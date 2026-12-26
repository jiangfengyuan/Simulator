"""Exchange synthetic saves between native hosts. See docs/macos.md for both directions."""

import argparse
import hashlib
import json
import platform
import re
import shutil
import sqlite3
import stat
import subprocess
import sys
import tempfile
from contextlib import closing
from pathlib import Path

SAVE = "group-check.sqlite3"
SEED = "order standard\nyes\nweek\ncredit-resource 1\nyes\nquit\n"
ACTIONS = "order standard\nyes\nweek\n" * 25 + "quit\n"
WORLD = Path("Worlds/world-check.sqlite3")
WORLD_SEED = "buy 100\nyes\naccept 60\nyes\nstart 1\nyes\nhours 2\nquit\n"
WORLD_ACTIONS = ("decision\ndeliver 1\nyes\nnext\nhire\nyes\nbudget 9000\nyes\n"
                 "delegate 15\nyes\ndays 182\ndigest\nquit\n")
SCENARIO = hashlib.sha256("\0".join((SEED, ACTIONS, WORLD_SEED, WORLD_ACTIONS)).encode()).hexdigest()
IDENTITY = ("version", "commit", "source", "desktop")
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
    info = file.lstat()
    check(stat.S_ISREG(info.st_mode) and info.st_nlink == 1 and
          not getattr(info, "st_file_attributes", 0) & getattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT", 0x400),
          f"Expected a regular closed test database: {file}")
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


def generate(exe, out):
    build = info(exe)
    out.mkdir(parents=True, exist_ok=False)
    run(exe, out, SEED, "--start", "manufacturing")
    file = out / SAVE
    tables = records(file)
    check(row(tables, "meta")["week"] == 2 and len(tables["reports"]["rows"]) == 1 and
          row(tables, "reports")["closing"] == 100700 and row(tables, "reports")["receipts"] == 0 and
          row(tables, "contracts")["total"] == 25608 and len(tables["payables"]["rows"]) == 1,
          "The manufacturing seed did not create the expected contract and supplier credit")
    log = run(exe, out, WORLD_SEED, "--world", "--start", "retail", "--challenge")
    closed(out / WORLD)
    check("未执行" not in log and "2010-01-01 10:00" in log, "World seed did not stop during trading")
    save_json(out / "seed.json", {"generator": build, "scenario": SCENARIO, "seed_sha256": digest(file),
                                 "world_seed_sha256": digest(out / WORLD)})


def lock_check(exe, work):
    file = work / SAVE
    before = records(file)
    with closing(sqlite3.connect(file)) as blocker:
        blocker.execute("BEGIN IMMEDIATE")
        try:
            # The first 'week' must be refused while the preview is pending.
            # Cancel explicitly before testing the independent settlement failure.
            log = run(exe, work, "order standard\nyes\nweek\ncancel\nweek\ndesk\nquit\n")
            check(log.lower().count("database is locked") >= 2, f"Both write transactions must fail:\n{log}")
            check("请先 yes 确认或 cancel 放弃当前方案" in log, "Failed order dropped the pending preview")
        finally:
            blocker.rollback()
    check(records(file) == before, "Write-lock failure changed at least one stored field")


def resume(exe, seed, out):
    build = info(exe)
    manifest = read_json(seed / "seed.json")
    check(manifest["scenario"] == SCENARIO, "Different campaign commands")
    for key in IDENTITY:
        original_value = manifest["generator"].get(key)
        check(original_value and original_value == build.get(key),
              f"Different {key}: {original_value} vs {build.get(key)}")
    original = seed / SAVE
    closed(original)
    check(digest(original) == manifest["seed_sha256"], "Seed changed after generation")
    closed(seed / WORLD)
    check(digest(seed / WORLD) == manifest["world_seed_sha256"], "World seed changed in transit")
    out.mkdir(parents=True, exist_ok=False)
    file = out / SAVE
    (out / WORLD).parent.mkdir()
    for name, key in ((SAVE, "seed_sha256"), (WORLD, "world_seed_sha256")):
        with (seed / name).open("rb") as src, (out / name).open("xb") as dst:
            shutil.copyfileobj(src, dst)
        check(digest(out / name) == manifest[key], f"Seed copy changed in transit: {name}")
    lock_check(exe, out)
    run(exe, out, ACTIONS)
    tables = records(file)
    check(len(tables["reports"]["rows"]) == 26 and row(tables, "meta")["week"] == 27,
          "Did not finish the 26-week campaign")
    check([row(tables, "reports", i)["receipts"] for i in range(3)] == [0, 0, 25608],
          "Manufacturing receipt missing, early or duplicated")
    check(digest(original) == manifest["seed_sha256"], "Source changed while resuming the copy")
    log = run(exe, out, WORLD_ACTIONS, "--world")
    check("未执行" not in log and "26 周挑战达成" in log, f"World replay failed: {log[-900:]}")
    result = log.strip().splitlines()[-1]
    check(re.fullmatch("[0-9a-f]{1,16}", result), "Missing world outcome digest")
    closed(out / WORLD)
    check(digest(seed / WORLD) == manifest["world_seed_sha256"], "World replay changed the source")
    save_json(out / "run.json", {**manifest, "build": build, "week": 26, "save_sha256": digest(file),
                                "world_sha256": digest(out / WORLD), "outcome": result})


def export(work, out):
    manifest = read_json(work / "run.json")
    file = work / SAVE
    closed(file)
    check(manifest["scenario"] == SCENARIO and digest(file) == manifest["save_sha256"],
          "Refusing to export a modified or unrelated database")
    world = work / WORLD
    closed(world)
    check(digest(world) == manifest["world_sha256"], "World was modified before export")
    with closing(sqlite3.connect(world.resolve().as_uri() + "?mode=ro&immutable=1", uri=True)) as db:
        time, revision, payload = db.execute(
            "SELECT tick,revision,payload FROM clock JOIN snapshot USING(id) WHERE id=1").fetchone()
    state = {"time": time, "revision": revision, "snapshot": hashlib.sha256(payload).hexdigest()}
    save_json(out, {**manifest, "world": state, "tables": records(file)})


def compare(left, right, cross=False):
    for key in ("scenario", "seed_sha256", "world_seed_sha256", "generator", "week"):
        check(left[key] == right[key], f"Not the same seed or campaign: {key}")
    check(left["scenario"] == SCENARIO and left["week"] == 26, "Unsupported campaign")
    check(left["world"] == right["world"] and left["outcome"] == right["outcome"],
          f"Different world outcomes: {left['world']} vs {right['world']}")
    a, b = left["build"], right["build"]
    for key in IDENTITY:
        check(a.get(key) and a[key] == b.get(key) == left["generator"].get(key),
              f"Mismatched {key} in exported builds")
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
    print(f"{a['platform']} -> {b['platform']}: identical world {left['outcome']} and 12 legacy tables over 26 weeks "
          f"({a['version']}, {a['commit']}).")


def local(left, right):
    # Preserve the two-executable invocation and enforce the same lock invariants.
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        seed = root / "seed"
        generate(left, seed)
        results = []
        for side, exe in (("left", left), ("right", right)):
            work, output = root / side, root / (side + ".json")
            resume(exe, seed, work)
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
