import json

BACKUP_CATEGORIES = {"full-backup", "devices", "learned", "activities", "macros",
                     "icons", "themes", "widgets", "learned-device", "device"}


def describe_backup(payload):
    """Validates a backup file and summarises it, or raises.

    Accepts a full backup and any single-category export (themes, icons,
    devices, ...), plus a single learned-device .ir JSON. Anything else is
    refused before a byte is sent, so a stray file cannot land in /backups.
    """
    try:
        document = json.loads(payload.decode("utf-8"))
    except ValueError:
        raise RuntimeError("That file is not valid JSON, so it is not an OpenRemote backup.")
    if not isinstance(document, dict):
        raise RuntimeError("That file is not an OpenRemote backup.")
    category = str(document.get("category") or "")
    backup_format = str(document.get("format") or "")
    if category not in BACKUP_CATEGORIES and not backup_format.startswith("OpenRemote"):
        raise RuntimeError("That JSON is not an OpenRemote backup (no recognised category).")
    if category == "full-backup":
        return _describe_full_backup(document)
    if category in ("learned-device", "device"):
        return _describe_device(document, category)
    if category:
        return _describe_category(document, category)
    return backup_format


def _describe_full_backup(document):
    counts = document.get("counts") or {}
    kinds = ("devices", "activities", "macros", "icons", "themes")
    return "Full backup - " + ", ".join(f"{counts.get(kind, 0)} {kind}" for kind in kinds)


def _describe_device(document, category):
    # "device" is WebConfig 3.26's Backup Device export: the same shape as
    # the older learned-device file but for any kind of device, so it says
    # which - infrared, RF433, Homebridge, MQTT, Home Assistant or
    # Bluetooth - rather than calling a Homebridge accessory a learned IR
    # device.
    device = document.get("device") or {}
    commands = device.get("commands")
    count = len(commands) if isinstance(commands, list) else 0
    kind = "learned IR device"
    if category == "device":
        # The label already reads as a noun ("Homebridge accessory",
        # "Bluetooth remote"), so appending "device" to it doubles up.
        label = str(document.get("deviceKindLabel") or document.get("deviceKind") or "").strip()
        kind = label or "OpenRemote device"
    return f"{kind} - {device.get('name') or 'unnamed'}, {count} command(s)"


def _describe_category(document, category):
    items = document.get("items")
    if not isinstance(items, list):
        return f"{category} backup - {1 if document.get('device') else 0} item(s)"
    summary = f"{category} backup - {len(items)} item(s)"
    # A devices export records file-backed Studio/IRDB devices by path
    # only - unlike a full backup it carries no copy of the .ir bytes. The
    # device record restores either way, but it will have nothing to send
    # unless that file is still in /devices, so say so before it looks
    # like a silent failure.
    external = [item.get("name") or "unnamed" for item in items
                if isinstance(item, dict) and item.get("fileBacked") and item.get("filePath")]
    if external:
        names = ", ".join(external[:4]) + (", ..." if len(external) > 4 else "")
        summary += f" ({len(external)} need their .ir file already in /devices: {names})"
    return summary
