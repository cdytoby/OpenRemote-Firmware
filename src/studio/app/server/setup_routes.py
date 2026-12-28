"""The Setup Remote and Set Up a New Dock tabs, and the job they share with Recovery."""
from app.dialogs.file_dialogs import choose_firmware_file, choose_sensor_test_file, choose_webconfig_file
from app.firmware.device_spec import DOCK
from app.jobs.factory_job import factory_job
from app.server.required_port import required_port
from app.setup.board_detection import detect_board
from app.setup.board_flashing import flash_sensor_test
from app.setup.remote_sd_setup import FORMAT_ANY_CARD, FORMAT_FIRMWARE, KEEP_CARD
from app.setup.setup_jobs import (format_unreadable_card, install_firmware, install_firmware_and_sd,
                                     recover_sd_card)
from app.setup.setup_selection import setup_selection
from app.usb.firmware_version import version_at_least


def job_state(_request):
    return factory_job.state


def selection(_request=None):
    return {"ok": True, "selection": setup_selection.as_json()}


def detect(request):
    factory_job.require_idle()
    detect_board(required_port(request.json_body()))
    return selection()


def choose_firmware(_request):
    return _choose(choose_firmware_file, setup_selection.choose_firmware)


def choose_webconfig(_request):
    return _choose(choose_webconfig_file, setup_selection.choose_webconfig)


def choose_sensor_test(_request):
    return _choose(choose_sensor_test_file, setup_selection.choose_sensor_test)


def install_sensor_test(request):
    port = required_port(request.json_body())
    setup_selection.verified_sensor_test()
    factory_job.start(flash_sensor_test, port, operation="sensor", view="setup",
                      status="Connecting to the ESP32-S3 bootloader...")
    return {"ok": True}


def install_dock(request):
    port = required_port(request.json_body())
    setup_selection.verified_firmware()
    return _start_dock_installation(port)


def install_remote(request):
    body = request.json_body()
    port = required_port(body)
    firmware = setup_selection.verified_firmware()
    # A dock is firmware and nothing else: no SD card, no WebConfig, no
    # icon or theme libraries. Requiring a WebConfig .html here - and
    # then running the SD preparation - would be asking for files that
    # have nowhere to go on an ESP32-C3.
    if setup_selection.detected_device == DOCK.key:
        return _start_dock_installation(port)
    format_card = FORMAT_ANY_CARD if body.get("formatCard") else KEEP_CARD
    # A formatted card has no WebConfig left to keep.
    if format_card:
        setup_selection.verified_webconfig()
    else:
        setup_selection.verified_webconfig_if_chosen()
    # Before anything is written: older firmware cannot format, and
    # would leave the remote half set up.
    if format_card and not version_at_least(firmware["version"], FORMAT_FIRMWARE):
        raise RuntimeError("Firmware " + firmware["version"] + " cannot format the SD card. Choose firmware "
                           + FORMAT_FIRMWARE + " or newer, or turn off Format SD card.")
    factory_job.start(install_firmware_and_sd, port, format_card, operation="install-all", view="setup",
                      status="Installing firmware...")
    return {"ok": True}


def prepare_sd_card(request):
    body = request.json_body()
    port = required_port(body)
    setup_selection.verified_webconfig()
    recovery = bool(body.get("recovery"))
    factory_job.start(recover_sd_card if recovery else format_unreadable_card, port,
                      operation="remote-sd", view="recovery" if recovery else "setup",
                      status="Preparing the SD card inside the remote...")
    return {"ok": True}


def _start_dock_installation(port):
    factory_job.start(install_firmware, port, operation="flash", view="dock",
                      status="Installing dock firmware...")
    return {"ok": True}


def _choose(ask, select):
    path = ask()
    if not path:
        return {"ok": False, "cancelled": True}
    select(path)
    return selection()


GET = {
    "/setup/status": job_state,
    "/setup/info": selection,
}
POST = {
    "/setup/detect": detect,
    "/setup/choose-firmware": choose_firmware,
    "/setup/choose-webconfig": choose_webconfig,
    "/setup/choose-sensor": choose_sensor_test,
    "/setup/flash-sensor": install_sensor_test,
    "/setup/flash": install_dock,
    "/setup/install-all": install_remote,
    "/setup/prepare-remote-sd": prepare_sd_card,
}
