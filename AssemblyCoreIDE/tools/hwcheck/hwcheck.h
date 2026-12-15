#pragma once
// acide_hwcheck: the command-line verification kit of the Edge auto-detection (P5, docs/EDGE_HW_VERIFICATION.md). What this PC sees of its
// USB-I2C adapters, without the IDE: list them, watch them being plugged in and pulled out, scan one adapter's bus and show the plan the IDE
// would make from it (dry run: nothing is written), and the adapter report. Uses only the Qt-free services (acide_services).
//
// The logic is hwcheckRun(); the program (acide_hwcheck.cpp) only fills the environment. Tests give it a registry with fake providers, a
// ManualHotplug and a memory file system.
//
// Exit codes: 0 ok, 2 usage error (also: a project or sensor folder that cannot be read), 3 no adapter of that type / serial / index is
// plugged in, 4 the scan failed or the adapter could not be opened.
#include <functional>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

#include "adapters/hotplug_port.h"
#include "adapters/link_registry.h"
#include "fs.h"

namespace acide {
namespace hwcheck {

enum Exit { ExitOk = 0, ExitUsage = 2, ExitNoAdapter = 3, ExitScanFailed = 4 };

struct Env {
    adapters::LinkRegistry* registry = nullptr;                          // null = adapters::LinkRegistry::instance()
    std::function<std::shared_ptr<adapters::IHotplugSource>()> hotplug; // empty = adapters::makeBuiltInHotplug
    std::shared_ptr<IFileSystem> fs;                                     // null = RealFileSystem (projects, sensor files, --out)
    std::string cwd;                                                     // relative paths of the arguments are taken from here ('/')
    std::string acideHome;                                               // ACIDE_HOME ("" = unset): the sensor library is looked for here first
    std::string exeDir;                                                  // the program's folder: then the sensor library is looked for from here
    std::string program = "acide_hwcheck";
    std::function<bool()> stopRequested;                                 // watch: true = stop now (Ctrl+C); empty = never
    std::function<void()> onWatching;                                    // watch: called once watching has started (tests plug adapters here)
    std::function<std::string()> now;                                    // timestamps; empty = hwReportNow
};

// Runs one command. `args` without the program name. Everything printed goes to `out` (and to --out FILE); usage errors go to `err`.
int hwcheckRun(const std::vector<std::string>& args, std::ostream& out, std::ostream& err, Env& env);

std::string usageText();
// "Linux x64 (GCC)", "Windows x64 (MSVC)" ...
std::string platformName();

}  // namespace hwcheck
}  // namespace acide
