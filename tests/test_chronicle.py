"""Black-box checks of the distributed archive and the native history queries."""
from functools import lru_cache
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from project import ROOT, chronicle_files


def check(value, reason):
    if not value:
        raise AssertionError(reason)


def archive(folder):
    files = chronicle_files()
    check(len([path for path in files if "/cities/" in path]) == 426, "City catalogue")
    @lru_cache(maxsize=None)
    def anchors(target):
        return set(re.findall(r'<a id="([^"]+)"></a>', Path(target).read_text(encoding="utf8")))
    known = set(files)
    count = 0
    for relative in files:
        item = folder / relative
        check(hashlib.sha256(item.read_bytes()).digest() == hashlib.sha256((ROOT / relative).read_bytes()).digest(),
              f"Stale or damaged release file {relative}")
        if not relative.endswith(".md"):
            continue
        text = item.read_text(encoding="utf8")
        for link in re.findall(r"\]\(([^)]+)\)", text):
            if link.startswith(("https://", "http://")):
                continue
            name, _, anchor = link.partition("#")
            target = os.path.normpath(os.path.join(os.path.dirname(relative), name)).replace("\\", "/") if name else relative
            check((target in known or target in {"docs/world-guide.md", "docs/world-sources.md"}) and
                  (folder / target).is_file(), f"Bad local link in {relative}: {link}")
            if anchor:
                check(anchor in anchors(folder / target), f"Missing anchor in {relative}: {link}")
            count += 1
    with (folder / "data/chronicle/v2/starts.jsonl").open(encoding="utf8") as rows:
        starts = [json.loads(s) for s in rows]
    check(len(starts) == 2556, "Incomplete archive")
    withheld = {s["city"] for s in starts if s["stage"] != "base"}
    check(all(s["city"] not in withheld or not s["eligibleMask"] for s in starts), "Edition mismatch")
    check(all(not withheld.intersection(p) for s in starts for p in s["entryPartners"].values()),
          "Reserved cross-border destination")
    print(f"Verified {len(files)} archive members, {count} internal references and {len(starts)} starting records")


def queries(exe):
    with tempfile.TemporaryDirectory(prefix="sim-chronicle-") as folder:
        def run(*args, success=True, commands=""):
            p = subprocess.run([exe, "--world", *map(str,args)], cwd=folder,
                               input=commands.encode("utf8"), stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                               timeout=30)
            text = p.stdout.decode("utf8")
            check((p.returncode == 0) == success, (args, p.returncode, text[:400]))
            return text

        def dossier(id_, year):
            return run("--dossier", "--city", id_, "--year", year, "--start", "retail")

        def right(origin, target, key, day, route="retail"):
            return run("--rights", "--action", key, "--as-of", day, "--city", origin,
                       "--partner-city", target, "--start", route)

        full = run("--cities", "全部")
        base = run("--cities")
        check(base == run("--cities", "首发") == run("--cities", "首期"), "Default release list")
        reserved = run("--cities", "预留")
        check(len(full.splitlines()) == 426 and len(base.splitlines()) == 378 and len(reserved.splitlines()) == 48,
              "Edition search")
        check("厦门" in base and "库比蒂诺" in base and "山景城" in base and "青岛" in reserved, "Scope")
        for id_ in [10, 13, 18]:
            page = dossier(id_, 2010)
            check("中国市场DLC" in page and "可申请路线" not in page and "仅供研究" in page, "Reserve explanation")
        closed = dossier(3, 1970)
        check("历史受限" in closed and "可申请路线" not in closed, "Mainland closure")
        check(all("可申请路线" in dossier(i, 1970) for i in (28, 29, 30)), "Alternatives")
        check("深圳墟" in dossier(4,1920) and "打狗" in dossier(31,1920), "Period names")
        check("1997" not in run("--timeline", "--city", 28, "--year", 1920), "Future event")
        check("1925" not in run("--timeline", "--city", 3, "--year", 1920), "Strike disclosed too soon")
        check("香港" in run("--partners", "--city", 3, "--start", "retail", "--year", 1920), "Retail direction")
        check("历史受限" in right(28, 3, "goods", "1925-06-19") and
              "有条件" in right(28, 3, "goods", "1926-10-10"), "Interrupted route")
        check("有条件" not in right(28, 4, "branch", "1980-08-25", "manufacturing") and
              "有条件" in right(28, 4, "branch", "1980-08-26", "manufacturing"), "Zone opening")
        check("https://" in run("--source", "CM19"), "Missing stable source")
        run("--timeline", "--as-of", "2001-02-29", success=False)
        check(not list(Path(folder).rglob("*.sqlite3")), "Read-only query created a save")
        run("--slot", "closed", "--city", 3, "--mode", "mainland", "--start-year", 1970,
            "--start", "retail", success=False)
        run("--slot", "hold", "--city", 13, "--start-year", 2010, "--start", "retail", success=False)
        check(not list(Path(folder).rglob("*.sqlite3")), "Refused launch left a slot")
        play = run("--slot", "trade", "--city", 3, "--start-year", 1920,
                   "--mode", "cross-border", "--partner-city", 28, "--start", "retail",
                   commands="dossier\ntimeline\nsource GZFX18\nquit\n")
        check("历史基准与本局" in play and "GZFX18" in play and "https://" in play, "Live history")
        check(len(list(Path(folder).rglob("*.sqlite3"))) == 1, "Unexpected save set")
    print("History queries, gated launches and live session passed")


if __name__ == "__main__":
    executable = Path(sys.argv[1]).resolve()
    archive(executable.parent)
    queries(executable)
