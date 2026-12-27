"""The platform Studio runs on, its version, and where its files are."""
import os
import sys
from pathlib import Path

IS_WINDOWS = os.name == "nt"
IS_LINUX = sys.platform.startswith("linux")
IS_PACKAGED = getattr(sys, "frozen", False)

APP_DIR = Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parent.parent))
WEB_DIR = APP_DIR / "web"
FACTORY_DIR = APP_DIR / "factory"
FACTORY_SD_TEMPLATE = FACTORY_DIR / "sd_template"
# version.txt sits in src/studio, and beside the web folder in a package.
APP_VERSION = ((APP_DIR if IS_PACKAGED else APP_DIR.parent) / "version.txt").read_text(encoding="utf-8").strip()

if IS_WINDOWS:
    DATA_DIR = Path(os.environ.get("APPDATA", str(Path.home()))) / "OpenRemote Studio"
    CACHE_DIR = Path(os.environ.get("LOCALAPPDATA", str(DATA_DIR))) / "OpenRemote Studio" / "Cache"
else:
    # XDG Base Directory spec, with the documented fallbacks. A distro that
    # sets neither variable still lands on the standard ~/.local/share and
    # ~/.cache locations.
    DATA_DIR = Path(os.environ.get("XDG_DATA_HOME") or Path.home() / ".local" / "share") / "OpenRemoteStudio"
    CACHE_DIR = Path(os.environ.get("XDG_CACHE_HOME") or Path.home() / ".cache") / "OpenRemoteStudio"


def prepare_environment():
    if not (IS_WINDOWS or IS_LINUX):
        raise SystemExit("OpenRemote Studio runs on Windows and Linux only.")
    if IS_LINUX and IS_PACKAGED:
        _restore_system_library_path()
    DATA_DIR.mkdir(parents=True, exist_ok=True)


def _restore_system_library_path():
    # PyInstaller points LD_LIBRARY_PATH at its own libraries. The system programs
    # Studio starts (browser, file chooser) must not load those.
    original = os.environ.get("LD_LIBRARY_PATH_ORIG")
    if original is not None:
        os.environ["LD_LIBRARY_PATH"] = original
    else:
        os.environ.pop("LD_LIBRARY_PATH", None)
