from studio.irdb.source_files import hash_file


class SeenFiles:
    """Recognises a file that another source, or another folder, also has."""

    def __init__(self):
        self._digests = set()

    def new_digest(self, path):
        """The file's SHA-1, or None if the same contents came by before."""
        digest = hash_file(path, "sha1")
        if digest in self._digests:
            return None
        self._digests.add(digest)
        return digest
