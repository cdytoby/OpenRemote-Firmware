"""Lets the tests import Studio. Import this before anything of it."""
import os
import sys
import tempfile
from pathlib import Path

# Keep Studio's data folders away from the real ones.
FOLDER = tempfile.TemporaryDirectory(ignore_cleanup_errors=True)
for name in ("APPDATA", "LOCALAPPDATA", "XDG_DATA_HOME", "XDG_CACHE_HOME"):
    os.environ[name] = FOLDER.name
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "app"))
