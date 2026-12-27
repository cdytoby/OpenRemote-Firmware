import hashlib
import re
from pathlib import Path

from studio.firmware.device_spec import DEVICE_SPECS, DOCK, REMOTE

# Where the application starts in a complete image, one that also carries the
# bootloader and partition table. It starts at 0 in an application-only file.
COMPLETE_IMAGE_APP_OFFSET = 0x10000
PARTITION_TABLE_OFFSET = 0x8000
PARTITION_TABLE_MAGIC = b"\xAA\x50"
IMAGE_MAGIC = 0xE9

# Text only the Sensor Test firmware contains; see src/sensor-test.
SENSOR_TEST_MARKER = b"openremote-selftest"


def inspect_firmware_file(path):
    path, data, app_offset, chip_id = _read_image(path)
    if SENSOR_TEST_MARKER in data:
        raise RuntimeError("This is the Sensor Test, not OpenRemote firmware. Use Install Sensor Test for it.")
    remote_version = _marked_version(data, REMOTE)
    dock_version = _marked_version(data, DOCK)
    spec = _identify_device(chip_id, remote_version, dock_version)
    if len(data) - app_offset > spec.app_partition:
        raise RuntimeError("The selected firmware is too large for the " + spec.label + " application partition.")
    version = remote_version or dock_version or _unmarked_version(data, path)
    if not version:
        raise RuntimeError("Studio could not find an OpenRemote version inside this firmware file.")
    return {"path": str(path), "name": path.name, "version": version,
            "kind": "factory" if app_offset else "application", "bytes": len(data),
            "sha256": hashlib.sha256(data).hexdigest(), "device": spec.key, "chip": spec.chip}


def require_complete_image(info):
    """Installing writes the bootloader and partition table too, which only a
    complete image has."""
    if info["kind"] == "factory":
        return
    advice = ("Choose the dock's complete image; its name ends in factory.bin."
              if info["device"] == DOCK.key else
              "Choose firmware 6.17 or newer, or for an older version the file whose name ends in "
              "factory.bin.")
    raise RuntimeError(info["name"] + " holds only the application, without the bootloader and "
                       "partition table Studio installs with it. " + advice)


def inspect_sensor_test_file(path):
    path, data, app_offset, chip_id = _read_image(path)
    if SENSOR_TEST_MARKER not in data or chip_id != REMOTE.chip_id:
        raise RuntimeError("This is not the OpenRemote Sensor Test.")
    if not app_offset:
        raise RuntimeError("This Sensor Test file holds only the application. Choose the complete "
                           "image that the build script makes.")
    return {"path": str(path), "name": path.name, "bytes": len(data),
            "sha256": hashlib.sha256(data).hexdigest()}


def _read_image(path):
    """Returns the path, its bytes, where the application starts, and the chip."""
    path = Path(path).expanduser().resolve()
    if path.suffix.lower() != ".bin" or not path.is_file():
        raise RuntimeError("Choose an OpenRemote .bin firmware file.")
    data = path.read_bytes()
    app_offset = COMPLETE_IMAGE_APP_OFFSET if _is_complete_image(data) else 0
    if len(data) < app_offset + 24 or data[app_offset] != IMAGE_MAGIC:
        raise RuntimeError("The selected file is not an ESP32 firmware image.")
    chip_id = int.from_bytes(data[app_offset + 12:app_offset + 14], "little")
    return path, data, app_offset, chip_id


def _is_complete_image(data):
    return (len(data) > COMPLETE_IMAGE_APP_OFFSET + 0x20
            and data[0] == IMAGE_MAGIC
            and data[PARTITION_TABLE_OFFSET:PARTITION_TABLE_OFFSET + 2] == PARTITION_TABLE_MAGIC
            and data[COMPLETE_IMAGE_APP_OFFSET] == IMAGE_MAGIC)


def _marked_version(data, spec):
    match = re.search(spec.version_marker + rb"=([0-9]+(?:\.[0-9]+)+)", data)
    return match.group(1).decode("ascii") if match else ""


def _unmarked_version(data, path):
    versions = re.findall(rb"(?:^|\x00)([0-9]+\.[0-9]{2})(?=\x00|$)", data)
    if versions:
        return versions[-1].decode("ascii")
    match = re.search(r"(?:openremote|firmware)[^0-9]*([0-9]+(?:\.[0-9]+)+)", path.stem, re.I)
    return match.group(1) if match else ""


def _identify_device(chip_id, remote_version, dock_version):
    # Which device this image is for, decided from the image itself rather than
    # its filename. Two independent signals have to agree: the chip the image
    # was built for, which is in the ESP32 header, and the version marker the
    # firmware embeds. The remote is an ESP32-S3 carrying
    # OPENREMOTE_FIRMWARE_VERSION=, the dock an ESP32-C3 carrying
    # OPENREMOTE_DOCK_VERSION=. Neither can be faked by renaming a file, which
    # is the point: writing remote firmware into a dock would brick it until it
    # was re-flashed over USB.
    if dock_version and remote_version:
        raise RuntimeError("This file carries both a remote and a dock version marker; Studio cannot tell what it is.")
    built_for = next((spec for spec in DEVICE_SPECS.values() if spec.chip_id == chip_id), None)
    marked_as = DOCK if dock_version else REMOTE if remote_version else built_for
    if marked_as is None:
        raise RuntimeError("The selected firmware is not built for an ESP32-S3 or ESP32-C3.")
    if marked_as is not built_for:
        raise RuntimeError("This looks like " + marked_as.label + " firmware but it is built for "
                           + (built_for.chip if built_for else "chip id " + str(chip_id))
                           + " rather than " + marked_as.chip + ". Studio will not install it.")
    return marked_as
