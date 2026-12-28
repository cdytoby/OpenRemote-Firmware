from app.firmware.firmware_image import (inspect_firmware_file, inspect_sensor_test_file,
                                            require_complete_image)
from app.firmware.webconfig_file import inspect_webconfig_file


class SetupSelection:
    """The board that was detected and the files that were chosen to install on it."""

    def __init__(self):
        self.clear()

    def clear(self):
        self.firmware = None
        self.webconfig = None
        self.sensor_test = None
        self.firmware_installed = False
        self.forget_board()

    def forget_board(self):
        self.board_detected = False
        self.detected_port = ""
        self.detected_device = ""
        self.detected_chip = ""

    def set_board(self, port, spec):
        self.board_detected = True
        self.detected_port = port
        self.detected_device = spec.key
        self.detected_chip = spec.chip

    def choose_firmware(self, path):
        info = inspect_firmware_file(path)
        require_complete_image(info)
        self.firmware = info
        self.firmware_installed = False

    def choose_webconfig(self, path):
        self.webconfig = inspect_webconfig_file(path)

    def choose_sensor_test(self, path):
        self.sensor_test = inspect_sensor_test_file(path)

    def require_board(self, port):
        if not self.board_detected or self.detected_port != port:
            raise RuntimeError("Check this board before installing firmware.")

    def verified_firmware(self):
        if not self.firmware:
            raise RuntimeError("Choose the OpenRemote firmware .bin file first.")
        info = self._verified(self.firmware, inspect_firmware_file, "The selected firmware")
        require_complete_image(info)
        return info

    def verified_webconfig(self):
        if not self.webconfig:
            raise RuntimeError("Choose the OpenRemote WebConfig .html file first.")
        return self._verified(self.webconfig, inspect_webconfig_file, "The selected WebConfig")

    def verified_webconfig_if_chosen(self):
        """None if no WebConfig was chosen, to keep the one on the SD card."""
        return self.verified_webconfig() if self.webconfig else None

    def verified_sensor_test(self):
        if not self.sensor_test:
            raise RuntimeError("Choose the Sensor Test .bin file first.")
        return self._verified(self.sensor_test, inspect_sensor_test_file, "The Sensor Test file")

    def as_json(self):
        return {"boardDetected": self.board_detected, "detectedPort": self.detected_port,
                "detectedDevice": self.detected_device, "detectedChip": self.detected_chip,
                "firmwareInstalled": self.firmware_installed, "firmware": self.firmware,
                "webConfig": self.webconfig, "sensorTest": self.sensor_test}

    @staticmethod
    def _verified(chosen, inspect, description):
        info = inspect(chosen["path"])
        if info["sha256"] != chosen["sha256"]:
            raise RuntimeError(description + " changed after it was chosen. Choose it again.")
        return info


setup_selection = SetupSelection()
