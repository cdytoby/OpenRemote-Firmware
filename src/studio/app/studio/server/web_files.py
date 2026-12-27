from studio.environment import WEB_DIR

# Named here, because Windows can map .js to text/plain, which browsers refuse.
CONTENT_TYPES = {".html": "text/html; charset=utf-8", ".css": "text/css; charset=utf-8",
                 ".js": "text/javascript; charset=utf-8", ".png": "image/png"}


def read_web_file(url_path):
    """Returns the content type and contents of a file in the web folder, or None."""
    file = (WEB_DIR / (url_path.lstrip("/") or "index.html")).resolve()
    if not file.is_relative_to(WEB_DIR.resolve()) or file.suffix not in CONTENT_TYPES or not file.is_file():
        return None
    return CONTENT_TYPES[file.suffix], file.read_bytes()
