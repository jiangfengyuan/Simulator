"""Exchange synthetic saves between native hosts. See docs/macos.md for both directions."""

import argparse
import hashlib
import json
import platform
import re
import shutil
import sqlite3
import subprocess
import sys
import tempfile
from contextlib import closing
from pathlib import Path

SAVE = "group-check.sqlite3"
SEED = "order standard\nyes\nweek\ncredit-resource 1\nyes\nquit\n"
ACTIONS = "order standard\nyes\nweek\n" * 25 + "quit\n"
SCENARIO = hashlib.sha256((SEED + "\0" + ACTIONS).encode()).hexdigest()
TABLES = ("audit", "companies", "contract_archive", "contracts", "holdings", "last_closed",
          "ledger", "meta", "payable_archive", "payables", "reports", "rules")


def check(ok, why):
    if not ok:
        raise ValueError(why)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def save_json(path, value):
    with path.open("x", encoding="utf-8", newline="\n") as out:
        json.dump(value, out, ensure_ascii=False, indent=2, sort_keys=True)
        out.write("\n")


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8"))


def info(exe):
    build = json.loads(subprocess.check_output([exe, "--build-info"], timeout=15))
    check(build["platform"] == platform.system(), "Run the native binary on its own host")
    build["host_arch"] = platform.machine()
    build["executable_sha256"] = digest(exe)
    return build


def run(exe, directory, commands, *args):
    return subprocess.run([exe, "--slot", "check", *args], cwd=directory, input=commands.encode(),
                          capture_output=True, check=True, timeout=60).stdout.decode("utf-8")


def closed(file):
    check(file.is_file() and not file.is_symlink(), f"Expected a regular closed test database: {file}")
    for suffix in ("-shm", "-wal", "-journal"):
        companion = file.with_name(file.name + suffix)
        check(not (companion.exists() or companion.is_symlink()), f"Keep the whole database together: {companion}")


def records(file):
    closed(file)
    with closing(sqlite3.connect(file.resolve().as_uri() + "?mode=ro", uri=True)) as db:
        db.execute("PRAGMA trusted_schema=OFF")
        db.execute("BEGIN")
        check(db.execute("PRAGMA application_id").fetchone() == (0x47525032,) and
              db.execute("PRAGMA user_version").fetchone() == (2,), "Unexpected save format")
        check(db.execute("PRAGMA integrity_check").fetchall() == [("ok",)] and
              not db.execute("PRAGMA foreign_key_check").fetchall(), "SQLite integrity failure")
        names = tuple(x[0] for x in db.execute("SELECT name FROM sqlite_schema WHERE type='table' ORDER BY name"))
        check(names == TABLES, f"Expected the 12 campaign tables, got {names}")
        result = {}
        for name in names:
            fields = db.execute(f'PRAGMA table_info("{name}")').fetchall()
            pk = "id" if name == "rules" else "n"
            check([r[1] for r in fields if r[5]] == [pk], f"Unexpected primary key in {name}")
            rows = db.execute(f'SELECT * FROM "{name}" ORDER BY "{pk}"').fetchall()
            result[name] = {"key": pk, "columns": [r[1] for r in fields], "rows": [list(row) for row in rows]}
        return result


def row(tables, name, index=0):
    table = tables[name]
    return dict(zip(table["columns"], table["rows"][index]))


def generate(exe, out, build=None):
    build = build or info(exe)
    out.mkdir(parents=True, exist_ok=False)
    run(exe, out, SEED, "--start", "manufacturing")
    file = out / SAVE
    tables = records(file)
    check(row(tables, "meta")["week"] == 2 and len(tables["reports"]["rows"]) == 1 and
          row(tables, "reports")["closing"] == 100700 and row(tables, "reports")["receipts"] == 0 and
          row(tables, "contracts")["total"] == 25608 and len(tables["payables"]["rows"]) == 1,
          "The manufacturing seed did not create the expected contract and supplier credit")
    save_json(out / "seed.json", {"generator": build, "scenario": SCENARIO, "seed_sha256": digest(file)})


def lock_check(exe, work, verify_preview=True):
    file = work / SAVE
    before = records(file)
    with closing(sqlite3.connect(file)) as blocker:
        blocker.execute("BEGIN IMMEDIATE")
        try:
            # The first 'week' must be refused while the preview is pending.
            # Cancel explicitly before testing the independent settlement failure.
            log = run(exe, work, "order standard\nyes\nweek\ncancel\nweek\ndesk\nquit\n")
            check(log.lower().count("database is locked") >= 2, f"Both write transactions must fail:\n{log}")
            if verify_preview:
                check("请先 yes 确认或 cancel 放弃当前方案" in log, "Failed order dropped the pending preview")
        finally:
            blocker.rollback()
    check(records(file) == before, "Write-lock failure changed at least one stored field")


def resume(exe, seed, out, build=None, verify_preview=True):
    build = build or info(exe)
    manifest = read_json(seed / "seed.json")
    check(manifest["scenario"] == SCENARIO, "Different campaign commands")
    for key in ("version", "commit", "source"):
        check(manifest["generator"][key] == build[key], f"Different {key}: {manifest['generator'][key]} vs {build[key]}")
    original = seed / SAVE
    closed(original)
    check(digest(original) == manifest["seed_sha256"], "Seed changed after generation")
    out.mkdir(parents=True, exist_ok=False)
    file = out / SAVE
    with original.open("rb") as src, file.open("xb") as dst:
        shutil.copyfileobj(src, dst)
    check(digest(file) == manifest["seed_sha256"], "Seed copy changed in transit")
    lock_check(exe, out, verify_preview)
    run(exe, out, ACTIONS)
    tables = records(file)
    check(len(tables["reports"]["rows"]) == 26 and row(tables, "meta")["week"] == 27,
          "Did not finish the 26-week campaign")
    check([row(tables, "reports", i)["receipts"] for i in range(3)] == [0, 0, 25608],
          "Manufacturing receipt missing, early or duplicated")
    check(digest(original) == manifest["seed_sha256"], "Source changed while resuming the copy")
    save_json(out / "run.json", {**manifest, "build": build, "week": 26, "save_sha256": digest(file)})


def export(work, out):
    manifest = read_json(work / "run.json")
    file = work / SAVE
    closed(file)
    check(manifest["scenario"] == SCENARIO and digest(file) == manifest["save_sha256"],
          "Refusing to export a modified or unrelated database")
    save_json(out, {**manifest, "tables": records(file)})


def compare(left, right, cross=False):
    for key in ("scenario", "seed_sha256", "generator", "week"):
        check(left[key] == right[key], f"Not the same seed or campaign: {key}")
    check(left["scenario"] == SCENARIO and left["week"] == 26, "Unsupported campaign")
    a, b = left["build"], right["build"]
    for key in ("version", "commit", "source"):
        check(a[key] == b[key] == left["generator"][key], f"Mismatched {key} in exported builds")
    if cross:
        check({a["platform"], b["platform"]} == {"Darwin", "Windows"} and
              left["generator"]["platform"] == a["platform"] and
              re.fullmatch("[a-f0-9]{40}|[a-f0-9]{64}", a["commit"]),
              "Need native originating and receiving OS results from the same commit, in that order")
        mac = a if a["platform"] == "Darwin" else b
        check(mac["arch"] == "arm64" and mac["host_arch"].lower() in ("arm64", "aarch64"),
              "Expected an arm64 client running on an Apple silicon host")

    def difference(table, pk, field, expected, actual, week=26):
        raise ValueError(json.dumps({"expected_build": a, "actual_build": b, "week": week,
                                     "table": table, "primary_key": pk, "field": field,
                                     "expected": expected, "actual": actual}, ensure_ascii=False, indent=2))

    for name in sorted(set(TABLES) | set(left["tables"]) | set(right["tables"])):
        x, y = left["tables"].get(name), right["tables"].get(name)
        if not x or not y or name not in TABLES:
            difference(name, None, "table", bool(x), bool(y))
        for key in ("key", "columns"):
            if x[key] != y[key]:
                difference(name, None, key, x[key], y[key])
        fields = x["columns"]
        index = fields.index(x["key"])
        for table in (x, y):
            ids = [record[index] for record in table["rows"]]
            check(ids == sorted(set(ids)) and all(len(r) == len(fields) for r in table["rows"]),
                  f"Malformed rows or inconsistent primary key order in {name}")
        xs, ys = ({record[index]: record for record in t["rows"]} for t in (x, y))
        for pk in sorted(xs.keys() | ys.keys()):
            before, after = xs.get(pk), ys.get(pk)
            details = dict(zip(fields, before or after))
            week = details.get("week", details.get("signed_week", details.get("issued_week", 26)))
            if before is None or after is None:
                difference(name, pk, "row", before, after, week)
            for field, expected, actual in zip(fields, before, after):
                if type(expected) != type(actual) or expected != actual:
                    difference(name, pk, field, expected, actual, week)
    check(len(left["tables"]["reports"]["rows"]) == 26, "Incomplete campaign")
    print(f"{a['platform']} -> {b['platform']}: identical records in 12 tables over 26 weeks "
          f"({a['version']}, {a['commit']}).")


def local(left, right):
    # Preserve the existing two-executable invocation, including pre-metadata clients.
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        seed = root / "seed"
        legacy = dict(platform=platform.system(), version="local comparison", commit="unverified", source="local")
        generate(left, seed, legacy)
        results = []
        for side, exe in (("left", left), ("right", right)):
            work, output = root / side, root / (side + ".json")
            resume(exe, seed, work, legacy, verify_preview=False)
            export(work, output)
            results.append(read_json(output))
        compare(*results)


def main():
    if len(sys.argv) == 3 and sys.argv[1] not in ("generate", "resume", "export", "compare"):
        local(*(Path(p).resolve() for p in sys.argv[1:]))
        return
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="operation", required=True)
    for name, keys in (("generate", ("exe", "out")), ("resume", ("exe", "seed", "out")),
                       ("export", ("run", "out")), ("compare", ("expected", "actual"))):
        cmd = sub.add_parser(name)
        for key in keys:
            cmd.add_argument("--" + key, type=Path, required=True)
        if name == "compare":
            cmd.add_argument("--require-cross", action="store_true")
    args = parser.parse_args()
    if args.operation == "generate":
        generate(args.exe.resolve(), args.out)
    elif args.operation == "resume":
        resume(args.exe.resolve(), args.seed, args.out)
    elif args.operation == "export":
        export(args.run, args.out)
    else:
        compare(read_json(args.expected), read_json(args.actual), args.require_cross)


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, KeyError, IndexError, sqlite3.Error, subprocess.SubprocessError) as error:
        raise SystemExit(str(error))
