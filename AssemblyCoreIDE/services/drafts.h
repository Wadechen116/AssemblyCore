#pragma once
// Crash recovery (IDE_PLAN A5 "drafts"): the unsaved text of the project's files is written now and then to <project folder>/.acide/drafts/.
// A draft goes away when its file is saved, when the change is undone, or when the project is closed normally (saved or discarded), so a draft
// that is still there when a project is opened means the IDE did not close normally: the person is offered its text back.
// The folder is made when a project is created (ensureDraftDir); for an older project, when the first draft is written. Nothing goes to the
// user's profile folder (it is on the system drive). Pure C++17, no Qt.
#include <ctime>
#include <set>
#include <string>
#include <vector>

#include "project.h"

namespace acide {

class Workspace;

std::string draftDir(const Project& p);                  // <project folder>/.acide/drafts ("" without a project file)
bool ensureDraftDir(Workspace& ws);                       // make the folder; false without a project or when it cannot be made

struct Draft {
    std::string file;                                     // the file it is a draft of (absolute)
    std::string draftPath;                                // where the draft is
    std::string text;                                     // the unsaved text
    long long savedAt = 0;                                // when it was written (seconds since 1970)
    long long baseStamp = -1;                             // IFileSystem::modified of the file when its buffer was read or saved (-1: never on disk)
    bool fileChanged = false;                             // the file on disk changed after that: restoring would overwrite newer work there
};

// Write a draft for every unsaved buffer of a file inside the project folder (`skip`: files not to keep, e.g. generated ones) and delete the
// drafts of files that have none any more. Writes a draft only when its text differs from the one already there. Returns how many were written.
int saveDrafts(Workspace& ws, std::time_t now, const std::set<std::string>& skip = {});
// Delete the draft of one file / every draft of the project.
void removeDraft(Workspace& ws, const std::string& file);
void clearDrafts(Workspace& ws);
// The drafts in the project's folder. Unreadable or foreign files there are ignored; a draft whose text is what the file holds now is deleted.
std::vector<Draft> pendingDrafts(Workspace& ws);
// Put a draft's text back into its buffer (unsaved), and delete the draft file (the next saveDrafts writes it again while it stays unsaved).
void restoreDraft(Workspace& ws, const Draft& d);

// The draft file format (exposed for tests): a header of "#acide-draft 1", "#file=<path relative to the project>", "#saved=<seconds>",
// "#base=<stamp>", "#---", then the text exactly.
std::string formatDraft(const std::string& relFile, long long savedAt, long long baseStamp, const std::string& text);
bool parseDraft(const std::string& content, std::string& relFile, long long& savedAt, long long& baseStamp, std::string& text);

}  // namespace acide
