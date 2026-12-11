#pragma once
// What the Project panel does to a project (IDE_PLAN A4): add files to a group, take one out (the file stays on disk), put the sources in another
// order, and -- after a rename (Workspace::renameFile) -- find the .include lines that still name the old file. Pure C++17, no Qt; the panel
// asks the questions and calls these.
#include <string>
#include <vector>

#include "project.h"

namespace acide {

class Workspace;

// The groups of the Project panel. Sources, blocks and scenarios are lists; the others hold one file each.
enum class ProjectGroup { Sources, Blocks, Scenarios, Hardware, SimParams, Profile, Environment };
bool isListGroup(ProjectGroup g);
const char* projectGroupKey(ProjectGroup g);              // the .acproj key: "source", "blocks", "scenario", "hardware", "simparams", "profile", "environment"
// The file extensions a group takes (".asm", ".inc" ...); the first is the one a new file gets.
std::vector<std::string> projectGroupExtensions(ProjectGroup g);
// The entries of a group, as written in the project (relative to its folder).
std::vector<std::string> projectGroupFiles(const Project& p, ProjectGroup g);

// Add files (absolute paths) to a group, stored relative to the project folder when inside it. A list group skips files it has already
// (in `skipped`); a one-file group takes the first and replaces what it had. Blocks are not added here (block_link.h attachBlocks also
// makes the generated file a source). Returns how many were added.
int addProjectFiles(Project& p, ProjectGroup g, const std::vector<std::string>& files, std::vector<std::string>* skipped = nullptr);
// Take a file (absolute) out of a group; the file itself is not touched. false: the group does not have it.
bool removeProjectFile(Project& p, ProjectGroup g, const std::string& file);
// Move source `from` to position `to` (indexes into p.sources; the assembly order). false: an index out of range or the same.
bool moveProjectSource(Project& p, int from, int to);

// A .include line that names a file.
struct IncludeUse {
    std::string file;                                     // absolute path of the file that has the line
    int line = 0;                                         // 1-based
    std::string text;                                     // the line, trimmed
};
// Every `.include "..."` in the project's sources, the open buffers and the .asm / .inc files of its folder and include directories whose
// file name is `name` (compared as the last part of the included path). Buffers win over the files on disk.
std::vector<IncludeUse> includeUses(Workspace& ws, const std::string& name);

}  // namespace acide
