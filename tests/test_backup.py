"""Exercise backup, restore and failure cases using only synthetic native campaigns."""

import json
import os
from contextlib import closing
from pathlib import Path
import shutil
import sqlite3
import subprocess
import sys
import tempfile

from compare_builds import SAVE, check, digest, records, row, run


def interrupt_write(path, update):
    # Terminate only this test writer after dirty pages have spilled, before
    # commit. A normal Python exit would roll the transaction back for us.
    writer = """
import os, sqlite3, sys
db = sqlite3.connect(sys.argv[1])
db.executescript('PRAGMA journal_mode=DELETE; PRAGMA synchronous=FULL; '
                 'PRAGMA cache_size=2; PRAGMA cache_spill=1; BEGIN IMMEDIATE;')
db.execute(sys.argv[2])
db.execute('CREATE TABLE uncommitted (item BLOB)')
db.execute('INSERT INTO uncommitted VALUES(zeroblob(204800))')
os._exit(0)
"""
    before = digest(path)
    subprocess.run([sys.executable, "-c", writer, path, update], timeout=20, check=True)
    check(before != digest(path) and Path(str(path) + "-journal").stat().st_size > 512,
          "The test did not leave a pending rollback")


def world_records(path):
    with closing(sqlite3.connect(path.resolve().as_uri() + "?mode=ro&immutable=1", uri=True)) as db:
        return db.execute("SELECT * FROM clock JOIN snapshot USING(id)").fetchall()


def main():
    classic, group = (Path(p).resolve() for p in sys.argv[1:])
    tool = Path(__file__).resolve().parents[1] / "scripts/save-backup.py"

    def invoke(*args, failure=None):
        result = subprocess.run([sys.executable, tool, *args], capture_output=True, timeout=20,
                                env={**os.environ, "PYTHONUTF8": "1"})
        log = result.stderr.decode("utf-8")
        if failure:
            check(result.returncode != 0 and failure in log, f"Expected {failure}, got {log}")
        else:
            check(result.returncode == 0, log)

    with tempfile.TemporaryDirectory(prefix="备份 回退 ") as tmp:
        root = Path(tmp)
        data, backup, restored = root / "原件", root / "升级前 备份", root / "新目录"
        data.mkdir()
        run(group, data, "order standard\nyes\nweek\nfork after\nquit\n", "--start", "retail")
        subprocess.run([classic, "--slot", "classic"], cwd=data, input=b"retail\n1\ny\nquit\n",
                       stdout=subprocess.PIPE, check=True, timeout=20)
        (data / "simulator_gui.cfg").write_bytes(b"view=office\nlastSlot=main\n")
        (data / "Screenshots").mkdir()
        (data / "Screenshots/private.bmp").touch()
        (data / "unrelated.txt").touch()
        classic_name = "simulator-classic.sav"
        world = "Worlds/world-check.sqlite3"
        run(group, data, "buy 100\nyes\naccept 60\nyes\nstart 1\nyes\nquit\n",
            "--world", "--start", "retail")
        (data / "Worlds/private.txt").touch()
        names = {SAVE, "group-after.sqlite3", classic_name, "simulator_gui.cfg", world}
        original = {name: digest(data / name) for name in names}
        alias = root / "alias.db"
        os.link(data / SAVE, alias)
        invoke("create", data, "--output", root / "linked", failure="independent regular file")
        check(not (root / "linked").exists(), "Linked save created a backup")
        alias.unlink()
        extra = data / "oversized.cfg"
        extra.write_bytes(b"view=office\n" + b" " * (128 * 1024))
        invoke("create", data, "--output", root / "oversized", failure="Invalid save or preference size")
        check(not (root / "oversized").exists(), "Oversized preference created a backup")
        extra.unlink()
        invoke("create", data, "--output", backup)
        invoke("verify", backup)
        manifest = backup / "Simulator-backup.json"
        os.link(manifest, alias)
        invoke("restore", backup, "--output", restored, failure="independent regular file")
        check(not restored.exists(), "Linked manifest created a restore directory")
        alias.unlink()
        check(json.loads(manifest.read_text(encoding="utf-8"))["sha256"] == original, "Wrong backup scope")
        check(not (backup / "Screenshots").exists() and not (backup / "unrelated.txt").exists(), "Unexpected files")
        invoke("create", data, "--output", backup, failure="already exists")
        invoke("restore", backup, "--output", data, failure="already exists")
        invoke("restore", backup, "--output", restored)
        check(all(digest(p / name) == sha for p in (restored, data) for name, sha in original.items()), "Copy changed")
        check(not (backup / "Worlds/private.txt").exists(), "Unexpected unrelated world files")
        interrupted, recovered = root / "意外退出", root / "恢复副本"
        invoke("recover", data, "--output", recovered, failure="matching database")
        shutil.copytree(data, interrupted)
        interrupt_write(interrupted / SAVE, "UPDATE companies SET cash=cash-1")
        interrupt_write(interrupted / world, "UPDATE clock SET tick=tick+1")
        def inventory():
            return {p.relative_to(interrupted): digest(p) for p in interrupted.rglob("*") if p.is_file()}

        evidence = inventory()
        for options in ([], ["--world"]):
            result = subprocess.run([group, "--slot", "check", *options], cwd=interrupted, input=b"quit\n",
                                    capture_output=True, timeout=20)
            check(result.returncode == 1 and b"save-backup.py recover" in result.stdout,
                  "Missing recovery instructions for an interrupted transaction")
        invoke("create", interrupted, "--output", recovered, failure="Close the clients")
        invoke("recover", interrupted, "--output", recovered)
        invoke("verify", recovered)
        invoke("recover", interrupted, "--output", recovered, failure="already exists")
        check(inventory() == evidence, "Recovery changed or removed an original database or journal")
        check(records(recovered / SAVE) == records(data / SAVE), "An uncommitted cash change survived recovery")
        check(world_records(recovered / world) == world_records(data / world), "World rollback lost a snapshot")
        invoke("restore", recovered, "--output", root / "恢复后继续")
        run(group, root / "恢复后继续", "desk\nquit\n")
        run(group, root / "恢复后继续", "decision\nquit\n", "--world")
        log = run(group, restored, "decision\ndeliver 1\nyes\nnext\nreports\nquit\n", "--world")
        check("未执行" not in log and "140" in log, "Could not finish the restored shop's sale")
        sidecar = data / (world + "-wal")
        sidecar.touch()
        invoke("create", data, "--output", root / "busy-world", failure="Close the clients")
        invoke("recover", data, "--output", root / "recover-wal", failure="Close the clients")
        sidecar.unlink()
        run(group, restored, "desk\nquit\n")
        db = records(restored / SAVE)
        check(row(db, "meta")["week"] == 2 and row(db, "companies")["cash"] == 125080, "Bad restored state")
        subprocess.run([classic, "--slot", "classic"], cwd=restored, input=b"quit\n",
                       stdout=subprocess.PIPE, check=True, timeout=20)

        (backup / SAVE).write_bytes(b"truncated")
        invoke("restore", backup, "--output", root / "bad", failure="Backup contents changed")
        check(not (root / "bad").exists(), "Corrupt backup created a restore destination")
        (data / (SAVE + "-wal")).write_bytes(b"preserve")
        invoke("create", data, "--output", root / "live", failure="Close the clients")
        check((data / (SAVE + "-wal")).read_bytes() == b"preserve", "Sidecar modified")
        check(all(digest(data / name) == sha for name, sha in original.items()), "Original changed")
        broken = root / "broken"
        broken.mkdir()
        shutil.copyfile(data / classic_name, broken / classic_name)
        with (broken / classic_name).open("ab") as out:
            out.write(b"damage")
        invoke("create", broken, "--output", root / "partial", failure="Classic checksum mismatch")
        invoke("verify", root / "partial", failure="Missing backup manifest")


if __name__ == "__main__":
    main()
