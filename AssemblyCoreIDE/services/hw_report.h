#pragma once
// The adapter diagnostic report (Edge auto-detection P5, docs/EDGE_HW_VERIFICATION.md): what this PC sees of its USB-I2C adapters, as plain
// text a person can attach to a verification record or a problem report. Shared by the IDE (Help > Adapter Diagnostics) and the command-line
// tool acide_hwcheck. Standard C++17; the caller gathers the facts, this only formats them.
#include <string>
#include <utility>
#include <vector>

#include "adapters/adapter_types.h"
#include "adapters/adapter_watch.h"
#include "live_relay.h"

namespace acide {

struct HwReport {
    std::string program;                                 // "AssemblyCoreIDE 1.2.0" / "acide_hwcheck 1.2.0"
    std::string platform;                                // "Windows x64 (MSVC)" ...
    bool libraryLinked = false;                          // built with the AutoDetectDevice library (adapters::builtWithAdapterLibrary)
    std::string ch341Driver;                             // "library" / "sdk"
    std::string hotplug;                                 // "" = watching; otherwise why not (AdapterWatch::hotplugUnavailable)
    std::vector<std::string> types;                      // the registered connection types
    std::vector<adapters::AdapterStatus> adapters;       // listed now
    std::vector<std::pair<std::string, std::string>> problems;    // type -> why it cannot be listed
    std::vector<std::pair<std::string, std::string>> settings;    // live.* key -> value
    struct Connection {
        std::string name, type;
        adapters::AdapterPick pick;
        bool found = false;                              // an adapter listed now answers to the pick
    };
    std::vector<Connection> connections;                 // of the open project ("" project: none)
    std::string project;                                 // the open project's file, "" = none
    struct Scan {
        adapters::AdapterInfo adapter;
        int khz = 0;
        std::string error;                               // "" = the scan ran
        std::vector<ScanHit> hits;
        std::string when;                                // local time, "2026-12-15 14:03:12"
    };
    std::vector<Scan> scans;                             // the last scans (oldest first)
};

// The report as text: a header, then one section per part, lines of "key: value"; addresses and bytes in hex. Stable wording (tests and the
// verification record quote it), English only (it is attached to reports).
std::string formatHwReport(const HwReport& r);

// One scan as the lines the report and acide_hwcheck scan print: "  0x68  ack   00=00 01=00  MPU6050" (registers 0x00 / 0x01 read) ...
std::vector<std::string> formatScanLines(const HwReport::Scan& s);

// The current local time as "YYYY-MM-DD HH:MM:SS".
std::string hwReportNow();

}  // namespace acide
