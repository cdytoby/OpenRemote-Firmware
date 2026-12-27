from studio.usb.remote_connection import RemoteConnection


def device_file_exists(port, name):
    with RemoteConnection(port, handshake_timeout=20) as remote:
        return remote.file_size("/devices/" + name) is not None


def reset_to_factory_settings(port):
    with RemoteConnection(port) as remote:
        result = remote.request("FACTORYRESET", timeout=60)
    if not result.get("ok"):
        raise RuntimeError(result.get("error", "The remote rejected the factory reset."))
    return result
