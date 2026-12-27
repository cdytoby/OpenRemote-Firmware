import hashlib
import re
from pathlib import Path

MIN_BYTES = 256
MAX_BYTES = 4 * 1024 * 1024


def inspect_webconfig_file(path):
    path = Path(path).expanduser().resolve()
    if path.suffix.lower() not in (".html", ".htm") or not path.is_file():
        raise RuntimeError("Choose an OpenRemote WebConfig .html file.")
    size = path.stat().st_size
    if not MIN_BYTES <= size <= MAX_BYTES:
        raise RuntimeError("The selected WebConfig file has an unexpected size.")
    data = path.read_bytes()
    text = data[:256 * 1024].decode("utf-8", "ignore")
    match = (re.search(r'<meta\s+name=["\']openremote-webconfig-version["\']\s+content=["\']([^"\']+)', text, re.I)
             or re.search(r"OpenRemote\s+Web\s+Config\s+v([0-9]+(?:\.[0-9]+)+)", text, re.I))
    if not match or "<html" not in text.lower():
        raise RuntimeError("This is not a versioned OpenRemote WebConfig HTML file.")
    return {"path": str(path), "name": path.name, "version": match.group(1),
            "bytes": size, "sha256": hashlib.sha256(data).hexdigest()}


def require_complete_webconfig(payload):
    if not payload:
        raise RuntimeError("Choose a WebConfig .html file first.")
    head = payload[:768].lower()
    if b"<html" not in head or b"openremote-webconfig-version" not in head:
        raise RuntimeError("That file is not an OpenRemote WebConfig .html.")
    if b"</html>" not in payload[-512:].lower():
        raise RuntimeError("That WebConfig file looks truncated (no closing </html>).")
