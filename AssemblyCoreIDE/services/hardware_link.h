#pragma once
// The Hardware Designer's bridge to the workspace. The description (.achw) and the two files generated from it live in the workspace as
// ordinary text buffers: the build and the debugger already use unsaved buffers, so an edit in the designer shows up in the next build
// without saving, and Save All / the unsaved-changes question cover them like any other file.
#include <string>
#include <vector>

#include "asmcore/blocks.h"
#include "asmcore/hardware.h"
#include "fs.h"
#include "workspace.h"

namespace acide {

struct HardwareFiles {
    std::string achw, include, env;               // absolute paths
};

HardwareFiles hardwareFiles(const std::string& achwPath, const asmcore::Hardware& hw);

// The symbols the description defines (CSRs, services, devices, constants: what its generated include defines), added to `table`, which then counts as an
// open world (names may come from the description). False if the description cannot be read. Used to check the names in block programs.
bool hardwareSymbols(Workspace& ws, const std::string& achwPath, asmcore::blocks::SymbolTable& table);

// Reads the description from the workspace (an open buffer wins over the disk). False with `errors` if it cannot be read or parsed.
bool loadHardware(Workspace& ws, const std::string& achwPath, asmcore::Hardware& hw, std::vector<std::string>& errors);

// Puts the description and the files generated from it into the workspace as buffers (nothing is written to disk).
void applyHardware(Workspace& ws, const std::string& achwPath, const asmcore::Hardware& hw);

// Makes the project use the description: `hardware = ...`, and -- when the generated files are the default ones next to the description --
// lists the generated include as the first source and the generated environment as the environment (unless the project already has one).
// Files named by include_file / env_file are assumed to be in the project already (that is the "adopt" case). Saves the project.
bool attachHardware(Workspace& ws, const std::string& achwPath, const asmcore::Hardware& hw, std::string& error);

// A new description with a sensible start (name from the file) written to disk and attached; or one imported from existing files.
bool createHardware(Workspace& ws, const std::string& achwPath, std::string& error);
// A profile file with the default values (and a header saying what it is), set as the project's profile and written to disk.
bool createProfile(Workspace& ws, const std::string& absPath, std::string& error);
// The profile of the project as the workspace sees it (an open or unsaved buffer first). False if the project has none or it cannot be read.
bool loadProjectProfile(Workspace& ws, std::string& text, std::string& path);

// ---- sensor definitions (docs/HARDWARE.md, docs/EDGE_SENSORS.md 10.2.2): one file pair per sensor, <NAME>.achw (a description with only
// that [sensor]) and <NAME>.inc (its register names, generateSensorInc). The examples live in lib/sensors.
std::string sensorFileText(const asmcore::HwSensor& s);
// The nearest lib/sensors at or above `startDir` (the program's folder: next to the exe in a package, the source tree in a build); "" if none.
std::string findSensorLibrary(IFileSystem& fs, const std::string& startDir);
// Writes dir/<NAME>.achw and dir/<NAME>.inc.
bool exportSensor(IFileSystem& fs, const std::string& dir, const asmcore::HwSensor& s, std::string& error);
// The [sensor] sections of a .achw. False with `errors` if it cannot be read or parsed, or holds no sensor.
bool readSensorFile(IFileSystem& fs, const std::string& achwPath, std::vector<asmcore::HwSensor>& out, std::vector<std::string>& errors);
// Adds the sensors to the description; one with the name of an existing definition replaces it. Returns the names that were replaced.
std::vector<std::string> mergeSensors(asmcore::Hardware& hw, const std::vector<asmcore::HwSensor>& in);

bool adoptHardware(Workspace& ws, const std::string& achwPath, const std::string& incPath, const std::string& envPath, std::vector<std::string>& messages, std::string& error);

}  // namespace acide
