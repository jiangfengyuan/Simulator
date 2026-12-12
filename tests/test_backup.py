"""Exercise backup, restore and failure cases using only synthetic native campaigns."""

import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from compare_builds import SAVE, check, digest, records, row, run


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
        names = {SAVE, "group-after.sqlite3", classic_name, "simulator_gui.cfg"}
        original = {name: digest(data / name) for name in names}
        invoke("create", data, "--output", backup)
        invoke("verify", backup)
        manifest = backup / "Simulator-backup.json"
        check(json.loads(manifest.read_text(encoding="utf-8"))["sha256"] == original, "Wrong backup scope")
        check(not (backup / "Screenshots").exists() and not (backup / "unrelated.txt").exists(), "Unexpected files")
        invoke("create", data, "--output", backup, failure="already exists")
        invoke("restore", backup, "--output", data, failure="already exists")
        invoke("restore", backup, "--output", restored)
        check(all(digest(p / name) == sha for p in (restored, data) for name, sha in original.items()), "Copy changed")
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
