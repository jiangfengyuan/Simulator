#!/usr/bin/env python3
import hashlib
import os
from pathlib import Path
import struct
import xml.etree.ElementTree as ET

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ASSETS = os.path.join(ROOT, "assets")
assets = Path(ASSETS)
sources = sorted((assets / "source").glob("*.svg"))
if len(sources) != 28:
    raise SystemExit("Expected 28 SVG sources in frontend/assets/source")
missing = [s.stem + ".bmp" for s in sources if not (assets / (s.stem + ".bmp")).is_file()]
if missing:
    raise SystemExit(f"Missing {len(missing)} textures. Run python frontend/tools/make_art.py --runtime-only")
font = assets / "NotoSansCJKsc-Regular.otf"
if not font.is_file() or hashlib.sha256(font.read_bytes()).hexdigest() != "2c76254f6fc379fddfce0a7e84fb5385bb135d3e399294f6eeb6680d0365b74b":
    raise SystemExit(f"Missing or unexpected {font.name}. See docs/packaging.md")
count = 0
for name in sorted(os.listdir(ASSETS)):
    path = os.path.join(ASSETS, name)
    if name.endswith(".bmp"):
        with open(path, "rb") as f:
            header = f.read(54)
        assert len(header) == 54 and header[:2] == b"BM", name
        width, height = struct.unpack_from("<II", header, 18)
        assert width and height and os.path.getsize(path) >= 54 + width * height * 3, name
        count += 1
    elif name.endswith(".ttf") or name.endswith(".otf"):
        with open(path, "rb") as f:
            signature = f.read(4)
        assert signature in (b"\x00\x01\x00\x00", b"OTTO", b"true"), name
        count += 1
for name in sorted(os.listdir(os.path.join(ASSETS, "source"))):
    if name.endswith(".svg"):
        root = ET.parse(os.path.join(ASSETS, "source", name)).getroot()
        assert root.tag.endswith("svg") and int(root.attrib["width"]) > 0 and int(root.attrib["height"]) > 0, name
        count += 1
for required in ("MANIFEST.txt", "NotoSansSC-OFL.txt", "SDL3-LICENSE.txt", "SDL3_ttf-LICENSE.txt"):
    assert os.path.getsize(os.path.join(ASSETS, required)) > 0, required
print("Validated", count, "binary/vector assets plus licenses in", ASSETS)
