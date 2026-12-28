import hashlib

NOT_REMOTES = {".md", ".txt", ".json"}


def hash_file(path, algorithm):
    with open(path, "rb") as file:
        return hashlib.file_digest(file, algorithm).hexdigest()


def read_text(path):
    try:
        return path.read_text(encoding="utf-8", errors="ignore")
    except OSError:
        return ""


def is_remote_file(path):
    return path.is_file() and path.suffix.lower() not in NOT_REMOTES and not path.name.startswith(".")


def device_record(*, digest, category, brand, model, source, file_format, path,
                  buttons, protocols, ir, search_terms):
    return {"id": digest[:16], "category": category, "brand": brand, "model": model,
            "source": source.name, "format": file_format, "original_path": path.as_posix(),
            "button_count": len(buttons), "buttons": buttons, "protocols": protocols, "ir": ir,
            "search": " ".join(search_terms).lower()}
