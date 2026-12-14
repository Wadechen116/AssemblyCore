#!/usr/bin/env python3
"""Checks the example project of the guide (chapter 3, guide/example/temp_alarm) with the command-line tools, the way the IDE builds and runs it.

  1. every fenced block of chapter 3 marked with a line `<!-- file: NAME -->` directly above it (other one-line HTML comments may stand
     between the mark and the block) is identical to guide/example/temp_alarm/NAME, and every file of guide/example/temp_alarm is shown
     at least once. The chapter is guide/chapters/03_full_project.md; where only the assembled manual is installed, chapter 3 of
     Guide_Manual.md (next to guide/) is read instead. A file name written inside a block (the old `; file: NAME` first line) fails:
     the reader would paste it and every line number of the chapter would be off by one;
  2. the hardware description is valid and board.gen.inc / board.gen.env.cfg are exactly what it generates (asmhw check / gen);
  3. the project builds with 0 errors and 0 warnings, writing the IDE's artifact set and the EEPROM image (asmc);
  4. both logical images and the EEPROM image disassemble back to identical bytes (asmdis --check);
  5. the EEPROM image is what the program burns (asmsim --verify-eeprom);
  6. every scenario of the project passes, from the sources and from the burned EEPROM image (asmsim --scenario).

usage: check_example.py [--bin-dir DIR]      (DIR holds asmc, asmsim, asmdis, asmhw)
  Without --bin-dir the tools are looked for in ../build (a source tree), ../bin (the Rocky RPM), .. (the Windows dist folder), and
  then on PATH. Everything is built in a temporary folder: guide/ is only read, so an installed (read-only) copy can be checked too.
"""
import os, re, shutil, subprocess, sys, tempfile

here = os.path.dirname(os.path.abspath(__file__))


def has_tools(d):
    return any(os.path.isfile(os.path.join(d, "asmc" + x)) for x in ("", ".exe"))


if "--bin-dir" in sys.argv:
    bin_dir = sys.argv[sys.argv.index("--bin-dir") + 1]
else:
    bin_dir = next((d for d in (os.path.join(here, "..", "build"), os.path.join(here, "..", "bin"), os.path.join(here, ".."))
                    if has_tools(d)), None)
    if bin_dir is None:
        found = shutil.which("asmc")
        bin_dir = os.path.dirname(found) if found else os.path.join(here, "..", "build")
bin_dir = os.path.abspath(bin_dir)                 # a relative DIR is taken from the current folder (the tools run with the project folder as theirs)
project_dir = os.path.join(here, "example", "temp_alarm")
chapter = os.path.join(here, "chapters", "03_full_project.md")
manual = os.path.join(here, "..", "Guide_Manual.md")


def exe(n):
    p = os.path.join(bin_dir, n)
    return p + ".exe" if os.name == "nt" or (not os.path.exists(p) and os.path.exists(p + ".exe")) else p


fails = 0


def report(ok, what, detail=""):
    global fails
    print(("  PASS  " if ok else "  FAIL  ") + what)
    if not ok:
        fails += 1
        if detail:
            print("        " + detail.strip().replace("\n", "\n        ")[:2000])


# A Windows exe started from WSL understands the working directory but not /mnt/... arguments: give it paths relative to that directory.
winexe_from_wsl = os.name != "nt" and exe("asmc").endswith(".exe")


def arg(path, cwd=project_dir):
    return os.path.relpath(path, cwd) if winexe_from_wsl else path


def run(cmd, cwd=project_dir):
    r = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=300)
    return r.returncode, r.stdout + r.stderr


def read(path):
    with open(path, encoding="utf-8", newline="") as f:
        return f.read()


def parse_project(path):
    p = {"source": [], "include_dir": [], "scenario": []}
    for line in read(path).splitlines():
        line = line.split("#", 1)[0].strip()
        if "=" not in line:
            continue
        k, v = [x.strip() for x in line.split("=", 1)]
        if k in p and isinstance(p[k], list):
            p[k].append(v)
        else:
            p[k] = v
    return p


# ---- 1. the code blocks of the chapter are the files of the example ------------------------------------------------------------------
def chapter_text():
    """Chapter 3: its own file, or (in an installation that has only the assembled manual) its part of Guide_Manual.md."""
    if os.path.exists(chapter):
        return os.path.relpath(chapter, here), read(chapter)
    if os.path.exists(manual):
        text = read(manual).replace("\r\n", "\n")
        start = text.find("\n# \u7b2c 3 \u7ae0")                        # "# chapter 3" heading
        if start >= 0:
            end = text.find("\n# \u7b2c ", start + 1)
            return "Guide_Manual.md, chapter 3", text[start:end if end >= 0 else len(text)]
    return None, None


def marked_blocks(text):
    """(name, body lines, line number) of every fenced block with a `<!-- file: NAME -->` line above it; problems found on the way."""
    out, problems = [], []
    lines = text.replace("\r\n", "\n").split("\n")
    name, at, i = None, 0, 0
    while i < len(lines):
        s = lines[i].strip()
        m = re.match(r"^<!-- file: (\S+) -->$", s)
        if m:
            if name:
                problems.append("line %d: the mark for '%s' has no block below it" % (at, name))
            name, at = m.group(1), i + 1
            i += 1
            continue
        f = re.match(r"^(\s*)(```+)", lines[i])
        if f:
            indent, fence = len(f.group(1)), f.group(2)
            body, j = [], i + 1
            while j < len(lines) and not re.match(r"^\s*" + fence + r"\s*$", lines[j]):
                body.append(lines[j][indent:] if lines[j][:indent].strip() == "" else lines[j].lstrip())
                j += 1
            first = body[0].strip() if body else ""
            if re.match(r"^[;#] file: \S+$", first):
                problems.append("line %d: the file name is inside the block (%s): put it above as <!-- file: NAME -->" % (i + 2, first))
            if name:
                out.append((name, body, i + 1))
            name = None
            i = j + 1
            continue
        if s and not s.startswith("<!--") and name:
            problems.append("line %d: the mark for '%s' is not directly above a block" % (at, name))
            name = None
        i += 1
    if name:
        problems.append("line %d: the mark for '%s' has no block below it" % (at, name))
    return out, problems


print("chapter code blocks")
where, text = chapter_text()
if text is None:
    report(False, "chapter 3 is there (%s or Guide_Manual.md)" % os.path.relpath(chapter, here))
else:
    blocks, problems = marked_blocks(text)
    for p_ in problems:
        report(False, "%s: %s" % (where, p_))
    shown = set()
    for name, body_lines, lineno in blocks:
        shown.add(name)
        path = os.path.join(project_dir, name)
        body = "".join(l + "\n" for l in body_lines)
        if not os.path.exists(path):
            report(False, "block '%s': the file exists in the example" % name)
            continue
        have = read(path).replace("\r\n", "\n")
        same = have == body
        detail = ""
        if not same:
            hl, bl = have.splitlines(), body.splitlines()
            for k in range(max(len(hl), len(bl))):
                x = hl[k] if k < len(hl) else "<end of file>"
                y = bl[k] if k < len(bl) else "<end of block>"
                if x != y:
                    detail = "first difference at line %d:\n  file:  %s\n  block: %s" % (k + 1, x, y)
                    break
        report(same, "block '%s' is identical to example/temp_alarm/%s" % (name, name), detail)
    files = sorted(n for n in os.listdir(project_dir) if os.path.isfile(os.path.join(project_dir, n)))
    missing = [n for n in files if n not in shown]
    report(not missing, "the chapter shows every file of the example (%d marked block(s), %d file(s))" % (len(blocks), len(files)),
           "not shown: " + ", ".join(missing))

if not has_tools(bin_dir):
    report(False, "the tools are in %s" % bin_dir, "asmc was not found there: give the folder with --bin-dir")
    print("\nFAILED  %d failure(s)" % fails)
    sys.exit(1)

# ---- 2..6 the project ----------------------------------------------------------------------------------------------------------------
acproj = os.path.join(project_dir, "temp_alarm.acproj")
p = parse_project(acproj)
print("\n" + p.get("name", "temp_alarm"))
tmp = tempfile.mkdtemp(prefix="acguide_", dir=os.environ.get("ACSAMPLE_TMP"))
common = []
for i in p["include_dir"]:
    common += ["-I", i]
if p.get("profile"):
    common += ["--profile", p["profile"]]
try:
    if p.get("hardware"):
        rc, out = run([exe("asmhw"), "check", p["hardware"]])
        report(rc == 0, "hardware description %s is valid (asmhw check)" % p["hardware"], out)
        gen = os.path.join(tmp, "hw")
        rc, out = run([exe("asmhw"), "gen", p["hardware"], "-o", arg(gen)])
        if rc == 0:
            for have, made in ((p["source"][0], gen + ".inc"), (p.get("environment", ""), gen + ".env.cfg")):
                same = os.path.exists(os.path.join(project_dir, have)) and read(os.path.join(project_dir, have)) == read(made)
                report(same, "%s is what %s generates (asmhw gen)" % (have, p["hardware"]))
        else:
            report(False, "asmhw gen", out)

    prefix = os.path.join(tmp, p.get("name", "temp_alarm"))
    # what F7 writes (services/artifacts.cpp), with the fetch time in the WCET as the IDE counts it
    cmd = [exe("asmc"), "--artifacts", "--eeprom", "--list", "--map", "--dbg", "--hex", "--fetch-time", "--call-model", p.get("call_model", "inline"),
           "--dataflow", p.get("dataflow", "warn")] + common + p["source"] + ["-o", arg(prefix)]
    rc, out = run(cmd)
    report(rc == 0 and "warning W" not in out, "builds with 0 errors and 0 warnings (asmc)", out)
    if rc == 0:
        for dom in ("main", "peri"):
            rc2, out2 = run([exe("asmdis"), "--" + dom, "--check", arg(prefix + "." + dom + ".bin"), "--events", arg(prefix + ".events.json")])
            report(rc2 == 0 and "check: OK" in out2, "%s image -> asmdis -> the same image" % dom, out2)
        eep = prefix + ".eeprom.bin"
        rc3, out3 = run([exe("asmdis"), "--eeprom", arg(eep), "--check"])
        report(rc3 == 0 and "identical image" in out3, "EEPROM image -> asmdis (with names) -> spec check -> the same image", out3)
        rc4, out4 = run([exe("asmsim")] + common + p["source"] + ["--verify-eeprom", arg(eep)])
        report(rc4 == 0 and "0 differ" in out4, "the EEPROM image is what the program burns (asmsim --verify-eeprom)", out4)
        for scn in p["scenario"]:
            for label, extra in (("sources", []), ("EEPROM image", ["--eeprom", arg(eep)])):
                cmd = [exe("asmsim")] + common + p["source"]
                if p.get("environment"):
                    cmd += ["--env", p["environment"]]
                if p.get("simparams"):
                    cmd += ["--params", p["simparams"]]
                rc5, out5 = run(cmd + extra + ["--scenario", scn])
                report(rc5 == 0 and "scenario: PASS" in out5, "scenario %s (%s)" % (scn, label), out5)
finally:
    shutil.rmtree(tmp, ignore_errors=True)

print("\n%s  %d failure(s)" % ("FAILED" if fails else "OK    ", fails))
sys.exit(1 if fails else 0)
