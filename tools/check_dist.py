#!/usr/bin/env python3
"""Check that a Windows release folder (dist/msvc2026) carries every DLL its programs need, and optionally add the missing VC++ runtime.

    python3 tools/check_dist.py [DIST] [--fix] [--redist DIR]

Every .exe and .dll in DIST (and its subfolders: Qt plugins) is read; for each DLL it imports (normal and delay-load imports) the check
decides where it comes from:
  in DIST             found next to the program (or anywhere in DIST: Qt plugins load from the main folder)
  VC++ runtime        msvcp140*, vcruntime140*, concrt140, vccorlib140: must be in DIST. A PC without Visual Studio or the VC++
                      Redistributable does not have them, even when this PC does (System32 is not looked at for these)
  Windows             api-ms-win-* / ext-ms-* (part of Windows 10 and later) and the DLLs in the Windows system folder
  missing             none of the above
DLLs loaded at run time (LoadLibrary) are not in the import tables; the ones the programs use are listed in RUNTIME_LOADED and must be in
the folder too: the USB-I2C vendor DLLs the AutoDetectDevice library loads (third_party/AutoDetectDevice-0.3.1/bin/Release/x64; the
build copies them next to the IDE). Their own imports are checked like any other DLL of the folder.
--fix copies the missing VC++ runtime DLLs from the Visual Studio redist folder (Microsoft.VC14x.CRT, the newest one installed, or
--redist DIR) into DIST, then checks again. Nothing is downloaded or installed.
Exit code: 0 = nothing missing, 1 = something is missing, 2 = bad arguments / DIST not found.
Runs on Windows Python or in WSL (it reads /mnt/c/... there). Only reads PE headers: no Windows tools are needed.
"""
import argparse
import glob
import os
import shutil
import struct
import sys

CRT_PREFIXES = ("msvcp140", "vcruntime140", "concrt140", "vccorlib140")
# DLLs the programs load at run time (LoadLibrary: not in the import tables), which the folder deliberately does not carry.
_ADM = "USB-I2C adapters through the AutoDetectDevice library (AssemblyCoreIDE/services/adapters/adm): "
RUNTIME_LOADED = [
    ("CH341DLLA64.DLL", _ADM + "CH341 (WCH)"),
    ("CH347DLLA64.DLL", _ADM + "CH347 (WCH)"),
    ("libmpsse.dll", _ADM + "FT2232H/FT4232H (FTDI MPSSE)"),
    ("ftd2xx.dll", _ADM + "FTDI D2XX, under libmpsse.dll and LibFT4222-64.dll"),
    ("LibFT4222-64.dll", _ADM + "FT4222 (FTDI)"),
    ("LibFT260.dll", _ADM + "FT260 (FTDI)"),
    ("SLABHIDtoSMBus.dll", _ADM + "CP2112 (Silicon Labs)"),
    ("SLABHIDDevice.dll", _ADM + "CP2112 (Silicon Labs), under SLABHIDtoSMBus.dll"),
    ("mcp2221_dll_um_x64.dll", _ADM + "MCP2221 (Microchip)"),
]


def is_crt(name):
    n = name.lower()
    return n.endswith(".dll") and n.startswith(CRT_PREFIXES)


def is_os_api_set(name):
    n = name.lower()
    return n.startswith("api-ms-win-") or n.startswith("ext-ms-")


def pe_imports(path):
    """Names of the DLLs a PE file imports (normal + delay-load). Raises ValueError when it is not a PE file."""
    with open(path, "rb") as f:
        data = f.read()
    if data[:2] != b"MZ":
        raise ValueError("not a PE file")
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe:pe + 4] != b"PE\0\0":
        raise ValueError("no PE signature")
    nsect = struct.unpack_from("<H", data, pe + 6)[0]
    optsize = struct.unpack_from("<H", data, pe + 20)[0]
    opt = pe + 24
    magic = struct.unpack_from("<H", data, opt)[0]
    dd = opt + (112 if magic == 0x20B else 96)          # data directories (PE32+ / PE32)
    ndirs = struct.unpack_from("<I", data, dd - 4)[0]
    sects = []
    so = opt + optsize
    for i in range(nsect):
        vsize, va, rsize, raw = struct.unpack_from("<IIII", data, so + i * 40 + 8)   # VirtualSize, VirtualAddress, SizeOfRawData, PointerToRawData
        sects.append((va, max(vsize, rsize), raw))

    def off(rva):
        for va, size, raw in sects:
            if va <= rva < va + size:
                return rva - va + raw
        return None

    def cstr(rva):
        o = off(rva)
        if o is None:
            return None
        e = data.find(b"\0", o)
        return data[o:e].decode("ascii", "replace")

    names = []
    for idx, entry, name_at in ((1, 20, 12), (13, 32, 4)):   # import directory (Name at +12), delay-load directory (DllNameRVA at +4)
        if idx >= ndirs:
            continue
        rva, size = struct.unpack_from("<II", data, dd + idx * 8)
        o = off(rva) if rva else None
        while o is not None and o + entry <= len(data):
            fields = data[o:o + entry]
            if fields == b"\0" * entry:
                break
            n = cstr(struct.unpack_from("<I", fields, name_at)[0])
            if n and n.isprintable() and n.lower().endswith(".dll"):
                names.append(n)
            o += entry
    return names


def windows_dir():
    if os.name == "nt":
        return os.path.join(os.environ.get("SystemRoot", r"C:\Windows"), "System32")
    return "/mnt/c/Windows/System32"


def find_redist():
    """The Microsoft.VC14x.CRT folder to copy from: the one of the Visual Studio environment (VCToolsRedistDir, set by vcvars64.bat) when
    there is one, otherwise the newest version of a released Visual Studio; Insiders / Preview installations only when nothing else is there."""
    env = os.environ.get("VCToolsRedistDir")
    if env:
        hit = sorted(glob.glob(os.path.join(env, "x64", "Microsoft.VC14*.CRT")))
        if hit:
            return hit[-1]
    roots = [r"C:\Program Files\Microsoft Visual Studio", r"C:\Program Files (x86)\Microsoft Visual Studio"] if os.name == "nt" else \
            ["/mnt/c/Program Files/Microsoft Visual Studio", "/mnt/c/Program Files (x86)/Microsoft Visual Studio"]
    found = []
    for r in roots:
        found += glob.glob(os.path.join(r, "*", "*", "VC", "Redist", "MSVC", "*", "x64", "Microsoft.VC14*.CRT"))

    def version(p):
        v = os.path.basename(os.path.dirname(os.path.dirname(p)))
        try:
            return tuple(int(x) for x in v.split("."))
        except ValueError:
            return ()
    def preview(p):
        return any(w in p.lower() for w in ("insiders", "preview"))
    found.sort(key=lambda p: (not preview(p), version(p)))
    return found[-1] if found else None


def scan(dist):
    """(programs, needs): programs = every PE file (relative path); needs = dll name (lower) -> [importing files]."""
    programs, needs = [], {}
    for root, _, files in os.walk(dist):
        for fn in files:
            if not fn.lower().endswith((".exe", ".dll")):
                continue
            p = os.path.join(root, fn)
            rel = os.path.relpath(p, dist)
            try:
                imps = pe_imports(p)
            except (ValueError, struct.error, OSError) as e:
                print("  (skipped %s: %s)" % (rel, e))
                continue
            programs.append(rel)
            for n in imps:
                needs.setdefault(n.lower(), []).append(rel)
    return programs, needs


def classify(dist, needs):
    present = set()
    for root, _, files in os.walk(dist):
        present.update(f.lower() for f in files)
    sysdir = windows_dir()
    sysfiles = set(f.lower() for f in os.listdir(sysdir)) if os.path.isdir(sysdir) else set()
    result = {"dist": [], "crt": [], "windows": [], "missing": []}
    for n in sorted(needs):
        if n in present:
            result["dist"].append(n)
        elif is_crt(n):
            result["crt"].append(n)                     # a VC++ runtime DLL that is not in DIST
        elif is_os_api_set(n) or n in sysfiles:
            result["windows"].append(n)
        else:
            result["missing"].append(n)
    return result


def main():
    ap = argparse.ArgumentParser(description="Check the DLLs of a Windows release folder.")
    ap.add_argument("dist", nargs="?", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "dist", "msvc2026"))
    ap.add_argument("--fix", action="store_true", help="copy the missing VC++ runtime DLLs from the Visual Studio redist folder")
    ap.add_argument("--redist", help="the Microsoft.VC14x.CRT folder to copy from (default: the newest one installed)")
    a = ap.parse_args()
    dist = os.path.abspath(a.dist)
    if not os.path.isdir(dist):
        print("ERROR  %s is not a folder" % dist)
        return 2
    programs, needs = scan(dist)
    r = classify(dist, needs)
    if a.fix and r["crt"]:
        src = a.redist or find_redist()
        if not src or not os.path.isdir(src):
            print("ERROR  no Visual Studio redist folder (Microsoft.VC14x.CRT) found; give it with --redist")
            return 2
        print("Copying the VC++ runtime from %s" % src)
        for n in r["crt"]:
            match = [f for f in os.listdir(src) if f.lower() == n]
            if match:
                shutil.copy2(os.path.join(src, match[0]), os.path.join(dist, match[0]))
                print("  copied %s" % match[0])
            else:
                print("  %s is not in the redist folder" % n)
        programs, needs = scan(dist)
        r = classify(dist, needs)
    print("%s: %d program(s) and DLL(s) read, %d DLL name(s) imported" % (dist, len(programs), len(needs)))
    print("  in the folder: %d" % len(r["dist"]))
    print("  Windows:       %d" % len(r["windows"]))
    bad = 0
    for n in r["crt"]:
        bad += 1
        print("MISSING  %s (VC++ runtime: copy it into the folder, or run with --fix) -- needed by %s" % (n, ", ".join(sorted(needs[n])[:3])))
    for n in r["missing"]:
        bad += 1
        print("MISSING  %s -- needed by %s" % (n, ", ".join(sorted(needs[n])[:3])))
    here = set(f.lower() for f in os.listdir(dist))
    for n, why in RUNTIME_LOADED:
        if n.lower() not in here:
            bad += 1
            print("MISSING  %s (loaded at run time) -- %s" % (n, why))
    if bad:
        print("FAIL     %d DLL(s) missing" % bad)
        return 1
    print("OK       every DLL is in the folder or part of Windows")
    return 0


if __name__ == "__main__":
    sys.exit(main())
