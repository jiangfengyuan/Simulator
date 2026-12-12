#!/usr/bin/env python3
"""Validate the only runtime resources of the native procedural frontend."""
import argparse
import hashlib
from pathlib import Path

FONT = "NotoSansCJKsc-Regular.otf"
DIGEST = "2c76254f6fc379fddfce0a7e84fb5385bb135d3e399294f6eeb6680d0365b74b"
LICENSES = {
    "NotoSansSC-OFL.txt": "1c05c68c34f9708415aada51f17e1b0092d2cea709bf4a94cd38114f9e73d7d9",
    "SDL3-LICENSE.txt": "97f35b302b361680ec1e891e95d2d52097bb95abff361434916d99dc1305f127",
    "SDL3_ttf-LICENSE.txt": "7826eca0a0f7e591f38dd844e207a200aac81a59b20d8a30c3af8c6282af13e6",
    "licenses/freetype.txt": "08c135755dd589039470f1fdbb400daaabaaa50d0b366d19cebff4d22986baa1",
    "licenses/harfbuzz.txt": "ba8f810f2455c2f08e2d56bb49b72f37fcf68f1f4fade38977cfd7372050ad64",
    "licenses/plutosvg.txt": "e008ab9f8b36ec517cc47be20e776e68d69f5ba75f8f774d506ae4696d0e50c4",
    "licenses/plutovg.txt": "308647f12c8111159e299a0aa50161c8b4309c59e58accd52a5f3a0c53702c05",
}


def validate(path, strict, macos):
    required = {name: digest for name, digest in LICENSES.items() if macos or "/" not in name}
    required[FONT] = DIGEST
    if macos:
        required["licenses/NOTICE.txt"] = None
    if strict:
        extra = {p.relative_to(path).as_posix() for p in path.rglob("*")
                 if not p.is_dir() or p.is_symlink() or p != path / "licenses" or not macos} - required.keys()
        if extra:
            raise SystemExit("Unexpected runtime assets: " + ", ".join(sorted(extra)))
    for name, digest in required.items():
        file = path / name
        if file.is_symlink() or not file.is_file() or not file.stat().st_size:
            raise SystemExit(f"Missing or invalid {file}")
        if digest and hashlib.sha256(file.read_bytes()).hexdigest() != digest:
            raise SystemExit(f"Unexpected SHA-256 of {file}. See docs/packaging.md")
    print(f"Validated font SHA-256 {DIGEST} and {len(required)-1} notices in {path}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--runtime", type=Path, help="Check a built assets directory and reject extra files")
    parser.add_argument("--macos", action="store_true", help="Require the bundled framework notices")
    args = parser.parse_args()
    validate(args.runtime or Path(__file__).resolve().parents[1] / "assets", bool(args.runtime), args.macos or not args.runtime)
