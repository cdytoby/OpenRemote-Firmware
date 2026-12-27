"""Tests the infrared database, from made-up sources. test_download_mode.py says how to run them."""
import contextlib
import io
import json
import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest import mock

import studio_path  # noqa: F401
from studio.environment import prepare_environment
from studio.irdb import database_builder
from studio.irdb.database_reader import database_info, device_detail, search_devices
from studio.irdb.database_upload import replace_active_database
from studio.irdb.ir_file_export import export_ir_file

PRONTO = "0000 006D 0002 0000 0010 0020 0010 0020"
SOURCES = {
    "Lucaslhm-Flipper-IRDB": {
        "r/TVs/Sony/KD-55.ir": "Filetype: IR signals file\nVersion: 1\n#\nname: Vol +\ntype: parsed\n"
                               "protocol: NEC\naddress: 04 00 00 00\ncommand: 08 00 00 00\n",
        "r/TVs/Sony/KD_55.ir": "Filetype: IR signals file\nVersion: 1\n#\nname: Vol +\ntype: parsed\n"
                               "protocol: NEC\naddress: 04 00 00 00\ncommand: 08 00 00 00\n"},
    "probonopd-irdb": {
        "r/codes/Yamaha/TV/4,7.csv": "functionname,protocol,device,subdevice,function\nPOWER,NEC1,4,7,21\n"},
    "probonopd-lirc-remotes": {
        "r/remotes/lg/a.conf": "begin remote\nname A\nbegin codes\nKEY_A 0x1\nend codes\nend remote\n"},
    "Logitech-Harmony-archive": {
        "r/codesets/1.json": json.dumps({"commands": [{"name": "PowerToggle", "pronto": PRONTO},
                                                      {"name": "Broken", "pronto": "0100"}]}),
        "r/devices/1.json": json.dumps({"globalDeviceId": 1, "codeset": "codesets/1.json",
                                        "manufacturer": "LG", "model": "X1", "deviceType": 1}),
        "r/devices/2.json": json.dumps({"globalDeviceId": 2, "codeset": "codesets/1.json",
                                        "manufacturer": "LG", "model": "X2", "deviceType": 1})},
}


def pretend_download(source, folder):
    folder.mkdir(parents=True, exist_ok=True)
    path = folder / (source.name + ".zip")
    with zipfile.ZipFile(path, "w") as archive:
        for name, text in SOURCES[source.name].items():
            archive.writestr(name, text)
    return path


class Irdb(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        prepare_environment()
        folder = tempfile.TemporaryDirectory()
        cls.addClassCleanup(folder.cleanup)
        with mock.patch.object(database_builder, "download_source", pretend_download), \
             contextlib.redirect_stdout(io.StringIO()):
            database_builder.build_database(folder.name, list(SOURCES))
        cls.release = [file.name for file in Path(folder.name).glob("*/*")]

    def find(self, query, which="all"):
        return search_devices(query, which)["results"]

    def exported(self, query):
        return export_ir_file(self.find(query)[0]["id"])["text"]

    def test_the_release_is_saved(self):
        self.assertIn("OpenRemote.irdb", self.release)

    def test_the_same_file_twice_is_one_device(self):
        info = database_info()
        self.assertEqual((info["devices"], info["index_version"]), (5, 3))

    def test_search(self):
        self.assertEqual([device["model"] for device in self.find("lg", "logitech")], ["X1", "X2"])
        self.assertEqual(len(self.find("", "openremote")), 3)
        self.assertEqual(self.find("x1")[0]["buttons"], ["Power Toggle"])

    def test_details(self):
        device = device_detail(self.find("sony")[0]["id"])
        self.assertEqual((device["category"], device["brand"], device["model"]), ("TV", "Sony", "KD 55"))
        self.assertEqual(device["ir"][1]["command"], "08 00 00 00")

    def test_export(self):
        self.assertIn("name: Vol_+\ntype: parsed\nprotocol: NEC\naddress: 04 00 00 00", self.exported("sony"))
        self.assertIn("name: POWER\ntype: parsed\nprotocol: NECext\naddress: 1031\ncommand: 21",
                      self.exported("yamaha"))
        self.assertIn("name: Power_Toggle\ntype: pronto\ndata: " + PRONTO, self.exported("x1"))
        with self.assertRaisesRegex(RuntimeError, "cannot be exported"): self.exported("lirc")

    def test_a_failed_upload_keeps_the_database(self):
        def fail(_file): raise RuntimeError("ended early")
        with self.assertRaises(RuntimeError): replace_active_database(fail)
        self.assertEqual(database_info()["devices"], 5)


if __name__ == "__main__":
    unittest.main()
