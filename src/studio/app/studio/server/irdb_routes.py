"""The IRDB Builder and IRDB Browser tabs."""
import threading

from studio.dialogs.file_dialogs import choose_release_folder
from studio.irdb.build_progress import build_progress
from studio.irdb.database_builder import run_build
from studio.irdb.database_reader import database_info, device_detail, search_devices
from studio.irdb.database_upload import replace_active_database
from studio.irdb.ir_file_export import export_ir_file
from studio.server.required_port import required_port
from studio.usb.remote_connection import RemoteConnection


def build_state(_request):
    return build_progress.state


def loaded_database(_request):
    return database_info()


def search(request):
    return search_devices(request.query("q"), request.query("db"))


def device(request):
    return device_detail(request.query("id"))


def start_build(request):
    source_names = request.json_body().get("sources", [])
    if build_progress.is_running():
        return {"ok": True}
    folder = choose_release_folder()
    if not folder:
        raise RuntimeError("Save cancelled.")
    build_progress.start()
    threading.Thread(target=run_build, args=(folder, source_names), daemon=True).start()
    return {"ok": True}


def upload_database(request):
    replace_active_database(request.copy_body_to)
    return {"ok": True}


def send_device(request):
    """Copies a device's .ir file to the remote."""
    body = request.json_body()
    port = required_port(body)
    ir_file = export_ir_file(body.get("id", ""))
    with RemoteConnection(port) as remote:
        saved = remote.write_ir_file(ir_file["filename"], ir_file["text"].encode("utf-8"))
    return {**saved, "device": ir_file["device"], "commands": ir_file["commands"], "filename": ir_file["filename"]}


GET = {
    "/status": build_state,
    "/db-info": loaded_database,
    "/search": search,
    "/device": device,
}
POST = {
    "/start-build": start_build,
    "/upload-db": upload_database,
    "/usb/import-device": send_device,
}
