#!/usr/bin/env python3
"""Make a flasher page for the branch you are on, without touching index.html.

    python3 devtools/mk_flasher.py                  builds src/ with build.sh, writes flasher-<branch>.html
    WX_DITDAH=1 python3 devtools/mk_flasher.py      the same with an opt-in build (WX_PAGER, WX_AU_CB, WX_DITDAH)
    python3 devtools/mk_flasher.py --bin FILE       use a binary you already built instead of building
    python3 devtools/mk_flasher.py --out DIR        write somewhere else (default: the repository root)

The page is index.html with its PROGRAM line (the firmware, its length, CRC-16 and SHA-256) replaced, and
the branch name added to the title so it cannot be mistaken for the released flasher. flasher-*.html is
ignored by git. Needs python3 and, unless --bin is given, what src/build.sh needs (clang, lld, llvm).
"""
import argparse, base64, hashlib, os, re, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OPTIONS = ("WX_PAGER", "WX_AU_CB", "WX_DITDAH")     # opt-in builds, named in the file when switched on


def crc16(data):                                    # as crc16() in index.html: CCITT, polynomial 0x1021
    crc = 0
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


def git(*args):
    return subprocess.run(["git", "-C", ROOT, *args], capture_output=True, text=True).stdout.strip()


def main():
    ap = argparse.ArgumentParser(description="Make a flasher page for the current branch.")
    ap.add_argument("--bin", help="a firmware binary to use instead of building one")
    ap.add_argument("--out", default=ROOT, help="folder for the page (default: the repository root)")
    args = ap.parse_args()

    branch = git("rev-parse", "--abbrev-ref", "HEAD")
    if not branch or branch == "HEAD":              # detached: the commit stands in for the branch
        branch = git("rev-parse", "--short", "HEAD") or "unknown"
    slug = re.sub(r"[^A-Za-z0-9._-]+", "-", branch).strip("-")
    on = [o[3:].lower() for o in OPTIONS if os.environ.get(o) == "1"]
    name = "flasher-" + slug + "".join("-" + o for o in on if o not in slug) + ".html"

    if args.bin:
        binpath = args.bin
    else:
        r = subprocess.run(["sh", "build.sh"], cwd=os.path.join(ROOT, "src"))
        if r.returncode:
            sys.exit("build failed: no page written")
        binpath = os.path.join(ROOT, "src", "wavex-uv32.bin")
    with open(binpath, "rb") as f:
        img = f.read()
    if len(img) > 120 * 1024:
        sys.exit("the binary is %d bytes: too big for the radio (120 blocks of 1 KB)" % len(img))

    with open(os.path.join(ROOT, "index.html"), encoding="utf-8") as f:
        page = f.read()
    pat = r'const PROGRAM = \{ b64: "[^"]+", len: \d+, crc: 0x[0-9A-Fa-f]+, sha256: "[0-9a-f]+" \};'
    if len(re.findall(pat, page)) != 1:
        sys.exit("index.html: the PROGRAM line was not found exactly once; the page layout changed")
    line = 'const PROGRAM = { b64: "%s", len: %d, crc: 0x%04X, sha256: "%s" };' % (
        base64.b64encode(img).decode(), len(img), crc16(img), hashlib.sha256(img).hexdigest())
    page = re.sub(pat, lambda m: line, page)
    page, n = re.subn(r"<title>(.*?)</title>", lambda m: "<title>%s [%s]</title>" % (m.group(1), branch), page, count=1)
    if n != 1:
        sys.exit("index.html: no <title> found")

    os.makedirs(args.out, exist_ok=True)
    path = os.path.join(args.out, name)
    with open(path, "w", encoding="utf-8") as f:
        f.write(page)
    print("%s\n  branch %s, %d bytes (%d of 120 blocks), CRC 0x%04X\n  sha256 %s" % (
        path, branch, len(img), (len(img) + 1023) // 1024, crc16(img), hashlib.sha256(img).hexdigest()))


main()
