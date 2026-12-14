#!/usr/bin/env python3
"""Re-runs every command-line example of the user manual (guide/chapters/*.md) and compares what the tools print with what the manual shows.

usage: check_guide.py [--bin-dir DIR] [--chapter N] [--update-report]
  --bin-dir DIR     holds asmc, asmsim, asmdis, asmhw, asmblk (default ../build relative to this folder; .exe on Windows)
  --chapter N       only chapter N (e.g. 10); repeatable
  --update-report   also write guide/check_guide.report.txt (the counts per chapter)
Exit status 0: every example matches; 1: a difference, a command example that is not marked, or a mark that is wrong.
Everything runs in temporary folders (or, with `repo`, read-only in the repository): the repository is never written.

THE MARKING CONVENTION: one-line HTML comments directly above the opening ``` of a block (no blank line between). They are invisible
on GitHub and in the PDF of AssemblyCoreIDE/tools/md2pdf (checked: the same text at the same positions as without them), as long as
each comment is one line and none follows a closing ``` (both rules are checked here).

  <!-- check: run [options] -->       the block below is a transcript: every line "$ command" is run, the lines after it (up to the next
                                      "$ ") are what it must print.  With cmd="..." (repeatable) the commands are given in the comment and
                                      the whole block is what they print together.
  <!-- check: cmd [options] -->       the block below holds bare commands (one per line, no "$"), and the next `outputs=N` blocks (default 1)
                                      are what they print (several output blocks = an excerpt, as if "..." stood between them;
                                      outputs=0: they print nothing).
  <!-- check: save file=F [session=S] -->   the block below is a file the manual asks the reader to create: it is written to F
                                      (relative to the current folder, or /tmp/F in the temporary folder) for the blocks after it.
  <!-- check: skip reason="..." -->   a command example that cannot run here (hardware, rpm install, the GUI); counted as skipped.
  <!-- check: edit file=F [from=G] (line=N text="..." | insert-after=N text="..." | delete=N | replace="old" with="new") [session=S] -->
                                      changes a file of the working folder before the block below runs, the way the manual tells the
                                      reader to (from=G: start F as a copy of G). Several edit comments may be stacked.
  <!-- check: write file=F text='line 1\nline 2' [session=S] -->
                                      writes F before the block below runs (\n = a new line). One line only: md2pdf prints the
                                      inner lines of a comment that spans several lines.

  Options of run / cmd:
    session=S       blocks with the same session in one chapter share the working folder, the current folder and the variables;
                    without it every block gets a fresh folder.
    copy=A,B        repo folders copied (with their repo-relative path) into the fresh temporary working folder when the session starts.
                    Nothing in the repository is ever written.
    repo            run in the repository itself (only for read-only scripts such as guide/check_example.py, tools/check_dist.py).
    cd=P            the current folder (relative to the working folder) before the block runs.
    root=LABEL      how the manual writes the absolute path of the first copied folder (e.g. ~/ac_work, …): replaced in the output.
    file=F          compare the block with file F (after the commands of cmd=... ran) instead of with the printed output.
    excerpt         the expected lines must appear in this order, but other lines may stand between them.
    ignore=REGEX    output lines matching REGEX are dropped before the comparison (e.g. ignore="^#" for a recording's header).
    rc=N            the exit status of the last command.
    before="..."    (repeatable) a command the prose asks for before the block (e.g. "先 mkdir out"); run, not compared.
    skiplines=N     the first N "$" lines only show the reader's setup (cd to the repo, cp -r, export PATH); copy=/cd= do it instead.
    sub="A=>B"      replace A by B in every command (a placeholder path such as /路徑/bp.scn).
    VAR=value       (upper-case name) a shell variable for the commands, like the manual's S=...

  <!-- check@2: ... -->               the same, for the second block below (or @3 ...): for a block that follows another block
                                      directly, because a comment right after a closing ``` adds an empty line to the PDF.

  In expected output: a line "..." (optionally followed by a note, e.g. "...（4 個 ok 同上）") stands for any number of lines; "..." inside
  a line stands for any text. Trailing blanks of every line and dates (YYYY-MM-DD) are not compared; a path written /tmp/X in a command
  runs in a temporary folder and is printed back as /tmp/X. Everything else must match exactly.

  Commands: the tools, written bare as the manual does (asmc asmsim asmdis asmhw asmblk: the reader has them on PATH, chapter 10.0; they
  run from --bin-dir here; the old form $B/asmc is still understood), python3 (this interpreter; a repo script that takes --bin-dir gets
  this checker's --bin-dir, a --bin-dir written in the command is replaced by it), and the shell commands the manual uses, done here in Python so it also runs on Windows: cd, mkdir [-p], ls,
  cat, head -N, tail -N, sed -n A,Bp, wc -l, grep, cmp, echo, cp [-r], rm, export (ignored), NAME=value, pipes "|", "2>&1" and "&&".
  The output is what a terminal shows: standard output and error of the last command of a pipe (and of one with 2>&1) together, the
  standard error of the commands before a "|" first.
  A command whose words contain "..." repeats the previous command: "... --param x" = the previous command up to its first "--param",
  then " --param x". A trailing full-width note "（...）" after a command is ignored.
  A block that looks like a command example (first line "$ " or a tool name) but has no check comment fails the check.
"""
import os, re, shlex, shutil, subprocess, sys, tempfile

try:
    sys.stdout.reconfigure(errors="replace")                            # a Windows console without every character of the manual
except AttributeError:
    pass

here = os.path.dirname(os.path.abspath(__file__))
repo = os.path.dirname(here)
args = sys.argv[1:]
bin_dir = os.path.join(here, "..", "build")
bin_dir_given = False
chapters_wanted = []
update_report = False
i = 0
while i < len(args):
    if args[i] == "--bin-dir" and i + 1 < len(args):
        bin_dir, bin_dir_given = args[i + 1], True
        i += 2
    elif args[i] == "--chapter" and i + 1 < len(args):
        chapters_wanted.append(int(args[i + 1]))
        i += 2
    elif args[i] == "--update-report":
        update_report = True
        i += 1
    else:
        print(__doc__.split("\n\n")[1])
        sys.exit(2)
bin_dir = os.path.abspath(bin_dir)
TOOLS = ("asmc", "asmsim", "asmdis", "asmhw", "asmblk")


def exe(n):
    p = os.path.join(bin_dir, n)
    return p + ".exe" if os.name == "nt" or (not os.path.exists(p) and os.path.exists(p + ".exe")) else p


# A Windows exe started from WSL understands the working directory but not /mnt/... arguments: give it paths relative to that directory.
winexe_from_wsl = os.name != "nt" and exe("asmc").endswith(".exe")


# ---- reading the chapters ------------------------------------------------------------------------------------------------------------
class Block:
    def __init__(self, line, indent, info, body, directives):
        self.line, self.indent, self.info, self.body, self.directives = line, indent, info, body, directives


def parse_directive(text):
    """'run session=a copy=x,y excerpt sub="A=>B"' -> ('run', {'session': 'a', ..., 'excerpt': True}, [('sub', 'A=>B'), ...])"""
    lex = shlex.shlex(text, posix=True)
    lex.whitespace_split = True
    lex.commenters = ""
    words = list(lex)
    kind, opts, seq = words[0], {}, []
    for w in words[1:]:
        if "=" in w:
            k, v = w.split("=", 1)
        else:
            k, v = w, True
        seq.append((k, v))
        opts.setdefault(k, v)
    return kind, opts, seq


PROBLEMS = []


def read_chapter(path):
    lines = open(path, encoding="utf-8").read().split("\n")
    blocks, pending, i = [], [], 0
    after_block = False                                                 # the last line that is not blank or a check comment closed a block
    while i < len(lines):
        line = lines[i]
        s = line.strip()
        mm = re.match(r"^<!-- check(@(\d+))?:", s)
        if mm:
            if after_block:
                PROBLEMS.append("%s:%d: a check comment right after a closing ``` adds an empty line to the PDF: put it above the "
                                "block before, as <!-- check@2: ... -->" % (os.path.basename(path), i + 1))
            j = i
            text = s[len(mm.group(0)):]
            offset = int(mm.group(2) or 1)
            body = []
            if "-->" in text:
                text = text[:text.index("-->")]
            else:                                                       # md2pdf would print its inner lines
                PROBLEMS.append("%s:%d: a check comment must be one line (end it with --> on the same line)" % (os.path.basename(path), i + 1))
                while j < len(lines) and "-->" not in lines[j]:
                    j += 1
                i = j + 1
                continue
            kind, opts, seq = parse_directive(text.strip())
            pending.append((kind, opts, seq, body, i + 1, offset))
            i = j + 1
            continue
        m = re.match(r"^(\s*)(```+)(.*)$", line)
        if m:
            indent, fence, info = len(m.group(1)), m.group(2), m.group(3).strip()
            body, j = [], i + 1
            while j < len(lines) and not re.match(r"^\s*" + fence + r"\s*$", lines[j]):
                body.append(lines[j][indent:] if lines[j][:indent].strip() == "" else lines[j].lstrip())
                j += 1
            blocks.append(Block(i + 1, indent, info, body, [d[:5] for d in pending if d[5] == 1]))
            pending = [d[:5] + (d[5] - 1,) for d in pending if d[5] > 1]          # check@N: for the N-th block below
            i = j + 1
            after_block = True
            continue
        if s:
            after_block = False
        if s and [d for d in pending if d[5] == 1] and not s.startswith("<!--"):
            blocks.append(Block(i + 1, 0, "", None, pending))     # a comment not followed by a block: reported below
            pending = []
        i += 1
    return blocks


def looks_like_command(b):
    first = next((l for l in b.body if l.strip()), "")
    if first.startswith("$ "):
        return True
    w = first.split()
    return bool(w) and (w[0] in TOOLS or w[0] in ("python3", "python", "sudo", "xcopy", "AssemblyCoreIDE.exe", "assemblycore-ide") or w[0].startswith("$B/"))


# ---- a tiny shell --------------------------------------------------------------------------------------------------------------------
class Session:
    def __init__(self, copies, in_repo=False):
        self.tmp = tempfile.mkdtemp(prefix="acguide_", dir=os.environ.get("ACSAMPLE_TMP"))
        self.in_repo = in_repo
        if in_repo:
            self.ws = repo
        else:
            self.ws = os.path.join(self.tmp, "ws")
            os.makedirs(self.ws)
        self.cwd = self.ws
        self.vars = {"B": bin_dir}
        self.root = None
        self.root_label = None
        self.prev_cmd = None
        self.copies = []
        for c in copies:
            self.copy(c)

    def copy(self, rel):
        src = os.path.join(repo, rel)
        dst = os.path.join(self.ws, rel)
        if os.path.isdir(src):
            shutil.copytree(src, dst, dirs_exist_ok=True)
        else:
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            shutil.copy2(src, dst)
        self.copies.append(dst)

    def tmpdir(self):
        d = os.path.join(self.tmp, "tmp")
        os.makedirs(d, exist_ok=True)
        return d

    def close(self):
        shutil.rmtree(self.tmp, ignore_errors=True)


def expand(word, vars_):
    return re.sub(r"\$(\w+)|\$\{(\w+)\}", lambda m: vars_.get(m.group(1) or m.group(2), m.group(0)), word)


def split_command(line):
    """'a "b c" | d && e' -> [[['a', 'b c'], ['d']], [['e']]]   (and-list of pipelines of argument lists)"""
    lex = shlex.shlex(line, posix=True, punctuation_chars="|&")
    lex.whitespace_split = True
    lex.commenters = ""
    andlist, pipe, cur = [], [], []
    for t in lex:
        if t == "|":
            pipe.append(cur)
            cur = []
        elif t == "&&":
            pipe.append(cur)
            andlist.append(pipe)
            pipe, cur = [], []
        else:
            cur.append(t)
    pipe.append(cur)
    andlist.append(pipe)
    return andlist


def repeat_previous(cmd, prev):
    """'... --param x' after 'asmsim a --param y' -> 'asmsim a --param x'; 'asmsim ... --replay r' -> prev up to its '--replay', then the rest"""
    if prev is None or "..." not in cmd.split():
        return cmd
    head, tail = cmd.split("...", 1)
    tail = tail.strip()
    first = tail.split()[0] if tail else ""
    k = prev.find(" " + first + " ") if first else -1
    if k < 0:
        k = prev.find(" " + first)
    if not prev.startswith(head.strip()) or k < 0:
        raise RuntimeError("cannot expand '...' in '%s' from the previous command '%s'" % (cmd, prev))
    return prev[:k] + " " + tail


def run_builtin(argv, stdin, s):
    name, a = argv[0], argv[1:]

    def path(p):
        return os.path.join(s.cwd, os.path.expanduser(p))

    def text_of(files):
        if not files:
            return stdin or ""
        return "".join(open(path(f), encoding="utf-8", errors="replace").read() for f in files)

    def nlines(opts):
        n = 10
        rest = []
        for x in opts:
            if re.match(r"^-\d+$", x):
                n = int(x[1:])
            elif x == "-n":
                continue
            elif x.isdigit() and rest == [] and n == 10:
                n = int(x)
            else:
                rest.append(x)
        return n, rest

    if name == "cd":
        d = path(a[0]) if a else s.ws
        if not os.path.isdir(d):
            return 1, "cd: %s: No such file or directory\n" % a[0]
        s.cwd = os.path.normpath(d)
        return 0, ""
    if name == "mkdir":
        for p in [x for x in a if not x.startswith("-")]:
            if os.path.exists(path(p)) and "-p" not in a:
                return 1, "mkdir: cannot create directory '%s': File exists\n" % p
            os.makedirs(path(p), exist_ok=True)
        return 0, ""
    if name == "ls":
        d = path(a[0]) if a else s.cwd
        return 0, "".join(x + "\n" for x in sorted(os.listdir(d)))
    if name == "cat":
        return 0, text_of(a)
    if name in ("head", "tail"):
        n, files = nlines(a)
        ls_ = text_of(files).splitlines(keepends=True)
        return 0, "".join(ls_[:n] if name == "head" else ls_[-n:] if n else [])
    if name == "sed":
        m = re.match(r"^(\d+),(\d+)p$", a[1]) if len(a) >= 2 and a[0] == "-n" else None
        if not m:
            raise RuntimeError("sed: only 'sed -n A,Bp [file]' is supported")
        ls_ = text_of(a[2:]).splitlines(keepends=True)
        return 0, "".join(ls_[int(m.group(1)) - 1:int(m.group(2))])
    if name == "wc":
        files = [x for x in a if x != "-l"]
        t = text_of(files)
        return 0, "%d%s\n" % (t.count("\n"), (" " + files[0]) if files else "")
    if name == "grep":
        pat, files = a[0], a[1:]
        out = [l for l in text_of(files).splitlines(keepends=True) if re.search(pat, l)]
        return (0 if out else 1), "".join(out)
    if name == "cmp":
        x, y = open(path(a[0]), "rb").read(), open(path(a[1]), "rb").read()
        if x == y:
            return 0, ""
        k = next((i for i in range(min(len(x), len(y))) if x[i] != y[i]), min(len(x), len(y)))
        return 1, "%s %s differ: byte %d\n" % (a[0], a[1], k + 1)
    if name == "echo":
        return 0, " ".join(a) + "\n"
    if name == "cp":
        src, dst = [x for x in a if not x.startswith("-")]
        if os.path.isdir(path(src)):
            shutil.copytree(path(src), path(dst), dirs_exist_ok=True)
        else:
            shutil.copy2(path(src), path(dst))
        return 0, ""
    if name == "rm":
        for p in [x for x in a if not x.startswith("-")]:
            if os.path.isdir(path(p)):
                shutil.rmtree(path(p))
            elif os.path.exists(path(p)):
                os.remove(path(p))
        return 0, ""
    if name == "export":
        return 0, ""
    return None


BUILTINS = ("cd", "mkdir", "ls", "cat", "head", "tail", "sed", "wc", "grep", "cmp", "echo", "cp", "rm", "export")


def run_external(argv, stdin, s, env_extra, merge):
    name = argv[0]
    base = os.path.basename(name)
    if base in TOOLS or base.endswith(".exe") and base[:-4] in TOOLS:
        argv = [exe(base[:-4] if base.endswith(".exe") else base)] + argv[1:]
        if winexe_from_wsl:
            argv = [argv[0]] + [os.path.relpath(x, s.cwd) if os.path.isabs(x) and x.startswith(s.tmp) else x for x in argv[1:]]
    elif base in ("python3", "python"):
        argv = [sys.executable] + argv[1:]
        script = next((x for x in argv[1:] if x.endswith(".py")), None)
        if script and "--bin-dir" not in argv and os.path.exists(os.path.join(s.cwd, script)) \
                and "--bin-dir" in open(os.path.join(s.cwd, script), encoding="utf-8").read():
            argv += ["--bin-dir", bin_dir]
        elif "--bin-dir" in argv:                                   # the manual names the installed folder: use the tools under test
            argv[argv.index("--bin-dir") + 1] = bin_dir
    else:
        raise RuntimeError("the checker does not know the command '%s'" % name)
    env = dict(os.environ)
    env.update(env_extra)
    env["PYTHONIOENCODING"] = "utf-8"
    r = subprocess.run(argv, cwd=s.cwd, input=stdin, stdout=subprocess.PIPE, stderr=subprocess.STDOUT if merge else subprocess.PIPE,
                       timeout=600, env=env, encoding="utf-8", errors="replace")
    return r.returncode, r.stdout, r.stderr or ""


def run_line(line, s, subs):
    """Runs one command line of the manual in session s; returns (exit status, output)."""
    line = re.sub(r"\s+（[^）]*）\s*$", "", line).strip()            # a note after the command
    for a, b in subs:
        line = line.replace(a, b)
    line = repeat_previous(line, s.prev_cmd)
    s.prev_cmd = line
    vars_ = dict(s.vars)
    vars_["PWD"] = s.cwd
    rc, out = 0, ""
    shown = ""                                                          # what reaches the screen: the stderr of piped commands, then the output
    for pipe in split_command(line.replace(" 2>&1", " __2to1__")):
        stdin = None
        for k, argv in enumerate(pipe):
            last = k == len(pipe) - 1
            merge = last or "__2to1__" in argv
            argv = [x for x in argv if x != "__2to1__"]
            argv = [expand(x, vars_) for x in argv]
            env_extra = {}
            while argv and re.match(r"^[A-Za-z_]\w*=", argv[0]):
                k, v = argv[0].split("=", 1)
                env_extra[k] = v
                argv = argv[1:]
            if not argv:                                               # NAME=value: a shell variable
                s.vars.update(env_extra)
                vars_.update(env_extra)
                rc, out = 0, ""
                continue
            argv = [x if not x.startswith("/tmp/") else os.path.join(s.tmpdir(), x[len("/tmp/"):]) for x in argv]
            env_extra = {k: v if not v.startswith("/tmp/") else os.path.join(s.tmpdir(), v[len("/tmp/"):]) for k, v in env_extra.items()}
            if argv[0] in BUILTINS:
                rc, out = run_builtin(argv, stdin, s)
            else:
                rc, out, err = run_external(argv, stdin, s, env_extra, merge)
                shown += err
            stdin = out
        shown += out
        if rc != 0:
            break
    return rc, shown


# ---- comparing -----------------------------------------------------------------------------------------------------------------------
DATE = re.compile(r"\b\d{4}-\d{2}-\d{2}\b")


def normalise_actual(text, s):
    text = text.replace(os.path.join(s.tmpdir(), ""), "/tmp/")
    if s.root and s.root_label:
        text = text.replace(s.root, s.root_label).replace(s.root.replace("\\", "/"), s.root_label)
    if not s.in_repo:
        text = text.replace(s.ws + os.sep, "").replace(s.ws, ".")
    return text


def clean(lines):
    lines = [DATE.sub("YYYY-MM-DD", l.rstrip()) for l in lines]
    while lines and not lines[-1]:
        lines.pop()
    return lines


def is_star(p):
    p = p.strip()
    return p == "…" or re.match(r"^\.\.\.(\s|（|$)", p) is not None


def line_match(p, a):
    if p == a:
        return True
    if "..." in p:
        rx = ".*".join(re.escape(x) for x in p.split("..."))
        return re.fullmatch(rx, a) is not None
    return False


def matches(pattern, actual, excerpt):
    pats = []
    for p in pattern:
        if is_star(p):
            if not pats or pats[-1] is not None:
                pats.append(None)
        else:
            if excerpt and (not pats or pats[-1] is not None):
                pats.append(None)
            pats.append(p)
    if excerpt and (not pats or pats[-1] is not None):
        pats.append(None)
    # glob matching over lines (None = any number of lines)
    n, m = len(pats), len(actual)
    ok = [[False] * (m + 1) for _ in range(n + 1)]
    ok[n][m] = True
    for i in range(n - 1, -1, -1):
        for j in range(m, -1, -1):
            if pats[i] is None:
                ok[i][j] = ok[i + 1][j] or (j < m and ok[i][j + 1])
            else:
                ok[i][j] = j < m and line_match(pats[i], actual[j]) and ok[i + 1][j + 1]
    return ok[0][0]


def difference(expected, actual):
    out = []
    for k in range(max(len(expected), len(actual))):
        e = expected[k] if k < len(expected) else "<end>"
        a = actual[k] if k < len(actual) else "<end>"
        if e != a:
            out.append("first difference at line %d:\n  manual: %s\n  real:   %s" % (k + 1, e, a))
            break
    out.append("real output:\n" + "\n".join("  | " + l for l in actual[:80]) + ("\n  | ..." if len(actual) > 80 else ""))
    return "\n".join(out)


# ---- running a chapter ---------------------------------------------------------------------------------------------------------------
counts = {}
fails = 0


def report(ok, what, detail=""):
    global fails
    print(("  PASS  " if ok else "  FAIL  ") + what)
    if not ok:
        fails += 1
        if detail:
            print("        " + detail.rstrip().replace("\n", "\n        ")[:6000])


def apply_edit(opts, s):
    f = os.path.join(s.cwd, opts["file"])
    src = os.path.join(s.cwd, opts.get("from", opts["file"]))
    text = open(src, encoding="utf-8", newline="").read()
    nl = "\r\n" if "\r\n" in text else "\n"
    lines = text.split(nl)
    if "line" in opts:
        lines[int(opts["line"]) - 1] = opts["text"]
    elif "insert-after" in opts:
        lines.insert(int(opts["insert-after"]), opts["text"])
    elif "delete" in opts:
        del lines[int(opts["delete"]) - 1]
    elif "replace" in opts:
        if text.count(opts["replace"]) != 1:
            raise RuntimeError("edit: '%s' occurs %d times in %s" % (opts["replace"], text.count(opts["replace"]), opts["file"]))
        lines = text.replace(opts["replace"], opts["with"]).split(nl)
    os.makedirs(os.path.dirname(f), exist_ok=True)
    with open(f, "w", encoding="utf-8", newline="") as h:
        h.write(nl.join(lines))


def check_chapter(path):
    name = os.path.basename(path)
    cnt = counts.setdefault(name, {"blocks": 0, "commands": 0, "files": 0, "skipped": 0, "failed": 0})
    sessions = {}
    del PROBLEMS[:]
    blocks = read_chapter(path)
    print("\n" + name)
    for prob in PROBLEMS:
        report(False, prob)
        cnt["failed"] += 1
    consumed = set()

    def session_for(opts):
        key = opts.get("session")
        if key and key in sessions:
            s = sessions[key]
            for c in [x for x in str(opts.get("copy", "")).split(",") if x]:
                if os.path.join(s.ws, c) not in s.copies:
                    s.copy(c)
        else:
            s = Session([x for x in str(opts.get("copy", "")).split(",") if x], in_repo="repo" in opts)
            if key:
                sessions[key] = s
            else:
                sessions[id(s)] = s
        if "root" in opts and s.copies:
            s.root, s.root_label = s.copies[0], opts["root"]
        if "cd" in opts:
            s.cwd = os.path.normpath(os.path.join(s.ws, opts["cd"]))
        for k, v in opts.items():
            if re.match(r"^[A-Z_][A-Z0-9_]*$", k) and isinstance(v, str):
                s.vars[k] = v
        return s

    try:
        for bi, b in enumerate(blocks):
            if bi in consumed:
                continue
            where = "%s:%d" % (name, b.line)
            if b.body is None:
                report(False, "%s: a check comment that is not right above a block" % where)
                cnt["failed"] += 1
                continue
            main = [d for d in b.directives if d[0] in ("run", "cmd", "skip", "save")]
            if not main:
                if looks_like_command(b):
                    report(False, "%s: a command example without a check comment (<!-- check: run|cmd|skip ... -->)" % where)
                    cnt["failed"] += 1
                continue
            kind, opts, seq, _, _ = main[-1]
            first = next((l for l in b.body if l.strip()), "").strip()
            label = "%s %s" % (where, first[:90])
            if kind == "skip":
                cnt["skipped"] += 1
                print("  SKIP  %s  (%s)" % (label, opts.get("reason", "no reason given")))
                continue
            if kind == "save":                                                   # a file the reader creates: the block is its text
                try:
                    s = session_for(opts)
                    f = opts["file"]
                    f = os.path.join(s.tmpdir(), f[len("/tmp/"):]) if f.startswith("/tmp/") else os.path.join(s.cwd, f)
                    os.makedirs(os.path.dirname(f), exist_ok=True)
                    with open(f, "w", encoding="utf-8", newline="\n") as h:
                        h.write("\n".join(b.body) + "\n")
                    print("  SAVE  %s  -> %s" % (label, opts["file"]))
                except Exception as ex:
                    report(False, label, "%s: %s" % (type(ex).__name__, ex))
                    cnt["failed"] += 1
                continue
            cnt["blocks"] += 1
            subs = [tuple(v.split("=>", 1)) for k, v in seq if k == "sub"]
            excerpt = "excerpt" in opts
            ignore = re.compile(opts["ignore"]) if "ignore" in opts else None
            try:
                s = session_for(opts)
                for k2, o2, _, body2, _ in b.directives:                     # edits and writes, in the order of the comments
                    if k2 == "edit":
                        apply_edit(o2, s)
                    elif k2 == "write":
                        f = os.path.join(s.cwd, o2["file"])
                        os.makedirs(os.path.dirname(f), exist_ok=True)
                        with open(f, "w", encoding="utf-8", newline="\n") as h:
                            h.write(o2["text"].replace("\\n", "\n") + "\n")
                # the steps: (command, expected lines or None)
                steps = []
                cmds = [v for k, v in seq if k == "cmd"]
                if kind == "cmd":
                    cmds = [l.strip() for l in b.body if l.strip()]
                    nout = int(opts.get("outputs", 1))
                    expected = []
                    for k in range(1, nout + 1):
                        if bi + k >= len(blocks) or blocks[bi + k].body is None:
                            raise RuntimeError("cmd: the output block %d is missing" % k)
                        consumed.add(bi + k)
                        if expected:
                            expected.append("...")
                        expected += blocks[bi + k].body
                    steps = [(c, None) for c in cmds[:-1]] + [(cmds[-1], expected)]
                    if nout == 0:                                            # commands that print nothing
                        steps = [(c, []) for c in cmds]
                    if "file" in opts:
                        steps = [(c, None) for c in cmds] + [(None, expected)]
                elif cmds:
                    if any(l.startswith("$ ") for l in b.body):
                        raise RuntimeError("run cmd=...: the block must not have '$' lines")
                    if "file" in opts:
                        steps = [(c, None) for c in cmds] + [(None, b.body)]
                    else:
                        steps = [(c, None) for c in cmds[:-1]] + [(cmds[-1], b.body)]
                elif "file" in opts:
                    steps = [(None, b.body)]
                else:
                    cur = None
                    for l in b.body:
                        if l.startswith("$ "):
                            if cur:
                                steps.append(cur)
                            cur = (l[2:], [])
                        elif cur:
                            cur[1].append(l)
                        elif l.strip():
                            raise RuntimeError("run: output before the first '$' line")
                    if cur:
                        steps.append(cur)
                    steps = steps[int(opts.get("skiplines", 0)):]
                if not steps:
                    raise RuntimeError("no command found")
                if all(c is None for c, _ in steps):
                    cnt["blocks"] -= 1                                       # a file the commands wrote, not a command example
                    cnt["files"] += 1
                for c in [v for k, v in seq if k == "before"]:              # preparation the prose asks for (e.g. "先 mkdir out")
                    rc0, out0 = run_line(c, s, subs)
                    if rc0 != 0:
                        raise RuntimeError("before=%s failed: %s" % (c, out0))
                collected, ok_all, details = [], True, []
                multi = kind == "run" and cmds and "file" not in opts
                rc = 0
                for c, exp in steps:
                    if c is not None:
                        cnt["commands"] += 1
                        rc, out = run_line(c, s, subs)
                        out = normalise_actual(out, s)
                        if multi or kind == "cmd":
                            collected += out.splitlines()
                    if exp is None:
                        continue
                    if c is None or "file" in opts:
                        fpath = os.path.join(s.cwd, opts["file"])
                        actual = open(fpath, encoding="utf-8", errors="replace").read().splitlines() if os.path.exists(fpath) else ["<no file %s>" % opts["file"]]
                    elif multi or kind == "cmd":
                        actual = collected
                    else:
                        actual = out.splitlines()
                    if ignore:
                        actual = [l for l in actual if not ignore.search(l)]
                    e, a = clean(exp), clean(actual)
                    if not matches(e, a, excerpt):
                        ok_all = False
                        details.append("$ %s\n%s" % (c if c else "(file %s)" % opts["file"], difference(e, a)))
                if "rc" in opts and rc != int(opts["rc"]):
                    ok_all = False
                    details.append("exit status %d, the manual says %s" % (rc, opts["rc"]))
                report(ok_all, label, "\n".join(details))
                if not ok_all:
                    cnt["failed"] += 1
            except Exception as ex:                                          # a broken mark or a missing file: a failure, not a crash
                report(False, label, "%s: %s" % (type(ex).__name__, ex))
                cnt["failed"] += 1
    finally:
        for s in sessions.values():
            s.close()


chapter_files = sorted(f for f in os.listdir(os.path.join(here, "chapters")) if re.match(r"^\d\d_.*\.md$", f))
for f in chapter_files:
    if chapters_wanted and int(f[:2]) not in chapters_wanted:
        continue
    check_chapter(os.path.join(here, "chapters", f))

KEYS = ("blocks", "commands", "files", "skipped", "failed")
head = "chapter                    examples  commands  files  skipped  failed"
print("\n" + head)
tot = [0] * len(KEYS)
lines_ = []
for name, c in counts.items():
    row = "%-28s %6d %9d %6d %8d %7d" % ((name,) + tuple(c[k] for k in KEYS))
    lines_.append(row)
    print(row)
    for k, key in enumerate(KEYS):
        tot[k] += c[key]
total = "%-28s %6d %9d %6d %8d %7d" % (("total",) + tuple(tot))
print(total)
print("(examples = command examples checked, commands = command lines run, files = output files compared, skipped = examples that cannot run here)")
if update_report:
    with open(os.path.join(here, "check_guide.report.txt"), "w", encoding="utf-8") as h:
        h.write("check_guide.py: the command examples of the manual, re-run and compared (%s failure(s))\n\n" % fails)
        h.write(head + "\n" + "\n".join(lines_) + "\n" + total + "\n")
print("\n%s  %d failure(s)" % ("FAILED" if fails else "OK    ", fails))
sys.exit(1 if fails else 0)
