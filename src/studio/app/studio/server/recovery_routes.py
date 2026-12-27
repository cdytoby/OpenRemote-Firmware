"""The Recovery tab. Its Prepare SD Card is in setup_routes."""
from studio.dialogs.file_dialogs import choose_backup_target
from studio.firmware.webconfig_file import require_complete_webconfig
from studio.jobs.factory_job import factory_job
from studio.jobs.transfer_job import transfer_job
from studio.recovery.recovery_file import RecoveryFile
from studio.recovery.recovery_transfer import install_webconfig, send_recovery_file
from studio.recovery.remote_backup import restore_backup, save_backup
from studio.recovery.remote_files import device_file_exists, reset_to_factory_settings
from studio.server.required_port import checked_port, required_port


def transfer_state(_request):
    return transfer_job.state


def back_up(request):
    factory_job.require_idle()
    body = request.json_body()
    port = required_port(body)
    path = choose_backup_target()
    if not path:
        return {"ok": False, "cancelled": True}
    factory_job.start(save_backup, port, path, operation="backup", status="Connecting to the remote...",
                      view="setup" if body.get("view") == "setup" else "recovery")
    return {"ok": True}


def restore(request):
    body = request.json_body()
    return restore_backup(required_port(body), body["name"])


def load_file(request):
    payload = request.body()
    port = checked_port(request.query("port"))
    file = RecoveryFile(request.query("name"), payload)
    transfer_job.start(send_recovery_file, port, file, total=len(payload))
    return {"ok": True, "name": file.name, "summary": file.summary, "backup": not file.is_signals_file}


def ir_file_exists(request):
    exists = device_file_exists(checked_port(request.query("port")), request.query("name"))
    return {"ok": True, "exists": exists}


def install_webconfig_file(request):
    payload = request.body()
    port = checked_port(request.query("port"))
    require_complete_webconfig(payload)
    transfer_job.start(install_webconfig, port, payload, total=len(payload))
    return {"ok": True}


def factory_reset(request):
    return reset_to_factory_settings(required_port(request.json_body()))


GET = {
    "/usb/transfer-status": transfer_state,
    "/usb/ir-exists": ir_file_exists,
}
POST = {
    "/usb/backup": back_up,
    "/usb/restore-backup": restore,
    "/usb/load-file": load_file,
    "/usb/install-webconfig": install_webconfig_file,
    "/usb/factory-reset": factory_reset,
}
