"""What the Setup, Dock and Recovery tabs start as a job."""
import time

from studio.jobs.factory_job import factory_job
from studio.setup.board_flashing import flash_firmware
from studio.setup.remote_sd_setup import FORMAT_ANY_CARD, FORMAT_UNREADABLE_CARD, RemoteSdSetup
from studio.setup.setup_selection import setup_selection


def install_firmware(port):
    installed = flash_firmware(port)
    factory_job.finish(status=installed)


def install_firmware_and_sd(port, format_card):
    """Step 2 of Setup New Remote: firmware, then the SD card, as one action.

    The SD card cannot be prepared first - preparing it talks to the running
    OpenRemote firmware over USB, which does not exist yet on a blank board.
    So the firmware is installed, given time to boot, and the card is then
    prepared through it.
    """
    flash_firmware(port)
    factory_job.update(operation="remote-sd", progress=2)
    factory_job.log("Firmware installed. Waiting for the remote to restart...")
    time.sleep(9)
    RemoteSdSetup(port, format_card, setup_selection.verified_firmware()["version"]).run()


def format_unreadable_card(port):
    """Finishes a setup that stopped because the remote cannot read its card."""
    RemoteSdSetup(port, FORMAT_UNREADABLE_CARD, setup_selection.verified_firmware()["version"]).run()


def recover_sd_card(port):
    """The Recovery tab's Prepare SD Card: formats the card, whatever is on it.

    It needs a WebConfig but no firmware, because the remote is already flashed.
    """
    RemoteSdSetup(port, FORMAT_ANY_CARD, firmware_version="unknown").run()
