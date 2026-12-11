#pragma once
// Tools > Upgrade from Spec v24 (IDE_PLAN A9): the open project's sources converted by asmcore::upgradeV24 and written, with the project file and
// the other files it names, to another folder -- the original project is not touched. Then the copy is assembled, and a report is written next
// to it (V24_UPGRADE_REPORT.txt). docs/V24_UPGRADE.md explains the marks. Pure C++17, no Qt.
#include <string>
#include <vector>

#include "asmcore/upgrade.h"

namespace acide {

class Workspace;

struct ProjectUpgrade {
    asmcore::UpgradeResult result;
    std::string outDir;
    std::string projectFile;                 // the upgraded copy's .acproj
    std::string reportFile;
    std::vector<std::string> written;        // the files written (absolute)
    std::vector<std::string> notWritten;     // changed files outside the project folder: upgrade them on their own
    bool assembles = false;
    int errors = 0, warnings = 0;
    std::string diagnostics;                 // the assembler's messages on the copy
    std::string report;                      // what reportFile holds
};

std::string defaultUpgradeDir(const Workspace& ws);   // <project folder>_v31 next to the project folder

// false (with `error`) when there is no saved project, or `outDir` is the project folder, or nothing could be written.
bool upgradeProjectFromV24(Workspace& ws, const std::string& outDir, const std::string& stamp, ProjectUpgrade& out, std::string& error);

}  // namespace acide
