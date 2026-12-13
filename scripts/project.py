"""Shared metadata for offline packaging and dependency preparation."""

import hashlib
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
VERSION = re.search(r"project\(Simulator\s+VERSION\s+([0-9.]+)", (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")).group(1)
STEM = f"MimiEnterprise-{VERSION}"
ASSETS = ROOT / "frontend/assets"
WORLD_DOCS = ("world-guide.md", "world-sources.md", "mpd-references.md", "world-playtest.md")


def chronicle_files():
    """Check the allowlist against the release manifest, including in a source ZIP."""
    manifest = "data/chronicle/v2/manifest.json"
    content = json.loads((ROOT / manifest).read_text(encoding="utf-8"))
    names = [manifest, "data/chronicle/UNICODE-LICENSE.txt"]
    names.extend(f"docs/chronicle/{title}.md" for title in ("README", "EDITION", "CITIES", "COVERAGE", "POLICY", "SOURCES"))
    names.extend(f"docs/chronicle/cities/{n:03}.md" for n in range(1, 427))
    for path, description in content["files"].items():
        if not re.fullmatch(r"data/chronicle/v2/[a-z0-9_-]+\.jsonl", path):
            raise ValueError(f"Unexpected history data path: {path}")
        if hashlib.sha256((ROOT / path).read_bytes()).hexdigest() != description["sha256"]:
            raise ValueError(f"Regenerate the history archive before packaging: {path}")
        names.append(path)
    return names

FONT_ASSETS = json.loads((ROOT / "frontend/fonts.json").read_text(encoding="utf-8"))
FONT_DIGESTS = {name: entry["sha256"] for name, entry in FONT_ASSETS.items()}
