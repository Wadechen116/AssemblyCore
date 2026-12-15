#!/usr/bin/env python3
"""build_manual.py -- assemble Guide_Manual.md (repo root) from guide/chapters/*.md, and optionally its PDF.

  build_manual.py                       write Guide_Manual.md
  build_manual.py --check               exit 1 if Guide_Manual.md is not what the chapters give (ctest guide_manual_sync)
  build_manual.py --pdf MD2PDF          also write Guide_Manual.pdf with the md2pdf tool (AssemblyCoreIDE/tools/md2pdf.cpp)

Edit the chapters, never Guide_Manual.md. Chapter files are taken in name order (00_ .. 12_). Image paths `figures/x.png`
become `guide/figures/x.png` (the manual sits two folders up from the chapters). A table of contents is built from the
chapter (#) and section (##) headings outside code blocks; each entry links to its heading (the anchor GitHub gives it), so the
entries work on GitHub and md2pdf prints their page numbers and makes them clickable. The PDF is made with --chapter-pages
(every chapter starts on a new page), body text at --font-size 16 and code blocks at --code-size 13 (FONT_PT, CODE_PT). md2pdf's sizes print at about 2/3 of the
number (its layout is 96 dpi on a 144 dpi page), so that is about 10.7 pt and 8.7 pt on paper; its defaults 10 / 9.2 (about
6.7 / 6.1 pt) read too small.
"""
import os, re, subprocess, sys, unicodedata

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
OUT = os.path.join(ROOT, "Guide_Manual.md")
TITLE = "AssemblyCoreIDE 操作手冊"
FONT_PT = "16"                                          # body text of the PDF (md2pdf size; about 10.7 pt printed)
CODE_PT = "13"                                          # code blocks of the PDF (md2pdf size; about 8.7 pt printed)

def headings(text, deepest=2):
    fence = False
    for line in text.split("\n"):
        if line.startswith("```"):
            fence = not fence
            continue
        if not fence:
            m = re.match(r"^(#{1,%d}) (.+)$" % deepest, line)
            if m:
                yield len(m.group(1)), m.group(2).strip()

def slug(heading):
    """The anchor GitHub gives a heading (md2pdf computes the same one): the rendered text in lower case, only letters, digits, marks,
    '_', '-' and spaces kept, spaces become '-'."""
    text = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", heading).lower()
    return "".join("-" if c in " -" else c for c in text
                   if c in " -" or unicodedata.category(c)[0] in "LMN" or unicodedata.category(c) == "Pc")

def build():
    names = sorted(n for n in os.listdir(os.path.join(HERE, "chapters")) if re.match(r"^\d\d_.*\.md$", n))
    chapters = []
    for n in names:
        with open(os.path.join(HERE, "chapters", n), encoding="utf-8") as f:
            t = f.read().replace("\r\n", "\n").rstrip("\n") + "\n"
        chapters.append(re.sub(r"\]\(figures/", "](guide/figures/", t))
    toc = []
    used = {slug(TITLE): 1, slug("目錄"): 1}             # anchors repeat with -1, -2, ... over all headings, as on GitHub (and in md2pdf)
    for t in chapters:
        for level, h in headings(t, 6):
            s = slug(h)
            n = used.get(s, 0)
            used[s] = n + 1
            if level <= 2:
                toc.append(("" if level == 1 else "    ") + "- [" + h + "](#" + (s if n == 0 else s + "-" + str(n)) + ")")
    head = ("# " + TITLE + "\n\n"
            "從無到有，一步一步操作 AssemblyCoreIDE：手敲代碼、積木拼接、虛擬與真實 I2C Edge 裝置、ISA Top 與模擬器參數、"
            "EEPROM 燒錄檔與命令列工具。每一步都寫出操作、會看到的結果與原因；手冊裡的指令與 IDE 步驟由自動測試逐步重現"
            "（guide/check_guide.py、guide/check_example.py、ctest acide_guide_a / acide_guide_b）。\n\n"
            "本檔由 guide/build_manual.py 從 guide/chapters/ 產生，請修改章節檔，不要直接改這個檔。\n\n"
            "## 目錄\n\n" + "\n".join(toc) + "\n")
    return head + "\n" + "\n".join(chapters)

def main():
    args = sys.argv[1:]
    text = build()
    if "--check" in args:
        try:
            with open(OUT, encoding="utf-8", newline="") as f:
                cur = f.read().replace("\r\n", "\n")
        except OSError:
            cur = None
        if cur != text:
            print("FAIL  Guide_Manual.md is not up to date: run guide/build_manual.py")
            return 1
        print("OK    Guide_Manual.md matches guide/chapters")
        return 0
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    print("wrote " + OUT)
    if "--pdf" in args:
        tool = args[args.index("--pdf") + 1]
        pdf = os.path.join(ROOT, "Guide_Manual.pdf")
        r = subprocess.run([tool, OUT, pdf, "--title", TITLE, "--chapter-pages", "--font-size", FONT_PT, "--code-size", CODE_PT])
        if r.returncode != 0:
            return r.returncode
        print("wrote " + pdf)
    return 0

if __name__ == "__main__":
    sys.exit(main())
