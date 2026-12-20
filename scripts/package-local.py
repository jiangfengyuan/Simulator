"""Create local source, Windows CLI and Windows GUI ZIPs with a SHA-256 manifest."""

import argparse
import hashlib
import re
import shutil
import struct
import subprocess
import tempfile
import zipfile
from pathlib import Path

from project import ASSETS, FONT_DIGESTS, ROOT, STEM, WORLD_DOCS, chronicle_files

MACHINE = {"x86": 0x14C, "x64": 0x8664, "arm64": 0xAA64}
CLI = ("simulator_group.exe", "simulator.exe", "dx12_probe.exe")
GUI = "MimiEnterprise.exe"
ASSET_TEXT = ("SDL3-LICENSE.txt", "SDL3_ttf-LICENSE.txt")
NOTICES = tuple("licenses/" + name + ".txt" for name in ("NOTICE", "freetype", "harfbuzz", "plutosvg", "plutovg"))
# Release DLLs from the two pinned VC archives in docs/packaging.md.
DLL_SHA = {
    "SDL3.dll": {
        "x86": "f518e3170fd062a0ee0a100edf1b179a6fec847f993ed6aae1370d171369b8c8",
        "x64": "b729fd73bc2e052761592011d2664b1e98d5842b9fca87f88ad4863b642e0491",
        "arm64": "b430757536ee3633771dc25a19d62d89b012082e08901e41d266eb515c584df5",
    },
    "SDL3_ttf.dll": {
        "x86": "f9061d74b084d5eaa0abf73110b533ba19a76db01a7786520b592823fac6da39",
        "x64": "95a20af07f194f057b6e778bee0ce608d3c90c3dbd64a4b5120dc4879f43a6be",
        "arm64": "962e66251395bbbc965a0de9d98ddde912881191494781fae0cef857855387d7",
    },
}


def digest(path):
    with path.open("rb") as f:
        h = hashlib.sha256()
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
        return h.hexdigest()


def check_file(base, path):
    if not path.is_file() or base.resolve() not in path.resolve().parents:
        raise ValueError(f"Missing file or link outside {base}: {path}")
    return path


def asset_names():
    # Every scene is drawn by the native client. Never ship image files from earlier builds.
    names = {*FONT_DIGESTS, *ASSET_TEXT}
    for name in names:
        file = check_file(ASSETS, ASSETS / name)
        if name in FONT_DIGESTS and digest(file) != FONT_DIGESTS[name]:
            raise ValueError(f"Restore the pinned {name} as described in docs/packaging.md")
    return sorted(names)


def sources(names):
    required = [
        "World_Cities_Directory.md", "tests/chronicle_expected.inc",
        ".gitignore", ".gitattributes", ".vscode/extensions.json", "CMakeLists.txt", "CMakePresets.json",
        "AGENTS.md", "README.md", "frontend/fonts.json", "frontend/CMakeLists.txt", "frontend/README.md", "third_party/sqlite/README.md",
        "third_party/sqlite/sqlite3.c", "third_party/sqlite/sqlite3.h",
    ]
    # Limit the archive to project inputs. Do not walk installed SDKs, personal
    # slots, acceptance captures or CMake build trees. Works in an extracted ZIP.
    patterns = (
        "cmake/*.cmake", "src/*.cpp", "src/*.hpp", "tests/*.cpp", "tests/*.cmake", "tests/*.py",
        "src/world/*.cpp", "src/world/*.hpp", "src/world/*.inc",
        "src/chronicle/*.cpp", "src/chronicle/*.hpp", "src/chronicle/*.inc",
        "data/chronicle/*.jsonl", "data/chronicle/*.tsv",
        "frontend/business/*.cpp", "frontend/business/*.hpp", "frontend/business/*.inc",
        "tests/fixtures/*.json", "scripts/*.ps1", "scripts/*.py", "docs/*.md", "docs/kimi/*.md",
        "frontend/*.cpp", "frontend/*.hpp", "frontend/tools/*.py", "frontend/tools/*.ps1", "frontend/*.rc.in",
        "frontend/graphics/*.cpp", "frontend/graphics/*.hpp", "frontend/graphics/*.mm",
        "frontend/graphics/*.metal", "frontend/graphics/*.hlsl", "frontend/graphics/*.h",
        "frontend/graphics/*.cmake", "frontend/graphics/*.h.in",
        "frontend/macos/*.svg", "frontend/macos/*.swift", "frontend/macos/*.plist.in",
        "frontend/macos/*.mm", "frontend/macos/*.hpp",
        ".github/workflows/*.yml",
    )
    files = set(required)
    files.update(chronicle_files())
    for pattern in patterns:
        files.update(p.relative_to(ROOT).as_posix() for p in ROOT.glob(pattern) if p.is_file())
    files.update("frontend/assets/" + n for n in (*names, *NOTICES))
    return {name: check_file(ROOT, ROOT / name) for name in files}


def archive_revision(entries, stage):
    # Keep --build-info usable after extraction without inheriting a parent
    # checkout. Uncommitted builds can still be tested locally.
    stamp = "SOURCE_REVISION.txt"
    if (ROOT / ".git").exists() and shutil.which("git"):
        def git(*args):
            return subprocess.check_output(["git", *args], cwd=ROOT, text=True).strip()

        if git("status", "--porcelain", "--", "CMakeLists.txt", "CMakePresets.json", "cmake",
               "src", "frontend", "scripts", "tests", "data/chronicle", "docs/chronicle",
               "World_Cities_Directory.md", "third_party/sqlite"):
            print("Local changes: no Git revision stamp for cross-host validation.")
            return
        revision = git("rev-parse", "--verify", "HEAD")
    elif (ROOT / stamp).is_file():
        revision = check_file(ROOT, ROOT / stamp).read_text(encoding="ascii").strip()
    else:
        return
    if not re.fullmatch(r"[0-9a-f]{40}|[0-9a-f]{64}", revision):
        raise ValueError("Invalid Git source revision")
    path = stage / stamp
    path.write_bytes((revision + "\n").encode("ascii"))
    entries[stamp] = path


def pe_file(directory, name, arch):
    path = check_file(directory, directory / name)
    with path.open("rb") as f:
        if f.read(2) != b"MZ":
            raise ValueError(f"Missing Windows executable header: {path}")
        f.seek(0x3C)
        f.seek(struct.unpack("<I", f.read(4))[0])
        if f.read(4) != b"PE\0\0":
            raise ValueError(f"Missing PE signature: {path}")
        machine = struct.unpack("<H", f.read(2))[0]
        if machine != MACHINE[arch]:
            raise ValueError(f"Expected {arch} for {path}, found PE machine 0x{machine:04x}")
    return path


def programs(arch, directory):
    entries = {name: pe_file(directory, name, arch) for name in CLI}
    entries["README.md"] = ROOT / "docs/play.md"
    entries.update({p: check_file(ROOT, ROOT / p) for p in chronicle_files()})
    entries.update({"docs/" + name: check_file(ROOT, ROOT / "docs" / name) for name in WORLD_DOCS})
    entries["third_party/sqlite/README.md"] = ROOT / "third_party/sqlite/README.md"
    return entries


def gui_programs(arch, build, names):
    # Accept the executable directory, build tree (VS or single-config
    # generator), or CMake installation prefix.
    candidates = [build / rel for rel in (".", "frontend/Release", "frontend", "Release", "bin")]
    directory = next((p for p in candidates if (p / GUI).is_file()), None)
    if directory is None:
        raise ValueError(f"Could not find {GUI} under {build}")
    entries = {GUI: pe_file(directory, GUI, arch), "README.md": ROOT / "frontend/README.md",
               "third_party/sqlite/README.md": ROOT / "third_party/sqlite/README.md"}
    entries.update({p: check_file(ROOT, ROOT / p) for p in chronicle_files()})
    entries.update({"docs/" + name: check_file(ROOT, ROOT / "docs" / name) for name in WORLD_DOCS})
    for name in NOTICES:
        entries["third_party/SDL3_ttf/" + name] = check_file(ASSETS, ASSETS / name)
    for dll, pinned in DLL_SHA.items():
        path = pe_file(directory, dll, arch)
        if digest(path) != pinned[arch]:
            raise ValueError(f"Unexpected {arch} runtime DLL: {path}. See docs/packaging.md")
        entries[dll] = path
    for name in names:
        path = check_file(directory, directory / "assets" / name)
        if digest(path) != digest(check_file(ASSETS, ASSETS / name)):
            raise ValueError(f"Resource differs from current source: {path}. Refresh the GUI build assets.")
        entries["assets/" + name] = path
    return entries


def add_archive(destination, entries):
    with zipfile.ZipFile(destination, "w") as archive:
        for name, path in sorted(entries.items()):
            item = zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
            item.create_system = 3
            item.external_attr = 0o100644 << 16
            archive.writestr(item, path.read_bytes(), compress_type=zipfile.ZIP_DEFLATED, compresslevel=8)
    with zipfile.ZipFile(destination) as archive:
        if archive.testzip() is not None:
            raise ValueError(f"ZIP read-back failed: {destination}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output-dir", type=Path, default=ROOT / "out")
    for arch in MACHINE:
        parser.add_argument("--" + arch, type=Path, metavar="CLI_RELEASE_DIR")
        parser.add_argument("--gui-" + arch, type=Path, metavar="GUI_BUILD_OR_RELEASE_DIR")
    args = parser.parse_args()
    assets = asset_names()
    packages = {f"{STEM}-source.zip": sources(assets)}
    for arch in MACHINE:
        cli_dir = getattr(args, arch)
        gui_dir = getattr(args, "gui_" + arch)
        if cli_dir:
            packages[f"{STEM}-windows-{arch}.zip"] = programs(arch, cli_dir)
        if gui_dir:
            packages[f"{STEM}-gui-windows-{arch}.zip"] = gui_programs(arch, gui_dir, assets)

    out = args.output_dir.resolve()
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".package-", dir=out) as work:
        stage = Path(work)
        archive_revision(packages[f"{STEM}-source.zip"], stage)
        hashes = []
        for name, entries in packages.items():
            path = stage / name
            add_archive(path, entries)
            hashes.append(f"{digest(path)}  {name}")
        manifest = f"{STEM}-SHA256SUMS.txt"
        (stage / manifest).write_bytes(("\n".join(hashes) + "\n").encode("ascii"))
        for name in [*packages, manifest]:
            (stage / name).replace(out / name)
    print("\n".join(hashes))


if __name__ == "__main__":
    main()
