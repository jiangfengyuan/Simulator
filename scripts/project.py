"""Shared metadata for offline packaging and dependency preparation."""

from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
VERSION = re.search(r"project\(Simulator\s+VERSION\s+([0-9.]+)", (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")).group(1)
STEM = f"MimiEnterprise-{VERSION}"
ASSETS = ROOT / "frontend/assets"
FONT = "NotoSansCJKsc-Regular.otf"
FONT_SHA = "2c76254f6fc379fddfce0a7e84fb5385bb135d3e399294f6eeb6680d0365b74b"
