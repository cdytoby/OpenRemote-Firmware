"""The two devices Studio can flash, and how to tell them apart. Everything that
decides "may this image go on this board" reads from here."""
from dataclasses import dataclass


@dataclass(frozen=True)
class DeviceSpec:
    key: str
    label: str
    chip: str
    chip_id: int
    esptool_chip: str
    app_partition: int
    version_marker: bytes


REMOTE = DeviceSpec(key="remote", label="OpenRemote remote", chip="ESP32-S3", chip_id=9,
                    esptool_chip="esp32s3", app_partition=0x330000,
                    version_marker=b"OPENREMOTE_FIRMWARE_VERSION")
DOCK = DeviceSpec(key="dock", label="OpenRemote dock", chip="ESP32-C3", chip_id=5,
                  esptool_chip="esp32c3", app_partition=0x1E0000,
                  version_marker=b"OPENREMOTE_DOCK_VERSION")
DEVICE_SPECS = {spec.key: spec for spec in (REMOTE, DOCK)}
