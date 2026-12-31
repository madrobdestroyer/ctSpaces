"""Check the exact Git index or a named public revision without printing matches."""
import argparse
import hashlib
import re
import subprocess
from pathlib import PurePosixPath


# Updating a digest requires an independent review of the expanded archive.
APPROVED_ARCHIVES = {
    "Default.7z": "54a0fe4b18c681353852dd86363306ac5e475784111fd76c949e829dc8464ea5",
    "tests/fixtures/backup-timestamps-6.3.5.0.7z":
        "2a1ed0c5cc54bc2c0692b59a034fc039527ae1872ddda8fff04c34e8d48356d6",
}
PRIVATE_NAMES = {
    "bookmarks", "bookmarks.bak", "cookies", "history", "login data", "web data",
    "preferences", "secure preferences", "local state", "favicons", "config.ini",
    "ctspaces-client-notes.txt", "ctspaces.portable", "project_memory.md",
    "jumpbox_handoff.md", "transfer.json", "ctspaces-transfer.json", ".env",
}
PRIVATE_SUFFIXES = {
    ".ctsetup", ".ctbackup", ".7z", ".zip", ".tar", ".gz", ".rar", ".bak",
    ".db", ".sqlite", ".sqlite3", ".dmp", ".pdb", ".exe", ".dll", ".lnk",
    ".pem", ".key", ".p12", ".pfx", ".ovpn", ".rdp", ".log", ".har", ".env",
    ".dpapi", ".p8",
}
USER_PATH = re.compile(r"(?i)(?:[a-z]:[\\/]+users|/users|/home)[\\/]+[^<>/\\\r\n]+[\\/]")
MAIL = re.compile(r"(?i)(?<![\w.+-])[\w.+-]{1,64}@([\w-]+(?:\.[\w-]+)+)")
SECRET = re.compile(
    r"-----BEGIN (?:[A-Z0-9 ]+ )?PRIVATE KEY-----|"
    r"\b(?:gh[pousr]_[\w-]{24,}|github_pat_[\w-]{30,}|[AS]KIA[A-Z0-9]{16}|"
    r"xox[baprs]-[a-zA-Z0-9-]{16,}|eyJ[\w-]{12,}\.[\w-]{12,}\.[\w-]{12,})\b"
)
ASSIGNMENT = re.compile(
    r"""(?i)\b(?:client[_-]?secret|api[_-]?key|access[_-]?token|refresh[_-]?token|password|"""
    r"""passwd|accountkey|connectionstring)\b['"]?\s*[:=]\s*(?:L)?["']?[a-z0-9/+._~=-]{10,}"""
)


def git(*args):
    return subprocess.check_output(["git", "--no-optional-locks", *args])


def records(ref):
    if ref:
        tree = git("rev-parse", "--verify", "--end-of-options", ref + "^{tree}").strip()
        raw = git("ls-tree", "-r", "-z", "--full-tree", tree.decode("ascii"))
    else:
        raw = git("ls-files", "--full-name", "--stage", "-z", ":/")
    for row in raw.split(b"\0"):
        if not row:
            continue
        header, name = row.split(b"\t", 1)
        mode, middle, last = header.split()
        if not ref and last != b"0":
            raise ValueError("Resolve the index conflicts before review.")
        yield name.decode("utf-8"), mode, last if ref else middle


def review(name, data):
    path = PurePosixPath(name.lower())
    if name in APPROVED_ARCHIVES:
        if hashlib.sha256(data).hexdigest() != APPROVED_ARCHIVES[name]:
            return "archive needs review"
        return None
    if (path.name in PRIVATE_NAMES or path.name.startswith(".env.") or
            path.suffix in PRIVATE_SUFFIXES or
            any(part == ".ctspaces-private" for part in path.parts) or
            path.parts[0] in {"build", "dist", "backups", "sites", "user data", ".codex"} or
            data.startswith((b"7z\xbc\xaf\x27\x1c", b"PK\x03\x04", b"SQLite format 3\0", b"MZ"))):
        return "private or unreviewed file"
    if path.suffix in {".jpg", ".ico"}:
        magic = b"\xff\xd8\xff" if path.suffix == ".jpg" else b"\0\0\1\0"
        return None if data.startswith(magic) else "unexpected image type"
    if data.startswith((b"\xff\xfe", b"\xfe\xff")):
        text = data.decode("utf-16")
    elif b"\0" in data:
        return "unreviewed binary"
    else:
        text = data.decode("utf-8-sig")
    if USER_PATH.search(text):
        return "personal directory"
    if "@" in text and any(not m[1].lower().endswith((".test", ".invalid"))
                           for m in MAIL.finditer(text)):
        return "email address"
    if SECRET.search(text) or ASSIGNMENT.search(text):
        return "possible credential"
    return None


def check(ref):
    found = set()
    total = 0
    archives = set()
    with subprocess.Popen(["git", "cat-file", "--batch"], stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE) as batch:
        try:
            for path, mode, oid in records(ref):
                if mode == b"160000" and path == "3p/7zip":
                    continue
                total += 1
                if mode not in (b"100644", b"100755"):
                    found.add("unexpected repository entry")
                    continue
                batch.stdin.write(oid + b"\n")
                batch.stdin.flush()
                header = batch.stdout.readline().split()
                if len(header) != 3 or header[:2] != [oid, b"blob"]:
                    raise ValueError("Missing Git blob.")
                size = int(header[2])
                if size > 16 * 1024 * 1024:
                    raise ValueError("Large file needs manual review.")
                data = batch.stdout.read(size)
                if len(data) != size or batch.stdout.read(1) != b"\n":
                    raise ValueError("Incomplete Git blob.")
                if path in APPROVED_ARCHIVES:
                    archives.add(path)
                reason = review(path, data)
                if reason:
                    found.add(reason)
        finally:
            batch.stdin.close()
            batch.stdout.close()
    if batch.returncode:
        raise ValueError("Git could not read the requested snapshot.")
    if archives != set(APPROVED_ARCHIVES):
        found.add("missing reviewed archive")
    if found:
        print("Publication blocked. Review the snapshot for " + ", ".join(sorted(found)) + ".")
        return 1
    print(f"Checked {total} files and verified {len(archives)} reviewed archives.")
    print("Review media, URLs and the final diff separately before publishing.")
    return 0


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ref", help="Check this revision instead of the staged index.")
    try:
        raise SystemExit(check(parser.parse_args().ref))
    except (OSError, ValueError, subprocess.CalledProcessError):
        raise SystemExit("Publication check incomplete. Review the snapshot and Git status.")
