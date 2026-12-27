"""The file transfers of the Recovery tab, run by transfer_job."""
from studio.jobs.transfer_job import transfer_job
from studio.usb.failure_diagnosis import with_diagnosis
from studio.usb.remote_connection import RemoteConnection


def send_recovery_file(port, file):
    remote = RemoteConnection(port)
    try:
        with remote:
            if file.is_signals_file:
                remote.write_ir_file(file.name, file.payload,
                                     transfer_job.progress("Sending IR device to the SD card..."))
                return "Installed " + file.name + "."
            path = "/backups/" + file.name
            remote.write_file(path, file.payload, transfer_job.progress("Sending backup to the SD card..."))
            return "Installed " + path + "."
    except Exception as error:
        raise with_diagnosis(error, port, remote.uptime)


def install_webconfig(port, payload):
    """Writes an HTML file to the remote's SD card as /www/index.html.

    This is the recovery path when a WebConfig install has left the web UI
    unreachable - the remote's own HTTP server cannot be used to replace a
    broken WebConfig, but the USB serial link is always available.
    """
    with RemoteConnection(port) as remote:
        remote.write_file("/www/index.html", payload, transfer_job.progress("Sending WebConfig to the SD card..."))
    return "Installed as /www/index.html. Reload WebConfig in your browser."
