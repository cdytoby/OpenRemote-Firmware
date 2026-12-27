from studio.irdb.device_names import readable_name
from studio.irdb.irdb_format import COMPACT_FORMAT
from studio.irdb.source_files import device_record, is_remote_file, read_text

CATEGORY = "IRDB Compact"


def read_compact_source(source, root, seen_files):
    codes = root / "codes"
    records = []
    for file in codes.rglob("*"):
        if not is_remote_file(file):
            continue
        digest = seen_files.new_digest(file)
        if digest is None:
            continue
        brand_folder, *model_parts = file.relative_to(codes).parts
        brand = readable_name(brand_folder).title()
        model = " ".join(readable_name(part) for part in model_parts) or readable_name(file.name)
        records.append(device_record(
            digest=digest, category=CATEGORY, brand=brand, model=model, source=source,
            file_format=COMPACT_FORMAT, path=file.relative_to(root), buttons=[], protocols=[],
            ir=[{"raw": read_text(file)}], search_terms=[CATEGORY, brand, model, source.name]))
    return records
