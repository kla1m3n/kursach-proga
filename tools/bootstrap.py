"""Download pinned dependencies for a local build without Conan."""
import hashlib
from pathlib import Path
import urllib.request
import zipfile

ROOT = Path(__file__).resolve().parents[1]
DEST = ROOT / "third_party"
SOURCES = [
    ("https://archives.boost.io/release/1.86.0/source/boost_1_86_0.zip", "boost_1_86_0.zip",
     "cd20a5694e753683e1dc2ee10e2d1bb11704e65893ebcc6ced234ba68e5d8646"),
    ("https://raw.githubusercontent.com/catchorg/Catch2/v2.13.10/single_include/catch2/catch.hpp", "catch.hpp",
     "3725c0f0a75f376a5005dde31ead0feb8f7da7507644c201b814443de8355170"),
]
DEST.mkdir(exist_ok=True)
for url, name, digest in SOURCES:
    target = DEST / name
    if not target.exists():
        print("Downloading", name)
        urllib.request.urlretrieve(url, target)
    if hashlib.file_digest(target.open("rb"), "sha256").hexdigest() != digest:
        raise SystemExit("SHA-256 mismatch: " + name)
    if name.endswith(".zip") and not (DEST / "boost_1_86_0/boost/version.hpp").exists():
        with zipfile.ZipFile(target) as archive:
            for entry in archive.infolist():
                if entry.filename.startswith("boost_1_86_0/boost/") or entry.filename.endswith("/LICENSE_1_0.txt"):
                    # Restrict extraction to the archive's single expected directory.
                    path = (DEST / entry.filename).resolve()
                    if not path.is_relative_to(DEST.resolve()):
                        raise SystemExit("Unsafe archive path")
                    archive.extract(entry, DEST)
print("Boost 1.86.0 and Catch2 2.13.10 are ready")
