"""What the IRDB Browser shows of the loaded OpenRemote.irdb."""
import datetime as dt
import json
import sqlite3
from contextlib import closing

from studio.irdb.embedded_index import index_version, read_detail
from studio.irdb.irdb_format import ACTIVE_DB, LOGITECH_FORMAT, LOGITECH_SOURCE

SEARCH_LIMIT = 100
INTERNAL_COLUMNS = ("search", "detail_offset", "detail_length", "original_path")


def open_active_database():
    if not ACTIVE_DB.exists():
        raise RuntimeError("No OpenRemote.irdb loaded yet.")
    connection = sqlite3.connect(ACTIVE_DB)
    connection.row_factory = sqlite3.Row
    return closing(connection)


def database_info():
    with open_active_database() as connection:
        try:
            metadata = _read_metadata(connection)
            devices, brands, buttons = connection.execute(
                "SELECT COUNT(*),COUNT(DISTINCT LOWER(brand)),SUM(button_count) FROM remotes").fetchone()
            sources = json.loads(metadata.get("source_stats") or "[]") or _count_sources(connection)
        except (sqlite3.Error, ValueError) as error:
            raise RuntimeError("OpenRemote.irdb could not be read: " + str(error))
    file = ACTIVE_DB.stat()
    created = (metadata.get("created_date") or metadata.get("scrape_date_local") or metadata.get("scrape_date_utc")
               or dt.datetime.fromtimestamp(file.st_mtime).astimezone().isoformat(timespec="seconds"))
    return {"path": str(ACTIVE_DB), "devices": devices, "brands": brands, "buttons": buttons or 0,
            "sources": sources, "index_version": index_version(ACTIVE_DB),
            "version": metadata.get("database_version", ""), "build_date_short": created[:10],
            "size_mb": file.st_size / 1024 / 1024}


def search_devices(query, which="all"):
    """which: "all", "openremote" (everything but Logitech) or "logitech"."""
    terms = query.lower().split()
    clauses = ["search LIKE ?"] * len(terms)
    values = [f"%{term}%" for term in terms]
    if which in ("logitech", "openremote"):
        clauses.append("source=?" if which == "logitech" else "source<>?")
        values.append(LOGITECH_SOURCE)
    where = " AND ".join(clauses) or "1=1"
    with open_active_database() as connection:
        total = connection.execute(f"SELECT COUNT(*) FROM remotes WHERE {where}", values).fetchone()[0]
        rows = connection.execute(f"SELECT * FROM remotes WHERE {where} ORDER BY LOWER(brand),LOWER(model) "
                                  f"LIMIT {SEARCH_LIMIT}", values).fetchall()
    return {"results": [_search_result(row) for row in rows], "total": total}


def device_detail(device_id):
    with open_active_database() as connection:
        row = connection.execute("SELECT * FROM remotes WHERE id=?", (device_id,)).fetchone()
    if not row:
        raise RuntimeError("Device not found.")
    device = _device(row)
    if "ir_json" in device:
        # A database built before the payload was de-duplicated. Still readable,
        # so an older .irdb keeps working rather than silently losing its codes.
        device["ir"] = json.loads(device.pop("ir_json") or "[]")
        return device
    detail = _stored_detail(device)
    if detail is None:
        raise RuntimeError("This database's IR payload section is missing or unreadable. "
                           "Rebuild it in IRDB Builder.")
    if device["format"] == LOGITECH_FORMAT:
        device["ir"] = [{"name": name, "pronto": pronto} for name, pronto in detail]
        device["buttons"] = [name for name, _ in detail]
    else:
        device["ir"] = json.loads(detail.get("irJson") or "[]")
    return _without_internal_columns(device)


def _read_metadata(connection):
    try:
        return dict(connection.execute("SELECT key,value FROM metadata").fetchall())
    except sqlite3.Error:
        return {}


def _count_sources(connection):
    # A database built before Studio 2.87 recorded no breakdown.
    return [{"name": name, "devices": devices, "brands": brands, "buttons": buttons or 0}
            for name, devices, brands, buttons in connection.execute(
                "SELECT source,COUNT(*),COUNT(DISTINCT LOWER(brand)),SUM(button_count) FROM remotes "
                "GROUP BY source ORDER BY COUNT(*) DESC")]


def _device(row):
    device = dict(row)
    device["buttons"] = json.loads(device.pop("buttons_json") or "[]")
    device["protocols"] = json.loads(device.pop("protocols_json") or "[]")
    return device


def _search_result(row):
    device = _device(row)
    if device["format"] == LOGITECH_FORMAT:
        # Logitech rows keep their names in the shared code set only.
        device["buttons"] = [name for name, _ in _stored_detail(device) or []]
    return _without_internal_columns(device)


def _stored_detail(device):
    blob = read_detail(ACTIVE_DB, device.get("detail_offset") or 0, device.get("detail_length") or 0)
    try:
        return json.loads(blob) if blob else None
    except ValueError:
        return None


def _without_internal_columns(device):
    return {key: value for key, value in device.items() if key not in INTERNAL_COLUMNS}
