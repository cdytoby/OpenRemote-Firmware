import os
import sqlite3
from contextlib import closing

from studio.irdb.build_progress import build_progress
from studio.irdb.irdb_format import ACTIVE_DB

# Studio 2.86's separate database. Refused as OpenRemote.irdb: it has no index.
SEPARATE_LOGITECH_FORMAT = "logitech-harmony-irdb"


def replace_active_database(write_to):
    """write_to(file) writes the new database.

    Written beside the live copy and checked before it replaces it, so
    choosing the wrong file cannot destroy the database already loaded.
    """
    staging = ACTIVE_DB.with_name(ACTIVE_DB.name + ".upload")
    try:
        with open(staging, "wb") as file:
            write_to(file)
        if _database_format(staging) == SEPARATE_LOGITECH_FORMAT:
            raise RuntimeError("That is the old Logitech.irdb from Studio 2.86. Logitech devices are now part of "
                               "OpenRemote.irdb: rebuild it in IRDB Builder with Logitech Harmony ticked.")
        os.replace(staging, ACTIVE_DB)
    finally:
        staging.unlink(missing_ok=True)
    build_progress.update(bin_mb=ACTIVE_DB.stat().st_size / 1024 / 1024)


def _database_format(path):
    """The metadata 'format' of an .irdb file, or "" when it has none."""
    try:
        with closing(sqlite3.connect(f"file:{path}?mode=ro", uri=True)) as connection:
            row = connection.execute("SELECT value FROM metadata WHERE key='format'").fetchone()
        return row[0] if row else ""
    except sqlite3.Error:
        return ""
