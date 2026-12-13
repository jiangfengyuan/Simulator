"""Embed pinned macOS frameworks, audit the dependency graph, sign and round-trip a ZIP."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import plistlib
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import zipfile

from project import ASSETS, FONT_DIGESTS, ROOT, STEM, VERSION, WORLD_DOCS, chronicle_files

FRAMEWORKS = {"SDL3": "3.2.16", "SDL3_ttf": "3.2.2"}
RPATH = "@executable_path/../Frameworks"
SYSTEM = ("/System/Library/", "/usr/lib/")


def check(ok, message):
    if not ok:
        raise ValueError(message)


def output(*args):
    return subprocess.check_output(args, text=True).strip()


def run(*args):
    subprocess.run(args, check=True)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def links(root):
    boundary = root.resolve(strict=True)
    for path in root.rglob("*"):
        if path.is_symlink():
            try:
                valid = not os.path.isabs(os.readlink(path)) and path.resolve(strict=True).is_relative_to(boundary)
            except (OSError, RuntimeError) as error:
                raise ValueError(f"Invalid or external link: {path} ({error})") from error
            check(valid, f"Invalid or external link: {path}")


def sign(app, identity="-"):
    options = ["--timestamp=none"] if identity == "-" else ["--options", "runtime", "--timestamp"]
    # Only the two audited frameworks are linked; neither has nested code.
    for name in FRAMEWORKS:
        run("codesign", "--force", "--sign", identity, *options, app / f"Contents/Frameworks/{name}.framework")
    run("codesign", "--force", "--sign", identity, *options, app)


def embed(app, frameworks):
    check(app.name == "MimiEnterprise.app" and (app / "Contents/MacOS/MimiEnterprise").is_file(), "Expected a built MimiEnterprise.app")
    check([p.name for p in frameworks] == [n + ".framework" for n in FRAMEWORKS], "Expected the two pinned SDKs")
    destination = app / "Contents/Frameworks"
    check(not destination.is_symlink() and not (app / "Contents").is_symlink(), "Invalid bundle layout")
    with tempfile.TemporaryDirectory(dir=app.parent) as work:
        stage = Path(work) / "Frameworks"
        for src in frameworks:
            links(src)
            dst = stage / src.name
            shutil.copytree(src, dst, symlinks=True, ignore=shutil.ignore_patterns(
                "Headers", "Modules", "PrivateHeaders", "CMake", "_CodeSignature", ".DS_Store"))
            links(dst)
            binary = (dst / src.stem).resolve(strict=True)
            check(binary.is_relative_to(dst), f"Unexpected framework executable {binary}")
            archs = output("lipo", "-archs", binary).split()
            check("arm64" in archs, f"Missing arm64: {src}")
            if len(archs) > 1:
                thin = Path(work) / src.stem
                run("lipo", binary, "-thin", "arm64", "-output", thin)
                thin.chmod(0o755)
                thin.replace(binary)
        if destination.exists():
            check(all(p.name in {f"{n}.framework" for n in FRAMEWORKS} for p in destination.iterdir()),
                  "Unexpected content in Frameworks. Use a clean build directory.")
            destination.rename(Path(work) / "previous")
        stage.rename(destination)
    sign(app)
    verify(app)


def deployment(version):
    return tuple(int(n) for n in (version.split(".") + ["0", "0"])[:3])


def dependencies(binary, main, minimum, expected):
    archs = output("lipo", "-archs", binary)
    check(archs == "arm64", f"{binary}: expected arm64 only, got {archs}")
    load = output("otool", "-l", binary)
    version = re.search(r"\bminos ([0-9.]+)", load)
    check(version and deployment(version[1]) <= deployment(minimum), f"{binary}: incompatible minimum OS")
    rpaths = re.findall(r"cmd LC_RPATH\s+cmdsize \d+\s+path (.*?) \(offset", load)
    if binary == main:
        check(RPATH in rpaths, "Missing embedded framework search path")
    check(all(p in (RPATH, "@loader_path/Frameworks") for p in rpaths), f"Unexpected search path: {rpaths}")
    print(f"{binary.name} {archs}, minOS {version[1]}, rpaths {rpaths}")
    listing = output("otool", "-L", binary)
    print(listing)
    resolved = set()
    for line in listing.splitlines()[1:]:
        ref = line.strip().split(" (compatibility version", 1)[0]
        if ref.startswith(SYSTEM) and ".." not in Path(ref).parts:
            continue
        roots = {"@executable_path": main.parent, "@loader_path": binary.parent,
                 "@rpath": main.parent.parent / "Frameworks"}
        token, _, tail = ref.partition("/")
        check(token in roots and tail and not tail.startswith("/"), f"Non-relocatable dependency: {ref}")
        target = (roots[token] / tail).resolve(strict=True)
        check(target in expected, f"Unexpected dependency {ref} from {binary}")
        if target != binary:
            resolved.add(target)
    return resolved


def verify(app):
    check(app.name == "MimiEnterprise.app" and app.is_dir(), f"Expected MimiEnterprise.app: {app}")
    links(app)
    contents = app / "Contents"
    run("plutil", "-lint", contents / "Info.plist")
    plist = plistlib.loads((contents / "Info.plist").read_bytes())
    required = {"CFBundleIdentifier": "com.jiangfengyuan.Simulator", "CFBundleExecutable": "MimiEnterprise",
                "CFBundleName": "MimiEnterprise", "CFBundleDisplayName": "MimiEnterprise",
                "CFBundleVersion": VERSION, "CFBundleShortVersionString": VERSION, "CFBundlePackageType": "APPL",
                "CFBundleIconFile": "MimiEnterprise.icns", "NSHighResolutionCapable": True}
    for key, value in required.items():
        check(plist.get(key) == value, f"Unexpected Info.plist {key}")
    main = contents / "MacOS/MimiEnterprise"
    check(not main.is_symlink() and os.access(main, os.X_OK), "Missing or non-executable MimiEnterprise")
    expected = {main}
    for name, version in FRAMEWORKS.items():
        framework = contents / "Frameworks" / (name + ".framework")
        for alias in (name, "Resources", "Versions/Current"):
            check((framework / alias).is_symlink(), f"Missing framework link: {name}/{alias}")
        binary = (framework / name).resolve(strict=True)
        check(binary.is_relative_to(framework) and os.access(binary, os.X_OK), f"Invalid {name} binary")
        metadata = plistlib.loads((framework / "Resources/Info.plist").read_bytes())
        check(metadata.get("CFBundleShortVersionString") == version and metadata.get("DTPlatformName") == "macosx",
              f"Unexpected {name} version or platform")
        expected.add(binary)
    # Reject unexpected binaries and executable payloads, including a stray SDK or helper.
    for path in contents.rglob("*"):
        if path.is_symlink() or not path.is_file() or path in expected:
            continue
        with path.open("rb") as file:
            magic = file.read(4)
        check(not path.stat().st_mode & 0o111 and magic not in
              (b"\xcf\xfa\xed\xfe", b"\xce\xfa\xed\xfe", b"\xca\xfe\xba\xbe", b"\xca\xfe\xba\xbf"),
              f"Unexpected executable: {path}")
    pending, visited = [main], set()
    while pending:
        binary = pending.pop()
        if binary in visited:
            continue
        visited.add(binary)
        pending.extend(dependencies(binary, main, plist["LSMinimumSystemVersion"], expected))
    check(visited == expected, "Bundle contains unreachable or missing frameworks")
    resources = contents / "Resources"
    check((resources / "MimiEnterprise.icns").read_bytes()[:4] == b"icns", "Invalid icon")
    for name in WORLD_DOCS:
        check(digest(resources / "docs" / name) == digest(ROOT / "docs" / name), f"World documentation mismatch: {name}")
    for path in chronicle_files():
        check(digest(resources / path) == digest(ROOT / path), f"History archive mismatch: {path}")
    assets = resources / "assets"
    required = {*FONT_DIGESTS, "SDL3-LICENSE.txt", "SDL3_ttf-LICENSE.txt"}
    required.update("licenses/" + n + ".txt" for n in ("NOTICE", "freetype", "harfbuzz", "plutovg", "plutosvg"))
    for name, pinned in FONT_DIGESTS.items():
        check((assets / name).is_file() and digest(assets / name) == pinned, f"Missing or changed font resource: {name}")
    actual = {p.relative_to(assets).as_posix() for p in assets.rglob("*") if p.is_file()}
    check(actual == required, f"Unexpected asset set: {actual ^ required}")
    for name in sorted(required):
        check(digest(assets / name) == digest(ASSETS / name), f"Asset mismatch: {name}")
    run("codesign", "--verify", "--deep", "--strict", "--verbose=2", app)
    print(f"Verified {app} ({VERSION}) with {len(actual)} assets and notices.")


def inventory(root):
    return {p.relative_to(root).as_posix(): (stat.S_IMODE(p.lstat().st_mode),
            os.readlink(p) if p.is_symlink() else digest(p) if p.is_file() else "directory")
            for p in root.rglob("*")}


def archive(app, destination):
    run("ditto", "-c", "-k", "--sequesterRsrc", "--keepParent", app, destination)
    with zipfile.ZipFile(destination) as zip_file:
        check(zip_file.testzip() is None, "ZIP read-back failed")


def package(app, out, identity, profile):
    verify(app)
    out.mkdir(parents=True, exist_ok=True)
    label = "public" if identity else "internal-adhoc"
    filename = f"{STEM}-macos-arm64-{label}.zip"
    with tempfile.TemporaryDirectory(prefix=".macos-", dir=out) as stage:
        work = Path(stage)
        copy = work / "MimiEnterprise.app"
        run("ditto", app, copy)
        if identity:
            check(identity.startswith("Developer ID Application:") and profile, "Specify Developer ID Application and a Keychain profile")
            sign(copy, identity)
            verify(copy)
            submission = work / "submission.zip"
            archive(copy, submission)
            reply = json.loads(output("xcrun", "notarytool", "submit", submission, "--keychain-profile", profile,
                                      "--wait", "--output-format", "json"))
            check(reply.get("status") == "Accepted", f"Notarization failed: {reply.get('status')} {reply.get('id')}")
            run("xcrun", "stapler", "staple", copy)
        else:
            sign(copy)
        verify(copy)
        zipped = work / filename
        archive(copy, zipped)
        unpacked = work / "重新解压 relocated"
        run("ditto", "-x", "-k", zipped, unpacked)
        restored = unpacked / "MimiEnterprise.app"
        verify(restored)
        check(inventory(restored) == inventory(copy), "ZIP changed bytes, permissions, or links")
        subprocess.run([restored / "Contents/MacOS/MimiEnterprise", "--help"], cwd=unpacked,
                       env={"PATH": "/usr/bin:/bin", "HOME": str(unpacked)}, timeout=30, check=True)
        if identity:
            run("xcrun", "stapler", "validate", restored)
            run("spctl", "--assess", "--type", "execute", "--verbose=4", restored)
        line = f"{digest(zipped)}  {filename}"
        manifest = work / (filename + ".sha256")
        manifest.write_text(line + "\n", encoding="ascii")
        zipped.replace(out / filename)
        manifest.replace(out / manifest.name)
        print(line)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(required=True, dest="command")
    for name in ("verify", "embed", "package", "notarize"):
        cmd = commands.add_parser(name)
        cmd.add_argument("app", type=Path)
        if name == "embed":
            cmd.add_argument("frameworks", nargs=2, type=Path)
        if name in ("package", "notarize"):
            cmd.add_argument("--output-dir", type=Path, default=ROOT / "out")
        if name == "notarize":
            cmd.add_argument("--identity", required=True)
            cmd.add_argument("--keychain-profile", required=True)
            cmd.add_argument("--confirm-public-submission", required=True, action="store_true")
    args = parser.parse_args()
    app = args.app.resolve(strict=True)
    if args.command == "embed":
        embed(app, args.frameworks)
    elif args.command == "verify":
        verify(app)
    else:
        package(app, args.output_dir.resolve(), getattr(args, "identity", None), getattr(args, "keychain_profile", None))


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit(str(error))
