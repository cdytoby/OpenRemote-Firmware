"""Names and limits shared by building, reading and exporting an OpenRemote.irdb."""
import re

from studio.environment import DATA_DIR

ACTIVE_DB = DATA_DIR / "OpenRemote.irdb"

FLIPPER_FORMAT = "flipper_ir"
COMPACT_FORMAT = "probonopd_irdb_compact"
LIRC_FORMAT = "lirc"
LOGITECH_FORMAT = "logitech_pronto"
LOGITECH_SOURCE = "Logitech Harmony"

# The remote's own per-device limit, MAX_DEVICE_COMMANDS in the firmware.
REMOTE_MAX_COMMANDS = 200


def single_spaced(text):
    return re.sub(r"\s+", " ", str(text or "")).strip()
