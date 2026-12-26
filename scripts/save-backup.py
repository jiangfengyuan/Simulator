"""Copy a closed Simulator save set to a fresh directory. Never merge or replace."""

import argparse
from contextlib import closing, contextmanager
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import shutil
import sqlite3
import tempfile
import zlib

MANIFEST = "Simulator-backup.json"
DATABASES = (".sqlite3", ".sqlite", ".db")


def check(condition, message):
    if not condition:
        raise ValueError(message)


@contextmanager
def open_regular(path):
    """Match the native clients' single-file policy before reading or copying."""
    info = path.lstat()
    check(stat.S_ISREG(info.st_mode) and info.st_nlink == 1 and
          not getattr(info, "st_file_attributes", 0) & getattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT", 0x400),
          f"Expected an independent regular file: {path}")
    flags = os.O_RDONLY | getattr(os, "O_BINARY", 0) | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_NONBLOCK", 0)
    with os.fdopen(os.open(path, flags), "rb") as stream:
        opened = os.fstat(stream.fileno())
        check(os.path.samestat(info, opened) and opened.st_nlink == 1, f"File changed while opening: {path}")
        if path.suffix.lower() in (".sav", ".cfg"):
            check(0 < opened.st_size <= 128 * 1024, f"Invalid save or preference size: {path}")
        yield stream


def fingerprint(path):
    sha = hashlib.sha256()
    with open_regular(path) as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            sha.update(chunk)
    return sha.hexdigest()


def inventory(directory, recovery=False):
    files = {}
    directories = [directory]
    worlds = directory / "Worlds"
    if worlds.exists() or worlds.is_symlink():
        attrs = getattr(worlds.lstat(), "st_file_attributes", 0)
        check(worlds.is_dir() and not worlds.is_symlink() and not attrs & getattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT", 0x400),
              f"Expected a regular Worlds directory: {worlds}")
        directories.append(worlds)
    for folder in directories:
        for path in sorted(folder.iterdir()):
            name = path.name.lower()
            if recovery and path.name.endswith("-journal") and Path(name[:-8]).suffix in DATABASES:
                files[path.relative_to(directory).as_posix()] = fingerprint(path)
                continue
            if name.endswith(("-wal", "-journal", "-shm", ".saving")) or ".creating." in name or ".tmp." in name:
                raise ValueError(f"Close the clients and retain the entire directory for recovery: {path}")
            if folder != directory and not re.fullmatch(r"world-[a-z0-9_-]{1,48}\.sqlite3", name):
                continue
            if path.suffix.lower() in (*DATABASES, ".sav", ".cfg"):
                files[path.relative_to(directory).as_posix()] = fingerprint(path)
    if recovery:
        journals = [name for name in files if name.endswith("-journal")]
        check(journals and all(name[:-8] in files for name in journals),
              "Recovery needs matching database and rollback journal files")
    check(any(Path(name).suffix.lower() != ".cfg" for name in files), "No Simulator save found")
    return files


def validate_world(db, path):
    # Keep the snapshot opaque. Full semantic checks run on opening in the
    # game. The backup tool independently verifies framing and payload damage.
    tables = db.execute("SELECT type, name FROM sqlite_schema WHERE name NOT GLOB 'sqlite_*' ORDER BY name LIMIT 3").fetchall()
    check(tables == [("table", "clock"), ("table", "snapshot")], f"Invalid world schema: {path}")
    meta = db.execute("SELECT id,typeof(uuid),length(uuid),revision,tick FROM clock LIMIT 2").fetchall()
    check(len(meta) == 1 and meta[0][:3] == (1, "blob", 16) and all(isinstance(n, int) for n in meta[0][3:])
          and 0 <= meta[0][3] < 100000000000
          and meta[0][4] >= 0, f"Invalid world clock: {path}")
    rows = db.execute("SELECT id,typeof(payload),length(payload) FROM snapshot LIMIT 2").fetchall()
    check(len(rows) == 1 and rows[0][:2] == (1, "blob") and 0 < rows[0][2] < 8 * 1024 * 1024,
          f"Invalid world snapshot: {path}")
    payload, stored = db.execute("SELECT payload,fingerprint FROM snapshot WHERE id=1").fetchone()
    value = 14695981039346656037
    for byte in payload:
        value = ((value ^ byte) * 1099511628211) & 0xffffffffffffffff
    check(stored == value & 0x7fffffffffffffff, f"World checksum mismatch: {path}")


def validate(path):
    # Run SQLite only against the finished copy, without creating sidecars.
    if path.suffix.lower() in DATABASES:
        with closing(sqlite3.connect(path.as_uri() + "?mode=ro&immutable=1", uri=True)) as db:
            db.execute("PRAGMA trusted_schema=OFF")
            signature = (db.execute("PRAGMA application_id").fetchone()[0],
                         db.execute("PRAGMA user_version").fetchone()[0])
            check(signature in ((0x47525032, 2), (0x574f5231, 1), (0x574f5231, 2), (0x574f5231, 3)),
                  f"Unexpected save format: {path}")
            check(not db.execute("SELECT 1 FROM sqlite_schema WHERE type NOT IN ('table','index') LIMIT 1").fetchone(),
                  f"Unsupported database object: {path}")
            check(db.execute("PRAGMA integrity_check").fetchall() == [("ok",)]
                  and not db.execute("PRAGMA foreign_key_check").fetchall(), f"SQLite integrity failure: {path}")
            if signature[0] == 0x574f5231:
                validate_world(db, path)
            else:
                check(db.execute("SELECT count(*) FROM meta").fetchone() == (1,), f"Incomplete campaign: {path}")
    elif path.suffix.lower() == ".sav":
        with open_regular(path) as stream:
            check(stream.readline(32) == b"SIMULATOR 1\n", f"Not a classic save: {path}")
            checksum = stream.readline(10)
            crc = 0
            for chunk in iter(lambda: stream.read(65536), b""):
                crc = zlib.crc32(chunk, crc)
            check(checksum == f"{crc:08x}\n".encode("ascii"), f"Classic checksum mismatch: {path}")
    else:
        with open_regular(path) as stream:
            check(stream.read(16).startswith((b"view=", b"textScale=", b"alias.")), f"Unknown preferences: {path}")


def verify(backup):
    manifest = backup / MANIFEST
    check(manifest.is_file() and not manifest.is_symlink(), f"Missing backup manifest: {manifest}")
    with open_regular(manifest) as stream:
        expected = json.load(stream)
    files = inventory(backup)
    # Only paths enumerated by inventory() are read, never paths from the manifest.
    check(expected == {"format": 1, "sha256": files}, f"Backup contents changed: {backup}")
    for name in files:
        validate(backup / name)
    return files


def check_target(source, target):
    check(not target.exists(), f"Destination already exists: {target}")
    check(not target.is_symlink() and not target.resolve().is_relative_to(source),
          "Choose a fresh directory outside the source")


def copy_files(source, target, files):
    if any(name.startswith("Worlds/") for name in files):
        (target / "Worlds").mkdir(mode=0o700)
    for name in files:
        with open_regular(source / name) as src, (target / name).open("xb") as dst:
            shutil.copyfileobj(src, dst)
            dst.flush()
            os.fsync(dst.fileno())


def copy_set(source, target, restore):
    check_target(source, target)
    files = verify(source) if restore else inventory(source)
    target.mkdir(mode=0o700, parents=True, exist_ok=False)
    copy_files(source, target, files)
    for name in files:
        validate(target / name)
    check(inventory(target) == files == inventory(source), "Source changed during the copy or copy incomplete")
    if not restore:
        # A failed or interrupted backup has no valid manifest and cannot be restored.
        with (target / MANIFEST).open("x", encoding="utf-8", newline="\n") as out:
            json.dump({"format": 1, "sha256": files}, out, ensure_ascii=False, indent=2, sort_keys=True)
            out.write("\n")
            out.flush()
            os.fsync(out.fileno())
        verify(target)
    return files


def recover(source, target):
    # Never open the player's files with SQLite. Only a matched rollback
    # journal in a private working copy may be replayed by the engine.
    check_target(source, target)
    files = inventory(source, recovery=True)
    target.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".simulator-recover-", dir=target.parent) as tmp:
        work = Path(tmp)
        copy_files(source, work, files)
        check(inventory(work, recovery=True) == files == inventory(source, recovery=True),
              "Source changed while preparing recovery")
        for name in files:
            if not name.endswith("-journal"):
                continue
            database = work / name[:-8]
            with closing(sqlite3.connect(database.as_uri() + "?mode=rw", uri=True, timeout=0)) as db:
                db.execute("PRAGMA trusted_schema=OFF")
                db.execute("PRAGMA query_only=ON")
                db.execute("PRAGMA schema_version").fetchone()
            check(not (work / name).exists(), f"SQLite did not consume the rollback journal: {name}")
        for name in inventory(work):
            validate(work / name)
        check(files == inventory(source, recovery=True), "Source changed during recovery")
        return copy_set(work, target, False)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="action", required=True)
    for action in ("create", "verify", "restore", "recover"):
        command = commands.add_parser(action, help="close all clients first, recover rollback journals on a copy"
                                      if action == "recover" else None)
        command.add_argument("source", type=Path, help="dedicated game data or backup directory")
        if action != "verify":
            command.add_argument("--output", required=True, type=Path, help="must not exist")
    args = parser.parse_args()
    source = args.source.resolve(strict=True)
    if args.action == "verify":
        files = verify(source)
    elif args.action == "recover":
        files = recover(source, args.output.absolute())
    else:
        files = copy_set(source, args.output.absolute(), args.action == "restore")
    print(f"{args.action}: {len(files)} files verified")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, sqlite3.Error) as error:
        raise SystemExit(str(error))
