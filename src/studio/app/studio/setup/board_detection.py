import re

from studio.firmware.device_spec import DEVICE_SPECS, REMOTE
from studio.jobs.factory_job import factory_job
from studio.setup import esptool_runner
from studio.setup.setup_selection import setup_selection
from studio.usb.download_mode import restart_board
from studio.usb.usb_lock import USB_LOCK


def detect_board(port):
    setup_selection.forget_board()
    setup_selection.firmware_installed = False
    factory_job.reset("detect", "Checking the USB board...", "setup")
    try:
        with USB_LOCK:
            spec = _ask_chip(port)
    except Exception as error:
        with USB_LOCK:
            leave_download_mode(port)
        problem = RuntimeError(str(error) + " Studio could not enter programming mode automatically. "
                               "Tap the remote's Reset button once, wait a moment, then press Detect again.")
        factory_job.fail(problem)
        raise problem
    setup_selection.set_board(port, spec)
    factory_job.finish(view=view_for(spec), status=spec.chip + " detected - this is " + spec.label + ".")
    return spec


def view_for(spec):
    return "setup" if spec is REMOTE else "dock"


def leave_download_mode(port):
    """restart_board() for the end of a job. Never hides that job's own result."""
    try:
        restart_board(port)
    except Exception as error:
        factory_job.log("Could not restart the board: " + str(error))


def _ask_chip(port):
    # Ask the board what it is rather than telling it. Studio flashes two
    # different chips now, and hardcoding esp32s3 here meant a dock either
    # failed to detect or - worse - detected as something it is not.
    output = esptool_runner.run_esptool(["--chip", "auto", "--port", port, "--baud", "115200",
                                         "--before", "default_reset", "--after", "no_reset", "chip_id"])
    spec = identify_chip(output)
    # Asking the chip puts it in download mode. Installing does that by
    # itself, so do not leave the remote dark until then, or for good if
    # nothing is installed. A dock runs on USB power, where unplugging
    # helps, and its USB port would disappear for a moment here.
    if spec is REMOTE:
        leave_download_mode(port)
    return spec


def identify_chip(esptool_output):
    """esptool announces the part it found as "Chip is ESP32-C3 (revision ...)".

    Reading that back is how Studio knows whether a remote or a dock is plugged
    in, which is what makes refusing the wrong firmware possible at all.
    """
    for spec in DEVICE_SPECS.values():
        if re.search(r"Chip is\s+" + re.escape(spec.chip) + r"\b", esptool_output, re.I):
            return spec
    found = re.search(r"Chip is\s+([A-Za-z0-9\-]+)", esptool_output, re.I)
    name = found.group(1) if found else "an unrecognised chip"
    raise RuntimeError("Studio found " + name + " on this port. It flashes the OpenRemote "
                       "remote (ESP32-S3) and dock (ESP32-C3) only.")
