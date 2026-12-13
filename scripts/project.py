"""Shared metadata for offline packaging and dependency preparation."""

from pathlib import Path
import json
import re

ROOT = Path(__file__).resolve().parents[1]
VERSION = re.search(r"project\(Simulator\s+VERSION\s+([0-9.]+)", (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")).group(1)
STEM = f"MimiEnterprise-{VERSION}"
ASSETS = ROOT / "frontend/assets"
FONT_ASSETS = json.loads((ROOT / "frontend/fonts.json").read_text(encoding="utf-8"))
FONT_DIGESTS = {name: entry["sha256"] for name, entry in FONT_ASSETS.items()}
