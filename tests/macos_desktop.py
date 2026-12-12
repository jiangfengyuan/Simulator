"""Opt-in desktop regression for a locally built, trusted Simulator.app or its ZIP.

Uses new, isolated test directories. Requires a real macOS display, Metal and
sandbox-exec. No system settings, network interfaces or player data are changed.
"""

import argparse
from contextlib import closing
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import sqlite3
import struct
import subprocess
import sys


def check(ok, why):
    if not ok:
        raise RuntimeError(why)


def digest(file):
    return hashlib.sha256(file.read_bytes()).hexdigest()


def verify_db(path, week, cash):
    with closing(sqlite3.connect(path.as_uri() + "?mode=ro", uri=True)) as db:
        check(db.execute("PRAGMA integrity_check").fetchall() == [("ok",)], f"Damaged database: {path}")
        check(not db.execute("PRAGMA foreign_key_check").fetchall(), "Missing business references")
        check(db.execute("SELECT week FROM meta").fetchall() == [(week,)], "Unexpected week")
        check(db.execute("SELECT cash FROM companies WHERE n=0").fetchone() == (cash,), "Unexpected cash")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("bundle", type=Path)
    parser.add_argument("--output-dir", type=Path, required=True, help="must not exist yet")
    parser.add_argument("--previous-group", type=Path, help="optional matching old native simulator_group")
    parser.add_argument("--previous-classic", type=Path, help="optional matching old native simulator")
    args = parser.parse_args()
    check(platform.system() == "Darwin" and platform.machine() == "arm64", "Use a native Apple silicon terminal")
    sandbox = shutil.which("sandbox-exec")
    check(sandbox, "This offline test requires sandbox-exec. Do not count an unrestricted run as offline.")
    root = args.output_dir.resolve()
    data_rel = Path("Library/Application Support/Jiangfengyuan/Simulator")
    real_data = (Path.home() / data_rel).resolve()
    check(not root.is_relative_to(real_data), "Use an independent output directory")
    package = args.bundle.resolve(strict=True)
    check(not root.is_relative_to(package), "Do not write inside the application")
    root.mkdir(parents=True, exist_ok=False)
    home, cwd = root / "模拟 用户", root / "无资源工作目录"
    home.mkdir()
    cwd.mkdir()
    data = home / data_rel
    app = root / "副本 Applications/Simulator.app"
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
    exe = app / "Contents/MacOS/Simulator"
    resume = ("--quit-after-frames", "6", "--expect-week", "2", "--expect-cash", "125080")

    def launch(label, *options, failure=False):
        command = [sandbox, "-p", profile, exe, *options]
        log = root / (label + ".log")
        with log.open("xb") as output:
            rc = subprocess.run(command, cwd=cwd, env=env, stdout=output, stderr=subprocess.STDOUT, timeout=180).returncode
        text = log.read_text(encoding="utf-8")
        if failure:
            check(rc == 1 and "已存在" in text, f"Expected a destination conflict: {text[-800:]}")
        else:
            check(rc == 0 and "Renderer: metal" in text, f"{label} failed ({rc})\n{text[-800:]}")
            check(f"Assets: {app}/Contents/Resources/assets" in text, "Resources outside bundle")
            if "--expect-week" in options:
                check("Resume check: week=2 cash=125080" in text, "Restart was not verified")
        print(f"[PASS] {label}", flush=True)
        return text

    initial = launch("empty-home", "--quit-after-frames", "6")
    prefs, save = data / "simulator_gui.cfg", data / "gui-main.sqlite3"
    check(f"Preferences: {prefs}" in initial and f"Save: {save}" in initial and data.is_dir(),
          "SDL preferences did not resolve under the isolated home")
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
    check(f"Save: {clone}" in loaded and all(digest(p) == h for p, h in hashes.items()),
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

    check(not any(cwd.iterdir()), "GUI wrote to the process working directory")
    subprocess.run(["codesign", "--verify", "--deep", "--strict", app], check=True)
    print("[PASS] offline app, writable paths and post-run signature")


if __name__ == "__main__":
    main()
