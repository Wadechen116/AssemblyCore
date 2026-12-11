// See drafts.h.
#include "drafts.h"

#include "fs.h"
#include "workspace.h"

namespace acide {

namespace {

const char* kExt = ".draft";

// The draft's file name: the path relative to the project folder with '%' and '/' escaped, so every file has its own draft.
std::string draftName(const std::string& rel) {
    std::string n;
    for (char c : rel) {
        if (c == '%') n += "%25";
        else if (c == '/') n += "%2F";
        else n += c;
    }
    return n + kExt;
}

bool insideProject(const Project& p, const std::string& file) { return relativeTo(p.baseDir(), file) != file; }

}  // namespace

std::string draftDir(const Project& p) { return p.file.empty() ? std::string() : joinPath(p.baseDir(), ".acide/drafts"); }

bool ensureDraftDir(Workspace& ws) {
    const std::string d = draftDir(ws.project());
    return !d.empty() && ws.fileSystem()->makeDir(d);
}

std::string formatDraft(const std::string& relFile, long long savedAt, long long baseStamp, const std::string& text) {
    return "#acide-draft 1\n#file=" + relFile + "\n#saved=" + std::to_string(savedAt) + "\n#base=" + std::to_string(baseStamp) + "\n#---\n" + text;
}

bool parseDraft(const std::string& content, std::string& relFile, long long& savedAt, long long& baseStamp, std::string& text) {
    if (content.compare(0, 15, "#acide-draft 1\n") != 0) return false;
    size_t pos = 15;
    relFile.clear();
    savedAt = 0;
    baseStamp = -1;
    while (pos < content.size()) {
        const size_t e = content.find('\n', pos);
        if (e == std::string::npos) return false;
        const std::string line = content.substr(pos, e - pos);
        pos = e + 1;
        if (line == "#---") { text = content.substr(pos); return !relFile.empty(); }
        try {
            if (line.compare(0, 6, "#file=") == 0) relFile = line.substr(6);
            else if (line.compare(0, 7, "#saved=") == 0) savedAt = std::stoll(line.substr(7));
            else if (line.compare(0, 6, "#base=") == 0) baseStamp = std::stoll(line.substr(6));
        } catch (...) {
            return false;
        }
    }
    return false;
}

int saveDrafts(Workspace& ws, std::time_t now, const std::set<std::string>& skip) {
    const Project& p = ws.project();
    const std::string dir = draftDir(p);
    if (dir.empty()) return 0;
    std::shared_ptr<IFileSystem> fs = ws.fileSystem();
    std::set<std::string> keep;
    int written = 0;
    for (const std::string& path : ws.openPaths()) {
        const Document* d = ws.find(path);
        if (!d || !d->dirty || skip.count(path) || !insideProject(p, path)) continue;
        const std::string rel = relativeTo(p.baseDir(), path), dp = joinPath(dir, draftName(rel));
        keep.insert(draftName(rel));
        std::string old, oldRel, oldText;
        long long a = 0, b = 0;
        if (fs->read(dp, old) && parseDraft(old, oldRel, a, b, oldText) && oldText == d->text && b == d->diskStamp) continue;    // unchanged
        if (!fs->exists(dir) && !fs->makeDir(dir)) return written;
        if (fs->write(dp, formatDraft(rel, (long long)now, d->diskStamp, d->text))) written++;
    }
    if (fs->exists(dir))
        for (const std::string& n : fs->list(dir))
            if (n.size() > 6 && n.compare(n.size() - 6, 6, kExt) == 0 && !keep.count(n)) fs->remove(joinPath(dir, n));
    return written;
}

void removeDraft(Workspace& ws, const std::string& file) {
    const Project& p = ws.project();
    const std::string dir = draftDir(p);
    if (dir.empty() || !insideProject(p, file)) return;
    ws.fileSystem()->remove(joinPath(dir, draftName(relativeTo(p.baseDir(), file))));
}

void clearDrafts(Workspace& ws) {
    const std::string dir = draftDir(ws.project());
    if (dir.empty()) return;
    std::shared_ptr<IFileSystem> fs = ws.fileSystem();
    if (!fs->exists(dir)) return;
    for (const std::string& n : fs->list(dir))
        if (n.size() > 6 && n.compare(n.size() - 6, 6, kExt) == 0) fs->remove(joinPath(dir, n));
}

std::vector<Draft> pendingDrafts(Workspace& ws) {
    std::vector<Draft> out;
    const Project& p = ws.project();
    const std::string dir = draftDir(p);
    if (dir.empty()) return out;
    std::shared_ptr<IFileSystem> fs = ws.fileSystem();
    if (!fs->exists(dir)) return out;
    for (const std::string& n : fs->list(dir)) {
        if (n.size() <= 6 || n.compare(n.size() - 6, 6, kExt) != 0) continue;
        Draft d;
        d.draftPath = joinPath(dir, n);
        std::string content, rel;
        if (!fs->read(d.draftPath, content) || !parseDraft(content, rel, d.savedAt, d.baseStamp, d.text)) continue;
        d.file = p.absolute(rel);
        std::string disk;
        if (fs->read(d.file, disk) && disk == d.text) { fs->remove(d.draftPath); continue; }   // saved after all: nothing to give back
        const long long now = fs->modified(d.file);
        d.fileChanged = now != d.baseStamp && !(now == -1 && d.baseStamp == -1);
        out.push_back(d);
    }
    return out;
}

void restoreDraft(Workspace& ws, const Draft& d) {
    ws.open(d.file);                                      // read the file (when it is there) so the buffer knows what is on disk
    ws.setText(d.file, d.text);
    ws.fileSystem()->remove(d.draftPath);
}

}  // namespace acide
