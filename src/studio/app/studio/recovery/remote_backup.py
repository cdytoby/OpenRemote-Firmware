"""Has the remote write a backup, or restore one."""
import os
import time

from studio.jobs.factory_job import factory_job
from studio.recovery.backup_file import describe_backup
from studio.usb.firmware_version import version_at_least
from studio.usb.remote_connection import RemoteConnection

BACKUP_FIRMWARE = "7.1.0"  # the first that writes a backup when asked over USB


def save_backup(port, path):
    """Saves a full backup of the remote to a file on this computer.

    The remote writes it to its own card first, so it is the same file as one
    made in WebConfig or on the remote, and any of the three can restore it.
    """
    try:
        payload = _fetch_backup(port)
        summary = describe_backup(payload)
        if not summary.startswith("Full backup"):
            raise RuntimeError("The remote sent something other than a full backup.")
        _write_whole_file(path, payload)
    except Exception:
        factory_job.log("No backup was saved.")
        raise
    factory_job.log(summary + ".")
    factory_job.log("Backup saved to " + path)
    factory_job.finish()


def restore_backup(port, name):
    """Asks the remote to apply a backup already sitting in /backups."""
    with RemoteConnection(port) as remote:
        result = _run_backup_command(remote, "RESTORE " + name)
    return {"ok": True, "name": result.get("name") or name, "restarting": bool(result.get("restarting"))}


def _fetch_backup(port):
    with RemoteConnection(port) as remote:
        if not version_at_least(remote.firmware_version, BACKUP_FIRMWARE):
            raise RuntimeError("This remote runs firmware " + remote.firmware_version
                               + ", and a backup over USB needs " + BACKUP_FIRMWARE + " or newer. "
                               "Save the backup in WebConfig instead.")
        factory_job.log("The remote is writing the backup. Its screen shows the progress...")
        factory_job.update(progress=5)
        name = _run_backup_command(remote, "BACKUP").get("name")
        if not name:
            raise RuntimeError("The remote did not name the backup it wrote.")
        factory_job.log("Copying " + name + " to this computer. This takes several minutes...")
        return remote.read_file("/backups/" + name, _report_copying)


def _report_copying(received, total):
    factory_job.update(bytesSent=received, bytesTotal=total, progress=30 + received * 70 // total)


def _write_whole_file(path, payload):
    """Leaves an existing file as it is unless all of the new one can be written."""
    part = path + ".part"
    try:
        with open(part, "wb") as file:
            file.write(payload)
            file.flush()
            os.fsync(file.fileno())
        os.replace(part, path)
    except OSError:
        if os.path.exists(part):
            os.remove(part)
        raise


def _run_backup_command(remote, command):
    """Has the remote write or restore a backup, and waits for the result.

    Firmware 5.37+ queues the job on its loop - which is what raises the LCD's
    overlay and progress bar - and answers "started" at once, so Studio then
    asks ORUSB BACKUPSTATUS until the job has finished. The same loop answers
    USB, so that reply comes only once the job is done. Older firmware restores
    inline and its first reply is already the result.
    """
    result = remote.request(command, timeout=90)
    if not result.get("ok"):
        raise RuntimeError(result.get("error", "The remote refused."))
    deadline = time.time() + 600
    while result.get("started") or result.get("running"):
        if time.time() > deadline:
            raise RuntimeError("The remote did not finish within ten minutes.")
        time.sleep(1)
        result = remote.request("BACKUPSTATUS", timeout=600)
    if result.get("error"):
        raise RuntimeError(result["error"])
    return result
