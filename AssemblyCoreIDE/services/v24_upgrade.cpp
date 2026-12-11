// See v24_upgrade.h.
#include "v24_upgrade.h"

#include <map>

#include "fs.h"
#include "project_edit.h"
#include "workspace.h"

namespace acide {

std::string defaultUpgradeDir(const Workspace& ws) {
    std::string base = ws.project().baseDir();
    while (!base.empty() && base.back() == '/') base.pop_back();
    return base.empty() ? std::string() : base + "_v31";
}

bool upgradeProjectFromV24(Workspace& ws, const std::string& outDirIn, const std::string& stamp, ProjectUpgrade& out, std::string& error) {
    const Project& p = ws.project();
    if (p.file.empty()) { error = "save the project first"; return false; }
    std::string outDir = outDirIn;
    while (outDir.size() > 1 && outDir.back() == '/') outDir.pop_back();
    std::string base = p.baseDir();
    while (base.size() > 1 && base.back() == '/') base.pop_back();
    if (outDir.empty() || outDir == base) { error = "choose another folder than the project's: the original project stays as it is"; return false; }
    std::shared_ptr<IFileSystem> fs = ws.fileSystem();
    const BuildInput in = ws.snapshot();
    auto resolver = [&in](const std::string& from, const std::string& name, asmcore::Source& s) {
        std::vector<std::string> tries{joinPath(dirName(from), name)};
        for (const std::string& d : in.includeDirs) tries.push_back(joinPath(d, name));
        for (const std::string& t : tries) {
            auto it = in.overlay.find(t);
            if (it != in.overlay.end()) { s.name = t; s.text = it->second; return true; }
            if (in.fs && in.fs->read(t, s.text)) { s.name = t; return true; }
        }
        return false;
    };
    out = ProjectUpgrade();
    out.outDir = outDir;
    out.result = asmcore::upgradeV24(in.sources, resolver, in.options.profile, stamp);

    // where a file of the project goes in the copy ("" outside the project folder)
    auto target = [&](const std::string& abs) {
        const std::string rel = relativeTo(base, abs);
        if (rel == abs || rel.compare(0, 3, "../") == 0) return std::string();
        return joinPath(outDir, rel);
    };
    std::map<std::string, std::string> texts;                // new path -> text
    bool ok = fs->makeDir(outDir);
    auto put = [&](const std::string& to, const std::string& text) {
        ok &= fs->makeDir(dirName(to)) && fs->write(to, text);
        texts[to] = text;
        out.written.push_back(to);
    };
    for (const asmcore::UpgradedFile& f : out.result.files) {
        const std::string to = target(f.name);
        if (to.empty()) { if (f.changed) out.notWritten.push_back(f.name); continue; }
        put(to, f.text);
    }
    // the project file and the other files it names, as they are
    std::vector<std::string> others{p.file};
    for (ProjectGroup g : {ProjectGroup::Blocks, ProjectGroup::Scenarios, ProjectGroup::Hardware, ProjectGroup::SimParams, ProjectGroup::Profile, ProjectGroup::Environment})
        for (const std::string& f : projectGroupFiles(p, g)) others.push_back(p.absolute(f));
    if (!p.debugEeprom.empty()) others.push_back(p.absolute(p.debugEeprom));
    for (const std::string& f : others) {
        const std::string to = target(f);
        if (to.empty() || texts.count(to)) continue;
        std::string text;
        const Document* d = ws.find(f);
        if (d) text = d->text;
        else if (!fs->read(f, text)) continue;
        put(to, text);
    }
    if (!ok) { error = "could not write everything to " + outDir; return false; }
    out.projectFile = joinPath(outDir, baseName(p.file));

    // assemble the copy
    std::vector<asmcore::Source> sources;
    for (const asmcore::Source& s : in.sources) {
        const std::string to = target(s.name);
        auto it = texts.find(to);
        sources.push_back(it != texts.end() ? asmcore::Source{to, it->second} : s);
    }
    std::vector<std::string> incs;
    for (const std::string& d : in.includeDirs) { const std::string t = target(d); incs.push_back(t.empty() ? d : t); }
    auto outResolver = [&](const std::string& from, const std::string& name, asmcore::Source& s) {
        std::vector<std::string> tries{joinPath(dirName(from), name)};
        for (const std::string& d : incs) tries.push_back(joinPath(d, name));
        for (const std::string& t : tries) {
            auto it = texts.find(t);
            if (it != texts.end()) { s.name = t; s.text = it->second; return true; }
            if (fs->read(t, s.text)) { s.name = t; return true; }
        }
        return false;
    };
    const asmcore::Result r = asmcore::assemble(sources, outResolver, in.options);
    out.assembles = r.ok;
    out.errors = r.errorCount();
    out.warnings = r.warningCount();
    out.diagnostics = r.diagnosticsText();

    out.report = out.result.report("v24 -> v31 upgrade of " + p.file + (stamp.empty() ? std::string() : " (" + stamp + ")") + " into " + outDir);
    for (const std::string& n : out.notWritten) out.report += "\nNOT WRITTEN (outside " + base + "): " + n + " - upgrade it on its own\n";
    out.report += "\nAssembling the upgraded project: " + std::string(r.ok ? "OK" : "FAILED") + " (" + std::to_string(out.errors) + " error(s), " + std::to_string(out.warnings) + " warning(s))\n" + out.diagnostics;
    out.reportFile = joinPath(outDir, "V24_UPGRADE_REPORT.txt");
    if (!fs->write(out.reportFile, out.report)) { error = "could not write " + out.reportFile; return false; }
    return true;
}

}  // namespace acide
