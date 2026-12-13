"""Exercise release asset checks without touching the source or the installed game."""

from pathlib import Path
import runpy
import shutil
import tempfile


ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "frontend/assets"
checker = runpy.run_path(str(ROOT / "frontend/tools/validate_assets.py"))
validate = checker["validate"]


def expect_failure(folder, reason):
    try:
        validate(folder, strict=True, macos=False)
    except SystemExit as exc:
        if reason in str(exc):
            return
        raise AssertionError(str(exc)) from exc
    raise AssertionError(f"Accepted invalid assets, expected {reason}")


def main():
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp) / "assets"
        folder.mkdir()
        for name in (*checker["FONTS"], "SDL3-LICENSE.txt", "SDL3_ttf-LICENSE.txt"):
            shutil.copyfile(ASSETS / name, folder / name)
        validate(folder, strict=True, macos=False)
        for name in ("IBMPlexSans-SemiBold.otf", "SourceHanSansSC-Regular.otf", "SourceHanSerif-OFL.txt"):
            file = folder / name
            file.unlink()
            expect_failure(folder, "Missing or invalid")
            file.write_bytes(b"invalid")
            expect_failure(folder, "Unexpected SHA-256")
            shutil.copyfile(ASSETS / name, file)
        (folder / "unused.otf").write_bytes(b"legacy")
        expect_failure(folder, "Unexpected runtime assets")


if __name__ == "__main__":
    main()
