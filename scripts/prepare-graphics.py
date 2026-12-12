"""Verify locally downloaded SDKs and unpack an isolated developer tree.

No network or installers. Nothing here is part of the redistributable game.
"""
import argparse
import hashlib
from pathlib import Path
import shutil
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
PACKAGES = {
    "nv": ("streamline-sdk-v2.14.16.zip",
           "32041e51db0cab709a271b72a352281b690c2abbd669a827809401a5dd23956b"),
    "nvarm": ("streamline-sdk-v2.14.16-aarch64.zip",
              "66b6ee8eca0421ad7f58fb56858c949fac0cf4b67da12e2d0f9e5d33397ef44e"),
    "intel": ("XeSS_SDK_3.0.2.zip",
              "88b8a373f30e33f3558a77a93e634f11b8132fc3047ea1a8edeead32b8471990"),
    "amd": ("FidelityFX-SDK-2.4.0.zip",
            "27120e3bbe0d0b30213825ad40f19077563f04f04572e252109a392d5fb522cb"),
}


def digest(stream):
    h = hashlib.sha256()
    for chunk in iter(lambda: stream.read(1024 * 1024), b""):
        h.update(chunk)
    return h.hexdigest()


def prepare(name, downloads, dest):
    archive, expected = PACKAGES[name]
    with (downloads / archive).open("rb") as src:
        if digest(src) != expected:
            raise ValueError(f"{archive}: unexpected SHA-256. No files extracted.")
        src.seek(0)
        dest.mkdir(parents=True, exist_ok=True)
        target = dest / name
        with zipfile.ZipFile(src) as package, tempfile.TemporaryDirectory(dir=dest) as tmp:
            staging = Path(tmp) / name
            present = target.exists()
            for f in package.infolist():
                if f.is_dir():
                    continue
                entry = f.filename
                if name == "amd":
                    entry = entry.split("/", 1)[1]
                    if not entry.startswith(("Kits/FidelityFX/", "Samples/")) and "/" in entry:
                        continue
                if name.startswith("nv") and "/" in entry and not entry.startswith(
                        ("include/", "lib/", "bin/", "docs/", "utils/")):
                    continue
                path = (target if present else staging) / entry
                if not path.resolve().is_relative_to((target if present else staging).resolve()):
                    raise ValueError(f"Unexpected path {entry}")
                if present:
                    with package.open(f) as data, path.open("rb") as disk:
                        if digest(data) != digest(disk):
                            raise ValueError(f"Local SDK file differs: {path}")
                else:
                    path.parent.mkdir(parents=True, exist_ok=True)
                    with package.open(f) as data, path.open("xb") as disk:
                        shutil.copyfileobj(data, disk)
            if not present:
                staging.rename(target)
        print(f"OK {archive} {expected}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--downloads", type=Path, default=ROOT / "build/vendor-downloads")
    parser.add_argument("--dest", type=Path, default=ROOT / "build/vendor-sdk")
    parser.add_argument("--only", choices=PACKAGES, nargs="+")
    args = parser.parse_args()
    for name in args.only or PACKAGES:
        prepare(name, args.downloads, args.dest)


if __name__ == "__main__":
    main()
