import re

from studio.recovery.backup_file import describe_backup


class RecoveryFile:
    """A file for one of the two Recovery slots, Restore Backup and Load .IR File.

    Which button was clicked does not decide how the file is treated - the
    contents do. A WebConfig learned-device export is named ".ir" but holds
    OpenRemote JSON, and a category export is a ".json" a user will
    reasonably drop into either slot; routing on the file extension
    or the button rejected both of those outright.
    """

    def __init__(self, name, payload):
        self.payload = payload
        self.name = re.sub(r"[^0-9A-Za-z._-]", "_", name) or "backup.json"
        self.is_signals_file = payload.startswith(b"Filetype: IR signals file")
        if self.is_signals_file:
            # A real Flipper signals file: the remote plays these straight
            # from /devices, so it goes there and needs no restore step.
            self.summary = ""
            self._add_suffix_unless(".ir")
        else:
            # OpenRemote JSON of any category - including a learned-device .ir.
            # It describes configuration, so it belongs in /backups where the
            # remote's restore can apply it, never in /devices.
            self.summary = self._describe()
            self._add_suffix_unless(".json", ".ir")

    def _add_suffix_unless(self, *suffixes):
        if not self.name.lower().endswith(suffixes):
            self.name += suffixes[0]

    def _describe(self):
        try:
            return describe_backup(self.payload)
        except RuntimeError as error:
            raise RuntimeError(str(error) + " Studio accepts Flipper-format .ir signals files, and OpenRemote full "
                               "backups, category exports and learned-device .ir exports.")
