#!/usr/bin/env python3
"""Check that the user documents quote the IDE's interface exactly (V31_MIGRATION U11, A15).

    python3 tools/check_doc_ui_strings.py [-v] [DOC.md ...]

The convention of the user documents (docs/QUICK_START.md, docs/UPGRADE_FROM_V24.md, docs/COMMON_ERRORS.md):

  * \u300c...\u300d is used ONLY for text the IDE shows: a menu, a menu path, a button, a dialog title, a panel name, a message.
    It is the Traditional Chinese text as the IDE shows it (the translation in AssemblyCoreIDE/ui/translations/acide_zh_TW.ts;
    an English source string is accepted too). Other quotations use \u201c...\u201d, **bold** or `code`.
  * A menu path is written \u300c\u9078\u55ae > \u9805\u76ee > \u5b50\u9805\u76ee\u300d: each part separated by " > " is checked on its own.
  * The accelerator may be left out or written as the IDE shows it: \u300c\u8aaa\u660e > \u6b61\u8fce\u9801\u300d and \u300c\u8aaa\u660e(H) > \u6b61\u8fce\u9801(W)\u300d are both fine
    (the '&' of the .ts and a "(X)" accelerator are ignored), and so is a trailing "..." / "\u2026".
  * A message with a variable part is quoted with an example value: \u300c\u6210\u529f - 12 \u6beb\u79d2\u300d matches "\u6210\u529f - %1 \u6beb\u79d2".
    A placeholder of the .ts (%1, %n) matches any text (also none: \u300c\u7a0b\u5f0f\u653e\u4e0d\u9032 EEPROM\uff1a\u2026\u300d); a string made only of
    placeholders never matches.
  * Backticks and ** inside \u300c\u300d are ignored (\u300c\u526f\u672c\u5beb\u5230\uff1a\u300d and \u300c`D:\\x`\u300d style values).
  * Fenced code blocks and HTML comments are not looked at.
  * A few buttons come from Qt itself (QDialogButtonBox / QWizard / QMessageBox) and are not in the .ts: QT_BUILTIN.

Also checked: every relative Markdown link of the documents points to a file that exists.

Exit status: 0 = every quoted string and link is found, 1 = something is not, 2 = a file cannot be read.
"""
import os
import re
import sys
import xml.etree.ElementTree as ET

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TS = os.path.join(ROOT, "AssemblyCoreIDE", "ui", "translations", "acide_zh_TW.ts")
DOCS = [os.path.join(ROOT, "docs", n) for n in ("QUICK_START.md", "UPGRADE_FROM_V24.md", "COMMON_ERRORS.md")]

# Buttons whose text Qt supplies (its own translation), as the zh_TW IDE shows them.
QT_BUILTIN = ["\u78ba\u5b9a", "\u53d6\u6d88", "\u95dc\u9589", "\u4e0b\u4e00\u500b(N) \uff1e"]

PLACEHOLDER = re.compile(r"%(?:\d+|n|L\d+)")


def norm(s):
    s = s.replace("&&", "\0").replace("&", "").replace("\0", "&")
    s = re.sub(r"\([A-Za-z0-9]\)", "", s)                     # accelerator as zh_TW shows it: \u6a94\u6848(F), \u7d50\u675f(X)
    s = s.replace("`", "").replace("**", "")
    s = s.strip()
    s = re.sub(r"(\.\.\.|\u2026)$", "", s).strip()
    return s


def candidates(text):
    """The forms one .ts string can be quoted in: the whole text, each line, the part before a tab (menu text + shortcut)."""
    out = {text}
    for line in text.split("\n"):
        out.add(line)
        out.add(line.split("\t")[0])
    return {norm(c) for c in out if c.strip()}


def load_ts(path):
    exact, patterns = set(), []
    root = ET.parse(path).getroot()
    for m in root.iter("message"):
        src = m.find("source").text or ""
        tr = m.find("translation")
        texts = [src]
        if tr is not None:
            if tr.text:
                texts.append(tr.text)
            texts += [nf.text or "" for nf in tr.findall("numerusform")]
        for t in texts:
            for c in candidates(t):
                if PLACEHOLDER.search(c):
                    literal = re.sub(r"[\W_]", "", PLACEHOLDER.sub("", c))
                    if len(literal) >= 2:                        # "%1 (%2)" would match anything
                        parts = PLACEHOLDER.split(c)
                        patterns.append(re.compile(".*?".join(re.escape(p) for p in parts) + r"\Z", re.S))
                else:
                    exact.add(c)
    exact.update(norm(b) for b in QT_BUILTIN)
    return exact, patterns


def strip_non_prose(text):
    text = re.sub(r"<!--.*?-->", "", text, flags=re.S)
    return re.sub(r"^```.*?^```[^\n]*$", "", text, flags=re.S | re.M)


def quoted(text):
    """(line number, whole quotation, [parts]) for every \u300c...\u300d outside code blocks and comments."""
    clean = strip_non_prose(text)
    # keep line numbers: strip_non_prose removed lines, so search the original text for each quotation found in the clean one
    found = []
    for m in re.finditer(r"\u300c([^\u300c\u300d\n]+)\u300d", clean):
        q = m.group(1)
        line = text.count("\n", 0, text.find("\u300c" + q + "\u300d")) + 1
        found.append((line, q, [p for p in q.split(" > ")]))
    return found


def links(path, text):
    bad = []
    for m in re.finditer(r"\]\(([^)\s]+)\)", strip_non_prose(text)):
        target = m.group(1).split("#")[0]
        if not target or re.match(r"[a-z]+:", target):
            continue
        if not os.path.exists(os.path.normpath(os.path.join(os.path.dirname(path), target))):
            bad.append(target)
    return bad


def main(argv):
    verbose = "-v" in argv
    docs = [a for a in argv if a != "-v"] or DOCS
    try:
        exact, patterns = load_ts(TS)
    except (OSError, ET.ParseError) as e:
        print(f"cannot read {TS}: {e}")
        return 2
    bad = 0
    total = 0
    for doc in docs:
        try:
            text = open(doc, encoding="utf-8").read()
        except OSError as e:
            print(f"cannot read {doc}: {e}")
            return 2
        name = os.path.relpath(doc, ROOT)
        for line, q, parts in quoted(text):
            for p in parts:
                total += 1
                n = norm(p)
                ok = n in exact or any(r.match(n) for r in patterns)
                if not ok:
                    bad += 1
                    print(f"{name}:{line}: \u300c{p}\u300d is not an interface string of acide_zh_TW.ts" + (f"  (in \u300c{q}\u300d)" if q != p else ""))
                elif verbose:
                    print(f"{name}:{line}: ok \u300c{p}\u300d")
        for target in links(doc, text):
            bad += 1
            print(f"{name}: the link {target} points to no file")
    if bad:
        print(f"FAILED: {bad} problem(s); {total} quoted interface string(s) in {len(docs)} document(s)")
        return 1
    print(f"OK: {total} quoted interface string(s) in {len(docs)} document(s) are in acide_zh_TW.ts; every link points to a file")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
