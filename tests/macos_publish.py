"""macOS-only fault injection for link(2) after a complete temporary save was written."""

import json
from pathlib import Path
import platform
import shutil
import subprocess
import sys
import tempfile


def check(ok, error):
    if not ok:
        raise RuntimeError(error)


def main(build):
    sandbox = shutil.which("sandbox-exec")
    check(platform.system() == "Darwin" and sandbox, "macOS with sandbox-exec required")
    classic, group = build / "simulator", build / "simulator_group"
    with tempfile.TemporaryDirectory(prefix="中文 链接失败 ") as tmp:
        root = Path(tmp).resolve()

        def run(program, slot, commands, *args, denied=None, status=0):
            command = [program, "--slot", slot, *args]
            if denied:
                name = json.dumps(str(root / denied), ensure_ascii=False)
                command = [sandbox, "-p", f"(version 1)(allow default)(deny file-write-create (literal {name}))",
                           *command]
            result = subprocess.run(command, cwd=root, input=commands.encode(), capture_output=True, timeout=30)
            log = (result.stdout + result.stderr).decode("utf-8")
            check(result.returncode == status, f"{program.name} returned {result.returncode}: {log[-300:]}")
            if denied:
                attempts = 2 if commands.startswith("new denied") else 1
                check(log.count("目标存档已存在或无法写入") == attempts and not (root / denied).exists(),
                      f"Expected failure at publication, not before writing the temporary file: {log[-300:]}")
                check("已切换存档" not in log, "Switched to a failed slot")

        run(classic, "cancel", "q\n")
        check(not any(root.iterdir()), "Cancel created a save")
        run(classic, "source", "retail\n1\ny\nquit\n")
        run(group, "source", "order standard\nyes\nweek\nquit\n", "--start", "retail")
        originals = {file.name: file.read_bytes() for file in root.iterdir()}
        check(set(originals) == {"simulator-source.sav", "group-source.sqlite3"}, "Unexpected initial saves")
        for exe, name, args, start, fork in [
            (classic, "simulator-denied.sav", [], "retail\n", "new denied\nretail\nfork denied\nquit\n"),
            (group, "group-denied.sqlite3", ["--start", "retail"], "quit\n", "fork denied\nquit\n"),
        ]:
            run(exe, "denied", start, *args, denied=name, status=1)
            run(exe, "source", fork, denied=name)
            check(originals == {file.name: file.read_bytes() for file in root.iterdir()},
                  "Failed publication modified the original or leaked a temporary file")
            print(f"PASS {exe.name}: link denied for new slot and fork, old files unchanged, no temporary files")


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve(strict=True))
