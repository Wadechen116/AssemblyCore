// See project_edit.h.
#include "project_edit.h"

#include <algorithm>
#include <set>
#include <sstream>

#include "fs.h"
#include "workspace.h"

namespace acide {

bool isListGroup(ProjectGroup g) { return g == ProjectGroup::Sources || g == ProjectGroup::Blocks || g == ProjectGroup::Scenarios; }

const char* projectGroupKey(ProjectGroup g) {
    switch (g) {
    case ProjectGroup::Sources: return "source";
    case ProjectGroup::Blocks: return "blocks";
    case ProjectGroup::Scenarios: return "scenario";
    case ProjectGroup::Hardware: return "hardware";
    case ProjectGroup::SimParams: return "simparams";
    case ProjectGroup::Profile: return "profile";
    case ProjectGroup::Environment: return "environment";
    }
    return "";
}

std::vector<std::string> projectGroupExtensions(ProjectGroup g) {
    switch (g) {
    case ProjectGroup::Sources: return {".asm", ".inc"};
    case ProjectGroup::Blocks: return {".acblk"};
    case ProjectGroup::Scenarios: return {".scn"};
    case ProjectGroup::Hardware: return {".achw"};
    case ProjectGroup::SimParams: return {".simparams"};
    case ProjectGroup::Profile: return {".profile", ".ini"};   // (profiles/default.profile)
    case ProjectGroup::Environment: return {".cfg"};
    }
    return {};
}

namespace {

std::vector<std::string>* listOf(Project& p, ProjectGroup g) {
    if (g == ProjectGroup::Sources) return &p.sources;
    if (g == ProjectGroup::Blocks) return &p.blocks;
    if (g == ProjectGroup::Scenarios) return &p.scenarios;
    return nullptr;
}

std::string* oneOf(Project& p, ProjectGroup g) {
    if (g == ProjectGroup::Hardware) return &p.hardware;
    if (g == ProjectGroup::SimParams) return &p.simParams;
    if (g == ProjectGroup::Profile) return &p.profile;
    if (g == ProjectGroup::Environment) return &p.environment;
    return nullptr;
}

std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

bool hasExt(const std::string& f, const char* e) {
    const size_t n = std::char_traits<char>::length(e);
    return f.size() >= n && f.compare(f.size() - n, n, e) == 0;
}

}  // namespace

std::vector<std::string> projectGroupFiles(const Project& p, ProjectGroup g) {
    Project& q = const_cast<Project&>(p);
    if (std::vector<std::string>* v = listOf(q, g)) return *v;
    std::string* one = oneOf(q, g);
    return one && !one->empty() ? std::vector<std::string>{*one} : std::vector<std::string>{};
}

int addProjectFiles(Project& p, ProjectGroup g, const std::vector<std::string>& files, std::vector<std::string>* skipped) {
    int added = 0;
    if (std::vector<std::string>* v = listOf(p, g)) {
        for (const std::string& f : files) {
            const bool have = std::any_of(v->begin(), v->end(), [&](const std::string& x) { return p.absolute(x) == f; });
            if (have) { if (skipped) skipped->push_back(f); continue; }
            v->push_back(relativeTo(p.baseDir(), f));
            added++;
        }
        return added;
    }
    std::string* one = oneOf(p, g);
    if (!one || files.empty()) return 0;
    if (!one->empty() && p.absolute(*one) == files[0]) { if (skipped) skipped->push_back(files[0]); return 0; }
    *one = relativeTo(p.baseDir(), files[0]);
    return 1;
}

bool removeProjectFile(Project& p, ProjectGroup g, const std::string& file) {
    if (std::vector<std::string>* v = listOf(p, g)) {
        auto it = std::find_if(v->begin(), v->end(), [&](const std::string& x) { return p.absolute(x) == file; });
        if (it == v->end()) return false;
        v->erase(it);
        return true;
    }
    std::string* one = oneOf(p, g);
    if (!one || one->empty() || p.absolute(*one) != file) return false;
    one->clear();
    return true;
}

bool moveProjectSource(Project& p, int from, int to) {
    const int n = (int)p.sources.size();
    if (from < 0 || from >= n || to < 0 || to >= n || from == to) return false;
    std::string f = p.sources[(size_t)from];
    p.sources.erase(p.sources.begin() + from);
    p.sources.insert(p.sources.begin() + to, f);
    return true;
}

std::vector<IncludeUse> includeUses(Workspace& ws, const std::string& name) {
    const Project& p = ws.project();
    std::set<std::string> files;
    for (const std::string& s : p.sources) files.insert(p.absolute(s));
    for (const std::string& o : ws.openPaths()) files.insert(o);
    std::vector<std::string> dirs{p.baseDir()};
    for (const std::string& d : p.includeDirs) dirs.push_back(p.absolute(d));
    std::shared_ptr<IFileSystem> fs = ws.fileSystem();
    for (const std::string& d : dirs)
        for (const std::string& n : fs->list(d))
            if (hasExt(n, ".asm") || hasExt(n, ".inc")) files.insert(joinPath(d, n));
    std::vector<IncludeUse> out;
    for (const std::string& f : files) {
        std::string text;
        if (const Document* doc = ws.find(f)) text = doc->text;
        else if (!fs->read(f, text)) continue;
        std::istringstream in(text);
        std::string line;
        int no = 0;
        while (std::getline(in, line)) {
            no++;
            const std::string t = trim(line);
            if (t.compare(0, 8, ".include") != 0) continue;
            const size_t a = t.find('"'), b = a == std::string::npos ? a : t.find('"', a + 1);
            if (b == std::string::npos) continue;
            const std::string inc = t.substr(a + 1, b - a - 1);
            if (baseName(inc) != name) continue;
            IncludeUse u;
            u.file = f;
            u.line = no;
            u.text = t;
            out.push_back(u);
        }
    }
    return out;
}

}  // namespace acide
