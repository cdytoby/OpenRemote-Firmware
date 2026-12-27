import json
import sqlite3
from contextlib import closing


def write_database(db_path, records, metadata, plan):
    """Writes the SQLite half of the .irdb.

    Deliberately WITHOUT the IR payloads. They live once, in the detail section
    appended after this database, and each row carries the offset and length
    that locate them there. Studio seeks to them exactly as the remote does.

    Keeping them in the table as well was costing 80MB on a real 14,551 device
    database - 104.8MB became 207.7MB once the detail section was appended - and
    every byte of that duplicate then had to travel to the remote over Wi-Fi.
    """
    with closing(sqlite3.connect(db_path)) as connection:
        cursor = connection.cursor()
        cursor.execute("PRAGMA journal_mode=OFF")
        cursor.execute("PRAGMA synchronous=OFF")
        cursor.execute("CREATE TABLE metadata(key TEXT PRIMARY KEY,value TEXT)")
        cursor.execute(
            "CREATE TABLE remotes(id TEXT PRIMARY KEY,category TEXT,brand TEXT,model TEXT,source TEXT,format TEXT,"
            "original_path TEXT,button_count INTEGER,buttons_json TEXT,protocols_json TEXT,"
            "detail_offset INTEGER,detail_length INTEGER,search TEXT)")
        # No index on search: Studio matches it with LIKE '%term%', which no index
        # can serve, and at 272,000 rows it cost 16MB for nothing.
        cursor.execute("CREATE INDEX idx_brand_model ON remotes(brand,model)")
        cursor.execute("CREATE INDEX idx_source ON remotes(source)")
        cursor.executemany("INSERT INTO metadata VALUES(?,?)",
                           [(key, value if isinstance(value, str) else json.dumps(value))
                            for key, value in metadata.items()])
        cursor.executemany("INSERT INTO remotes VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?)",
                           [_row(record, *plan.placement[record["id"]]) for record in records])
        connection.commit()


def _row(record, detail_offset, detail_length):
    return (record["id"], record["category"], record["brand"], record["model"], record["source"],
            record["format"], record["original_path"], record["button_count"],
            json.dumps(record["buttons"], ensure_ascii=False),
            json.dumps(record["protocols"], ensure_ascii=False),
            detail_offset, detail_length, record["search"])
