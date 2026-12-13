"""Negative checks on disposable copies of the built application, never the build itself."""

from pathlib import Path
import os
import plistlib
import subprocess
import sys
import tempfile


def check(ok, message):
    if not ok:
        raise RuntimeError(message)


def main():
    app = Path(sys.argv[1]).resolve(strict=True)
    tool = Path(__file__).resolve().parents[1] / "scripts/package-macos.py"
    with tempfile.TemporaryDirectory(prefix="打包校验 ") as tmp:
        root = Path(tmp)
        copy = root / "MimiEnterprise.app"
        subprocess.run(["ditto", app, copy], check=True)

        def verify(expected=None):
            result = subprocess.run([sys.executable, tool, "verify", copy], capture_output=True, text=True)
            if expected is None:
                check(result.returncode == 0, result.stderr)
            else:
                check(result.returncode != 0 and expected in result.stderr,
                      f"Expected rejection containing {expected}, got {result.returncode}: {result.stderr}")
                print(f"Rejected: {expected}")

        verify()
        contents = copy / "Contents"
        main_exe = contents / "MacOS/MimiEnterprise"
        mode = main_exe.stat().st_mode
        main_exe.chmod(0o644)
        verify("non-executable")
        main_exe.chmod(mode)

        ttf = contents / "Frameworks/SDL3_ttf.framework"
        moved = root / ttf.name
        ttf.rename(moved)
        verify("Missing framework link")
        moved.rename(ttf)
        current = ttf / "Versions/Current"
        version = os.readlink(current)
        current.unlink()
        current.symlink_to(moved)
        verify("Invalid or external link")
        current.unlink()
        current.symlink_to(version)

        plist = contents / "Info.plist"
        old = plist.read_bytes()
        document = plistlib.loads(old)
        document["CFBundleIdentifier"] = "invalid"
        plist.write_bytes(plistlib.dumps(document))
        verify("CFBundleIdentifier")
        plist.write_bytes(old)
        license_file = contents / "Resources/assets/SourceHanSerif-OFL.txt"
        old = license_file.read_bytes()
        license_file.write_bytes(b"changed")
        verify("Missing or changed font resource: SourceHanSerif-OFL.txt")
        license_file.write_bytes(old)
        for name in ("SourceHanSansSC-Medium.otf", "IBMPlexSans-Regular.otf", "SourceSerif4-Semibold.otf"):
            font = contents / "Resources/assets" / name
            original_font = root / name
            font.rename(original_font)
            font.write_bytes(b"truncated")
            verify("Missing or changed font resource: " + name)
            original_font.replace(font)
        verify()

        # A foreign absolute load path must fail the dependency audit itself,
        # even before checking the signature invalidated by install_name_tool.
        subprocess.run(["install_name_tool", "-add_rpath", root / "sdk", main_exe], check=True)
        verify("Unexpected search path")
        subprocess.run(["codesign", "--verify", "--deep", "--strict", app], check=True)


if __name__ == "__main__":
    main()
