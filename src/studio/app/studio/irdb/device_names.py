"""Guesses a device's category, brand and model from where its file is."""
from pathlib import Path

from studio.irdb.irdb_format import single_spaced

IGNORED_FOLDERS = {".git", ".github", "__pycache__", "docs", "documentation", "images", "img",
                   "metadata", "tools", "scripts", "test", "tests"}
CATEGORY_ALIASES = {
    "tv": "TV", "tvs": "TV", "television": "TV", "televisions": "TV",
    "audio": "Audio", "receiver": "Audio", "receivers": "Audio", "avr": "Audio",
    "soundbar": "Audio", "soundbars": "Audio",
    "projector": "Projector", "projectors": "Projector",
    "set top box": "Set-top Box", "stb": "Set-top Box",
    "air conditioner": "Air Conditioner", "ac": "Air Conditioner",
    "dvd": "Disc Player", "bluray": "Disc Player",
    "streaming": "Streaming",
}


def readable_name(name):
    return single_spaced(Path(name).stem.replace("_", " ").replace("-", " ")) or "Unknown"


def category_name(folder):
    name = readable_name(folder)
    return CATEGORY_ALIASES.get(name.lower(), name.title())


def guess_names(relative_path):
    folders = [part for part in relative_path.parts[:-1] if part.lower() not in IGNORED_FOLDERS]
    category = category_name(folders[0]) if folders else "Other"
    brand = readable_name(folders[1]).title() if len(folders) >= 2 else "Unknown"
    file_name = readable_name(relative_path.name)
    words = [readable_name(folder) for folder in folders[2:]] + [file_name]
    model = " ".join(word for word in words if word.lower() not in ("ir", "infrared"))
    return category, brand, model or file_name
