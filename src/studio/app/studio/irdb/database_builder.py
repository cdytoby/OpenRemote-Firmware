import datetime as dt
import json
import shutil
from pathlib import Path

from studio.environment import APP_VERSION, CACHE_DIR
from studio.irdb.build_progress import build_progress
from studio.irdb.compact_source import read_compact_source
from studio.irdb.database_writer import write_database
from studio.irdb.embedded_index import append_index
from studio.irdb.flipper_source import read_flipper_source
from studio.irdb.index_plan import plan_index
from studio.irdb.irdb_format import ACTIVE_DB
from studio.irdb.irdb_source import IRDB_SOURCES
from studio.irdb.lirc_source import read_lirc_source
from studio.irdb.logitech_archive import LogitechArchive
from studio.irdb.seen_files import SeenFiles
from studio.irdb.source_download import download_source, extract_source
from studio.irdb.source_files import hash_file

SOURCE_READERS = {"flipper": read_flipper_source, "compact": read_compact_source, "lirc": read_lirc_source}
# The share of the progress bar that reading the sources takes.
SOURCES_PERCENT = 62


def run_build(save_folder, source_names):
    try:
        build_database(save_folder, source_names)
        build_progress.finish()
    except Exception as error:
        build_progress.fail(error)


def build_database(save_folder, source_names):
    sources = [source for source in IRDB_SOURCES if source.name in source_names]
    if not sources:
        raise RuntimeError("No sources selected.")
    release = CACHE_DIR / "release_v1"
    if release.exists():
        shutil.rmtree(release)
    release.mkdir(parents=True)

    records, code_sets = _read_sources(sources, CACHE_DIR / "cache")
    build_progress.log("Creating OpenRemote.irdb database...")
    build_progress.update(progress=78)
    records.sort(key=lambda record: (record["category"].lower(), record["brand"].lower(), record["model"].lower()))
    metadata = _metadata(records, sources)
    db_path = release / "OpenRemote.irdb"
    embedded = _write_irdb(db_path, records, code_sets, metadata)
    _write_release_texts(release, db_path, metadata, embedded)

    shutil.copy2(db_path, ACTIVE_DB)
    build_progress.update(bin_mb=db_path.stat().st_size / 1024 / 1024)
    target = Path(save_folder) / f"OpenRemote.irdb v{metadata['database_version']}"
    if target.exists():
        shutil.rmtree(target)
    shutil.copytree(release, target)
    shutil.rmtree(release, ignore_errors=True)
    build_progress.log(f"Finished. OpenRemote.irdb release saved to {target}")


def _read_sources(sources, cache):
    records = []
    code_sets = {}
    seen_files = SeenFiles()
    for number, source in enumerate(sources, 1):
        zip_path = download_source(source, cache)
        if source.type == "logitech":
            build_progress.log(f"Reading {source.name}...")
            found, code_sets = LogitechArchive.read(zip_path)
            # 220MB that is never read again; the next build downloads a fresh copy.
            zip_path.unlink(missing_ok=True)
        else:
            root = extract_source(zip_path, cache / ("extract_" + source.folder_name))
            build_progress.log(f"Scanning {source.name}...")
            found = SOURCE_READERS[source.type](source, root, seen_files)
        records.extend(found)
        build_progress.log(f"Records so far: {len(records)}")
        build_progress.update(records=len(records), progress=int(number / len(sources) * SOURCES_PERCENT))
    return records, code_sets


def _metadata(records, sources):
    now = dt.datetime.now().astimezone()
    created = now.isoformat(timespec="seconds")
    names = dict.fromkeys(record["source"] for record in records)
    return {"database_name": "OpenRemote IRDB", "database_version": now.strftime("%Y.%m.%d.%H%M"),
            "created_date": created, "scrape_date_local": created, "device_count": len(records),
            "brand_count": _count_brands(records), "button_count": _count_buttons(records),
            "builder_version": APP_VERSION, "format": "sqlite-irdb",
            "sources": [source.name for source in sources],
            "source_stats": [_source_stats(name, [record for record in records if record["source"] == name])
                             for name in names]}


def _source_stats(name, records):
    return {"name": name, "devices": len(records), "brands": _count_brands(records),
            "buttons": _count_buttons(records)}


def _count_brands(records):
    return len({record["brand"].lower() for record in records})


def _count_buttons(records):
    return sum(record["button_count"] for record in records)


def _write_irdb(db_path, records, code_sets, metadata):
    # Planned first: the rows need to know where their payloads will land.
    build_progress.log("Planning the search index...")
    plan = plan_index(records, code_sets)
    write_database(db_path, records, metadata, plan)
    # Appended last, so the SQLite file above is complete and closed first.
    build_progress.log("Embedding the searchable index into OpenRemote.irdb...")
    embedded = append_index(db_path, metadata, plan)
    build_progress.log(f"Embedded index: {embedded['search_bytes'] / 1024 / 1024:.2f} MB searchable, "
                       f"{embedded['detail_bytes'] / 1024 / 1024:.1f} MB of compressed device detail, "
                       f"{embedded['device_count']} devices")
    return embedded


def _write_release_texts(release, db_path, metadata, embedded):
    manifest = {**metadata, "irdb_sha256": hash_file(db_path, "sha256"),
                "irdb_size_bytes": db_path.stat().st_size, "embedded_index": embedded}
    (release / "Database Manifest.json").write_text(json.dumps(manifest, ensure_ascii=False, indent=2),
                                                    encoding="utf-8")
    breakdown = "".join(f"  {source['name']}: {source['devices']} devices, {source['brands']} brands, "
                        f"{source['buttons']} buttons\n" for source in metadata["source_stats"])
    (release / "Release Notes.txt").write_text(
        f"OpenRemote.irdb\nVersion: {metadata['database_version']}\nCreated: {metadata['created_date']}\n"
        f"Devices: {metadata['device_count']}\nBrands: {metadata['brand_count']}\n"
        f"Buttons: {metadata['button_count']}\n\n{breakdown}\n"
        f"Copy OpenRemote.irdb to /irdb on the remote SD card, or install it from\n"
        f"WebConfig's Settings. That one file is all the remote needs.\n\n"
        f"This is index format 3. It needs remote firmware 5.86 and WebConfig 3.45\n"
        f"or newer; older firmware will report that no database is installed.\n",
        encoding="utf-8")
