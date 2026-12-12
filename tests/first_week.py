"""Verify the original two fixtures and the other 20 real CLI runs captured at 1918c9e."""

import json
from pathlib import Path
import subprocess
import sys
import tempfile

from compare_builds import SAVE, check, read_json, records, row, run


def verify(exe):
    fixtures = Path(__file__).resolve().parent / "fixtures"
    original = read_json(fixtures / "first-week.json")
    check(json.loads(subprocess.check_output([exe, "--fixtures"], timeout=15)) == original,
          "The original retail and manufacturing quotes changed")
    expected = original + read_json(fixtures / "first-week-other-1918c9e.json")
    check(len(expected) == len({item["sector"] for item in expected}) == 22, "Expected 22 distinct industries")
    for item in expected:
        with tempfile.TemporaryDirectory(prefix="首周 校验 ") as tmp:
            work = Path(tmp)
            run(exe, work, "order standard\nyes\nquit\n", "--start", item["sector"])
            signed = records(work / SAVE)
            run(exe, work, "week\nquit\n")
            settled = records(work / SAVE)
            run(exe, work, "desk\nquit\n")  # reopen the closed database in a third process
            check(records(work / SAVE) == settled, "Restart changed the save")
            report = row(settled, "reports")
            contract = row(settled, "contract_archive")
            actual = dict(sector=item["sector"], opening=report["opening"], outlay=contract["cost"],
                          contract=contract["total"], cashAfterSigning=row(signed, "companies")["cash"],
                          dueWeek=contract["due"], overhead=report["expenses"], weekOneClose=report["closing"])
            check(actual == item, f"Expected {item}, got {actual}")
            check(row(settled, "meta")["week"] == 2 and row(settled, "companies")["cash"] == item["weekOneClose"],
                  f"Restart mismatch for {item['sector']}")
            print(actual)


if __name__ == "__main__":
    verify(Path(sys.argv[1]).resolve())
