"""Publish reviewed Simulator changes after a round. Never stage files or force-push."""

import argparse
from pathlib import Path
import subprocess


ROOT = Path(__file__).resolve().parents[1]
REF = "refs/heads/main"
ORIGIN = "https://github.com/jiangfengyuan/Simulator.git"


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT).decode("utf-8").strip("\r\n")


def remote_head():
    return git("ls-remote", "--exit-code", "--refs", "origin", REF).split()[0]


def check_paths(paths):
    for name in paths.split("\0"):
        path = name.strip("\n").lower()
        if not path:
            continue
        parts = path.split("/")
        if (set(parts) & {"build", "out", ".vs", "gui-acceptance", "screenshots", "__pycache__"}
                or parts[-1].startswith((".env", "simulator_gui.cfg"))
                or path.startswith(("third_party/sdl3", "third_party/notosans"))
                or path.endswith((".sav", ".db", ".sqlite", ".sqlite3", ".zip", ".7z", ".exe",
                                  ".dll", ".pdb", ".lib", ".obj", ".dylib", ".bmp", ".otf",
                                  ".ttf", ".pem", ".key", ".pfx", ".cfg", ".pyc", ".wpix", ".pix3",
                                  ".etl", ".rdc", ".dmp", ".nv-gpudmp", ".gputrace"))
                or any(ext in parts[-1] for ext in (".sqlite-", ".sqlite3-", ".db-", ".sav.", ".cfg.tmp",
                                                     ".sqlite.creating.", ".sqlite3.creating.", ".db.creating."))):
            raise SystemExit(f"Refusing to publish a local file: {name}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-m", "--message", help="commit message for reviewed, staged changes")
    args = parser.parse_args()
    if Path(git("rev-parse", "--show-toplevel")).resolve() != ROOT or git("symbolic-ref", "HEAD") != REF:
        raise SystemExit("Run from a Simulator checkout on main.")
    for mode in ([], ["--push"]):
        urls = git("remote", "get-url", *mode, "--all", "origin").splitlines()
        if urls not in ([ORIGIN], ["git@github.com:jiangfengyuan/Simulator.git"]):
            raise SystemExit("Unexpected origin. Check the Simulator fetch and push URLs.")

    base = remote_head()
    git("merge-base", "--is-ancestor", base, "HEAD")
    staged = git("diff", "--cached", "--name-only", "-z", "--no-renames")
    if staged:
        if not args.message:
            raise SystemExit("Review staged changes and supply a commit message with -m.")
        check_paths(git("diff", "--cached", "--name-only", "-z", "--diff-filter=ACMT", "--no-renames"))
        git("diff", "--cached", "--check")
        print(git("commit", "-m", args.message))

    tip = git("rev-parse", "HEAD")
    if base == tip:
        print("Already synchronized:", tip)
        return
    # Check each outgoing commit, including files removed again before the tip.
    check_paths(git("log", "--format=", "-m", "--name-only", "-z", "--diff-filter=ACMT",
                    "--no-renames", f"{base}..{tip}"))
    git("push", "--no-follow-tags", "origin", f"{tip}:{REF}")
    if remote_head() != tip:
        raise SystemExit("Remote main changed. Review its history before retrying.")
    print("Verified origin/main:", tip)


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as error:
        raise SystemExit(f"Git failed ({error.returncode}) during {error.cmd[1]}. "
                         "Check local changes, connectivity and origin/main before retrying.")
