from studio.irdb.device_names import IGNORED_FOLDERS, guess_names
from studio.irdb.irdb_format import FLIPPER_FORMAT
from studio.irdb.source_files import device_record, read_text


def read_flipper_source(source, root, seen_files):
    records = []
    for file in root.rglob("*.ir"):
        path = file.relative_to(root)
        if any(part.lower() in IGNORED_FOLDERS for part in path.parts):
            continue
        digest = seen_files.new_digest(file)
        if digest is None:
            continue
        category, brand, model = guess_names(path)
        buttons, protocols, signals = parse_signals_file(read_text(file))
        records.append(device_record(
            digest=digest, category=category, brand=brand, model=model, source=source,
            file_format=FLIPPER_FORMAT, path=path, buttons=buttons, protocols=protocols, ir=signals,
            search_terms=[category, brand, model, file.stem, " ".join(buttons), " ".join(protocols), source.name]))
    return records


def parse_signals_file(text):
    """Returns the button names, the protocols, and every signal's fields."""
    signals = []
    signal = {}
    for line in text.splitlines():
        line = line.strip()
        if not line or line.startswith("#") or ":" not in line:
            continue
        key, value = line.split(":", 1)
        key = key.strip().lower().replace(" ", "_")
        if key == "name" and signal:
            signals.append(signal)
            signal = {}
        signal[key] = value.strip()
    if signal:
        signals.append(signal)
    # Keyed by lower case, so that the first spelling of a name is the one kept.
    buttons = {}
    for signal in signals:
        if signal.get("name"):
            buttons.setdefault(signal["name"].lower(), signal["name"])
    protocols = {signal["protocol"] for signal in signals if signal.get("protocol")}
    return list(buttons.values()), sorted(protocols), signals
