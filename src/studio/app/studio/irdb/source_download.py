import shutil
import ssl
import urllib.error
import urllib.request
import zipfile

import certifi

from studio.irdb.build_progress import build_progress

BLOCK_BYTES = 128 * 1024


def download_source(source, folder):
    folder.mkdir(parents=True, exist_ok=True)
    zip_path = folder / (source.folder_name + ".zip")
    build_progress.log(f"Downloading {source.name}...")
    request = urllib.request.Request(source.zip_url, headers={"User-Agent": "OpenRemoteStudio"})
    with open_https_url(request, timeout=180) as response, open(zip_path, "wb") as file:
        length = response.headers.get("Content-Length") or ""
        of_total = f" of {int(length) / 1024 / 1024:.1f} MB" if length.isdigit() else ""
        received = 0
        while block := response.read(BLOCK_BYTES):
            file.write(block)
            received += len(block)
            build_progress.add_downloaded(len(block))
            build_progress.update(current=f"Downloading {source.name}: {received / 1024 / 1024:.1f} MB" + of_total)
    build_progress.log(f"Downloaded {source.name} ({zip_path.stat().st_size / 1024 / 1024:.1f} MB)")
    return zip_path


def extract_source(zip_path, folder):
    """Returns the one folder that GitHub puts everything in."""
    if folder.exists():
        shutil.rmtree(folder)
    folder.mkdir(parents=True)
    build_progress.log(f"Extracting {zip_path.name}...")
    with zipfile.ZipFile(zip_path) as archive:
        archive.extractall(folder)
    root = next((path for path in folder.iterdir() if path.is_dir()), None)
    if root is None:
        raise RuntimeError("No extracted root folder found.")
    return root


def open_https_url(request, timeout):
    # urlopen() with no explicit context relies on Python's own default CA
    # bundle, which a packaged Python may not have on every machine - the result
    # is "CERTIFICATE_VERIFY_FAILED: unable to get local issuer certificate"
    # even though the connection itself is fine.
    #
    # certifi ships its own CA bundle as package data, so this works the same
    # on every machine regardless of what the OS or an install script did or
    # did not set up.
    #
    # But certifi's bundle is a snapshot frozen at whatever version was
    # installed when this build was made - it cannot update itself the way a
    # live OS or browser's trust store does, so it is not a permanent
    # guarantee on its own over a many-year lifetime. If the certifi bundle
    # ever fails verification (as opposed to a network/DNS/timeout error,
    # which retrying with different trust roots cannot fix and should not
    # mask), fall back to the machine's own current trust store - whatever
    # that machine has by then is more likely to be current than a bundle
    # frozen at build time.
    try:
        return urllib.request.urlopen(request, timeout=timeout,
                                      context=ssl.create_default_context(cafile=certifi.where()))
    except urllib.error.URLError as error:
        if not isinstance(error.reason, ssl.SSLCertVerificationError):
            raise
        return urllib.request.urlopen(request, timeout=timeout, context=ssl.create_default_context())
