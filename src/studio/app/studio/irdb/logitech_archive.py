import json
import re
import zipfile
import zlib

from studio.irdb.build_progress import build_progress
from studio.irdb.irdb_format import (LOGITECH_FORMAT, LOGITECH_SOURCE, REMOTE_MAX_COMMANDS,
                                     single_spaced)
from studio.irdb.pronto import pronto_playable

# OpenRemote.irdb ids are hex SHA-1 prefixes, so an "lh" id can never collide.
ID_PREFIX = "lh"
# Logitech's deviceType codes, named from the models filed under each. Codes
# not listed are rare and land in "Other".
DEVICE_TYPES = {
    1: "TV", 2: "VCR", 3: "CD Player", 4: "Disc Player", 5: "Audio", 6: "Cassette Deck", 7: "Projector",
    8: "Computer", 9: "Game Console", 10: "Computer", 11: "CD Player", 12: "Set-top Box", 13: "TV", 14: "Set-top Box",
    15: "TV", 16: "Set-top Box", 18: "Set-top Box", 19: "Audio", 20: "Audio", 21: "Audio", 22: "Home Theater",
    23: "Disc Recorder", 24: "Lighting", 25: "Disc Player", 28: "Disc Player", 29: "Audio", 30: "Video Switch",
    32: "Home Theater", 33: "Media Player", 34: "Disc Recorder", 35: "Computer", 36: "Audio", 37: "TV", 38: "TV",
    44: "Other", 45: "Air Conditioner", 47: "Disc Recorder", 48: "TV", 52: "Streaming", 53: "Home Automation",
    999: "Home Automation"}


class LogitechArchive:
    """Reads the Logitech Harmony IR archive in place, without extracting the zip.

    Extracting it would put 1.3GB of 347,000 small files on disk just to read
    each one once.

    79% of Harmony devices share a byte-identical code set with another device,
    so code sets are stored once and devices point at them.
    """

    def __init__(self, archive):
        self._archive = archive
        names = archive.namelist()
        self._root = names[0].split("/", 1)[0] + "/"
        self._code_set_files = self._json_files(names, "codesets/")
        self._device_files = [name for name in self._json_files(names, "devices/")
                              if not name.endswith("/index.json")]
        if not self._code_set_files or not self._device_files:
            raise RuntimeError("The Logitech archive did not contain codesets/ and devices/ - "
                               "its layout may have changed.")
        self.code_sets = {}
        self._code_set_info = {}

    @classmethod
    def read(cls, zip_path):
        """Returns the device records and the code sets they share."""
        with zipfile.ZipFile(zip_path) as archive:
            logitech = cls(archive)
            logitech._read_code_sets()
            return logitech._read_devices(), logitech.code_sets

    def _json_files(self, names, folder):
        return [name for name in names if name.startswith(self._root + folder) and name.endswith(".json")]

    def _read_json(self, name):
        try:
            return json.loads(self._archive.read(name))
        except (ValueError, zipfile.BadZipFile):
            return {}

    def _read_code_sets(self):
        """A code set keeps only commands the remote can play, under
        readable names, at most REMOTE_MAX_COMMANDS of them, and is stored as zlib
        JSON [[name,pronto],...] - exactly what WebConfig and Studio import.
        """
        files = self._code_set_files
        build_progress.log(f"Reading {len(files)} Logitech code sets...")
        total = kept = 0
        for number, file in enumerate(files, 1):
            commands = self._read_json(file).get("commands") or []
            total += len(commands)
            rows, protocols = playable_commands(commands)
            if rows:
                kept += len(rows)
                name = file[len(self._root):]
                text = json.dumps(rows, ensure_ascii=False, separators=(",", ":"))
                self.code_sets[name] = zlib.compress(text.encode("utf-8"), 9)
                self._code_set_info[name] = len(rows), protocols
            if number % 2000 == 0:
                build_progress.update(current=f"Logitech code sets: {number} of {len(files)}")
        build_progress.log(f"Logitech code sets: {len(self.code_sets)} usable, {kept} of {total} commands kept")

    def _read_devices(self):
        records = []
        seen = set()
        skipped = 0
        for number, file in enumerate(self._device_files, 1):
            device = self._read_json(file)
            code_set = device.get("codeset")
            if code_set not in self._code_set_info:
                skipped += 1
                continue
            record = self._device_record(device, code_set)
            # The same model filed twice against the same codes is one device.
            identity = (record["brand"].lower(), record["model"].lower(), record["category"], code_set)
            if identity not in seen:
                seen.add(identity)
                records.append(record)
            if number % 10000 == 0:
                build_progress.update(current=f"Logitech devices: {number} of {len(self._device_files)}")
        build_progress.log(f"Logitech devices: {len(records)} added, {skipped} skipped with no playable codes")
        return records

    def _device_record(self, device, code_set):
        button_count, protocols = self._code_set_info[code_set]
        category = DEVICE_TYPES.get(device.get("deviceType"), "Other")
        brand = single_spaced(device.get("manufacturer")) or "Unknown"
        model = single_spaced(device.get("model")) or f"Device {device.get('globalDeviceId')}"
        return {"id": ID_PREFIX + str(device.get("globalDeviceId")), "category": category, "brand": brand,
                "model": model, "source": LOGITECH_SOURCE, "format": LOGITECH_FORMAT, "original_path": "",
                "button_count": button_count, "buttons": [], "protocols": protocols, "codeset": code_set,
                "search": " ".join([category, brand, model, "logitech harmony"]).lower()}


def playable_commands(commands):
    """Returns [name, pronto] rows and the protocols among them."""
    rows = []
    names = set()
    protocols = []
    for command in commands:
        pronto = str(command.get("pronto") or "").strip()
        if len(rows) >= REMOTE_MAX_COMMANDS or not pronto_playable(pronto):
            continue
        name = display_name(command.get("name"))
        if name.lower() in names:
            continue
        names.add(name.lower())
        rows.append([name, pronto])
        protocol = str(command.get("protocol") or "").strip()
        if protocol and protocol not in protocols:
            protocols.append(protocol)
    return rows, protocols


def display_name(name):
    """PowerToggle -> Power Toggle, Input1 -> Input 1, 3DInvert -> 3D Invert.

    A digit followed by a letter is not split, so "3D" and "16x9" stay whole.
    """
    text = re.sub(r"(?<=[a-z])(?=[A-Z])|(?<=[A-Z])(?=[A-Z][a-z])|(?<=[A-Za-z]{2})(?=[0-9])", " ", str(name or ""))
    return re.sub(r"[\s_]+", " ", text).strip() or "Command"
