"""Opt-in desktop regression for a locally built, trusted MimiEnterprise.app or its ZIP.

Uses new, isolated test directories. Requires a real macOS display, Metal and
sandbox-exec. No system settings, network interfaces or player data are changed.
"""

import argparse
from contextlib import closing
import json
from pathlib import Path
from verify_graphics import validate as validate_graphics
import platform
import plistlib
import shutil
import sqlite3
import struct
import subprocess
import sys
import tempfile

from compare_builds import SAVE, SCENARIO, check, digest, read_json, records


DATA = Path("Library/Application Support/Jiangfengyuan/Simulator")


def location(log, key, expected):
    # Cocoa may report /var while Python canonicalizes it to /private/var.
    # The menu reports future paths before the first save actually exists.
    paths = [Path(line.split(": ", 1)[1]) for line in log.splitlines() if line.startswith(key + ": ")]
    check(paths and all(p.is_absolute() and p.name == expected.name and p.parent.samefile(expected.parent)
                        and (not expected.exists() or p.samefile(expected)) for p in paths),
          f"Unexpected {key} location: {paths}. Expected {expected}")


def verify_db(path, week, cash):
    with closing(sqlite3.connect(path.as_uri() + "?mode=ro", uri=True)) as db:
        check(db.execute("PRAGMA integrity_check").fetchall() == [("ok",)], f"Damaged database: {path}")
        check(not db.execute("PRAGMA foreign_key_check").fetchall(), "Missing business references")
        check(db.execute("SELECT week FROM meta").fetchall() == [(week,)], "Unexpected week")
        check(db.execute("SELECT cash FROM companies WHERE n=0").fetchone() == (cash,), "Unexpected cash")


def launch_services(app, save, log_dir):
    # Separate from sandbox-exec. The system launches its own process. Avoid
    # using Desktop/Documents for the simulated home or prompting for access.
    with tempfile.TemporaryDirectory(prefix="Simulator check ", dir="/Applications") as parent, \
            tempfile.TemporaryDirectory(prefix="Simulator 测试 ") as folder:
        installed = Path(parent) / "MimiEnterprise.app"
        subprocess.run(["ditto", app, installed], check=True)
        home = Path(folder)
        data = home / DATA
        data.mkdir(parents=True)
        slot = data / "gui-main.sqlite3"
        shutil.copyfile(save, slot)
        original = digest(save)
        for i in (1, 2):
            log = log_dir / f"launch-{i}.log"
            subprocess.run(["open", "-n", "-W", installed, "--stdout", log, "--stderr", log.with_suffix(".err"),
                            "--env", f"HOME={home}", "--env", f"CFFIXED_USER_HOME={home}",
                            "--env", "PATH=/usr/bin:/bin", "--args", "--quit-after-frames", "8",
                            "--expect-week", "2", "--expect-cash", "125080"], cwd=home, check=True, timeout=60)
            text = log.read_text(encoding="utf-8")
            check("Renderer: metal" in text and "Resume check: week=2 cash=125080" in text, text[-800:])
            location(text, "Assets", installed / "Contents/Resources/assets")
            location(text, "Save", slot)
            location(text, "Preferences", data / "simulator_gui.cfg")
            check(original == digest(slot) == digest(save), "LaunchServices changed the campaign")
        subprocess.run(["codesign", "--verify", "--strict", "--deep", installed], check=True)
    print("[PASS] two LaunchServices restarts in a temporary directory under /Applications")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("bundle", type=Path)
    parser.add_argument("--output-dir", type=Path, required=True, help="must not exist yet")
    parser.add_argument("--graphics", action="store_true", help="Verify native Metal and available graphics profiles")
    parser.add_argument("--previous-group", type=Path, help="optional matching old native simulator_group")
    parser.add_argument("--previous-classic", type=Path, help="optional matching old native simulator")
    parser.add_argument("--windows-seed", type=Path, help="closed synthetic Windows seed from compare_builds.py")
    parser.add_argument("--applications", action="store_true",
                        help="also test LaunchServices in a temporary directory under /Applications")
    args = parser.parse_args()
    check(platform.system() == "Darwin" and platform.machine() == "arm64", "Use a native Apple silicon terminal")
    sandbox = shutil.which("sandbox-exec")
    check(sandbox, "This offline test requires sandbox-exec. Do not count an unrestricted run as offline.")
    root = args.output_dir.resolve()
    real_data = (Path.home() / DATA).resolve()
    check(not root.is_relative_to(real_data), "Use an independent output directory")
    package = args.bundle.resolve(strict=True)
    check(not root.is_relative_to(package), "Do not write inside the application")
    root.mkdir(parents=True, exist_ok=False)
    home, cwd = root / "模拟 用户", root / "无资源工作目录"
    home.mkdir()
    cwd.mkdir()
    data = home / DATA
    app = root / "副本 Applications/MimiEnterprise.app"
    script = Path(__file__).resolve().parents[1] / "scripts/package-macos.py"

    def install():
        if package.is_file() and package.suffix == ".zip":
            subprocess.run(["ditto", "-x", "-k", package, app.parent], check=True)
        else:
            subprocess.run(["ditto", package, app], check=True)
        subprocess.run([sys.executable, script, "verify", app], check=True)

    install()
    profile = '(version 1)(allow default)(deny network*)(deny file-write* (subpath %s) (subpath %s))' % (
        json.dumps(str(real_data), ensure_ascii=False), json.dumps(str(app), ensure_ascii=False))
    env = {"HOME": str(home), "CFFIXED_USER_HOME": str(home), "PATH": "/usr/bin:/bin", "TMPDIR": str(root)}
    exe = app / "Contents/MacOS/MimiEnterprise"
    resume = ("--quit-after-frames", "6", "--expect-week", "2", "--expect-cash", "125080")

    def launch(label, *options, failure=False):
        command = [sandbox, "-p", profile, exe, *options]
        log = root / (label + ".log")
        with log.open("xb") as output:
            rc = subprocess.run(command, cwd=cwd, env=env, stdout=output, stderr=subprocess.STDOUT, timeout=600 if "--graphics-check" in options else 180).returncode
        text = log.read_text(encoding="utf-8")
        if failure:
            check(rc == 1 and "已存在" in text, f"Expected a destination conflict: {text[-800:]}")
        else:
            check(rc == 0 and "Renderer: metal" in text, f"{label} failed ({rc})\n{text[-800:]}")
            location(text, "Assets", app / "Contents/Resources/assets")
            if "--expect-week" in options:
                week = options[options.index("--expect-week") + 1]
                cash = options[options.index("--expect-cash") + 1]
                check(f"Resume check: week={week} cash={cash}" in text, "Restart was not verified")
        print(f"[PASS] {label}", flush=True)
        return text

    initial = launch("empty-home", "--quit-after-frames", "6")
    prefs, save = data / "simulator_gui.cfg", data / "gui-main.sqlite3"
    check(data.is_dir(), "Missing isolated preference directory")
    location(initial, "Preferences", prefs)
    location(initial, "Save", data / "Worlds")
    check(not list((data / "Worlds").iterdir()), "Opening an empty menu created a world")
    legacy = launch("empty-legacy", "--legacy", "--quit-after-frames", "6")
    location(legacy, "Save", save)
    check(not save.exists() and not prefs.exists(), "Opening an empty menu created player records")

    # Five original UI steps: preview, switch, commit, reject stale peer, settle.
    launch("retail", "--acceptance", "--acceptance-limit", "5", "--save", save,
           "--preferences", prefs, "--output-dir", root / "首周 截图")
    verify_db(save, 2, 125080)
    check(prefs.is_file() and "view=terminal" in prefs.read_text(), "Display preferences missing")
    before = digest(save)
    launch("reopen", *resume)
    launch("start-existing", "--start", "manufacturing", *resume)
    check(digest(save) == before, "Startup replaced a live campaign")

    # Match the calibrated finance opening in tests/world_desktop.cmake.
    expected = "World resume: route=finance date=2010-01-01 08:00 week=1 cash=CNY 4,405.5 revision=0"
    created = launch("new-world", "--slot", "bank", "--start", "finance", "--quit-after-frames", "6")
    bank = data / "Worlds/world-bank.sqlite3"
    check(expected in created and bank.is_file(), "Unable to open the bank route")
    original = digest(bank)
    resumed = launch("resume-world", "--slot", "bank", "--quit-after-frames", "6")
    check(expected in resumed and original == digest(bank), "Resuming a paused world changed it")
    world = root / "经营世界 验收"
    launch("world", "--world-check", "--output-dir", world, "--width", "1280", "--height", "720")
    check((world / "05-find.bmp").is_file() and (world / "31-restart.bmp").is_file()
          and (world / "Worlds/world-independent.sqlite3").is_file(),
          "Missing world desktop evidence")
    check(digest(save) == before, "World acceptance modified the original weekly campaign")
    captures = root / "完整 验收"
    launch("metal", "--acceptance", "--output-dir", captures)
    report = (captures / "acceptance.txt").read_text(encoding="utf-8")
    check("渲染后端：metal" in report and "双击及延迟到达" in report and "另一个窗口拒绝过期" in report,
          "Incomplete acceptance run")
    with (captures / "terminal-narrow-900x600.bmp").open("rb") as image:
        header = image.read(26)
    width, height = struct.unpack_from("<ii", header, 18)
    check(header[:2] == b"BM" and width >= 900 and abs(height) >= 600, "Truncated display capture")
    print("Acceptance checks:", report.count("[通过]"), "screenshots:", len(list(captures.glob("*.bmp"))),
          "900x600 backing pixels:", width, abs(height))

    if args.graphics:
        measurements = root / "原生图形"
        launch("metal-graphics", "--graphics-check", "--output-dir", measurements)
        validate_graphics(measurements, backend="Metal")
        check(digest(save) == before, "Graphics test wrote to an existing save")

    branch = next(captures.glob("gui-control-*.sqlite3"))
    branch_hash = digest(branch)
    launch("branch-copy", "--import", branch, "--slot", "branch-test", "--quit-after-frames", "6")
    fork = data / "gui-branch-test.sqlite3"
    check(branch_hash == digest(branch), "Imported branch modified its source")
    with closing(sqlite3.connect(fork.as_uri() + "?mode=ro", uri=True)) as db:
        check(db.execute("SELECT COUNT(*) FROM branch_origin").fetchone() == (1,), "Branch lost its parent")
    launch("new-slot", "--import", save, "--slot", "retail-copy", *resume)
    clone = data / "gui-retail-copy.sqlite3"
    hashes = {p: digest(p) for p in (save, prefs, fork, clone)}
    launch("reject-conflict", "--import", save, "--slot", "branch-test", "--quit-after-frames", "1", failure=True)
    check(all(digest(p) == h for p, h in hashes.items()), "Conflict damaged user data")

    # Replace only the test copy. The original ZIP and previous app remain intact.
    app.rename(root / "original.app")
    install()
    loaded = launch("replacement", *resume)
    location(loaded, "Save", clone)
    check(all(digest(p) == h for p, h in hashes.items()),
          "App replacement lost the selected slot, branch, or preferences")
    check(digest(save) == before, "Opening, forking or importing modified the original")
    verify_db(clone, 2, 125080)

    old = root / "升级前 备份"
    old.mkdir()
    if args.previous_group:
        program = args.previous_group.resolve(strict=True)
        subprocess.run([program, "--slot", "old", "--start", "retail"], cwd=old,
                       input=b"order standard\nyes\nweek\nquit\n", stdout=subprocess.PIPE, check=True, timeout=20)
        source = old / "group-old.sqlite3"
        fingerprint = digest(source)
        launch("upgrade", "--import", source, "--slot", "upgrade", *resume)
        check(fingerprint == digest(source), "Upgrading changed the backup")
        restored = old / "group-restore.sqlite3"
        shutil.copyfile(source, restored)
        subprocess.run([program, "--slot", "restore"], cwd=old, input=b"desk\nquit\n",
                       stdout=subprocess.PIPE, check=True, timeout=20)
        verify_db(restored, 2, 125080)
        check(fingerprint == digest(source), "Restoring changed the backup")
        print("[PASS] previous native executable opened its restored pre-upgrade copy")
    if args.previous_classic:
        subprocess.run([args.previous_classic.resolve(strict=True), "--slot", "legacy"], cwd=old,
                       input=b"retail\n1\ny\nquit\n", stdout=subprocess.PIPE, check=True, timeout=20)
        source = old / "simulator-legacy.sav"
        fingerprint = digest(source)
        launch("classic", "--import", source, "--slot", "legacy", "--quit-after-frames", "6")
        verify_db(data / "gui-legacy.sqlite3", 1, 112400)
        check(fingerprint == digest(source), "Import modified the classic save")

    if args.windows_seed:
        seed = read_json(args.windows_seed / "seed.json")
        source = (args.windows_seed / SAVE).absolute()
        version = plistlib.loads((app / "Contents/Info.plist").read_bytes())["CFBundleShortVersionString"]
        check(seed["generator"]["platform"] == "Windows" and seed["generator"]["version"] == version
              and seed["scenario"] == SCENARIO and digest(source) == seed["seed_sha256"], "Wrong Windows seed")
        expected = records(source)
        destination = data / "gui-from-win.sqlite3"
        for label, options in (("windows-import", ("--import", source, "--slot", "from-win")), ("windows-reopen", ())):
            text = launch(label, *options, "--quit-after-frames", "6", "--expect-week", "2", "--expect-cash", "100700")
            location(text, "Save", destination)
            check(records(destination) == expected and digest(source) == seed["seed_sha256"], "Windows data changed")
        print("[PASS] Windows seed imported and reopened with all 12 tables intact")

    check(not any(cwd.iterdir()), "GUI wrote to the process working directory")
    subprocess.run(["codesign", "--verify", "--deep", "--strict", app], check=True)
    print("[PASS] offline app, writable paths and post-run signature")
    if args.applications:
        launch_services(app, save, root)


if __name__ == "__main__":
    main()
