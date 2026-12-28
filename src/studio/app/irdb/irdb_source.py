from dataclasses import dataclass


@dataclass(frozen=True)
class IrdbSource:
    """A GitHub repository that OpenRemote.irdb can be built from."""
    name: str
    owner: str
    repo: str
    branch: str
    type: str

    @property
    def folder_name(self):
        return f"{self.owner}_{self.repo}_{self.branch}"

    @property
    def zip_url(self):
        return f"https://codeload.github.com/{self.owner}/{self.repo}/zip/refs/heads/{self.branch}"


IRDB_SOURCES = [
    IrdbSource("Lucaslhm-Flipper-IRDB", "Lucaslhm", "Flipper-IRDB", "main", "flipper"),
    IrdbSource("probonopd-irdb", "probonopd", "irdb", "master", "compact"),
    IrdbSource("Flipper-Firmware-Official", "flipperdevices", "flipperzero-firmware", "dev", "flipper"),
    IrdbSource("probonopd-lirc-remotes", "probonopd", "lirc-remotes", "master", "lirc"),
    IrdbSource("Logitech-Harmony-archive", "pickysysadmin", "logitech-harmony-ir-archive", "main", "logitech"),
]
