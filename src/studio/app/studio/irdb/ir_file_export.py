"""Turns a device of the database into a Flipper .ir file, which the remote can use."""
import re

from studio.irdb.database_reader import device_detail
from studio.irdb.irdb_format import (COMPACT_FORMAT, FLIPPER_FORMAT, LOGITECH_FORMAT, REMOTE_MAX_COMMANDS,
                                     single_spaced)

SUPPORTED_PROTOCOLS = {"NEC", "NECext", "NEC1", "Samsung32", "RC5", "RC5X", "RC6", "SIRC", "SIRC15", "SIRC20"}


def export_ir_file(device_id):
    device = device_detail(device_id)
    signal_writers = {FLIPPER_FORMAT: _flipper_signals, COMPACT_FORMAT: _compact_signals,
                      LOGITECH_FORMAT: _logitech_signals}
    if device["format"] not in signal_writers:
        raise RuntimeError("This IRDB record cannot be exported as a .ir file yet.")
    signals = signal_writers[device["format"]](device["ir"])
    if not signals:
        raise RuntimeError("This IRDB record does not contain any usable IR commands.")
    lines = ["Filetype: IR signals file", "Version: 1"]
    for index, (name, fields) in enumerate(signals):
        lines += ["#", "name: " + signal_name(name, index), *fields]
    return {"filename": _file_name(device), "text": "\n".join(lines) + "\n",
            "device": single_spaced(device["brand"] + " " + device["model"]) or "IR Device",
            "commands": len(signals)}


def signal_name(name, index):
    text = re.sub(r"\s+", "_", str(name or "").strip())
    return re.sub(r"[^A-Za-z0-9_+-]+", "_", text).strip("_") or f"Command_{index + 1}"


def _file_name(device):
    name = re.sub(r"[^A-Za-z0-9-]+", "_", device["brand"] + "_" + device["model"]).strip("_") or "ir_device"
    return name[:48] + "_" + device["id"][:8] + ".ir"


def _flipper_signals(entries):
    return [(entry["name"], _flipper_fields(entry)) for entry in entries if entry.get("name")]


def _flipper_fields(entry):
    signal_type = entry.get("type") or "parsed"
    fields = ["type: " + signal_type]
    if signal_type == "raw":
        fields.append("frequency: " + (entry.get("frequency") or "38000"))
        fields.append("duty_cycle: " + (entry.get("duty_cycle") or "0.33"))
        if entry.get("data"):
            fields.append("data: " + entry["data"])
    else:
        fields += [f"{key}: {entry[key]}" for key in ("protocol", "address", "command") if key in entry]
    return fields


def _logitech_signals(entries):
    return [(entry["name"], ["type: pronto", "data: " + entry["pronto"]])
            for entry in entries[:REMOTE_MAX_COMMANDS]]


def _compact_signals(entries):
    """Reads the rows functionname,protocol,device,subdevice,function."""
    signals = []
    for line in entries[0]["raw"].splitlines()[1:]:
        cells = line.split(",")
        try:
            device, subdevice, function = (int(cell) for cell in cells[2:5])
        except ValueError:
            continue
        protocol, address = cells[1].strip(), device
        if protocol.upper().startswith("NEC"):
            protocol = "NEC"
            if subdevice >= 0:
                protocol, address = "NECext", ((device & 255) << 8) | (subdevice & 255)
        if protocol not in SUPPORTED_PROTOCOLS:
            continue
        signals.append((cells[0].strip() or "Command",
                        ["type: parsed", "protocol: " + protocol, f"address: {address}", f"command: {function}"]))
        if len(signals) >= REMOTE_MAX_COMMANDS:
            break
    return signals
