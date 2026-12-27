import json
import re
import zlib
from dataclasses import dataclass


@dataclass(frozen=True)
class IndexPlan:
    """The sections appended to the database, and every record's place in them.

    Version 3 exists because of the Logitech Harmony archive: 257,000 devices
    on top of OpenRemote's 14,500. The remote searches by reading the index
    off the SD card, about 2MB a second, so the size of that index is the
    search time.

    - Search lines are tab-separated, not JSON. Source and format are small
      numbers into lists kept in the metadata, and Logitech lines carry no
      protocol. That is about 60 bytes a device instead of 200.
    - Lines are sorted by brand, and a brand directory says where each
      brand's lines are. A query that names a brand reads only that brand's
      lines - "sony bravia" reads 2,000 lines instead of 272,000.
    - Detail records are zlib-compressed. A Logitech code set is shared by
      many devices and stored only once; devices point at it. Pronto hex
      compresses about 25:1, so 800MB of Logitech code sets become 31MB.

    Columns of a search line, in order: id, source index, format index,
    category, brand, model, button count, protocol, detail offset, detail
    length. The offset is relative to the detail section.
    """
    search_bytes: bytes
    detail_bytes: bytes
    brand_bytes: bytes
    brand_count: int
    sources: list
    formats: list
    placement: dict   # record id -> (offset, length) in the detail section


def plan_index(records, code_sets):
    records = sorted(records, key=lambda record: (index_field(record["brand"]).lower(),
                                                  index_field(record["model"]).lower(), record["id"]))
    detail_bytes, placement = _place_details(records, code_sets)
    sources = list(dict.fromkeys(record["source"] for record in records))
    formats = list(dict.fromkeys(record["format"] for record in records))
    lines = [_search_line(record, sources, formats, placement[record["id"]]) for record in records]
    brands = _brand_directory(records, lines)
    return IndexPlan(search_bytes=b"".join(lines), detail_bytes=detail_bytes,
                     brand_bytes="".join(brands).encode("utf-8"), brand_count=len(brands),
                     sources=sources, formats=formats, placement=placement)


def index_field(value):
    """One tab-separated search field: no tabs or newlines, no stray spaces."""
    return re.sub(r"[\t\r\n]+", " ", str(value or "")).strip()


def _place_details(records, code_sets):
    blobs = []
    placement = {}
    shared = {}
    offset = 0
    for record in records:
        code_set = record.get("codeset")
        if code_set not in shared:
            blob = code_sets[code_set] if code_set else _compressed_detail(record)
            place = (offset, len(blob))
            blobs.append(blob)
            offset += len(blob)
            if code_set:
                shared[code_set] = place
        else:
            place = shared[code_set]
        placement[record["id"]] = place
    return b"".join(blobs), placement


def _compressed_detail(record):
    detail = {
        "id": record["id"], "category": record["category"], "type": record["category"],
        "brand": record["brand"], "model": record["model"], "source": record["source"],
        "format": record["format"], "originalPath": record["original_path"],
        "buttonCount": record["button_count"], "commands": record["buttons"],
        "protocols": record["protocols"], "protocol": ", ".join(record["protocols"]),
        "irJson": json.dumps(record["ir"], ensure_ascii=False),
    }
    return zlib.compress(json.dumps(detail, ensure_ascii=False, separators=(",", ":")).encode("utf-8"), 9)


def _search_line(record, sources, formats, place):
    protocol = "" if record.get("codeset") else index_field(", ".join(record["protocols"]))[:48]
    fields = [index_field(record["id"]), sources.index(record["source"]), formats.index(record["format"]),
              index_field(record["category"]), _brand(record), index_field(record["model"]),
              record["button_count"], protocol, *place]
    return ("\t".join(map(str, fields)) + "\n").encode("utf-8")


def _brand(record):
    return index_field(record["brand"]) or "Unknown"


def _brand_directory(records, lines):
    """One line per run of records with the same brand: brand, offset, length, device count."""
    runs = []
    offset = 0
    for record, line in zip(records, lines):
        brand = _brand(record).lower()
        if not runs or runs[-1][0] != brand:
            runs.append([brand, offset, 0, 0])
        runs[-1][2] += len(line)
        runs[-1][3] += 1
        offset += len(line)
    return ["\t".join(map(str, run)) + "\n" for run in runs]
