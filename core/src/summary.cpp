// The build summary: see include/asmcore/summary.h.
#include "asmcore/summary.h"

#include <algorithm>
#include <cstdio>
#include <sstream>

#include "asmcore/eeprom.h"
#include "asmcore/readiness.h"
#include "asmcore/sram.h"

namespace asmcore {

int SummaryUse::level() const {
    if (limit <= 0) return 0;
    if (used > limit) return 2;
    return used * 10 >= limit * 9 ? 1 : 0;
}

int SummaryUse::percent() const { return limit > 0 ? (int)(used * 100 / limit) : 0; }

int BuildSummary::worstLevel() const {
    int w = 0;
    for (const SummaryUse& u : sizes) w = std::max(w, u.level());
    for (const SummaryUse& u : tables) w = std::max(w, u.level());
    return w;
}

namespace {

std::string tableKey(const std::string& section) {
    static const struct { const char* name; const char* key; } k[] = {
        {"MainMoveDesc_32b", "main_move_depth"}, {"MainBranchDesc_16b", "main_branch_depth"}, {"MainCsrOneByteDesc_16b", "main_csr1_depth"},
        {"MainCsrMultiByteDesc_16b", "main_csrm_depth"}, {"MainAluDesc_8b", "main_alu_depth"}, {"MAIN_CONST_POOL", "const_pool_max"},
        {"PeriXferOneByteDesc_16b", "peri_xfer1_depth"}, {"PeriXferMultiByteDesc_16b", "peri_xferm_depth"}, {"PeriPublishDesc_16b", "peri_pub_depth"},
        {"PeriBranchDesc_16b", "peri_branch_depth"}, {"PeriCsrOneByteDesc_16b", "peri_csr1_depth"}, {"DeviceMap", "device_map_depth"},
    };
    for (const auto& x : k) if (section == x.name) return x.key;
    return std::string();
}

SummaryUse use(const std::string& id, const std::string& domain, const std::string& name, const std::string& unit, int64_t used, int64_t limit,
               const std::string& from) {
    SummaryUse u;
    u.id = id;
    u.domain = domain;
    u.name = name;
    u.unit = unit;
    u.used = used;
    u.limit = limit;
    u.limitFrom = from;
    return u;
}

}  // namespace

BuildSummary buildSummary(const Result& r, const Profile& pf) {
    BuildSummary s;
    s.ok = r.ok;
    s.errors = r.errorCount();
    s.warnings = r.warningCount();
    const Readiness rd = r.readinessSet ? r.readiness : readiness(pf);
    s.readinessLevel = rd.level;
    s.readinessMissing = (int)rd.missing.size();
    s.profileId = pf.profileId;
    const MemoryProof mp = memoryProof(r, pf);
    for (Domain d : {Domain::Main, Domain::Peri}) {
        const DomainImage& im = r.image(d);
        if (!im.present) continue;
        const bool m = d == Domain::Main;
        const std::string dn = domainName(d), p = m ? "main" : "peri";
        s.sizes.push_back(use(p + ".image", dn, "image", "bytes", (int64_t)im.bytes.size(), m ? pf.mainCapacityBytes : pf.periCapacityBytes, p + "_capacity_bytes"));
        const int pcw = m ? pf.mainPcWidth : pf.periPcWidth;
        const int64_t byPc = pcw >= 31 ? INT64_MAX : (int64_t)1 << pcw;
        const int64_t codeLimit = std::min<int64_t>(pf.maxCodeBytes, byPc);
        s.sizes.push_back(use(p + ".code", dn, "code", "bytes", im.codeSize, codeLimit, codeLimit == byPc && byPc < pf.maxCodeBytes ? p + "_pc_width" : "max_code_bytes"));
        for (const SectionInfo& sec : im.sections) {
            if (sec.name == "code") continue;
            s.tables.push_back(use("table." + sec.name, dn, sec.name, sec.name == "MAIN_CONST_POOL" ? "bytes" : "entries", sec.entries, sec.depth, tableKey(sec.name)));
        }
    }
    for (const MemoryProof::Window* w : {&mp.main, &mp.peri}) {
        if (!(w == &mp.main ? r.main.present : r.peri.present)) continue;
        const std::string p = w == &mp.main ? "main" : "peri";
        s.sizes.push_back(use("sram." + p, w->domain, "SRAM window", "words", w->occupiedWords, w->reservedWords, p + "_image_base_word / " + p + "_capacity_bytes"));
    }
    if (r.main.present || r.peri.present) {
        // what the two images occupy of the whole SRAM (their reserved windows normally split all of it, so the windows are not the measure)
        const uint64_t used = (r.main.present ? mp.main.occupiedWords : 0) + (r.peri.present ? mp.peri.occupiedWords : 0);
        s.sizes.push_back(use("sram.total", "", "SRAM (both images)", "words", (int64_t)used, mp.depthWords, "sram_depth_words"));
    }
    if (r.ok && (r.main.present || r.peri.present)) {
        std::vector<uint8_t> image;
        EepromMap em;
        std::string err;
        if (buildEeprom(r, pf, image, em, err)) {
            uint64_t end = 0;
            for (const EepromRegion& g : em.region) end = std::max<uint64_t>(end, (uint64_t)g.addr + g.size);
            s.sizes.push_back(use("eeprom", "", "EEPROM", "bytes", (int64_t)end, em.capacity, "eeprom_capacity"));
        } else {
            s.eepromNote = err;
        }
    } else {
        s.eepromNote = r.ok ? "no image" : "the build has errors";
    }
    std::stable_sort(s.tables.begin(), s.tables.end(), [](const SummaryUse& a, const SummaryUse& b) {
        const int64_t pa = a.limit > 0 ? a.used * 1000 / a.limit : -1, pb = b.limit > 0 ? b.used * 1000 / b.limit : -1;
        return pa > pb;
    });
    s.wcet = r.wcet;
    for (Domain d : {Domain::Main, Domain::Peri}) {
        const EventTiming& t = r.eventTiming[d == Domain::Main ? 0 : 1];
        if (!t.present) continue;
        BuildSummary::Events e;
        e.domain = domainName(d);
        e.bounded = t.bounded;
        e.worstCycles = t.worstCycles;
        e.handlers = (int)t.handlers.size();
        s.events.push_back(e);
    }
    s.callModel = r.callModel;
    s.maxCallDepth = r.maxCallDepth;
    s.procedures = (int)r.procs.size();
    int slots = 0;
    for (const ProcInfo& p : r.procs) {
        if (p.emitted) s.emittedProcedures++;
        if (p.slot >= 0) slots++;
    }
    if (r.callModel == "softret" && s.emittedProcedures > 0) {
        if (slots) s.reservedScratchpad.push_back({pf.retSlotBase, 2 * slots});
        s.reservedScratchpad.push_back({pf.retStageBase, 2});
    }
    return s;
}

std::string formatSummary(const BuildSummary& s) {
    std::ostringstream o;
    auto mark = [](int level) { return level == 2 ? "OVER" : level == 1 ? ">=90%" : "ok"; };
    auto row = [&](const SummaryUse& u) {
        char line[320];
        const std::string what = (u.domain.empty() ? std::string() : u.domain + " ") + u.name;
        if (u.limit > 0)
            std::snprintf(line, sizeof line, "  %-34s %7lld / %-7lld %-7s %3d%%  %-5s (%s)\n", what.c_str(), (long long)u.used, (long long)u.limit, u.unit.c_str(), u.percent(), mark(u.level()), u.limitFrom.c_str());
        else
            std::snprintf(line, sizeof line, "  %-34s %7lld %-7s\n", what.c_str(), (long long)u.used, u.unit.c_str());
        o << line;
    };
    o << "build summary" << (s.profileId.empty() ? std::string() : " (profile " + s.profileId + ")") << "\n";
    o << "  result: " << (s.ok ? "built" : "failed") << ", " << s.errors << " error(s), " << s.warnings << " warning(s)\n";
    o << "  readiness: L" << s.readinessLevel << (s.readinessMissing ? ", " + std::to_string(s.readinessMissing) + " item(s) missing for L2 (asmc --readiness)" : std::string()) << "\n";
    o << "\nsizes\n";
    for (const SummaryUse& u : s.sizes) row(u);
    if (!s.eepromNote.empty()) o << "  EEPROM: not placed (" << s.eepromNote << ")\n";
    o << "\ntables (the fullest first)\n";
    for (const SummaryUse& u : s.tables) row(u);
    o << "\nWCET";
    if (s.wcet.empty()) o << ": none asked (.wcet / --wcet A:B)\n";
    else {
        o << " (planning values, not a timing signoff)\n";
        for (const WcetResult& w : s.wcet)
            o << "  " << w.name << "  " << w.from << " -> " << w.to << "  "
              << (w.bounded ? std::to_string(w.cycles) + " cycles" + (w.fetchCycles ? " (" + std::to_string(w.cycles - w.fetchCycles) + " executing + " + std::to_string(w.fetchCycles) + " fetching)" : std::string()) : "unbounded") << "\n";
    }
    for (const BuildSummary::Events& e : s.events)
        o << "  events (" << e.domain << ", " << e.handlers << " handler(s)): " << (e.bounded ? std::to_string(e.worstCycles) + " cycles worst response" : "no upper bound") << "\n";
    o << "\ncalls: model " << s.callModel << ", max depth " << s.maxCallDepth << ", " << s.procedures << " procedure(s)";
    if (s.callModel == "softret") o << " (" << s.emittedProcedures << " with code of their own)";
    o << "\n";
    for (const auto& r : s.reservedScratchpad) o << "  MAIN_SCRATCHPAD[" << r.first << ".." << r.first + r.second - 1 << "] is reserved for softret\n";
    const int w = s.worstLevel();
    if (!s.ok) o << "\nthe build failed: the sizes above are only what was placed before the errors\n";
    else o << "\n" << (w == 2 ? "OVER: something does not fit (see OVER above)" : w == 1 ? "NOTE: something is at 90% or more of its limit" : "everything fits") << "\n";
    return o.str();
}

}  // namespace asmcore
