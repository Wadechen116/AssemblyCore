#include "new_project.h"

#include <algorithm>
#include <sstream>

#include "fs.h"
#include "project.h"

namespace acide {

namespace {

// The template programs. They are the first thing a new colleague reads, so they stay short, every line is commented, and each one
// builds with no errors and no warnings (the services tests assemble all three with the default options).
std::string minimalProgram(const std::string& name) {
    return
        "; " + name + " - a minimal AssemblyCore program (Main only)\n"
        "; Writes a CSR, counts MAIN_SCRATCHPAD[0..1] from 0 up to 5 with the ALU, writes the count to a CSR and halts.\n"
        "; Try: build (F7); put a breakpoint on the line after \"loop:\" (F9), debug (F5) and step (F10) while watching\n"
        "; the State and Memory panels; then change the limit 5 and build again.\n"
        "\n"
        ".csr CTRL  = 0x010                   ; example CSR addresses: use the ones of your chip's CSR table\n"
        ".csr COUNT = 0x120\n"
        "\n"
        ".main\n"
        "start:\n"
        "    EXEC_CSR WRITE8 CTRL, 0x01                  ; one-byte CSR write (also SET8 / CLR8)\n"
        "    MOV CONST(0, 2) -> MAIN_SCRATCHPAD[0..1]    ; counter = 0 (constants go to the scratchpad first)\n"
        "    MOV CONST(1, 2) -> MAIN_SCRATCHPAD[2..3]    ; step = 1\n"
        "    MOV CONST(5, 2) -> MAIN_SCRATCHPAD[4..5]    ; limit = 5\n"
        "loop:\n"
        "    MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA\n"
        "    MOV MAIN_SCRATCHPAD[2..3] -> ALU_OPB\n"
        "    ALU ADD unsigned\n"
        "    MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[0..1]  ; counter += step\n"
        "    MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA\n"
        "    MOV MAIN_SCRATCHPAD[4..5] -> ALU_OPB\n"
        "    ALU CMP.EQ unsigned                         ; counter == limit ?\n"
        "    BR.COND ALU_CMP_TRUE, finish\n"
        "    JMP loop\n"
        "finish:\n"
        "    EXEC_CSR WRITE_SP COUNT, len=2, ptr=0       ; CSR[COUNT], CSR[COUNT+1] = MAIN_SCRATCHPAD[0..1]\n"
        "done:\n"
        "    JMP done                                    ; a branch to itself: the program has finished (Main halts)\n";
}

std::string periMainProgram(const std::string& name) {
    // (ui/templates.cpp newProgramText() returns this one too: there is a single copy of the text)
    return
        "; " + name + " - AssemblyCore project\n"
        "; Peri reads a sensor and publishes the bytes; Main picks them up from the result slot.\n"
        "\n"
        ".service SVC = 1                    ; service id shared by Main and Peri\n"
        ".devmap 0, I2C, 0x68, sensor        ; DeviceMap entry 0\n"
        "\n"
        ".main\n"
        "wait:\n"
        "    BR.COND PERI_RESULT_VALID, check\n"
        "    JMP wait\n"
        "check:\n"
        "    MOV PERI_RESULT_META[0..1] -> ALU_OPA       ; the service id\n"
        "    MOV CONST(SVC) -> MAIN_SCRATCHPAD[20..21]   ; constants go to the scratchpad first\n"
        "    MOV MAIN_SCRATCHPAD[20..21] -> ALU_OPB\n"
        "    ALU CMP.EQ unsigned\n"
        "    BR.COND ALU_CMP_TRUE, handle\n"
        "    MOV PERI_RESULT_SLOT[0..0] -> MAIN_SCRATCHPAD[31]   ; an unknown service: consume and drop\n"
        "    JMP wait\n"
        "handle:\n"
        "    MOV PERI_RESULT_SLOT[0..5] -> MAIN_SCRATCHPAD[0..5]\n"
        "    JMP wait\n"
        "\n"
        ".peri\n"
        "poll:\n"
        "    EXEC_XFER READ dev=0, len=6, ptr=0, ext=[0x10]\n"
        "    EXEC_PUB service=SVC, src=0, len=6\n"
        "    JMP poll\n";
}

std::string eventsProgram(const std::string& name) {
    return
        "; " + name + " - hardware events: .vector, a safe branch, a handler ending in BR.ERET\n"
        "; Main idles in a loop; event 0 can be dispatched only at the branch marked \"safe\". Its handler counts the\n"
        "; events in MAIN_SCRATCHPAD[10..11] and returns with BR.ERET.\n"
        "; Try: debug (F5), inject event 0 from the Debug menu a few times and watch MAIN_SCRATCHPAD[10..11] in the Memory panel.\n"
        "\n"
        ".main\n"
        ".vector 0, on_event                             ; event 0 of Main -> on_event\n"
        "start:\n"
        "    MOV CONST(0, 2) -> MAIN_SCRATCHPAD[10..11]  ; events counted = 0\n"
        "    MOV CONST(1, 2) -> MAIN_SCRATCHPAD[12..13]  ; step = 1\n"
        "idle:\n"
        "    JMP idle, safe                              ; \"safe\": a pending event may be dispatched here (only at safe branches)\n"
        "\n"
        "on_event:                                       ; a handler: after the main loop, entered only through .vector\n"
        "    MOV MAIN_SCRATCHPAD[10..11] -> ALU_OPA      ; the hardware saves nothing: use bytes the main loop does not need\n"
        "    MOV MAIN_SCRATCHPAD[12..13] -> ALU_OPB\n"
        "    ALU ADD unsigned\n"
        "    MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[10..11]  ; events counted += 1\n"
        "    BR.ERET                                     ; back to the interrupted flow\n";
}

bool endsWith(const std::string& s, const std::string& tail) {
    return s.size() >= tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0;
}

std::string trim(const std::string& s) {
    size_t b = s.find_first_not_of(" \t\r\n"), e = s.find_last_not_of(" \t\r\n");
    return b == std::string::npos ? "" : s.substr(b, e - b + 1);
}

// Markdown marks the wizard cannot show: **bold**, `code`, [text](link) -> text.
std::string plainText(const std::string& md) {
    std::string out;
    for (size_t i = 0; i < md.size();) {
        if (md.compare(i, 2, "**") == 0) { i += 2; continue; }
        if (md[i] == '`') { i++; continue; }
        if (md[i] == '[') {
            size_t close = md.find(']', i);
            if (close != std::string::npos && close + 1 < md.size() && md[close + 1] == '(') {
                size_t paren = md.find(')', close);
                if (paren != std::string::npos) { out += plainText(md.substr(i + 1, close - i - 1)); i = paren + 1; continue; }
            }
        }
        out += md[i++];
    }
    return out;
}

// At most ~maxChars characters (UTF-8 code points: the READMEs are mostly Chinese), cut at a space when there is one near the end, else
// at a character boundary.
std::string shorten(const std::string& s, size_t maxChars) {
    size_t chars = 0, cut = std::string::npos;
    for (size_t i = 0; i < s.size(); i++) {
        if (((unsigned char)s[i] & 0xC0) == 0x80) continue;          // a continuation byte
        if (chars == maxChars) { cut = i; break; }
        chars++;
    }
    if (cut == std::string::npos) return s;
    size_t sp = s.rfind(' ', cut);
    if (sp != std::string::npos && sp > cut * 2 / 3) cut = sp;
    std::string head = s.substr(0, cut);
    while (!head.empty() && (head.back() == ' ' || head.back() == ',' || head.back() == ';')) head.pop_back();
    return head + "...";
}

// The first paragraph after the first '# ' heading, as one plain line.
std::string readmeDescription(const std::string& text) {
    std::istringstream in(text);
    std::string line, para;
    bool afterHeading = false;
    while (std::getline(in, line)) {
        std::string t = trim(line);
        if (!afterHeading) { afterHeading = t.compare(0, 2, "# ") == 0; continue; }
        if (t.empty()) { if (!para.empty()) break; continue; }
        if (t[0] == '#') { if (!para.empty()) break; continue; }      // a sub-heading before any text: keep looking; after text: the paragraph ended
        if (!para.empty()) para += ' ';
        para += t;
    }
    return shorten(trim(plainText(para)), 300);
}

bool validName(const std::string& n) {
    if (n.empty() || n[0] == '.') return false;
    for (char c : n)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.')) return false;
    return true;
}

// Every file of a sample folder that a new project gets (paths relative to `root`). Build output ("out*" folders), backups (*.bak) and the
// IDE's own folder (.acide: drafts of someone else's session) are not part of the sample.
void sampleFiles(IFileSystem& fs, const std::string& root, const std::string& rel, std::vector<std::string>& out) {
    std::string dir = rel.empty() ? root : joinPath(root, rel);
    for (auto& n : fs.list(dir)) {
        std::string r = rel.empty() ? n : rel + "/" + n;
        if (fs.isDir(joinPath(dir, n))) {
            if (n.compare(0, 3, "out") == 0 || n == ".acide") continue;
            sampleFiles(fs, root, r, out);
        } else if (!endsWith(n, ".bak")) {
            out.push_back(r);
        }
    }
}

// "a/b/../c" -> "a/c" (a leading '/' is kept)
std::string normalized(const std::string& path) {
    std::vector<std::string> parts;
    size_t i = 0;
    while (i <= path.size()) {
        size_t j = path.find('/', i);
        if (j == std::string::npos) j = path.size();
        const std::string part = path.substr(i, j - i);
        if (part == "..") { if (!parts.empty() && parts.back() != "..") parts.pop_back(); else parts.push_back(part); }
        else if (!part.empty() && part != ".") parts.push_back(part);
        i = j + 1;
    }
    std::string out = !path.empty() && path[0] == '/' ? "/" : "";
    for (size_t k = 0; k < parts.size(); k++) out += (k ? "/" : "") + parts[k];
    return out;
}

// A sample may name an include folder outside its own (every sample with `include_dir = ../common` shares sample/common). The copy gets
// such a folder inside it, so the new project stands alone: original value -> {absolute source folder, its name in the copy}.
struct SharedDir {
    std::string value, source, name;
};
std::vector<SharedDir> sharedDirs(IFileSystem& fs, const std::string& sampleFolder) {
    std::vector<SharedDir> v;
    std::vector<std::string> own = fs.list(sampleFolder);
    for (const std::string& n : own) {
        if (!endsWith(n, ".acproj")) continue;
        std::string text;
        if (!fs.read(joinPath(sampleFolder, n), text)) continue;
        std::istringstream in(text);
        for (std::string line; std::getline(in, line);) {
            const size_t eq = line.find('=');
            if (eq == std::string::npos || trim(line.substr(0, eq)) != "include_dir") continue;
            const std::string val = trim(line.substr(eq + 1));
            if (val.compare(0, 3, "../") != 0) continue;
            bool known = false;
            for (const SharedDir& d : v) known |= d.value == val;
            if (known) continue;
            SharedDir d;
            d.value = val;
            d.source = normalized(joinPath(sampleFolder, val));
            d.name = baseName(d.source);
            if (std::find(own.begin(), own.end(), d.name) != own.end()) d.name += "_shared";   // the sample has a folder of that name
            if (fs.isDir(d.source)) v.push_back(d);
        }
    }
    return v;
}

// <folder> may be used when it is not there yet or is an empty folder.
bool folderUsable(IFileSystem& fs, const std::string& folder, std::string& error) {
    bool dir = fs.isDir(folder);
    if (!dir && !fs.exists(folder)) return true;                       // (a memory file system's exists() does not see the folders of files)
    if (!dir) { error = "'" + folder + "' exists and is not a folder."; return false; }
    if (!fs.list(folder).empty()) { error = "The folder '" + folder + "' exists and is not empty."; return false; }
    return true;
}

}  // namespace

std::vector<ProjectStarter> projectTemplates() {
    std::vector<ProjectStarter> v(3);
    v[0].id = "minimal";
    v[0].title = "Minimal program";
    v[0].description = "Main only: a CSR write, an ALU loop that counts to 5, the result written to a CSR, then halt.";
    v[1].id = "peri_main";
    v[1].title = "Peri and Main";
    v[1].description = "Peri reads a sensor over I2C and publishes the bytes; Main waits for the result, checks the service id and copies the data.";
    v[2].id = "events";
    v[2].title = "Hardware events";
    v[2].description = "A .vector, a main loop with a safe branch where events are dispatched, and a handler that counts events and returns with BR.ERET.";
    return v;
}

std::string templateProgramText(const std::string& id, const std::string& projectName) {
    if (id == "minimal") return minimalProgram(projectName);
    if (id == "peri_main") return periMainProgram(projectName);
    if (id == "events") return eventsProgram(projectName);
    return "";
}

std::vector<ProjectStarter> listSamples(IFileSystem& fs, const std::string& sampleDir) {
    std::vector<ProjectStarter> v;
    for (auto& folderName : fs.list(sampleDir)) {
        std::string folder = joinPath(sampleDir, folderName);
        if (!fs.isDir(folder)) continue;
        std::vector<std::string> acprojs;
        for (auto& n : fs.list(folder))
            if (endsWith(n, ".acproj") && !fs.isDir(joinPath(folder, n))) acprojs.push_back(n);
        if (acprojs.empty()) continue;                                    // e.g. sample/common: shared files, not a project
        std::string readme, description;
        if (fs.read(joinPath(folder, "README.md"), readme)) description = readmeDescription(readme);
        for (auto& a : acprojs) {
            ProjectStarter s;
            s.id = a.substr(0, a.size() - 7);
            // the README headings mix English and Chinese and are shared by the projects of one folder (07_errors): the id reads well
            s.title = s.id;
            std::replace(s.title.begin(), s.title.end(), '_', ' ');
            s.description = description;
            s.sample = true;
            s.acproj = joinPath(folder, a);
            s.folder = folder;
            v.push_back(s);
        }
    }
    std::sort(v.begin(), v.end(), [](const ProjectStarter& a, const ProjectStarter& b) { return a.id < b.id; });
    return v;
}

bool planNewProject(IFileSystem& fs, const ProjectStarter& s, const std::string& location, const std::string& name, NewProjectPlan& plan, std::string& error) {
    plan = NewProjectPlan();
    error.clear();
    if (name.empty()) { error = "Enter a project name."; return false; }
    if (!validName(name)) { error = "A project name may use only letters, digits, '_', '-' and '.', and must not start with '.'."; return false; }
    if (location.empty()) { error = "Choose the folder to create the project in."; return false; }
    std::string folder = joinPath(location, name);
    if (!folderUsable(fs, folder, error)) return false;
    plan.folder = folder;
    if (!s.sample) {
        if (templateProgramText(s.id, name).empty()) { error = "Unknown template '" + s.id + "'."; return false; }
        plan.acproj = joinPath(folder, name + ".acproj");
        plan.files = {plan.acproj, joinPath(folder, "main.asm")};
        return true;
    }
    if (s.folder.empty() || !fs.isDir(s.folder) || !fs.exists(s.acproj)) { error = "The sample '" + s.id + "' was not found."; return false; }
    plan.acproj = joinPath(folder, baseName(s.acproj));
    std::vector<std::string> rel;
    sampleFiles(fs, s.folder, "", rel);
    for (auto& r : rel) plan.files.push_back(joinPath(folder, r));
    for (const SharedDir& d : sharedDirs(fs, s.folder)) {
        std::vector<std::string> shared;
        sampleFiles(fs, d.source, "", shared);
        for (auto& r : shared) plan.files.push_back(joinPath(joinPath(folder, d.name), r));
    }
    return true;
}

bool createNewProject(IFileSystem& fs, const ProjectStarter& s, const NewProjectPlan& plan, std::string& error) {
    error.clear();
    if (plan.folder.empty()) { error = "There is no plan to create the project from."; return false; }
    if (!folderUsable(fs, plan.folder, error)) return false;           // something may have appeared there since the plan was made
    if (!fs.makeDir(plan.folder)) { error = "Cannot create the folder '" + plan.folder + "'."; return false; }
    if (!s.sample) {
        std::string name = baseName(plan.folder);
        Project p;
        p.name = name;
        p.sources = {"main.asm"};
        if (!fs.write(plan.acproj, p.serialize())) { error = "Cannot write '" + plan.acproj + "'."; return false; }
        std::string mainAsm = joinPath(plan.folder, "main.asm");
        if (!fs.write(mainAsm, templateProgramText(s.id, name))) { error = "Cannot write '" + mainAsm + "'."; return false; }
    } else {
        const std::vector<SharedDir> shared = sharedDirs(fs, s.folder);
        for (auto& f : plan.files) {
            const std::string rel = relativeTo(plan.folder, f);
            std::string src = joinPath(s.folder, rel), data;
            for (const SharedDir& d : shared)
                if (rel.compare(0, d.name.size() + 1, d.name + "/") == 0) src = joinPath(d.source, rel.substr(d.name.size() + 1));
            if (!fs.read(src, data)) { error = "Cannot read '" + src + "'."; return false; }
            if (endsWith(f, ".acproj") && !shared.empty()) {                 // include_dir = ../common -> include_dir = common
                std::istringstream in(data);
                std::string out;
                for (std::string line; std::getline(in, line);) {
                    const size_t eq = line.find('=');
                    if (eq != std::string::npos && trim(line.substr(0, eq)) == "include_dir")
                        for (const SharedDir& d : shared)
                            if (trim(line.substr(eq + 1)) == d.value) line = line.substr(0, eq + 1) + " " + d.name + (!line.empty() && line.back() == '\r' ? "\r" : "");
                    out += line + "\n";
                }
                data = out;
            }
            if (!fs.write(f, data)) { error = "Cannot write '" + f + "'."; return false; }
        }
    }
    std::string drafts = joinPath(plan.folder, ".acide/drafts");
    if (!fs.makeDir(drafts)) { error = "Cannot create the folder '" + drafts + "'."; return false; }
    return true;
}

}  // namespace acide
