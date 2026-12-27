"""The searchable index at the end of an OpenRemote.irdb, which the remote reads."""
import json
import os
import struct
import zlib

INDEX_MAGIC = b"ORIDX1\x00\x00"
INDEX_FORMAT_VERSION = 3
FOOTER_SIZE = 64
MAX_METADATA_BYTES = 4096


def append_index(db_path, metadata, plan):
    """Append the searchable index to the end of the SQLite .irdb file.

    SQLite takes its database size from the page count in its own header, so
    bytes appended after that are ignored by every reader - the file stays a
    perfectly valid SQLite database that Studio opens exactly as before. The
    remote does not parse SQLite at all; it reads a fixed 64-byte footer at the
    end of the file, which tells it where the appended sections start.

    Layout (version 3):
        [ SQLite database          ]  unchanged, byte for byte
        [ search section, TSV      ]  one line per device, sorted by brand
        [ detail section, zlib     ]  device records and shared code sets
        [ brand directory, TSV     ]  brand, offset, length, device count
        [ metadata, JSON           ]  under 4KB, the firmware's limit
        [ 64-byte footer           ]

    The metadata's "index" object names the sources and formats the search
    lines number, and where the brand directory is.
    """
    search_offset = db_path.stat().st_size
    detail_offset = search_offset + len(plan.search_bytes)
    brand_offset = detail_offset + len(plan.detail_bytes)
    meta_offset = brand_offset + len(plan.brand_bytes)
    meta_bytes = _metadata_bytes(metadata, plan, brand_offset)
    device_count = metadata["device_count"]

    footer = bytearray(FOOTER_SIZE)
    footer[0:8] = INDEX_MAGIC
    struct.pack_into("<QQQQII", footer, 8,
                     search_offset, len(plan.search_bytes),
                     detail_offset, len(plan.detail_bytes),
                     device_count, INDEX_FORMAT_VERSION)
    struct.pack_into("<I", footer, 48, zlib.crc32(plan.search_bytes))
    struct.pack_into("<QI", footer, 52, meta_offset, len(meta_bytes))

    with db_path.open("ab") as file:
        for section in (plan.search_bytes, plan.detail_bytes, plan.brand_bytes, meta_bytes, footer):
            file.write(section)
    return {"search_offset": search_offset, "search_bytes": len(plan.search_bytes),
            "detail_offset": detail_offset, "detail_bytes": len(plan.detail_bytes),
            "brand_offset": brand_offset, "brand_bytes": len(plan.brand_bytes),
            "meta_offset": meta_offset, "meta_bytes": len(meta_bytes),
            "device_count": device_count, "format_version": INDEX_FORMAT_VERSION}


def index_version(db_path):
    footer = _read_footer(db_path)
    return footer["version"] if footer else 0


def read_detail(db_path, offset, length):
    """One record's bytes from the detail section, decompressed for format 3."""
    footer = _read_footer(db_path)
    if not footer or length <= 0 or offset < 0 or offset + length > footer["detail_length"]:
        return None
    try:
        with open(db_path, "rb") as file:
            file.seek(footer["detail_offset"] + offset)
            data = file.read(length)
        return zlib.decompress(data) if footer["version"] >= 3 else data
    except (OSError, zlib.error):
        return None


def _metadata_bytes(metadata, plan, brand_offset):
    kept = ("database_name", "database_version", "created_date", "brand_count", "button_count", "format",
            "device_count")
    content = {key: metadata[key] for key in kept}
    content["index"] = {"sources": plan.sources, "formats": plan.formats,
                        "brands": {"offset": brand_offset, "length": len(plan.brand_bytes),
                                   "count": plan.brand_count}}
    content["sourceStats"] = [[source["name"], source["devices"], source["brands"], source["buttons"]]
                              for source in metadata["source_stats"]]
    data = json.dumps(content, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
    if len(data) >= MAX_METADATA_BYTES:
        raise RuntimeError("IRDB metadata grew past the remote's 4KB limit.")
    return data


def _read_footer(db_path):
    """The part of the 64-byte trailer that Studio needs, or None without one."""
    try:
        with open(db_path, "rb") as file:
            file.seek(-FOOTER_SIZE, os.SEEK_END)
            footer = file.read(FOOTER_SIZE)
    except OSError:
        return None
    if footer[:8] != INDEX_MAGIC:
        return None
    _, _, detail_offset, detail_length, _, version = struct.unpack_from("<QQQQII", footer, 8)
    return {"detail_offset": detail_offset, "detail_length": detail_length, "version": version}
