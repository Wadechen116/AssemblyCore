#!/usr/bin/env python3
"""Builds and runs every sample project the way the IDE would, with the command-line tools of the same engine.

For each */*.acproj:  assemble (every call model in `sample_models`, default inline), check the expected outcome (`sample_expect = ok|fail`,
`sample_errors = E101 ...` must all be reported), run every `scenario`, and for good projects disassemble the images again
(asmdis --check: the text must assemble to the identical image), and the EEPROM image of both domains with its names (asmdis --eeprom --check:
through the assembler's rules to the identical image). Then every */images.txt: burned images with the outcome each must have.

usage: check_samples.py [--bin-dir DIR]      (DIR holds asmc, asmsim, asmdis; default ../build)
"""
import glob, os, subprocess, sys, tempfile

here = os.path.dirname(os.path.abspath(__file__))
bin_dir = os.path.join(here, "..", "build")
if "--bin-dir" in sys.argv:
    bin_dir = sys.argv[sys.argv.index("--bin-dir") + 1]
bin_dir = os.path.abspath(bin_dir)                 # a relative DIR is taken from the current folder (the tools run with the project folder as theirs)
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
            print("        " + detail.strip().replace("\n", "\n        ")[:1500])

def replays(achw):
    """The [datasource] lines DEVICE = replay FILE [on_mismatch=...] of a hardware description: what the IDE replays (asmsim --replay)."""
    out, section = [], ""
    for line in open(achw, encoding="utf-8"):
        line = line.split(";", 1)[0].strip()
        if line.startswith("["):
            section = line.strip("[]").strip()
            continue
        if section != "datasource" or "=" not in line:
            continue
        dev, v = [x.strip() for x in line.split("=", 1)]
        w = v.split()
        if w and w[0] == "replay" and len(w) > 1:
            f = v[len("replay"):].strip()
            f = f[1:f.index('"', 1)] if f.startswith('"') else f.split()[0]
            mode = "virtual" if "on_mismatch=virtual" in v else "stop"
            out.append((dev, os.path.join(os.path.dirname(achw), f), mode))
    return out

def parse(path):
    p = {"source": [], "include_dir": [], "scenario": [], "wcet": []}
    for line in open(path, encoding="utf-8"):
        line = line.split("#", 1)[0].strip()
        if "=" not in line:
            continue
        k, v = [x.strip() for x in line.split("=", 1)]
        if k in p:
            p[k].append(v)
        else:
            p[k] = v
    return p

# A Windows exe started from WSL understands the working directory but not /mnt/... arguments: give it paths relative to that directory.
winexe_from_wsl = os.name != "nt" and exe("asmc").endswith(".exe")
def arg(path, cwd):
    return os.path.relpath(path, cwd) if winexe_from_wsl else path

def run(cmd, cwd):
    r = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout + r.stderr

projects = sorted(glob.glob(os.path.join(here, "[0-9]*", "*.acproj")))
print("%d sample projects" % len(projects))
tmp = tempfile.mkdtemp(prefix="acsample_", dir=os.environ.get("ACSAMPLE_TMP"))
for proj in projects:
    d = os.path.dirname(proj)
    p = parse(proj)
    name = p.get("name", os.path.basename(proj))
    print("\n" + name)
    models = p.get("sample_models", "inline").split()
    common = []
    for i in p["include_dir"]:
        common += ["-I", i]
    if p.get("profile"):
        common += ["--profile", p["profile"]]
    for w in p["wcet"]:
        common += ["--wcet", w]
    if p.get("hardware"):
        # the description must be valid, and the generated files in the project must be exactly what it generates now
        rc0, out0 = run([exe("asmhw"), "check", p["hardware"]], d)
        report(rc0 == 0, "hardware description %s is valid" % p["hardware"], out0)
        gen_prefix = os.path.join(tmp, name + "_hw")
        rc1, out1 = run([exe("asmhw"), "gen", p["hardware"], "-o", arg(gen_prefix, d)], d)
        if rc1 == 0:
            for have, made in ((p["source"][0], gen_prefix + ".inc"), (p.get("environment", ""), gen_prefix + ".env.cfg")):
                same = os.path.exists(os.path.join(d, have)) and open(os.path.join(d, have), encoding="utf-8").read() == open(made, encoding="utf-8").read()
                report(same, "%s is what %s generates (run asmhw gen board.achw)" % (have, p["hardware"]))
        else:
            report(False, "asmhw gen", out1)
    if p.get("blocks"):
        # the block file must be sound, and the generated text in the project must be what it generates now
        rc0, out0 = run([exe("asmblk"), "check", p["blocks"]], d)
        report(rc0 == 0, "block file %s is sound" % p["blocks"], out0)
        gen = os.path.join(tmp, name + "_blocks.asm")
        rc1, out1 = run([exe("asmblk"), "gen", p["blocks"], "-o", arg(gen, d)], d)
        if rc1 == 0:
            same = open(os.path.join(d, p["source"][0]), encoding="utf-8").read() == open(gen, encoding="utf-8").read()
            report(same, "%s is what %s generates (run asmblk gen)" % (p["source"][0], p["blocks"]))
        else:
            report(False, "asmblk gen", out1)
    expect = p.get("sample_expect", "ok")
    for model in models:
        prefix = os.path.join(tmp, name + "_" + model)
        cmd = [exe("asmc"), "--call-model", model, "--artifacts", "--eeprom"] + common + p["source"] + ["-o", arg(prefix, d)]
        rc, out = run(cmd, d)
        if expect == "fail":
            codes = {w.rstrip(":") for w in out.replace("error ", " error ").split() if len(w) >= 4 and w[0] == "E" and w[1:4].isdigit()}
            want = set(p.get("sample_errors", "").split())
            report(rc == 1 and want <= codes, "%s: build fails with %s" % (model, " ".join(sorted(want))), "exit %d, got %s\n%s" % (rc, sorted(codes), out))
            continue
        report(rc == 0, "%s: builds without errors" % model, out)
        if rc != 0:
            continue
        # the artifacts exist and the logical images disassemble back to identical bytes
        for dom in ("main", "peri"):
            bin_ = prefix + "." + dom + ".bin"
            if not os.path.exists(bin_):
                continue
            cmd = [exe("asmdis"), "--" + dom, "--check", arg(bin_, d), "--events", arg(prefix + ".events.json", d)]
            if p.get("profile"):
                cmd += ["--profile", p["profile"]]
            rc2, out2 = run(cmd, d)
            report(rc2 == 0 and "check: OK" in out2, "%s: %s image -> asmdis -> same image" % (model, dom), out2)
        # the EEPROM image: both domains back to source with their names, through the assembler (every rule of the specification), to the same image
        eep = prefix + ".eeprom.bin"
        cmd = [exe("asmdis"), "--eeprom", arg(eep, d), "--check"]
        if p.get("profile"):
            cmd += ["--profile", p["profile"]]
        rc4, out4 = run(cmd, d)
        report(rc4 == 0 and "check: OK" in out4 and "identical image" in out4, "%s: EEPROM image -> asmdis (with names) -> spec check -> same image" % model, out4)
        for scn in p["scenario"]:
            cmd = [exe("asmsim"), "--call-model", model] + common + p["source"]
            if p.get("environment"):
                cmd += ["--env", p["environment"]]
            if p.get("simparams"):                                  # the project's hardware parameters, as the IDE runs it
                cmd += ["--params", p["simparams"]]
            if p.get("hardware"):                                   # devices that answer from a recording, as the IDE runs them
                for dev, f, mode in replays(os.path.join(d, p["hardware"])):
                    cmd += ["--replay", dev + "=" + arg(f, d), "--replay-mismatch", mode]
            cmd += ["--scenario", scn]
            rc3, out3 = run([c for c in cmd if c != "--wcet" and not (":" in c and c in p["wcet"])], d)
            report(rc3 == 0 and "scenario: PASS" in out3, "%s: scenario %s" % (model, scn), out3)
# burned EEPROM images with the outcome each must have (*/images.txt)
for listing in sorted(glob.glob(os.path.join(here, "[0-9]*", "images.txt"))):
    d = os.path.dirname(listing)
    print("\n" + os.path.basename(d) + " (EEPROM images)")
    for line in open(listing, encoding="utf-8"):
        w = line.split("#")[0].split()
        if len(w) < 3:
            continue
        img, want_dis, want_ver = w[0], w[1], w[2]
        expect = " ".join(w[3:])
        image = img + ".eeprom.bin"
        if not os.path.exists(os.path.join(d, image)):
            report(False, "%s: the image exists (run make_images.py)" % img)
            continue
        rc, out = run([exe("asmdis"), "--eeprom", arg(os.path.join(d, image), d), "--check"], d)
        report((rc == 0) == (want_dis == "ok") and (not expect or expect in out), "%s: disassembly check %s%s" % (img, want_dis, (", says '%s'" % expect) if expect else ""), out)
        rc, out = run([exe("asmsim"), "main_peri.asm", "-I", "../common", "--verify-eeprom", arg(os.path.join(d, image), os.path.join(here, "14_main_peri_sim"))], os.path.join(here, "14_main_peri_sim"))
        report((rc == 0) == (want_ver == "ok"), "%s: verify against example 14 %s" % (img, want_ver), out)
print("\n%s  %d failure(s)" % ("FAILED" if fails else "OK    ", fails))
sys.exit(1 if fails else 0)
