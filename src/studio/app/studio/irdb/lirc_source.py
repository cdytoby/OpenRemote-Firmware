import re

from studio.irdb.device_names import guess_names
from studio.irdb.irdb_format import LIRC_FORMAT
from studio.irdb.source_files import device_record, is_remote_file, read_text


def read_lirc_source(source, root, seen_files):
    records = []
    for file in root.rglob("*"):
        if not is_remote_file(file):
            continue
        text = read_text(file)
        if "begin remote" not in text[:2000]:
            continue
        digest = seen_files.new_digest(file)
        if digest is None:
            continue
        path = file.relative_to(root)
        category, brand, model = guess_names(path)
        codes = parse_lirc_file(text)
        buttons = [code["name"] for code in codes]
        records.append(device_record(
            digest=digest, category=category, brand=brand, model=model, source=source,
            file_format=LIRC_FORMAT, path=path, buttons=buttons, protocols=["LIRC"], ir=codes,
            search_terms=[category, brand, model, file.stem, " ".join(buttons), source.name, "lirc"]))
    return records


def parse_lirc_file(text):
    name = re.search(r"name\s+([^\s]+)", text)
    remote = name.group(1) if name else ""
    codes = []
    in_codes = False
    for line in text.splitlines():
        line = line.strip()
        if line.startswith("begin codes"):
            in_codes = True
        elif line.startswith("end codes"):
            in_codes = False
        elif in_codes and not line.startswith("#"):
            words = line.split()
            if len(words) >= 2:
                codes.append({"name": words[0], "code": words[1], "remote": remote})
    return codes
