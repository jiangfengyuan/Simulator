"""Compare complete SQLite records produced by two runnable simulator_group builds."""

import shutil
import sqlite3
import subprocess
import sys
import tempfile
from contextlib import closing
from pathlib import Path


def run(exe, directory, commands, *args):
    subprocess.run([exe, "--slot", "check", *args], cwd=directory,
                   input=commands.encode(), stdout=subprocess.DEVNULL, check=True, timeout=30)


def records(file):
    with closing(sqlite3.connect(file.as_uri() + "?mode=ro", uri=True)) as db:
        tables = [row[0] for row in db.execute("SELECT name FROM sqlite_schema WHERE type='table' ORDER BY name")]
        return {table: list(db.execute(f'SELECT * FROM "{table}" ORDER BY rowid')) for table in tables}


def main(left, right):
    left, right = Path(left).resolve(), Path(right).resolve()
    with tempfile.TemporaryDirectory() as tmp:
        a, b = Path(tmp) / "left", Path(tmp) / "right"
        a.mkdir()
        b.mkdir()
        save = "group-check.sqlite3"
        run(left, a, "order standard\nyes\nweek\ncredit-resource 1\nyes\nquit\n", "--start", "manufacturing")
        shutil.copyfile(a / save, b / save)
        # Force SQLite to reject both a confirmed order and a settlement.
        # Readers can still open the slot, and failed writes must change nothing.
        before = records(a / save)
        with closing(sqlite3.connect(a / save)) as blocker:
            blocker.execute("BEGIN IMMEDIATE")
            failed = subprocess.run([right, "--slot", "check"], cwd=a,
                                    input=b"order standard\nyes\nweek\ndesk\nquit\n",
                                    capture_output=True, check=True, timeout=20)
            if failed.stdout.lower().count(b"database is locked") < 2:
                raise RuntimeError("The write-lock test did not reach both transaction failures")
            blocker.rollback()
        if records(a / save) != before:
            raise RuntimeError("A failed write changed the stored session")
        # Continue exactly the same slot under both binaries. A receipt and a supplier
        # payment cross architectures, then the company completes the original challenge.
        actions = "order standard\nyes\nweek\n" * 25 + "quit\n"
        run(left, a, actions)
        run(right, b, actions)
        original, resumed = records(a / save), records(b / save)
        if len(original["reports"]) != 26 or original != resumed:
            raise RuntimeError("The builds did not produce the same 26-week history and final state")
        print(f"Identical records in {len(original)} tables over 26 weeks.")


if __name__ == "__main__":
    main(*sys.argv[1:])
