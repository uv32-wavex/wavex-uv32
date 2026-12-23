#!/usr/bin/env python3
"""Make a flasher page for the branch you are on, without touching index.html.

  Build and write a page
    mk_flasher.py                                  default build -> flasher-<branch>-<commit>.html
    mk_flasher.py --with APRSRX --without REPEAT SAT
                                                   --with X sets WX_X=1, --without X sets WX_NOX=1
    WX_APRSRX=1 mk_flasher.py                      WX_* environment variables still work
    mk_flasher.py --bin FILE                       use a binary you already built (no build, no budget report)

  Develop
    mk_flasher.py --list-flags                     the flags build.sh accepts, what they do, known conflicts
    mk_flasher.py --check --with APRSRX            build and report only: no page written
    mk_flasher.py --report --top 25                also list the biggest functions
    mk_flasher.py --compare default --with APRSRX  size change per function against another build
    mk_flasher.py --compare flags:NOSAT     ... against a build with these flags
    mk_flasher.py --compare old.bin                ... against a binary (total bytes only)
    mk_flasher.py --matrix auto                    table of default + each opt-in flag alone
    mk_flasher.py --matrix "APRSRX" "APRSRX NOREPEAT NOSAT"
                                                   table for the flag sets you name ("default" = none)

Builds run in a temporary copy of src/, so src/ is left as it is. The flags are found in src/build.sh
(-DWX_X=${WX_X:-0}) and the conflicts in src/main.c (#if ... then #error), so a new flag needs only its line
in build.sh. The page is index.html with its PROGRAM line replaced and the branch, flags and commit added to
the title; a .json next to it records the same and the SHA-256. flasher-*.html/.json are ignored by git.
Needs python3 and what src/build.sh needs (clang 18, lld, llvm); clang 18 is looked for in the usual
Homebrew and Debian places if the clang on PATH is another version.
"""
import argparse, base64, glob, hashlib, json, os, re, shutil, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "src")
FLASH = 0x1E000                                     # LENGTH of FLASH in src/link.ld: 120 blocks of 1 KB + 1 KB loader gap
RAM = 0x1000                                        # the variables must end below 0x20001000
BLOCK = 1024
BLOCKS = 120


# ---- small helpers -------------------------------------------------------------------------------------
def crc16(data):                                    # as crc16() in index.html: CCITT, polynomial 0x1021
    crc = 0
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


def git(*args):
    return subprocess.run(["git", "-C", ROOT, *args], capture_output=True, text=True).stdout.strip()


def toolchain_env():
    """The environment to build in, and a note about the compiler. Prefers clang 18, the one the repo's
    reproducible build uses (newer ones add warnings that -Werror turns into errors)."""
    env = dict(os.environ)

    def major(path_env):
        try:
            out = subprocess.run(["clang", "--version"], capture_output=True, text=True, env=path_env).stdout
            m = re.search(r"clang version (\d+)", out)
            return (int(m.group(1)), out.splitlines()[0]) if m else (None, "")
        except OSError:
            return (None, "")
    v, line = major(env)
    if v != 18:
        cands = ["/opt/homebrew/opt/llvm@18/bin", "/usr/local/opt/llvm@18/bin", "/usr/lib/llvm-18/bin"]
        for c in cands:
            if os.path.exists(os.path.join(c, "clang")):
                env["PATH"] = c + os.pathsep + env["PATH"]
                v, line = major(env)
                break
    note = line or "no clang found"
    if v != 18:
        note += "  (warning: not clang 18, the build may fail on new warnings or differ in size)"
    return env, note


def tool(env, name):
    return shutil.which(name, path=env["PATH"]) or shutil.which("llvm-" + name.replace("llvm-", ""), path=env["PATH"])


# ---- flags and conflicts -------------------------------------------------------------------------------
def discover():
    """flags: {name: description}; conflicts: [(python expression, message)] from src/main.c."""
    with open(os.path.join(SRC, "build.sh"), encoding="utf-8") as f:
        sh = f.read()
    names = re.findall(r"-D(WX_[A-Z0-9_]+)=\$\{\1:-0\}", sh)
    with open(os.path.join(SRC, "main.c"), encoding="utf-8") as f:
        c = f.read()
    flags = {}
    for n in names:
        m = re.search(r"#ifndef %s\b[^\n]*?/\*\s*(.*?)\s*\*/" % n, c)
        flags[n] = re.sub(r"^\d+\.\d+[a-z]?:\s*", "", m.group(1)) if m else ""
    conflicts = []
    for m in re.finditer(r"^#if\s+(.+?)\s*\n#error\s+\"(.*?)\"", c, re.M):
        expr = m.group(1)
        ids = re.findall(r"WX_[A-Z0-9_]+", expr)
        if ids and all(i in flags for i in ids) and re.fullmatch(r"[\sA-Z0-9_!&|()]+", expr):
            conflicts.append((expr, m.group(2)))
    return flags, conflicts


def resolve(flags, words, off=False):
    out = []
    for w in words:
        for part in re.split(r"[,\s]+", w):
            if not part:
                continue
            n = part.upper()
            n = n if n.startswith("WX_") else "WX_" + n
            if off:
                n = "WX_NO" + n[3:]
            if n not in flags:
                sys.exit("unknown flag %s: the flags are %s" % (n, ", ".join(sorted(flags))))
            out.append(n)
    return out


def check_conflicts(conflicts, active):
    bad = []
    for expr, msg in conflicts:
        py = re.sub(r"WX_[A-Z0-9_]+", lambda m: "1" if m.group(0) in active else "0", expr)
        py = py.replace("&&", " and ").replace("||", " or ").replace("!", " not ")
        if eval(py, {"__builtins__": {}}):          # only 0, 1, and, or, not, ( ): checked by discover()
            bad.append(msg)
    return bad


# ---- building ------------------------------------------------------------------------------------------
class Result:
    ok = False
    why = ""
    size = ram = 0
    funcs = ()
    img = b""
    log = ""


def build(active, env):
    r = Result()
    tmp = tempfile.mkdtemp(prefix="wxbuild-")
    try:
        work = os.path.join(tmp, "src")
        shutil.copytree(SRC, work, ignore=shutil.ignore_patterns("*.o", "*.elf", "*.map", "*.bin", "__pycache__"))
        e = dict(env)
        for k in list(e):
            if k.startswith("WX_"):
                del e[k]
        for n in active:
            e[n] = "1"
        p = subprocess.run(["sh", "build.sh"], cwd=work, env=e, capture_output=True, text=True)
        r.log = p.stdout + p.stderr
        nm = tool(env, "llvm-nm")
        mo = os.path.join(work, "main.o")
        if os.path.exists(mo) and nm:
            out = subprocess.run([nm, "-S", "-t", "d", mo], capture_output=True, text=True).stdout
            fl = {}
            for ln in out.splitlines():
                t = ln.split()
                if len(t) == 4 and t[2] in "tT":
                    fl[t[3].split(".")[0]] = fl.get(t[3].split(".")[0], 0) + int(t[1])
            r.funcs = fl
        if p.returncode:
            over = re.findall(r"section '(\.\w+)' will not fit in region '(\w+)': overflowed by (\d+) bytes", r.log)
            if over:
                r.size = FLASH + max(int(o[2]) for o in over)       # at least this: the sections overflow one after the other
                r.why = "over the ROM by %d bytes" % max(int(o[2]) for o in over)
            elif "_ebss" in r.log or "variables reach" in r.log:
                r.why = "RAM: the variables reach the loader's jump table"
            else:
                lines = [l for l in r.log.splitlines() if "error" in l]
                r.why = "build failed: " + (lines[0].strip() if lines else "see the log")
            return r
        with open(os.path.join(work, "wavex-uv32.bin"), "rb") as f:
            r.img = f.read()
        r.size = len(r.img)
        sz = tool(env, "llvm-size")
        elf = os.path.join(work, "fw.elf")
        if sz and os.path.exists(elf):
            m = re.search(r"^\s*(\d+)\s+(\d+)\s+(\d+)", subprocess.run([sz, elf], capture_output=True, text=True).stdout, re.M)
            if m:
                r.ram = int(m.group(3))
        r.ok = True
        return r
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def budget(r):
    if r.ok:
        s = "%s / %s bytes (%.1f%%), %s free, %d of %d blocks" % (
            format(r.size, ","), format(FLASH, ","), 100.0 * r.size / FLASH, format(FLASH - r.size, ","), (r.size + BLOCK - 1) // BLOCK, BLOCKS)
        if r.ram:
            s += "; RAM %d / %d bytes (%d free)" % (r.ram, RAM, RAM - r.ram)
        return s
    return "FAIL: " + r.why


def top(funcs, n):
    return sorted(funcs.items(), key=lambda kv: -kv[1])[:n]


def label(active):
    return " ".join(n[3:] for n in sorted(active)) or "default"


def diff_funcs(a, b, n=15):
    """per-function change from build a (baseline) to build b."""
    rows = []
    for k in set(a) | set(b):
        d = b.get(k, 0) - a.get(k, 0)
        if d:
            rows.append((d, k, a.get(k, 0), b.get(k, 0)))
    rows.sort(key=lambda t: -abs(t[0]))
    return rows[:n]


# ---- commands ------------------------------------------------------------------------------------------
def main():
    ap = argparse.ArgumentParser(description="Make a flasher page for the current branch, and check what a build costs.",
                                 formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    ap.add_argument("--bin", help="a firmware binary to use instead of building one")
    ap.add_argument("--out", default=ROOT, help="folder for the page (default: the repository root)")
    ap.add_argument("--with", dest="with_", nargs="+", default=[], metavar="FLAG", help="opt-in builds: APRSRX ...")
    ap.add_argument("--without", nargs="+", default=[], metavar="APP", help="leave apps out: REPEAT SAT ... (sets WX_NO<APP>)")
    ap.add_argument("--list-flags", action="store_true", help="list the flags and their conflicts, then stop")
    ap.add_argument("--check", action="store_true", help="build and report, write no page")
    ap.add_argument("--report", action="store_true", help="list the biggest functions too")
    ap.add_argument("--top", type=int, default=0, metavar="N", help="how many functions to list (default 8 on --report, 10 on overflow)")
    ap.add_argument("--compare", metavar="BASE", help="default | flags:A,B | FILE.bin: the change from BASE to this build")
    ap.add_argument("--matrix", nargs="+", metavar="SET", help="auto, or flag sets such as \"APRSRX NOSAT\": a table, no page")
    args = ap.parse_args()

    flags, conflicts = discover()
    if args.list_flags:
        print("flags in src/build.sh:")
        for n, d in flags.items():
            print("  %-14s %s" % (n[3:], d[:100]))
        print("\nconflicts in src/main.c (an #error when true):")
        for e, m in conflicts:
            print("  %-45s %s" % (e, m))
        return

    env, cc = toolchain_env()
    active = set(resolve(flags, args.with_)) | set(resolve(flags, args.without, off=True))
    active |= {n for n in flags if os.environ.get(n) == "1"}

    if args.matrix:
        return matrix(args.matrix, flags, conflicts, env, cc)

    print("toolchain: " + cc)
    print("flags:     " + label(active))
    bad = check_conflicts(conflicts, active)
    if bad and not args.bin:
        sys.exit("this combination is refused by src/main.c:\n  " + "\n  ".join(bad))

    if args.bin:
        with open(args.bin, "rb") as f:
            img = f.read()
        if len(img) > BLOCKS * BLOCK:
            sys.exit("the binary is %d bytes: too big for the radio (%d blocks of 1 KB)" % (len(img), BLOCKS))
        res = None
    else:
        res = build(active, env)
        print("budget:    " + budget(res))
        if not res.ok:
            n = args.top or 10
            print("\nthe %d biggest functions:" % n)
            for k, v in top(res.funcs, n):
                print("  %6d  %s" % (v, k))
            sys.exit("no page written")
        img = res.img
        if args.report or args.top:
            n = args.top or 8
            print("\nthe %d biggest functions:" % n)
            for k, v in top(res.funcs, n):
                print("  %6d  %s" % (v, k))
        if args.compare:
            compare(args.compare, res, flags, env)

    if args.check:
        return

    branch = git("rev-parse", "--abbrev-ref", "HEAD")
    commit = git("rev-parse", "--short", "HEAD") or "nocommit"
    dirty = bool(git("status", "--porcelain", "--", "src"))
    if not branch or branch == "HEAD":              # detached: the commit stands in for the branch
        branch = commit
    slug = re.sub(r"[^A-Za-z0-9._-]+", "-", branch).strip("-")
    on = [n[3:].lower() for n in sorted(active) if n[3:].lower() not in slug]
    stamp = commit + ("+" if dirty else "")
    name = "flasher-" + slug + "".join("-" + o for o in on) + "-" + commit + ("-dirty" if dirty else "") + ".html"

    with open(os.path.join(ROOT, "index.html"), encoding="utf-8") as f:
        page = f.read()
    pat = r'const PROGRAM = \{ b64: "[^"]+", len: \d+, crc: 0x[0-9A-Fa-f]+, sha256: "[0-9a-f]+" \};'
    if len(re.findall(pat, page)) != 1:
        sys.exit("index.html: the PROGRAM line was not found exactly once; the page layout changed")
    sha = hashlib.sha256(img).hexdigest()
    line = 'const PROGRAM = { b64: "%s", len: %d, crc: 0x%04X, sha256: "%s" };' % (
        base64.b64encode(img).decode(), len(img), crc16(img), sha)
    page = re.sub(pat, lambda m: line, page)
    tag = "%s %s @%s" % (branch, "+".join(n[3:] for n in sorted(active)) or "default", stamp)
    page, n = re.subn(r"<title>(.*?)</title>", lambda m: "<title>%s [%s]</title>" % (m.group(1), tag), page, count=1)
    if n != 1:
        sys.exit("index.html: no <title> found")

    os.makedirs(args.out, exist_ok=True)
    path = os.path.join(args.out, name)
    with open(path, "w", encoding="utf-8") as f:
        f.write(page)
    manifest = {"page": name, "branch": branch, "commit": commit, "src_dirty": dirty, "flags": sorted(active),
                "bytes": len(img), "blocks": (len(img) + BLOCK - 1) // BLOCK, "crc16": "0x%04X" % crc16(img),
                "sha256": sha, "ram_bytes": res.ram if res else None, "toolchain": cc if res else None,
                "binary": os.path.abspath(args.bin) if args.bin else None}
    with open(path[:-5] + ".json", "w", encoding="utf-8") as f:
        json.dump(manifest, f, indent=2)
        f.write("\n")
    print("\n%s\n  branch %s @%s, %d bytes (%d of %d blocks), CRC 0x%04X\n  sha256 %s" % (
        path, branch, stamp, len(img), manifest["blocks"], BLOCKS, crc16(img), sha))


def compare(base, res, flags, env):
    if base.lower().endswith(".bin") and os.path.exists(base):
        with open(base, "rb") as f:
            n = len(f.read())
        print("\nvs %s: %+d bytes (%d -> %d)" % (base, res.size - n, n, res.size))
        return
    bset = set() if base == "default" else set(resolve(flags, [base[6:]])) if base.startswith("flags:") else None
    if bset is None:
        sys.exit("--compare: use default, flags:A,B or a .bin file")
    b = build(bset, env)
    print("\nvs %s: %s" % (label(bset), budget(b)))
    if not b.ok:
        return
    print("  total %+d bytes (%d -> %d)" % (res.size - b.size, b.size, res.size))
    for d, k, x, y in diff_funcs(b.funcs, res.funcs):
        print("  %+6d  %-28s %d -> %d" % (d, k, x, y))


def matrix(sets, flags, conflicts, env, cc):
    if "auto" in sets:
        auto = ["default"] + [n[3:] for n in flags if not n.startswith("WX_NO")]
        sets = [x for s in sets for x in (auto if s == "auto" else [s])]
    print("toolchain: " + cc)
    rows = []
    for s in sets:
        act = set() if s.strip().lower() in ("", "default") else set(resolve(flags, [s]))
        bad = check_conflicts(conflicts, act)
        if bad:
            rows.append((label(act), "REFUSED", "", "", bad[0][:60]))
            continue
        r = build(act, env)
        if r.ok:
            rows.append((label(act), "ok", format(r.size, ","), format(FLASH - r.size, ","), "%d blocks" % ((r.size + BLOCK - 1) // BLOCK)))
        else:
            rows.append((label(act), "FAIL", "", "", r.why))
    w = max(len(r[0]) for r in rows)
    print("\n%-*s  %-7s %9s %9s  %s" % (w, "flags", "result", "bytes", "free", "note"))
    for r in rows:
        print("%-*s  %-7s %9s %9s  %s" % (w, r[0], r[1], r[2], r[3], r[4]))


if __name__ == "__main__":
    main()
