#pragma once
// The build summary (docs/ASM_SYNTAX.md "build summary", U7): every number of a build that says whether the program fits -- the image sizes
// against their windows, the program SRAM, the EEPROM, each descriptor table against its depth -- plus the WCET results, the call model and the
// readiness level, in one place. Nothing new is computed: the numbers are the ones of the .map / memory.json / EEPROM map, gathered.
// asmc --summary prints formatSummary(); AssemblyCoreIDE shows the same struct in its "Build summary" panel (worded in the UI language).
#include <cstdint>
#include <string>
#include <vector>

#include "asmcore/asmcore.h"

namespace asmcore {

// One "used of limit" number.
struct SummaryUse {
    std::string id;               // stable key: "main.image", "main.code", "sram.main", "sram.total", "eeprom", "table.MainMoveDesc_32b" ...
    std::string domain;           // "Main", "Peri" or "" (SRAM depth, EEPROM)
    std::string name;             // what is counted: "image", "code", "SRAM window", "EEPROM", or the section name
    std::string unit;             // "bytes", "words", "entries"
    int64_t used = 0;
    int64_t limit = 0;            // 0 = no limit
    std::string limitFrom;        // where the limit comes from: the profile key(s), e.g. "main_capacity_bytes", "max_code_bytes / main_pc_width"
    // 0 = fine, 1 = 90 % of the limit or more, 2 = over the limit
    int level() const;
    int percent() const;          // used * 100 / limit, rounded down (0 when there is no limit)
};

struct BuildSummary {
    bool ok = false;
    int errors = 0, warnings = 0;
    int readinessLevel = 0;       // L0 / L1 / L2 (asmcore/readiness.h)
    int readinessMissing = 0;     // how many items stand between this build and L2
    std::string profileId;
    std::vector<SummaryUse> sizes;          // images, code, SRAM windows, EEPROM: in that order
    std::vector<SummaryUse> tables;         // every descriptor table, const pool and DeviceMap, the fullest first
    std::vector<WcetResult> wcet;
    struct Events { std::string domain; bool bounded = false; int worstCycles = 0; int handlers = 0; };
    std::vector<Events> events;             // a domain that declares .vector
    std::string callModel;                  // "inline" | "softret"
    int maxCallDepth = 0;
    int procedures = 0, emittedProcedures = 0;
    // SoftRet reserves MAIN_SCRATCHPAD bytes for itself: [retSlotBase, ..) for the return slots used and [retStageBase, +2)
    std::vector<std::pair<int, int>> reservedScratchpad;    // (first byte, count)
    std::string eepromNote;                 // why there is no EEPROM row ("" = there is one)
    int worstLevel() const;                 // the highest level of sizes and tables
};

BuildSummary buildSummary(const Result& r, const Profile& pf);
// The summary as text (asmc --summary), English.
std::string formatSummary(const BuildSummary& s);

}  // namespace asmcore
