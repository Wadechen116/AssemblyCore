#pragma once
// What every UI component can reach. Components talk to each other only through the signals here, never directly, so any of them can be
// replaced or removed.
#include <memory>
#include <string>
#include <vector>

#include <QString>

#include <functional>

#include "auto_fix.h"
#include "build.h"
#include "debugger.h"
#include "hw_report.h"
#include "settings.h"
#include "workspace.h"

namespace acide {

struct Location {
    std::string file;
    int line = 1;                    // 1-based
    int col = 0, endCol = 0;         // bytes, 0-based, [col, endCol)
};

struct AppContext {
    AppContext(Workspace& w, BuildService& b, Settings& s, Debugger& d, std::shared_ptr<const asmcore::lang::Language> l)
        : workspace(w), build(b), settings(s), debugger(d), language(std::move(l)) {}
    Workspace& workspace;
    BuildService& build;
    Settings& settings;
    Debugger& debugger;                                // the simulator session is reached through it (debugger.session())
    adapters::AdapterWatch* adapters = nullptr;        // the USB-I2C adapters plugged into this PC (null in tests that do not set one)
    std::shared_ptr<const asmcore::lang::Language> language;

    SnapshotPtr snapshot;                              // the newest finished build (may be null before the first one)

    Signal<SnapshotPtr> snapshotChanged;               // a build finished
    Signal<const Location&> goTo;                      // show this place in an editor
    Signal<const QString&> showPanel;                  // open this panel (memory csrs signals state watch events ...)
    Signal<const std::string&> showDevice;             // show this [device] of the project's hardware description in the Hardware Designer
    Signal<const Location&> showExecution;             // show the place the simulator is at / a finding is about: on the blocks of a block program, else in the text
    Signal<const std::string&, int> cursorMoved;       // an editor's caret: file, line (for views that follow the caret)
    Signal<const QString&, const std::vector<Location>&> showReferences;    // title, places
    Signal<const QString&> status;                     // a message for the status bar
    Signal<const QString&> log;                        // a line for the output panel
    Signal<> requestBuild;                             // someone wants a build now
    Signal<const HwReport::Scan&> busScanned;          // an I2C bus was scanned (Edge offer, Hardware Designer [Scan the bus]): kept for Help > Adapter Diagnostics
    // One problem: the diagnostics on `line` of `file` (with `code`: only that one). What the editor's "Fix" menu entries call.
    std::function<AutoFixOutcome(bool apply, const std::string& file, int line, const std::string& code)> autoFixAt;
    std::function<AutoFixOutcome(bool apply)> autoFix; // the main window repairs the program (apply) or only looks at what it would repair; empty without a window
    // Before something makes the simulator do again what it did (restart, rewind, run to a past cycle): false = do not. The main window asks when
    // devices answer from real sensors (live relay, docs/EDGE_SENSORS.md 10.7): their transactions would be sent to the sensors again. Empty: go on.
    std::function<bool()> confirmRedo;
    // The Project panel renames a file (absolute paths): the main window closes the tabs that show it (asking about unsaved changes where a tab
    // cannot follow the rename), renames it (Workspace::renameFile) and opens it again. Empty: the panel renames in the workspace only.
    std::function<bool(const std::string& from, const std::string& to, std::string& error)> renameFile;
    Signal<const std::string&> openBlockProgram;       // the Project panel: open (and add) this block program (.acblk) -- the main window's Open Block Program
    Signal<const std::string&> newBlockProgram;        // the Project panel: create this block program (.acblk) -- the main window's New Empty Block Program
    Signal<const std::string&> languageRequested;      // the user picked a language ("auto", "en", "zh_TW"); the shell rebuilds the window
};

}  // namespace acide
