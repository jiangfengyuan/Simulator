"""Copy a closed Simulator save set to a fresh directory. Never merge or replace."""

import argparse
from contextlib import closing
import hashlib
import json
import os
from pathlib import Path
import shutil
import sqlite3
import zlib

MANIFEST = "Simulator-backup.json"
DATABASES = (".sqlite3", ".sqlite", ".db")


def check(condition, message):
    if not condition:
        raise ValueError(message)


def fingerprint(path):
    check(path.is_file() and not path.is_symlink(), f"Expected a regular file: {path}")
    sha = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            sha.update(chunk)
    return sha.hexdigest()


def inventory(directory):
    files = {}
    for path in sorted(directory.iterdir()):
        name = path.name.lower()
        if name.endswith(("-wal", "-journal", "-shm", ".saving")) or ".creating." in name or ".tmp." in name:
            raise ValueError(f"Close the clients and retain the entire directory for recovery: {path}")
        if path.suffix.lower() in (*DATABASES, ".sav", ".cfg"):
            files[path.name] = fingerprint(path)
    check(any(Path(name).suffix.lower() != ".cfg" for name in files), "No Simulator save found")
    return files


def validate(path):
    # Run SQLite only against the finished copy, without creating sidecars.
    if path.suffix.lower() in DATABASES:
        with closing(sqlite3.connect(path.as_uri() + "?mode=ro&immutable=1", uri=True)) as db:
            db.execute("PRAGMA trusted_schema=OFF")
            check(db.execute("PRAGMA application_id").fetchone() == (0x47525032,)
                  and db.execute("PRAGMA user_version").fetchone() == (2,), f"Unexpected save format: {path}")
            check(db.execute("PRAGMA integrity_check").fetchall() == [("ok",)]
                  and not db.execute("PRAGMA foreign_key_check").fetchall(), f"SQLite integrity failure: {path}")
            check(db.execute("SELECT count(*) FROM meta").fetchone() == (1,), f"Incomplete campaign: {path}")
    elif path.suffix.lower() == ".sav":
        with path.open("rb") as stream:
            check(stream.readline(32) == b"SIMULATOR 1\n", f"Not a classic save: {path}")
            checksum = stream.readline(10)
            crc = 0
            for chunk in iter(lambda: stream.read(65536), b""):
                crc = zlib.crc32(chunk, crc)
            check(checksum == f"{crc:08x}\n".encode("ascii"), f"Classic checksum mismatch: {path}")
    else:
        with path.open("rb") as stream:
            check(stream.read(16).startswith((b"view=", b"textScale=", b"alias.")), f"Unknown preferences: {path}")


def verify(backup):
    manifest = backup / MANIFEST
    check(manifest.is_file() and not manifest.is_symlink(), f"Missing backup manifest: {manifest}")
    expected = json.loads(manifest.read_text(encoding="utf-8"))
    files = inventory(backup)
    # Paths always come from the immediate directory listing, never from the manifest.
    check(expected == {"format": 1, "sha256": files}, f"Backup contents changed: {backup}")
    for name in files:
        validate(backup / name)
    return files


def copy_set(source, target, restore):
    check(not target.exists(), f"Destination already exists: {target}")
    check(not target.is_symlink() and not target.resolve().is_relative_to(source),
          "Choose a fresh directory outside the source")
    files = verify(source) if restore else inventory(source)
    target.mkdir(mode=0o700, parents=True, exist_ok=False)
    for name in files:
        with (source / name).open("rb") as src, (target / name).open("xb") as dst:
            shutil.copyfileobj(src, dst)
            dst.flush()
            os.fsync(dst.fileno())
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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="action", required=True)
    for action in ("create", "verify", "restore"):
        command = commands.add_parser(action)
        command.add_argument("source", type=Path, help="dedicated game data or backup directory")
        if action != "verify":
            command.add_argument("--output", required=True, type=Path, help="must not exist")
    args = parser.parse_args()
    source = args.source.resolve(strict=True)
    if args.action == "verify":
        files = verify(source)
    else:
        files = copy_set(source, args.output.absolute(), args.action == "restore")
    print(f"{args.action}: {len(files)} files verified")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, sqlite3.Error) as error:
        raise SystemExit(str(error))
