"""End-to-end single-host regression for the distributed save protocol."""

import copy
import json
from pathlib import Path
import sys
import tempfile

import compare_builds as exchange


def expect_failure(fn, text):
    try:
        fn()
    except (ValueError, FileExistsError) as error:
        if text not in str(error):
            raise
        return str(error)
    raise RuntimeError(f"Expected a failure containing {text}")


def main():
    exe = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory(prefix="双向 续玩 ") as tmp:
        root = Path(tmp)
        seed, work = root / "seed", root / "run"
        exchange.generate(exe, seed)
        expect_failure(lambda: exchange.generate(exe, seed), "")
        exchange.resume(exe, seed, work)
        result = root / "records.json"
        exchange.export(work, result)
        report = exchange.read_json(result)
        exchange.compare(report, report)
        expect_failure(lambda: exchange.compare(report, report, cross=True), "native")
        for key in ("time", "revision", "snapshot"):
            edited = copy.deepcopy(report)
            edited["world"][key] = None
            expect_failure(lambda: exchange.compare(report, edited), "Different world outcomes")
        edited = copy.deepcopy(report)
        reports = edited["tables"]["reports"]
        reports["rows"][2][reports["columns"].index("receipts")] += 1
        diff = json.loads(expect_failure(lambda: exchange.compare(report, edited), "primary_key"))
        exchange.check((diff["table"], diff["primary_key"], diff["field"], diff["week"],
                        diff["expected"], diff["actual"]) == ("reports", 2, "receipts", 3, 25608, 25609),
                       "Incomplete field-level diagnostic")
        edited = copy.deepcopy(report)
        edited["tables"]["ledger"]["rows"].pop(1)
        expect_failure(lambda: exchange.compare(report, edited), '"field": "row"')
        edited = copy.deepcopy(report)
        edited["build"]["version"] += "-different"
        expect_failure(lambda: exchange.compare(report, edited), "version")
        (seed / (exchange.SAVE + "-wal")).touch()
        expect_failure(lambda: exchange.resume(exe, seed, root / "bad"), "whole database")
        (seed / (exchange.SAVE + "-wal")).unlink()
        with (seed / exchange.SAVE).open("ab") as handle:
            handle.write(b"corrupt")
        expect_failure(lambda: exchange.resume(exe, seed, root / "changed"), "Seed changed")


if __name__ == "__main__":
    main()
