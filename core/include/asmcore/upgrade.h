#pragma once
// Upgrading source written for spec v24 to spec v31 (IDE_PLAN A9; docs/V24_UPGRADE.md).
//
// v31 changed three rules old programs depend on (docs/SPEC_V24_VS_V31.md A3/A4): a MOV can no longer write MAIN_CSR_DATA_BUF
// (constants now go to MAIN_SCRATCHPAD), and EXEC_CSR WRITE_BUF became WRITE_SP, which reads the scratchpad instead of the csrbuf.
// The upgrade moves the bytes v24 programs kept in the csrbuf by MOV to the scratchpad and rewrites the instructions that touch them.
// Where it cannot know the answer it still converts as far as it safely can and marks the line, so that a person checks it:
//   [V31-AUTO]  mechanical (same offsets, nothing else in the project uses them)
//   [V31-CHECK] converted, but a choice was made a person must confirm (a scratchpad position picked, an instruction added, a read left as is)
//   [V31-TODO]  not converted: the line is left as it was and the file will not assemble until it is fixed by hand
// Every mark names a rule (U01..) explained in docs/V24_UPGRADE.md. The rules are this tool's reading of v24/v31 today; when the
// specification says more (e.g. a fixed scratchpad map), they are meant to be refined there.
#include <string>
#include <vector>

#include "asmcore.h"

namespace asmcore {

struct UpgradeMark {
    std::string file;
    int line = 0;                  // 1-based line in the UPGRADED file (the instruction the mark is about)
    int originalLine = 0;          // the same instruction's line in the original file
    std::string level;             // "AUTO" "CHECK" "TODO"
    std::string rule;              // "U01".. (docs/V24_UPGRADE.md)
    std::string text;              // what was done and what to confirm
    std::string original;          // the v24 line as it was (trimmed)
};

struct UpgradeMove {               // one run of csrbuf bytes moved to the scratchpad
    int csrFrom = 0, csrTo = 0;    // MAIN_CSR_DATA_BUF[csrFrom..csrTo]
    int spFrom = 0;                // -> MAIN_SCRATCHPAD[spFrom..spFrom+(csrTo-csrFrom)]
    bool copy = false;             // a copy for WRITE_SP of bytes a READ put in the csrbuf (U04), not a move
};

struct UpgradedFile {
    std::string name;              // as in the input (Source::name / the resolver's name)
    std::string text;              // the upgraded text (= the original when unchanged)
    bool changed = false;
};

struct UpgradeResult {
    std::vector<UpgradedFile> files;            // every file read (the sources, then includes in the order met)
    std::vector<UpgradeMark> marks;
    std::vector<UpgradeMove> moves;
    std::vector<std::string> problems;          // files that could not be read, etc.
    int count(const std::string& level) const;
    bool anythingToDo() const { return !marks.empty(); }
    std::string report(const std::string& title) const;   // plain text (English), for the report file / the Output panel
};

// `stamp` goes into the header of every changed file (e.g. the date). `profile` gives the SoftRet scratchpad bytes that must stay free.
UpgradeResult upgradeV24(const std::vector<Source>& sources, const IncludeResolver& resolver, const Profile& profile, const std::string& stamp);

}  // namespace asmcore
