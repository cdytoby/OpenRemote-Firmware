def required_port(body):
    return checked_port(body.get("port"))


def checked_port(port):
    port = (port or "").strip()
    if not port:
        raise RuntimeError("Choose the USB serial port first.")
    return port
