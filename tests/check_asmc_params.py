#!/usr/bin/env python3
"""asmc --params / --param / --fetch-time: the command line counts cycles and the WCET the way AssemblyCoreIDE and the simulator do;
asmc --summary prints the build summary (docs/ASM_SYNTAX.md 8.1).

usage: check_asmc_params.py --bin-dir DIR      (DIR holds asmc; the .exe of a Windows build works from WSL too)
The expected numbers are the ones AssemblyCoreIDE's build gives for the same program (AssemblyCoreIDE/tests/services_tests.cpp,
t_build_follows_params): one program, one model, two front ends.
"""
import os, subprocess, sys, tempfile

bin_dir = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "build")
if "--bin-dir" in sys.argv: bin_dir = sys.argv[sys.argv.index("--bin-dir") + 1]
bin_dir = os.path.abspath(bin_dir)                 # a relative DIR is taken from the current folder
asmc = os.path.join(bin_dir, "asmc")
if not os.path.exists(asmc) and os.path.exists(asmc + ".exe"): asmc += ".exe"
win_from_wsl = os.name != "nt" and asmc.endswith(".exe")

def arg(path):                       # a path the tool understands
    return subprocess.run(["wslpath", "-w", path], capture_output=True, text=True).stdout.strip() if win_from_wsl else path

SRC = (".main\n.wcet T, a, b\na: MOV CONST(1, 2) -> MAIN_SCRATCHPAD[0..1]\n MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA\n"
       " MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPB\n ALU ADD unsigned\nb: JMP b\n")
failures = 0
def check(ok, name, detail=""):
    global failures
    print(("  PASS  " if ok else "  FAIL  ") + name + ("" if ok else "\n        " + detail))
    if not ok: failures += 1

base = os.environ.get("ACIDE_TEST_OUT") if win_from_wsl else None      # a Windows tool needs a folder on a Windows drive
with tempfile.TemporaryDirectory(dir=base) as d:
    src = os.path.join(d, "w.asm")
    open(src, "w", newline="\n").write(SRC)
    par = os.path.join(d, "w.simparams")
    open(par, "w", newline="\n").write("[params]\nlatency.alu = 7\n")
    def run(tag, *opts):
        r = subprocess.run([asmc, arg(src), "-o", arg(os.path.join(d, tag)), "--map", "--dbg"] + [arg(o) if o == par else o for o in opts], capture_output=True, text=True)
        img = open(os.path.join(d, tag + ".main.bin"), "rb").read() if r.returncode == 0 else b""
        mp = open(os.path.join(d, tag + ".map")).read() if r.returncode == 0 else ""
        dbg = open(os.path.join(d, tag + ".dbg.json")).read() if r.returncode == 0 else ""
        return r, img, mp, dbg
    plain, img0, map0, dbg0 = run("p0")
    check(plain.returncode == 0 and "WCET T: 10 cycles\n" in plain.stdout and "fetch" not in plain.stdout and "fetching" not in map0 and "fetch" not in dbg0,
          "without the options nothing changes: WCET 10, no fetch numbers anywhere", plain.stdout + plain.stderr)
    ft, img1, map1, dbg1 = run("p1", "--fetch-time")
    check("WCET T: 33443 cycles (10 executing + 33433 fetching the instructions)" in ft.stdout and "I2C EEPROM, one read per region, 400000 Hz" in ft.stdout,
          "--fetch-time: the default fetch (I2C EEPROM) is counted, 33433 cycles, as the IDE's build gives", ft.stdout + ft.stderr)
    check("33443 cycles (10 executing + 33433 fetching)" in map1 and '"fetchCycles":33433' in dbg1 and '"fetch":6080' in dbg1, "the map and the debug JSON carry the two parts")
    pf, img2, _, _ = run("p2", "--params", par)
    check("WCET T: 33449 cycles (16 executing + 33433 fetching the instructions)" in pf.stdout, "--params FILE: latency.alu = 7 from the file, and the fetching", pf.stdout + pf.stderr)
    both, _, _, _ = run("p3", "--params", par, "--param", "latency.alu=2", "--param", "fetch.read_mode=instant")
    check("WCET T: 11 cycles\n" in both.stdout and "fetch" not in both.stdout, "--param wins over the file; fetch.read_mode = instant adds nothing", both.stdout + both.stderr)
    fe, img4, _, _ = run("p4", "--param", "fetch.source=frontend")
    check("WCET T: 27 cycles (10 executing + 17 fetching the instructions)" in fe.stdout and "program SRAM through the Frontend" in fe.stdout,
          "fetch.source = frontend: a few cycles per instruction", fe.stdout + fe.stderr)
    check(img0 and img0 == img1 == img2 == img4, "the image is the same in every case")
    bad, _, _, _ = run("p5", "--param", "nokey=1")
    check(bad.returncode == 2 and "unknown parameter" in bad.stderr, "an unknown parameter is refused (exit 2)", bad.stderr)
    bad2, _, _, _ = run("p6", "--params", os.path.join(d, "none.simparams"))
    check(bad2.returncode == 2 and "cannot read" in bad2.stderr, "a parameter file that cannot be read is refused (exit 2)", bad2.stderr)
    # --summary (docs/ASM_SYNTAX.md 8.1): the same WCET as the line above it, the sizes against their limits, and said when the build fails
    sm, _, _, _ = run("p7", "--summary", "--fetch-time")
    check(sm.returncode == 0 and "build summary" in sm.stdout and "Main code" in sm.stdout and "(max_code_bytes)" in sm.stdout and "MainMoveDesc_32b" in sm.stdout
          and "T  a -> b  33443 cycles (10 executing + 33433 fetching)" in sm.stdout and "planning values, not a timing signoff" in sm.stdout and "everything fits" in sm.stdout,
          "--summary: sizes, tables, the WCET of --fetch-time, everything fits", sm.stdout + sm.stderr)
    badsrc = os.path.join(d, "bad.asm")
    open(badsrc, "w", newline="\n").write(".main\nFROBNICATE 1\nh: JMP h\n")
    sf = subprocess.run([asmc, arg(badsrc), "-o", arg(os.path.join(d, "p8")), "--summary"], capture_output=True, text=True)
    check(sf.returncode == 1 and "result: failed, 1 error(s)" in sf.stdout and "the build failed" in sf.stdout and "everything fits" not in sf.stdout,
          "--summary of a build that fails: printed, says so, exit 1", sf.stdout + sf.stderr)

    # output folders (docs/ASM_SYNTAX.md 1): a missing folder on the way to an output file is made, every level of it
    nest = os.path.join(d, "new1", "new2", "hello")
    nw = subprocess.run([asmc, arg(src), "-o", arg(nest), "--artifacts", "--eeprom", "--map"], capture_output=True, text=True)
    check(nw.returncode == 0 and all(os.path.isfile(nest + x) for x in (".main.bin", ".main.layout.json", ".boot.json", ".eeprom.bin", ".map")),
          "-o into a folder that does not exist yet (two levels): the folders are made and every file is written", nw.stdout + nw.stderr)
    # ... and when the folder cannot be made (a file is in the way), the file and the reason are named, no "->" line, exit 2
    open(os.path.join(d, "blocker"), "w").write("a file, not a folder\n")
    blk = os.path.join(d, "blocker", "sub", "hello")
    wf = subprocess.run([asmc, arg(src), "-o", arg(blk), "--eeprom"], capture_output=True, text=True)
    check(wf.returncode == 2 and "asmc: cannot write " in wf.stderr and "hello.main.bin" in wf.stderr and "cannot make the folder" in wf.stderr
          and "could not write an output file" in wf.stderr and "->" not in wf.stdout and not os.path.exists(os.path.join(d, "blocker", "sub")),
          "a write failure: the file and the reason on stderr, no false '-> file' line, exit 2", "exit %d\n%s%s" % (wf.returncode, wf.stdout, wf.stderr))
    # the other tools that write files do the same (asmdis -o, asmsim --trace)
    asmdis = os.path.join(bin_dir, "asmdis" + (".exe" if asmc.endswith(".exe") else ""))
    if os.path.exists(asmdis):
        dis_out = os.path.join(d, "dis1", "dis2", "back.asm")
        ds = subprocess.run([asmdis, "--main", "-o", arg(dis_out), arg(nest + ".main.bin")], capture_output=True, text=True)
        check(ds.returncode == 0 and os.path.isfile(dis_out), "asmdis -o into a folder that does not exist yet", ds.stdout + ds.stderr)
        db = subprocess.run([asmdis, "--main", "-o", arg(os.path.join(d, "blocker", "back.asm")), arg(nest + ".main.bin")], capture_output=True, text=True)
        check(db.returncode == 2 and "asmdis: cannot write " in db.stderr and "back.asm" in db.stderr, "asmdis: a write failure names the file, exit 2", db.stdout + db.stderr)
    asmsim = os.path.join(bin_dir, "asmsim" + (".exe" if asmc.endswith(".exe") else ""))
    if os.path.exists(asmsim):
        tr = os.path.join(d, "sim1", "sim2", "run.trace")
        ss = subprocess.run([asmsim, arg(src), "--cycles", "50", "--trace", arg(tr)], capture_output=True, text=True)
        check(ss.returncode in (0, 1) and os.path.isfile(tr), "asmsim --trace into a folder that does not exist yet", ss.stdout + ss.stderr)

print(("OK" if not failures else "FAILED") + "      %d failure(s)" % failures)
sys.exit(1 if failures else 0)
