import json

from studio.environment import FACTORY_DIR
from studio.firmware.device_spec import DEVICE_SPECS, DOCK, REMOTE
from studio.jobs.factory_job import factory_job
from studio.setup import esptool_runner
from studio.setup.board_detection import leave_download_mode
from studio.setup.setup_selection import setup_selection
from studio.usb.serial_port import SERIAL_BAUD
from studio.usb.usb_lock import USB_LOCK


def flash_firmware(port):
    """Returns what was installed, for the job's status."""
    setup_selection.require_board(port)
    firmware = setup_selection.verified_firmware()
    board = DEVICE_SPECS[setup_selection.detected_device]
    _require_matching_device(firmware, board)
    factory_job.update(operation="flash", progress=2, status="Connecting to the " + board.chip + " bootloader...")
    setup_selection.firmware_installed = False
    _flash(port, firmware["path"], board, retry="Install")
    setup_selection.firmware_installed = True
    return board.label + " firmware " + firmware["version"] + " installed and verified."


def flash_sensor_test(port):
    setup_selection.require_board(port)
    # Sensor Test exercises the remote's display, SD card and microphone. None
    # of that exists on a dock, and the image is built for the wrong chip.
    if setup_selection.detected_device != REMOTE.key:
        raise RuntimeError("Sensor Test is for the OpenRemote remote. The board plugged in "
                           "is the dock, which has none of the hardware it tests.")
    factory_job.update(progress=2)
    _flash(port, setup_selection.verified_sensor_test()["path"], REMOTE, retry="Install Sensor Test")
    setup_selection.firmware_installed = False
    factory_job.finish(status="Sensor Test installed and verified. To return to OpenRemote, choose its "
                              "firmware and press Install.")


def write_complete_image(port, image, spec):
    """Writes a complete image: bootloader, partition table and application.

    In one piece from 0x0, so it also erases the NVS partition at 0x9000-0xE000.
    The remote keeps its settings on the SD card and loads them from there at
    every start; since firmware 7.1 that includes Bluetooth pairings and a copy
    of the battery history. From older firmware, those two are lost.
    """
    manifest = json.loads((FACTORY_DIR / "manifest.json").read_text(encoding="utf-8"))
    with USB_LOCK:
        try:
            esptool_runner.run_esptool([
                "--chip", spec.esptool_chip, "--port", port, "--baud", str(SERIAL_BAUD),
                "--before", "default_reset", "--after", "hard_reset", "write_flash",
                "--flash_mode", manifest["flashMode"],
                "--flash_freq", manifest["flashFrequency"],
                "--flash_size", "4MB" if spec is DOCK else manifest["flashSize"],
                "0x0", str(image),
            ])
        except Exception:
            leave_download_mode(port)
            raise


def _flash(port, image, spec, retry):
    try:
        write_complete_image(port, image, spec)
    except Exception as error:
        raise RuntimeError(str(error) + " Keep the USB cable connected. Tap the remote's Reset button once, "
                           "wait a moment, then press " + retry + " again.")


def _require_matching_device(firmware, board):
    # The check the whole exercise exists for. Both halves were established
    # independently - the board said what chip it is, the image says what it is
    # built for - so a mismatch is refused before a single byte is written.
    # Writing remote firmware into a dock leaves it dead until someone
    # re-flashes it over USB, and the two .bin files look alike in a file
    # picker.
    built_for = DEVICE_SPECS[firmware["device"]]
    if built_for is not board:
        raise RuntimeError(f"That is {built_for.label} firmware ({built_for.chip}) and the board plugged in is "
                           f"{board.label} ({board.chip}). Studio will not install it. Choose the "
                           f"{board.label} firmware instead.")
