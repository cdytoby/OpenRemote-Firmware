def version_parts(version):
    """Compares old versions such as 6.17 and new ones such as 7.0.0 correctly."""
    return tuple(int(part) for part in str(version).split("."))


def version_at_least(version, minimum):
    try:
        return version_parts(version) >= version_parts(minimum)
    except ValueError:
        return False
