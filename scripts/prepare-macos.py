"""Fetch verified GUI inputs into the checkout. No global installs or build-time network."""

import argparse
import hashlib
from pathlib import Path
import platform
import plistlib
import shutil
import subprocess
import sys
import tempfile

from project import ASSETS, FONT_ASSETS, ROOT

DEPS = ROOT / "build/deps"
FRAMEWORKS = {
    "SDL3": ("SDL", "3.2.16", "7ef04b32733355f3aeeee9915660359962163056a337a92c0bcbea4027ba499f"),
    "SDL3_ttf": ("SDL_ttf", "3.2.2", "2c7035eba9e63df137dbe95d2672f4c52e68d76bf6dd7c47a325f29bb6ba3cf7"),
}


def verify(path, expected):
    if not path.is_file() or path.is_symlink() or hashlib.sha256(path.read_bytes()).hexdigest() != expected:
        raise ValueError(f"Expected SHA-256 {expected} for {path}. Existing inputs have not been replaced.")
    print(f"Verified {path.name} {expected}", flush=True)


def obtain(cache, name, urls, expected, offline):
    path = cache / name
    if not path.exists() and not offline:
        cache.mkdir(exist_ok=True, parents=True)
        with tempfile.TemporaryDirectory(dir=cache) as tmp:
            candidate = Path(tmp) / name
            for url in urls:
                try:
                    subprocess.run(["curl", "-fLSs", "--proto", "=https", "--proto-redir", "=https",
                                    "--retry", "2", "--connect-timeout", "20", "--speed-time", "30",
                                    "--speed-limit", "256", "--max-time", "600" if name.endswith(".otf") else "180",
                                    "-o", candidate, url], check=True)
                    verify(candidate, expected)
                    candidate.rename(path)
                    break
                except (ValueError, subprocess.CalledProcessError) as error:
                    print(error, file=sys.stderr)
    verify(path, expected)
    return path


def prepare_assets(cache, offline):
    for name, info in FONT_ASSETS.items():
        target = ASSETS / name
        if name.endswith(".otf") and not target.exists():
            repo, ref, path = info["repository"], info["revision"], info["path"]
            urls = [f"https://raw.githubusercontent.com/{repo}/{ref}/{path}",
                    f"https://cdn.jsdelivr.net/gh/{repo}@{ref}/{path}"]
            font = obtain(cache, name, urls, info["sha256"], offline)
            with font.open("rb") as source, target.open("xb") as output:
                shutil.copyfileobj(source, output)
        verify(target, info["sha256"])
    subprocess.run([sys.executable, ROOT / "frontend/tools/validate_assets.py"], check=True)


def extract(image, name, destination):
    # Newer macOS releases provide the image commands in diskutil. Probe the
    # actual tool rather than assuming an OS version or changing the SDK.
    help_text = subprocess.run(["diskutil", "image", "attach", "--help"],
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT).stdout
    modern = all(flag in help_text for flag in (b"--readOnly", b"--nobrowse", b"--mountPoint"))
    attach = (["diskutil", "image", "attach", "--readOnly", "--nobrowse", "--mountPoint"] if modern
              else ["hdiutil", "attach", "-readonly", "-nobrowse", "-noautoopen", "-mountpoint"])
    detach = ["diskutil", "eject"] if modern else ["hdiutil", "detach"]
    with tempfile.TemporaryDirectory() as tmp:
        mount = Path(tmp) / "volume"
        # macOS 15 diskutil needs an existing empty directory. Newer
        # versions accept this as well, but can also create it themselves.
        mount.mkdir()
        subprocess.run([*attach, mount, image], check=True)
        if not mount.is_mount():
            raise ValueError(f"Expected an independent mount point for {image}")
        try:
            xc = mount / (name + ".xcframework")
            metadata = plistlib.loads((xc / "Info.plist").read_bytes())
            choices = [entry for entry in metadata["AvailableLibraries"]
                       if entry["SupportedPlatform"] == "macos" and "SupportedPlatformVariant" not in entry
                       and "arm64" in entry["SupportedArchitectures"]]
            if len(choices) != 1:
                raise ValueError(f"No unique arm64 macOS framework in {image}")
            source = xc / choices[0]["LibraryIdentifier"] / choices[0]["LibraryPath"]
            if not source.resolve().is_relative_to(xc.resolve()) or source.name != name + ".framework":
                raise ValueError(f"Unexpected XCFramework path {source}")
            with tempfile.TemporaryDirectory(dir=destination.parent) as stage:
                copy = Path(stage) / source.name
                subprocess.run(["ditto", source, copy], check=True)
                inspect(copy, name)
                copy.rename(destination)
        finally:
            subprocess.run([*detach, mount], check=True)


def inspect(framework, name):
    metadata = plistlib.loads((framework / "Resources/Info.plist").read_bytes())
    if metadata.get("CFBundleShortVersionString") != FRAMEWORKS[name][1] or metadata.get("DTPlatformName") != "macosx":
        raise ValueError(f"Unexpected SDK at {framework}. Choose a clean --framework-dir.")
    # cctools lipo treats every argument after -verify_arch as an architecture.
    subprocess.run(["lipo", framework / name, "-verify_arch", "arm64"], check=True)
    print(f"Verified {framework} {metadata['CFBundleShortVersionString']} macOS arm64")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache", type=Path, default=DEPS / "downloads")
    parser.add_argument("--framework-dir", type=Path, default=DEPS / "macos")
    parser.add_argument("--offline", action="store_true", help="only use existing files or cached, verified DMGs")
    parser.add_argument("--assets-only", action="store_true", help="also works on Windows")
    args = parser.parse_args()
    prepare_assets(args.cache, args.offline)
    if args.assets_only:
        return
    if platform.system() != "Darwin" or platform.machine() != "arm64":
        raise SystemExit("Use an Apple silicon Mac and a native arm64 Python interpreter.")
    args.framework_dir.mkdir(parents=True, exist_ok=True)
    for name, (repo, version, sha) in FRAMEWORKS.items():
        framework = args.framework_dir / (name + ".framework")
        if framework.exists():
            inspect(framework, name)
            continue
        dmg = f"{name}-{version}.dmg"
        url = f"https://github.com/libsdl-org/{repo}/releases/download/release-{version}/{dmg}"
        extract(obtain(args.cache, dmg, [url], sha, args.offline), name, framework)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        raise SystemExit(str(error))
