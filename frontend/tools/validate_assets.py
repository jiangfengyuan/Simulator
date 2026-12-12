#!/usr/bin/env python3
"""Validate the only runtime resources of the native procedural frontend."""
import argparse
import hashlib
from pathlib import Path

FONT = "NotoSansCJKsc-Regular.otf"
DIGEST = "2c76254f6fc379fddfce0a7e84fb5385bb135d3e399294f6eeb6680d0365b74b"
LICENSES = {"NotoSansSC-OFL.txt", "SDL3-LICENSE.txt", "SDL3_ttf-LICENSE.txt"}


def validate(path, strict):
    if strict:
        extra = {p.name for p in path.iterdir()} - LICENSES - {FONT}
        if extra:
            raise SystemExit("Unexpected runtime assets: " + ", ".join(sorted(extra)))
    font = path / FONT
    if not font.is_file() or hashlib.sha256(font.read_bytes()).hexdigest() != DIGEST:
        raise SystemExit(f"Missing or unexpected {font}. See docs/packaging.md")
    for name in LICENSES:
        license_path = path / name
        if not license_path.is_file() or not license_path.stat().st_size:
            raise SystemExit(f"Missing or empty {license_path}")
    print(f"Validated font SHA-256 and three licenses in {path}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--runtime", type=Path, help="Check a built assets directory and reject extra files")
    args = parser.parse_args()
    validate(args.runtime or Path(__file__).resolve().parents[1] / "assets", bool(args.runtime))
