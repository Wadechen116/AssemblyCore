// Upgrading v24 source to v31: see asmcore/upgrade.h and docs/V24_UPGRADE.md (the rules U01..U06 are explained there).
#include "asmcore/upgrade.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>
#include <sstream>

#include "util.h"

namespace asmcore {

namespace {

const int kBytes = 32;                     // MAIN_CSR_DATA_BUF and MAIN_SCRATCHPAD are 32 bytes each

std::string up(std::string s) {
    for (char& c : s) c = (char)std::toupper((unsigned char)c);
    return s;
}
bool identChar(char c) { return std::isalnum((unsigned char)c) || c == '_'; }

enum class Reg { None, CsrBuf, Scratch };

// A reference REGION[a..b] / REGION[a] in a line: where it is and what it covers.
struct Ref {
    Reg reg = Reg::None;
    size_t pos = 0, end = 0;               // [pos, end) in the line: from the region name to the closing bracket
    std::string inner;                     // the text between the brackets
    bool single = false;                   // REGION[a]
    bool ok = false;                       // evaluated
    int from = 0, to = -1;
};

struct Line {
    std::string raw;
    std::string code;                      // raw without the comment
    bool main = false;                     // in a .main part
    size_t opPos = std::string::npos;      // where the mnemonic starts (after any labels)
    std::string op;                        // upper case
    std::vector<Ref> refs;
};

struct File {
    std::string name;
    std::vector<Line> lines;
};

class Upgrader {
public:
    Upgrader(const IncludeResolver& r, const Profile& p, const std::string& stamp) : resolver_(r), profile_(p), stamp_(stamp) {}

    UpgradeResult run(const std::vector<Source>& sources) {
        for (const Source& s : sources) read(s);
        for (File& f : files_) structure(f);
        for (int pass = 0; pass < 2; pass++)                    // .equ may be defined in an include read after the file that uses it
            for (File& f : files_)
                for (Line& ln : f.lines) if (ln.opPos != std::string::npos) defineEqu(ln.code.substr(ln.opPos));
        for (File& f : files_) scan(f);
        classify();
        allocate();
        for (File& f : files_) rewrite(f);
        return std::move(res_);
    }

private:
    const IncludeResolver& resolver_;
    const Profile& profile_;
    std::string stamp_;
    std::vector<File> files_;
    std::set<std::string> seen_;
    std::map<std::string, int64_t> equ_;
    UpgradeResult res_;

    // what the whole project does with the bytes
    bool movWrites_[kBytes] = {};          // a MOV writes csrbuf[b] (v24)
    bool readWrites_[kBytes] = {};         // READ8 / READ_BUF / .assume put csrbuf[b] there
    bool wbReads_[kBytes] = {};            // WRITE_BUF sends csrbuf[b]
    bool spUsed_[kBytes] = {};             // the program uses scratchpad[b] itself
    bool spUnknown_ = false;               // a scratchpad range could not be evaluated: what is free is not certain
    bool usesCall_ = false;
    int moveTo_[kBytes];                   // csrbuf[b] -> scratchpad[moveTo_[b]] (-1: stays / no room)
    std::map<std::pair<int, int>, int> copies_;   // a WRITE_BUF range of READ bytes -> where its copy goes in the scratchpad (-1: no room)
    bool spTaken_[kBytes] = {};

    void problem(const std::string& s) { res_.problems.push_back(s); }

    void read(const Source& s) {
        if (!seen_.insert(s.name).second) return;
        File f;
        f.name = s.name;
        std::istringstream in(s.text);
        std::string l;
        bool main = false;
        std::vector<std::pair<std::string, std::string>> includes;
        while (std::getline(in, l)) {
            if (!l.empty() && l.back() == '\r') l.pop_back();
            Line ln;
            ln.raw = l;
            ln.code = stripComment(l);
            const std::string t = up(trim(ln.code));
            if (t == ".MAIN" || t.compare(0, 6, ".MAIN ") == 0) main = true;
            else if (t == ".PERI" || t.compare(0, 6, ".PERI ") == 0) main = false;
            ln.main = main;
            f.lines.push_back(ln);
            if (t.compare(0, 8, ".INCLUDE") == 0) {
                const size_t q = ln.code.find('"'), q2 = q == std::string::npos ? q : ln.code.find('"', q + 1);
                if (q2 != std::string::npos) includes.push_back({s.name, ln.code.substr(q + 1, q2 - q - 1)});
            }
            if (t == ".END") break;
        }
        // keep the text after .end too, so nothing is lost when the file is written back
        while (std::getline(in, l)) {
            if (!l.empty() && l.back() == '\r') l.pop_back();
            Line ln;
            ln.raw = l;
            f.lines.push_back(ln);
        }
        files_.push_back(std::move(f));
        for (auto& inc : includes) {
            Source s2;
            if (resolver_ && resolver_(inc.first, inc.second, s2)) read(s2);
            else problem("cannot read '" + inc.second + "' (included by " + inc.first + "): the bytes it uses were not taken into account");
        }
    }

    bool eval(const std::string& text, int& out) {
        int64_t v = 0;
        std::string err;
        auto lookup = [this](const std::string& n, int64_t& x) {
            auto it = equ_.find(n);
            if (it == equ_.end()) return false;
            x = it->second;
            return true;
        };
        if (!evalExpr(trim(text), lookup, v, err)) return false;
        out = (int)v;
        return true;
    }

    void defineEqu(const std::string& code) {
        std::string t = trim(code);
        // skip labels
        std::string name, expr;
        const std::string u = up(t);
        if (u.compare(0, 4, ".EQU") == 0 && (t.size() == 4 || std::isspace((unsigned char)t[4]))) {
            std::string r = trim(t.substr(4));
            size_t i = 0;
            while (i < r.size() && identChar(r[i])) i++;
            name = r.substr(0, i);
            std::string rest = trim(r.substr(i));
            if (!rest.empty() && (rest[0] == '=' || rest[0] == ',')) expr = rest.substr(1);
        } else {
            std::istringstream ts(t);
            std::string a, b;
            ts >> a >> b;
            if (up(b) == "EQU" && !a.empty()) { name = a; expr = t.substr(t.find(b, a.size()) + b.size()); }
        }
        int v = 0;
        if (!name.empty() && !expr.empty() && eval(expr, v)) equ_[name] = v;
    }

    // REGION[...] references to the csrbuf and the scratchpad in `code`
    void findRefs(Line& ln) {
        static const std::vector<std::pair<std::string, Reg>> names = {
            {"MAIN_CSR_DATA_BUF", Reg::CsrBuf}, {"CSR_DATA_BUF", Reg::CsrBuf}, {"CSRBUF", Reg::CsrBuf},
            {"MAIN_SCRATCHPAD", Reg::Scratch}, {"SCRATCHPAD", Reg::Scratch}, {"SCRATCH", Reg::Scratch}};
        const std::string u = up(ln.code);
        size_t i = 0;
        while (i < u.size()) {
            if (!(std::isalpha((unsigned char)u[i]) || u[i] == '_') || (i > 0 && identChar(u[i - 1]))) { i++; continue; }
            size_t j = i;
            while (j < u.size() && identChar(u[j])) j++;
            const std::string word = u.substr(i, j - i);
            Reg reg = Reg::None;
            for (auto& n : names) if (word == n.first) reg = n.second;
            size_t k = j;
            while (k < u.size() && (u[k] == ' ' || u[k] == '\t')) k++;
            if (reg != Reg::None && k < u.size() && u[k] == '[') {
                const size_t close = u.find(']', k);
                if (close != std::string::npos) {
                    Ref r;
                    r.reg = reg;
                    r.pos = i;
                    r.end = close + 1;
                    r.inner = ln.code.substr(k + 1, close - k - 1);
                    const size_t dots = r.inner.find("..");
                    int a = 0, b = 0;
                    if (dots == std::string::npos) { r.single = true; r.ok = eval(r.inner, a); b = a; }
                    else r.ok = eval(r.inner.substr(0, dots), a) && eval(r.inner.substr(dots + 2), b);
                    if (r.ok && (a < 0 || b < a || b >= kBytes)) r.ok = false;
                    r.from = a;
                    r.to = b;
                    ln.refs.push_back(r);
                    i = close + 1;
                    continue;
                }
            }
            i = j;
        }
    }

    // the "name = expr" operand of EXEC_CSR (len=, ptr=): its text span in the line
    static bool namedArg(const std::string& code, const std::string& key, size_t& b, size_t& e) {
        const std::string u = up(code);
        size_t i = 0;
        while ((i = u.find(key, i)) != std::string::npos) {
            if (i > 0 && identChar(u[i - 1])) { i++; continue; }
            size_t j = i + key.size();
            while (j < u.size() && (u[j] == ' ' || u[j] == '\t')) j++;
            if (j < u.size() && u[j] == '=') {
                j++;
                while (j < u.size() && (u[j] == ' ' || u[j] == '\t')) j++;
                size_t k = j;
                while (k < u.size() && u[k] != ',') k++;
                while (k > j && std::isspace((unsigned char)u[k - 1])) k--;
                b = j;
                e = k;
                return true;
            }
            i++;
        }
        return false;
    }

    std::string subop(const Line& ln) const {
        if (ln.op != "EXEC_CSR") return "";
        size_t i = ln.opPos + 8;
        while (i < ln.code.size() && std::isspace((unsigned char)ln.code[i])) i++;
        size_t j = i;
        while (j < ln.code.size() && identChar(ln.code[j])) j++;
        return up(ln.code.substr(i, j - i));
    }

    bool wbRange(const Line& ln, int& from, int& to) {
        size_t lb = 0, le = 0, pb = 0, pe = 0;
        int len = 0, ptr = 0;
        if (!namedArg(ln.code, "LEN", lb, le) || !namedArg(ln.code, "PTR", pb, pe)) return false;
        if (!eval(ln.code.substr(lb, le - lb), len) || !eval(ln.code.substr(pb, pe - pb), ptr) || len < 1 || ptr < 0 || ptr + len > kBytes) return false;
        from = ptr;
        to = ptr + len - 1;
        return true;
    }

    void structure(File& f) {
        for (Line& ln : f.lines) {
            // labels
            size_t start = ln.code.find_first_not_of(" \t");
            if (start == std::string::npos) continue;
            size_t p = start;
            for (;;) {
                size_t i = p;
                if (i >= ln.code.size() || !(std::isalpha((unsigned char)ln.code[i]) || ln.code[i] == '_')) break;
                while (i < ln.code.size() && identChar(ln.code[i])) i++;
                size_t j = i;
                while (j < ln.code.size() && (ln.code[j] == ' ' || ln.code[j] == '\t')) j++;
                if (j < ln.code.size() && ln.code[j] == ':' && !(j + 1 < ln.code.size() && ln.code[j + 1] == ':')) {
                    size_t nb = ln.code.find_first_not_of(" \t", j + 1);
                    if (nb == std::string::npos) { p = ln.code.size(); break; }
                    p = nb;
                } else break;
            }
            if (p >= ln.code.size()) continue;
            ln.opPos = p;
            size_t e = p;
            while (e < ln.code.size() && !std::isspace((unsigned char)ln.code[e])) e++;
            ln.op = up(ln.code.substr(p, e - p));
        }
    }

    void scan(File& f) {
        for (Line& ln : f.lines) {
            if (ln.opPos == std::string::npos) continue;
            if (ln.op == "CALL") usesCall_ = true;
            findRefs(ln);
            const bool assume = ln.op == ".ASSUME";
            if (!ln.main && !assume) continue;
            const size_t p = ln.opPos;
            for (const Ref& r : ln.refs) {
                if (r.reg == Reg::Scratch) {
                    if (!r.ok) { spUnknown_ = true; continue; }
                    for (int b = r.from; b <= r.to; b++) spUsed_[b] = true;
                }
            }
            if (ln.op == "MOV") {
                const size_t arrow = ln.code.find("->", p);
                for (const Ref& r : ln.refs)
                    if (r.reg == Reg::CsrBuf && r.ok && arrow != std::string::npos && r.pos > arrow)
                        for (int b = r.from; b <= r.to; b++) movWrites_[b] = true;
            } else if (assume) {
                for (const Ref& r : ln.refs)
                    if (r.reg == Reg::CsrBuf && r.ok) for (int b = r.from; b <= r.to; b++) readWrites_[b] = true;
            } else if (ln.op == "EXEC_CSR") {
                const std::string s = subop(ln);
                int a = 0, b = 0;
                if (s == "READ8") {
                    for (const Ref& r : ln.refs) if (r.reg == Reg::CsrBuf && r.ok) for (int x = r.from; x <= r.to; x++) readWrites_[x] = true;
                } else if (s == "READ_BUF" && wbRange(ln, a, b)) {
                    for (int x = a; x <= b; x++) readWrites_[x] = true;
                } else if (s == "WRITE_BUF" && wbRange(ln, a, b)) {
                    for (int x = a; x <= b; x++) wbReads_[x] = true;
                } else if (s == "WRITE_SP" && wbRange(ln, a, b)) {
                    for (int x = a; x <= b; x++) spUsed_[x] = true;
                }
            }
        }
    }

    bool moved(int b) const { return movWrites_[b] || (wbReads_[b] && !readWrites_[b]); }

    void classify() {
        for (int b = 0; b < kBytes; b++) moveTo_[b] = -1;
        if (usesCall_) {                                       // SoftRet's own scratchpad bytes (ASM_SYNTAX 6)
            for (int b = std::max(0, profile_.retSlotBase); b < kBytes; b++) spUsed_[b] = true;
            for (int b = profile_.retStageBase; b <= profile_.retStageBase + 1 && b < kBytes; b++) if (b >= 0) spUsed_[b] = true;
        }
        for (int b = 0; b < kBytes; b++) spTaken_[b] = spUsed_[b];
    }

    // a free run of `n` scratchpad bytes: at `prefer` if it is free, else the lowest; -1 when there is none
    int take(int prefer, int n) {
        auto freeAt = [&](int s) {
            if (s < 0 || s + n > kBytes) return false;
            for (int i = 0; i < n; i++) if (spTaken_[s + i]) return false;
            return true;
        };
        int at = freeAt(prefer) ? prefer : -1;
        for (int s = 0; at < 0 && s + n <= kBytes; s++) if (freeAt(s)) at = s;
        if (at >= 0) for (int i = 0; i < n; i++) spTaken_[at + i] = true;
        return at;
    }

    void allocate() {
        for (int b = 0; b < kBytes;) {
            if (!moved(b)) { b++; continue; }
            int e = b;
            while (e + 1 < kBytes && moved(e + 1)) e++;
            const int at = take(b, e - b + 1);
            UpgradeMove m;
            m.csrFrom = b;
            m.csrTo = e;
            m.spFrom = at;
            if (at >= 0) for (int x = b; x <= e; x++) moveTo_[x] = at + (x - b);
            res_.moves.push_back(m);
            b = e + 1;
        }
        // the WRITE_BUF ranges of bytes only a READ wrote: a copy each (U04)
        for (File& f : files_)
            for (Line& ln : f.lines) {
                int a = 0, b = 0;
                if (!ln.main || ln.op != "EXEC_CSR" || subop(ln) != "WRITE_BUF" || !wbRange(ln, a, b)) continue;
                bool allRead = true;
                for (int x = a; x <= b; x++) allRead &= readWrites_[x] && !movWrites_[x];
                if (!allRead || copies_.count({a, b})) continue;
                const int at = take(a, b - a + 1);
                copies_[{a, b}] = at;
                UpgradeMove m;
                m.csrFrom = a;
                m.csrTo = b;
                m.spFrom = at;
                m.copy = true;
                res_.moves.push_back(m);
            }
    }

    // words of `t` in lines of at most `width` characters
    static std::vector<std::string> wrap(const std::string& t, size_t width) {
        std::vector<std::string> out;
        std::istringstream in(t);
        std::string w, cur;
        while (in >> w) {
            if (!cur.empty() && cur.size() + 1 + w.size() > width) { out.push_back(cur); cur.clear(); }
            cur += (cur.empty() ? "" : " ") + w;
        }
        if (!cur.empty()) out.push_back(cur);
        return out;
    }

    static std::string rng(int a, int b) { return a == b ? std::to_string(a) : std::to_string(a) + ".." + std::to_string(b); }
    static std::string sp(int a, int b) { return "MAIN_SCRATCHPAD[" + rng(a, b) + "]"; }
    static std::string cb(int a, int b) { return "MAIN_CSR_DATA_BUF[" + rng(a, b) + "]"; }

    // where csrbuf[a..b] went: true with the scratchpad start when every byte moved, in one piece
    bool mapped(int a, int b, int& to) const {
        if (moveTo_[a] < 0) return false;
        for (int x = a; x <= b; x++) if (moveTo_[x] != moveTo_[a] + (x - a)) return false;
        to = moveTo_[a];
        return true;
    }

    std::string confirmFree(int s, int e) const {
        std::string t = "CONFIRM that nothing outside these files (another project file, a boot sequence, an event handler in another file) uses " + sp(s, e) + ".";
        if (spUnknown_) t += " Some scratchpad ranges in the project could not be evaluated, so they were not taken into account.";
        return t;
    }

    struct Edit {
        std::string level, rule, text;
    };

    void rewrite(File& f) {
        UpgradedFile out;
        out.name = f.name;
        std::vector<std::string> lines;
        struct PendingMark { size_t lineIndex; int originalLine; Edit e; std::string original; };
        std::vector<PendingMark> marks;
        int no = 0;
        for (Line& ln : f.lines) {
            no++;
            std::vector<Edit> edits;
            std::vector<std::string> before;        // instructions inserted before this line
            std::string code = ln.code;
            const std::string comment = ln.raw.substr(ln.code.size());
            if (ln.main && ln.op == "MOV") rewriteMov(ln, code, edits);
            else if (ln.main && ln.op == "EXEC_CSR" && subop(ln) == "WRITE_BUF") rewriteWriteBuf(ln, code, edits, before);
            if (edits.empty()) { lines.push_back(ln.raw); continue; }
            const std::string indent = ln.raw.substr(0, ln.raw.find_first_not_of(" \t") == std::string::npos ? 0 : ln.raw.find_first_not_of(" \t"));
            const std::string orig = trim(ln.raw);
            for (const Edit& e : edits) {
                const std::string tag = "; [V31-" + e.level + " " + e.rule + "] ";
                bool first = true;
                for (const std::string& part : wrap(e.text, 110)) {
                    lines.push_back(indent + (first ? tag : ";" + std::string(tag.size() - 1, ' ')) + part);
                    first = false;
                }
                marks.push_back({0, no, e, orig});
            }
            lines.push_back(indent + ";     v24 was: " + orig);
            for (const std::string& b : before) lines.push_back(indent + b);
            lines.push_back(code + comment);
            for (size_t i = marks.size(); i-- > 0 && marks[i].originalLine == no;) marks[i].lineIndex = lines.size();
        }
        out.changed = !marks.empty();
        if (!out.changed) {
            out.text = joinAll(f, lines);
            res_.files.push_back(out);
            return;
        }
        std::vector<std::string> head = header();
        for (PendingMark& m : marks) {
            UpgradeMark um;
            um.file = f.name;
            um.line = (int)(m.lineIndex + head.size());
            um.originalLine = m.originalLine;
            um.level = m.e.level;
            um.rule = m.e.rule;
            um.text = m.e.text;
            um.original = m.original;
            res_.marks.push_back(um);
        }
        head.insert(head.end(), lines.begin(), lines.end());
        out.text = joinAll(f, head);
        res_.files.push_back(out);
    }

    std::string joinAll(const File&, const std::vector<std::string>& lines) const {
        std::string t;
        for (const std::string& l : lines) t += l + "\n";
        return t;
    }

    std::vector<std::string> header() const {
        std::vector<std::string> h;
        const std::string bar = "; " + std::string(100, '=');
        h.push_back(bar);
        h.push_back("; UPGRADED FROM SPEC v24 TO v31 by AssemblyCore (asmc --upgrade-v24 / IDE: Tools > Upgrade from Spec v24)" + (stamp_.empty() ? std::string() : ", " + stamp_));
        h.push_back("; What the marks mean:");
        h.push_back(";   [V31-AUTO  Uxx]  converted mechanically (same offsets, nothing else uses them): a glance is enough");
        h.push_back(";   [V31-CHECK Uxx]  converted, but the tool made a choice: CONFIRM what the mark says, then delete the mark");
        h.push_back(";   [V31-TODO  Uxx]  NOT converted: change the line by hand - this file does not assemble until then");
        h.push_back(";   Each mark is followed by 'v24 was:' and the original line. Search for \"V31-\" to find every mark.");
        h.push_back(";   The rules Uxx are in docs/V24_UPGRADE.md. They follow spec v24/v31 as far as they are clear today.");
        bool any = false;
        for (const UpgradeMove& m : res_.moves) {
            if (!any) h.push_back("; csrbuf bytes the project keeps in the scratchpad from now on (v31: MOV cannot write MAIN_CSR_DATA_BUF):");
            any = true;
            std::string t = ";   " + cb(m.csrFrom, m.csrTo) + "  ->  ";
            t += m.spFrom < 0 ? std::string("NO ROOM in MAIN_SCRATCHPAD (lines using it are marked TODO)") : sp(m.spFrom, m.spFrom + (m.csrTo - m.csrFrom));
            if (m.copy) t += "   (a copy made before WRITE_SP; the csrbuf bytes stay where READ puts them)";
            else if (m.spFrom == m.csrFrom) t += "   (same offsets)";
            h.push_back(t);
        }
        h.push_back(bar);
        return h;
    }

    void rewriteMov(const Line& ln, std::string& code, std::vector<Edit>& edits) {
        const size_t arrow = ln.code.find("->", ln.opPos);
        if (arrow == std::string::npos) return;
        // work from the right so earlier positions stay valid
        std::vector<Ref> refs = ln.refs;
        std::sort(refs.begin(), refs.end(), [](const Ref& a, const Ref& b) { return a.pos > b.pos; });
        for (const Ref& r : refs) {
            if (r.reg != Reg::CsrBuf) continue;
            const bool dst = r.pos > arrow;
            const std::string was = ln.code.substr(r.pos, r.end - r.pos);
            if (!r.ok) {
                edits.push_back({"TODO", "U06", "the range of " + was + " could not be evaluated, so the tool cannot tell where it went. "
                                 + std::string(dst ? "v31: a MOV cannot write MAIN_CSR_DATA_BUF - write it to MAIN_SCRATCHPAD instead and change every read of these bytes."
                                                   : "If a MOV wrote these bytes in v24, read them from where they now are in MAIN_SCRATCHPAD.")});
                continue;
            }
            int to = 0;
            const bool isMapped = mapped(r.from, r.to, to);
            if (dst) {
                if (!isMapped) {
                    edits.push_back({"TODO", "U06", "v31 5.1: a MOV cannot write MAIN_CSR_DATA_BUF, and no free MAIN_SCRATCHPAD bytes were left for " + cb(r.from, r.to)
                                     + ". Free some scratchpad bytes, write the value there, and change the reads of these bytes."});
                    continue;
                }
                code.replace(r.pos, r.end - r.pos, replacement(r, to));
                if (to == r.from) edits.push_back({"AUTO", "U01", "v31 5.1: a MOV cannot write MAIN_CSR_DATA_BUF; the value now goes to " + sp(to, to + r.to - r.from) + " (same offsets, not used elsewhere in these files)."});
                else edits.push_back({"CHECK", "U01", "v31 5.1: a MOV cannot write MAIN_CSR_DATA_BUF; the value now goes to " + sp(to, to + r.to - r.from) + " - a position the tool picked ("
                                      + sp(r.from, r.to) + " is in use). " + confirmFree(to, to + r.to - r.from)});
                if (readWrites_[r.from] || readWrites_[r.to]) edits.push_back({"CHECK", "U05", cb(r.from, r.to) + " is also filled by EXEC_CSR READ8/READ_BUF (or .assume) elsewhere. "
                                                                               "CONFIRM that each later read of these bytes reads the right place: what this MOV wrote is now in the scratchpad, what READ writes stays in the csrbuf."});
            } else {
                bool anyMov = false, anyRead = false, allMov = true;
                for (int b = r.from; b <= r.to; b++) { anyMov |= movWrites_[b]; anyRead |= readWrites_[b]; allMov &= moved(b) && !readWrites_[b]; }
                if (!anyMov) continue;                                 // data a READ put there: v31 reads it the same way
                if (allMov && isMapped) {
                    code.replace(r.pos, r.end - r.pos, replacement(r, to));
                    if (to == r.from) edits.push_back({"AUTO", "U03", "these bytes were written by a MOV, so they are now in " + sp(to, to + r.to - r.from) + " (same offsets)."});
                    else edits.push_back({"CHECK", "U03", "these bytes were written by a MOV, so they are now read from " + sp(to, to + r.to - r.from) + " (moved from " + cb(r.from, r.to) + "). " + confirmFree(to, to + r.to - r.from)});
                } else if (!anyRead && !isMapped) {
                    edits.push_back({"TODO", "U06", cb(r.from, r.to) + " was written by a MOV, but there was no room for it in MAIN_SCRATCHPAD (or it spans bytes that went to different places). Read it from where its MOV now writes it."});
                } else {
                    std::string where = isMapped ? sp(to, to + r.to - r.from) : std::string("MAIN_SCRATCHPAD (see the table at the top)");
                    edits.push_back({"CHECK", "U05", "left reading " + cb(r.from, r.to) + ": these bytes are written by a MOV (now in " + where + ") AND by EXEC_CSR READ8/READ_BUF. "
                                     "CONFIRM which one this line wants: keep it for the READ value, or change it to " + where + " for the MOV value."});
                }
            }
        }
    }

    static std::string replacement(const Ref& r, int to) {
        if (to == r.from) return "MAIN_SCRATCHPAD[" + r.inner + "]";        // the same offsets: keep the expression as written
        return r.single ? "MAIN_SCRATCHPAD[" + std::to_string(to) + "]" : "MAIN_SCRATCHPAD[" + rng(to, to + r.to - r.from) + "]";
    }

    void rewriteWriteBuf(const Line& ln, std::string& code, std::vector<Edit>& edits, std::vector<std::string>& before) {
        int a = 0, b = 0;
        if (!wbRange(ln, a, b)) {
            edits.push_back({"TODO", "U06", "len= / ptr= of this WRITE_BUF could not be evaluated. v31 4.3: WRITE_BUF is now WRITE_SP and sends MAIN_SCRATCHPAD[ptr..ptr+len-1]: "
                             "put the data in the scratchpad and write 'EXEC_CSR WRITE_SP csr, len=N, ptr=P'."});
            return;
        }
        size_t pb = 0, pe = 0;
        namedArg(ln.code, "PTR", pb, pe);
        const size_t w = up(ln.code).find("WRITE_BUF", ln.opPos);
        auto apply = [&](int newPtr) {
            std::string c = ln.code;
            if (newPtr != a) c.replace(pb, pe - pb, std::to_string(newPtr));
            c.replace(w, 9, "WRITE_SP");
            code = c;
        };
        bool allMoved = true, allRead = true, anyBoth = false, anyUnwritten = false;
        for (int x = a; x <= b; x++) {
            allMoved &= moved(x);
            allRead &= readWrites_[x] && !movWrites_[x];
            anyBoth |= readWrites_[x] && movWrites_[x];
            anyUnwritten |= !readWrites_[x] && !movWrites_[x];
        }
        int to = 0;
        if (allMoved && mapped(a, b, to)) {
            apply(to);
            const std::string range = sp(to, to + b - a);
            if (anyBoth) {
                edits.push_back({"CHECK", "U02", "v31 4.3: WRITE_BUF is now WRITE_SP and sends " + range + ". Some of these bytes are written by a MOV (now in the scratchpad) AND by EXEC_CSR READ8/READ_BUF: "
                                 "the tool assumed this write sends what the MOV prepared. CONFIRM; if it should send what READ put in the csrbuf, add 'MOV " + cb(a, b) + " -> " + range + "' before it."});
            } else if (to == a && !anyUnwritten) {
                edits.push_back({"AUTO", "U02", "v31 4.3: WRITE_BUF is now WRITE_SP and sends " + range + " (the bytes its MOVs now write there; same offsets)."});
            } else {
                std::string t = "v31 4.3: WRITE_BUF is now WRITE_SP and sends " + range + (to == a ? std::string(" (same offsets).") : " (moved from " + cb(a, b) + "). ");
                if (anyUnwritten) t += " Nothing in these files writes some of " + cb(a, b) + " (set elsewhere?): CONFIRM they are now set in " + range + ". ";
                if (to != a) t += confirmFree(to, to + b - a);
                edits.push_back({"CHECK", "U02", trim(t)});
            }
            return;
        }
        if (allRead) {
            auto it = copies_.find({a, b});
            if (it != copies_.end() && it->second >= 0) {
                const int c = it->second;
                before.push_back("MOV " + cb(a, b) + " -> " + sp(c, c + b - a) + "   ; ADDED by the v24 upgrade (U04)");
                apply(c);
                edits.push_back({"CHECK", "U04", "v31 4.3: WRITE_SP sends the scratchpad, but these bytes come from EXEC_CSR READ8/READ_BUF (they stay in the csrbuf). The tool ADDED "
                                 "'MOV " + cb(a, b) + " -> " + sp(c, c + b - a) + "' before it (one more instruction: size and timing change). " + confirmFree(c, c + b - a)});
                return;
            }
        }
        edits.push_back({"TODO", "U06", "v31 4.3: WRITE_BUF is now WRITE_SP and sends MAIN_SCRATCHPAD[ptr..ptr+len-1], but " + cb(a, b)
                         + (allRead || allMoved ? std::string(" has no room in MAIN_SCRATCHPAD.") : std::string(" mixes bytes that went to different places."))
                         + " Put the bytes to send together in the scratchpad and write 'EXEC_CSR WRITE_SP csr, len=" + std::to_string(b - a + 1) + ", ptr=P'."});
    }
};

}  // namespace

int UpgradeResult::count(const std::string& level) const {
    int n = 0;
    for (const UpgradeMark& m : marks) n += m.level == level;
    return n;
}

std::string UpgradeResult::report(const std::string& title) const {
    std::ostringstream o;
    o << title << "\n\n";
    if (marks.empty()) o << "Nothing to upgrade: no MOV writes MAIN_CSR_DATA_BUF and no EXEC_CSR WRITE_BUF was found.\n";
    else o << "Marks: " << count("AUTO") << " AUTO (a glance is enough), " << count("CHECK") << " CHECK (confirm, then delete the mark), " << count("TODO")
           << " TODO (not converted - fix by hand; the file does not assemble until then).\nRules U01..U06: docs/V24_UPGRADE.md.\n";
    if (!moves.empty()) {
        o << "\ncsrbuf bytes moved to the scratchpad:\n";
        for (const UpgradeMove& m : moves) {
            o << "  MAIN_CSR_DATA_BUF[" << m.csrFrom << ".." << m.csrTo << "] -> ";
            if (m.spFrom < 0) o << "no room";
            else o << "MAIN_SCRATCHPAD[" << m.spFrom << ".." << m.spFrom + (m.csrTo - m.csrFrom) << "]";
            if (m.copy) o << "  (copy before WRITE_SP)";
            o << "\n";
        }
    }
    for (const UpgradedFile& f : files) {
        bool head = false;
        for (const UpgradeMark& m : marks) {
            if (m.file != f.name) continue;
            if (!head) o << "\n" << f.name << "   (line = in the upgraded file; was = in the original)\n";
            head = true;
            o << "  line " << m.line << " (was " << m.originalLine << ")  [V31-" << m.level << " " << m.rule << "]  " << m.text << "\n      v24 was: " << m.original << "\n";
        }
    }
    if (!problems.empty()) {
        o << "\nProblems:\n";
        for (const std::string& p : problems) o << "  " << p << "\n";
    }
    return o.str();
}

UpgradeResult upgradeV24(const std::vector<Source>& sources, const IncludeResolver& resolver, const Profile& profile, const std::string& stamp) {
    Upgrader u(resolver, profile, stamp);
    return u.run(sources);
}

}  // namespace asmcore
