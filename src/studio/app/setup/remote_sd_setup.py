import time

from app.jobs.factory_job import factory_job
from app.setup.sd_card_files import (WEBCONFIG_PATH, default_library_files, required_card_files,
                                        runtime_config_file)
from app.setup.setup_selection import setup_selection
from app.usb.failure_diagnosis import with_diagnosis
from app.usb.remote_connection import RemoteConnection

FORMAT_FIRMWARE = "6.16"  # the first that can format its SD card
PREPARE_FIRMWARE = "2.03"

# What to do with the card before the files go on it.
KEEP_CARD = ""
FORMAT_UNREADABLE_CARD = "unreadable"
FORMAT_ANY_CARD = "all"


class RemoteSdSetup:
    """Prepares the SD card inside the remote over USB.

    format_card is one of:
      KEEP_CARD               only add what is missing, so a card that was already
                              in use keeps its settings. If the remote cannot read
                              the card, cardUnreadable in the job's state makes the
                              page offer to format it, which starts this again with
                              FORMAT_UNREADABLE_CARD.
      FORMAT_UNREADABLE_CARD  format it, unless the remote can read it after all.
      FORMAT_ANY_CARD         format it whatever is on it.

    A WebConfig must have been chosen to format the card. With KEEP_CARD it is
    optional: without one, the WebConfig on the card stays, and webConfigMissing
    in the job's state says that there is none.

    firmware_version is what version.json on the card says.

    Firmware .bin files are never copied to the card - the remote runs from
    internal flash, and a spare copy on the card only wasted minutes of a
    460800 baud transfer.
    """

    def __init__(self, port, format_card, firmware_version):
        self._port = port
        self._format_card = format_card
        self._firmware_version = firmware_version
        self._remote = None

    def run(self):
        try:
            self._prepare()
        except Exception as error:
            if self._remote is None:
                raise
            raise with_diagnosis(error, self._port, self._remote.uptime)

    def _prepare(self):
        webconfig = (setup_selection.verified_webconfig() if self._format_card
                     else setup_selection.verified_webconfig_if_chosen())
        required_files = required_card_files(webconfig, self._firmware_version)
        factory_job.update(progress=2, status="Waiting for the installed OpenRemote firmware...")
        formatted = self._format() if self._format_card else False
        with self._connect(PREPARE_FIRMWARE, open_timeout=20 if self._format_card else 0) as remote:
            card = self._create_folders(remote)
            if formatted:
                # The remote made the folders itself when it restarted.
                card["foldersCreated"] = card.get("foldersTotal", 0)
            if not card.get("runtimeExists"):
                required_files.append(runtime_config_file())
            missing_files, skipped = self._find_missing_files(remote, required_files + default_library_files())
            installed_bytes = self._install_files(remote, missing_files)
            webconfig_missing = not webconfig and not remote.file_size(WEBCONFIG_PATH)
        if webconfig:
            result = "SD card ready with WebConfig " + webconfig["version"]
        elif webconfig_missing:
            result = "SD card ready, but it has no WebConfig. Install one with Recovery > Install WebConfig"
        else:
            result = "SD card ready. Its WebConfig was kept"
        factory_job.finish(
            status=result + (f" ({skipped} file(s) already present were skipped)." if skipped else "."),
            webConfigMissing=webconfig_missing, filesInstalled=len(missing_files), bytesInstalled=installed_bytes,
            filesSkipped=skipped, foldersCreated=card.get("foldersCreated", 0), foldersTotal=card.get("foldersTotal", 0),
            cardMb=card.get("cardMb", 0))

    def _connect(self, minimum_firmware, open_timeout=0):
        self._remote = RemoteConnection(self._port, minimum_firmware, handshake_timeout=45,
                                        open_timeout=open_timeout)
        return self._remote

    def _format(self):
        """Returns False if the remote kept the card because it can read it."""
        with self._connect(FORMAT_FIRMWARE) as remote:
            factory_job.log("Formatting the SD card. This can take a few minutes...")
            command = "FORMATSD" if self._format_card == FORMAT_ANY_CARD else "FORMATSD UNREADABLE"
            reply = remote.request(command, timeout=300)
        if not reply.get("ok"):
            raise RuntimeError(reply.get("error", "The remote could not format its SD card."))
        formatted = reply.get("formatted", True)
        factory_job.log(("SD card formatted." if formatted else
                         "The remote can read the card after all. Nothing was erased.")
                        + " Waiting for the remote to restart...")
        factory_job.update(progress=4)
        time.sleep(5)
        return formatted

    def _create_folders(self, remote):
        reply = remote.request("PREPARESD", timeout=30)
        if not reply.get("ok"):
            if reply.get("cardUnreadable") and not self._format_card:
                factory_job.update(cardUnreadable=True, port=self._port)
            raise RuntimeError(reply.get("error", "The remote could not prepare its SD card."))
        return reply

    @staticmethod
    def _find_missing_files(remote, files):
        """Skips anything the card already holds at the same size.

        Without this every setup re-sends several megabytes over USB even when
        the card is already populated. Firmware older than 2.71 cannot tell file
        sizes, in which case everything is sent.
        """
        missing = []
        for path, payload in files:
            # A chosen WebConfig is always written, never size-skipped. It is the file
            # most likely to be the reason someone is running setup or recovery in
            # the first place, and a same-size-but-wrong copy (a truncated or
            # older build) would otherwise be silently kept.
            if path != WEBCONFIG_PATH and remote.file_size(path) == len(payload):
                factory_job.log("Already present, skipped " + path)
            else:
                missing.append((path, payload))
        return missing, len(files) - len(missing)

    @staticmethod
    def _install_files(remote, files):
        total = sum(len(payload) for _, payload in files)
        completed = 0

        def report(sent, _length):
            sent_bytes = completed + sent
            factory_job.update(progress=4 + int(sent_bytes / total * 95), bytesSent=sent_bytes, bytesTotal=total)

        for path, payload in files:
            factory_job.update(status="Installing " + path)
            remote.write_file(path, payload, report)
            completed += len(payload)
            factory_job.log(f"Installed {path} ({len(payload)} bytes)")
        return completed
