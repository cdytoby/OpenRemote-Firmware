"""The files Studio puts on the remote's SD card, as (path on the card, contents)."""
import json
from pathlib import Path

from app.environment import APP_VERSION, FACTORY_SD_TEMPLATE

WEBCONFIG_PATH = "/www/index.html"


def required_card_files(webconfig, firmware_version):
    """webconfig is None to keep the one on the card, whose version Studio does not know."""
    version_info = json.dumps({
        "firmwareVersion": firmware_version,
        "webConfigVersion": webconfig["version"] if webconfig else "unknown",
        "preparedBy": "OpenRemote Studio " + APP_VERSION,
    }, indent=2) + "\n"
    files = [("/config/version.json", version_info.encode("utf-8"))]
    if webconfig:
        files.insert(0, (WEBCONFIG_PATH, Path(webconfig["path"]).read_bytes()))
    return files


def runtime_config_file():
    return "/config/runtime.json", (FACTORY_SD_TEMPLATE / "config" / "runtime.json").read_bytes()


def default_library_files():
    # Default themes: the .rgb565 wallpapers the LCD renders, their PNG
    # previews and themes.json. The matching _source.png originals are
    # deliberately not bundled - they are ~5.6 MB that only WebConfig's
    # re-crop editor ever reads, and this link is 460800 baud.
    return _template_files("icons/Default") + _template_files("themes/Default")


def _template_files(folder):
    root = FACTORY_SD_TEMPLATE / folder
    return [(f"/{folder}/{source.relative_to(root).as_posix()}", source.read_bytes())
            for source in sorted(root.rglob("*"))
            if source.is_file() and not source.name.startswith(".")]
