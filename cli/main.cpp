// asmc -- command-line assembler for the Sensor Micro-Sequencer ISA v1.6 r10.
// The only file in the project that touches the file system; the core library works on text.
#include <cstdio>
#include <cstring>
#include <ctime>
#include <map>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

#include "asmcore/summary.h"
#include "asmcore/upgrade.h"
#include "asmcore/asmcore.h"
#include "asmcore/eeprom.h"
#include "asmcore/diagnostics.h"
#include "asmcore/profile_info.h"
#include "asmcore/readiness.h"
#include "asmcore/sim.h"
#include "out_file.h"

namespace fs = std::filesystem;

namespace {

bool readFile(const fs::path& p, std::string& out) {
    std::ifstream in(p, std::ios::binary);
    if (!in) return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}
// a missing output folder is made; a file that cannot be written is named on stderr with the reason (out_file.h)
bool writeFile(const fs::path& p, const void* data, size_t n) { return asmcli::writeOutFile("asmc", p, data, n); }
bool writeText(const fs::path& p, const std::string& s) { return writeFile(p, s.data(), s.size()); }

void usage() {
    std::puts(
        "usage: asmc [options] file.asm [file2.asm ...]\n"
        "  -o PREFIX            output name prefix (default: the first input without extension)\n"
        "  --call-model M       inline (default) | softret   how CALL / RET are lowered\n"
        "  --profile FILE       target profile (table depths, latencies, softret slots); see profiles/default.profile\n"
        "  -I DIR               include search directory (also the including file's directory)\n"
        "  --list               write PREFIX.lst   (listing with addresses, bytes, cycles, decoded descriptors)\n"
        "  --map                write PREFIX.map   (sections, table usage, procedures, symbols, WCET)\n"
        "  --summary            print the build summary: image / code / SRAM / EEPROM sizes and every table against their limits\n"
        "                       (>=90% and OVER marked), the WCET, the call model, the readiness level (also when the build fails)\n"
        "  --dbg                write PREFIX.dbg.json (debug information for the simulator / IDE)\n"
        "  --hex                write PREFIX.main.hex / PREFIX.peri.hex (Intel HEX of the logical images)\n"
        "  --artifacts          write the v31 artifact set next to the images (see below)\n"
        "  --wcet A:B           worst-case cycles between Main labels A and B (repeatable)\n"
        "  --params FILE        the simulator's hardware parameters (a .simparams file: [params], key = value) for the cycle counts and the WCET\n"
        "  --param KEY=VALUE    one hardware parameter, e.g. clock.i2c_hz=1000000 (repeatable; wins over --params)\n"
        "  --fetch-time         count the time to fetch each instruction in the WCET with the default parameters (implied by --params / --param)\n"
        "  --pad-tables         pad every descriptor table to the profile depth\n"
        "  --werror             warnings fail the build\n"
        "  --dataflow M         off | warn (default) | error   the data-flow check (docs/ASM_SYNTAX.md, W5xx)\n"
        "  --no-warn CODE       drop a warning code, e.g. W502 (repeatable)\n"
        "  --eeprom             also write the EEPROM image (see below)\n"
        "  --print-profile      print the effective profile and exit\n"
        "  --profile-gaps       list what the effective profile still leaves unconfirmed (planning values) and exit\n"
        "  --readiness          the readiness level of the profile (and the parameters given): L0 structural / L1 binary-approved /\n"
        "                       L2 timing-approved, what it allows, what is missing for the next one; then exit\n"
        "  --explain CODE       what a diagnostic code means and how to fix it (e.g. E202, W514), with its spec v31 name\n"
        "  --list-codes         every diagnostic code with its spec v31 name\n"
        "  --upgrade-v24 DIR    convert source written for spec v24 to v31 (MOV into MAIN_CSR_DATA_BUF, EXEC_CSR WRITE_BUF): the inputs\n"
        "                       (.asm files, or one .acproj and the files it names) are written to DIR with the same relative paths --\n"
        "                       the originals are not touched -- then assembled. Every changed line gets a mark: [V31-AUTO] mechanical,\n"
        "                       [V31-CHECK] confirm, [V31-TODO] not converted. DIR/V24_UPGRADE_REPORT.txt lists them; docs/V24_UPGRADE.md\n"
        "                       explains the rules. Exit status 0: converted and assembles; 1: TODO marks or assembly errors remain\n"
        "  -h, --help           this text\n"
        "Always writes PREFIX.main.bin / PREFIX.peri.bin (the LOGICAL images: code, descriptor tables, const pool / DeviceMap; no ImageLayout inside)\n"
        "and PREFIX.main.layout.json / PREFIX.peri.layout.json (the six ImageLayout offsets, delivered to the sideband latches). A .bin is meaningless\n"
        "without its layout.json: keep them together.\n"
        "--artifacts adds: PREFIX.sram.hex (the 32-bit words of the one shared program SRAM), PREFIX.boot.json (boot load plan), PREFIX.memory.json\n"
        "(placement proof), PREFIX.sections.json, PREFIX.descriptors.json, PREFIX.services.json, PREFIX.events.json, PREFIX.validation.json,\n"
        "PREFIX.manifest.json.\n"
        "--params / --param / --fetch-time make asmc count as AssemblyCoreIDE and the simulator do: the parameters of the cycle model (latency.*,\n"
        "clock.*_hz) replace the profile's numbers, and the WCET adds what the decoders spend FETCHING each instruction (fetch.source: the I2C EEPROM by\n"
        "default, the program SRAM with frontend, nothing with sram or fetch.read_mode = instant). Waiting for the other sequencer is not counted.\n"
        "Without them the WCET is the execution alone, as before. The images never depend on them. `asmsim --list-params` lists the parameters.\n"
        "--eeprom adds what is burned into the I2C EEPROM the decoders fetch from: PREFIX.eeprom.bin (the image), PREFIX.eeprom.hex (Intel HEX for a\n"
        "programmer), PREFIX.eeprom.json (where each of the six regions starts; asmsim --eeprom and asmdis --eeprom read it) and PREFIX.eeprom.sym (the\n"
        "names: labels, CSRs, services, devices -- asmdis --eeprom gives them back to the disassembly). The addresses are the\n"
        "profile's eeprom_*_addr.   Exit status: 0 ok, 1 assembly errors, 2 usage / I/O error.");
}

std::string today() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char b[16];
    std::strftime(b, sizeof b, "%Y-%m-%d", &tm);
    return b;
}

std::string trimmed(const std::string& s) {
    const size_t b = s.find_first_not_of(" \t\r"), e = s.find_last_not_of(" \t\r");
    return b == std::string::npos ? std::string() : s.substr(b, e - b + 1);
}

// asmc --upgrade-v24 DIR: see usage() and docs/V24_UPGRADE.md
int upgradeV24(const std::vector<std::string>& inputs, std::vector<std::string> incDirs, std::string profilePath, asmcore::Options opt, const std::string& dirArg) {
    fs::path base;
    std::vector<std::string> srcFiles, otherFiles;                       // relative to base
    std::string acproj;
    if (inputs.size() == 1 && fs::path(inputs[0]).extension() == ".acproj") {
        acproj = inputs[0];
        base = fs::absolute(fs::path(acproj)).parent_path();
        std::string text;
        if (!readFile(acproj, text)) { std::fprintf(stderr, "asmc: cannot read %s\n", acproj.c_str()); return 2; }
        std::istringstream in(text);
        std::string line;
        while (std::getline(in, line)) {
            line = trimmed(line);
            if (line.empty() || line[0] == '#' || line[0] == ';') continue;
            const size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            const std::string key = trimmed(line.substr(0, eq)), val = trimmed(line.substr(eq + 1));
            if (key == "source") srcFiles.push_back(val);
            else if (key == "include_dir") incDirs.push_back((base / val).string());
            else {
                if (key == "profile" && profilePath.empty() && fs::path(val).extension() == ".profile") profilePath = (base / val).string();
                if (fs::is_regular_file(base / val)) otherFiles.push_back(val);
            }
        }
    } else {
        base = fs::absolute(fs::path(inputs[0])).parent_path();
        for (const std::string& in : inputs) srcFiles.push_back(fs::relative(fs::absolute(in), base).generic_string());
    }
    if (!profilePath.empty()) {
        std::string text;
        std::vector<std::string> errs;
        if (!readFile(profilePath, text) || !opt.profile.load(text, errs)) { std::fprintf(stderr, "asmc: cannot read the profile %s\n", profilePath.c_str()); return 2; }
    }
    const fs::path dir = fs::absolute(fs::path(dirArg));
    std::error_code ec;
    if (fs::equivalent(dir, base, ec)) { std::fprintf(stderr, "asmc: --upgrade-v24 needs another folder than the sources' (%s): the originals stay as they are\n", base.string().c_str()); return 2; }
    fs::create_directories(dir, ec);
    if (!fs::is_directory(dir)) { std::fprintf(stderr, "asmc: cannot make %s\n", dir.string().c_str()); return 2; }

    std::vector<asmcore::Source> sources;
    for (const std::string& rel : srcFiles) {
        asmcore::Source s;
        s.name = (base / rel).lexically_normal().generic_string();
        if (!readFile(s.name, s.text)) { std::fprintf(stderr, "asmc: cannot read %s\n", s.name.c_str()); return 2; }
        sources.push_back(s);
    }
    auto diskResolver = [&](const std::string& from, const std::string& name, asmcore::Source& out) {
        std::vector<fs::path> tries{fs::path(from).parent_path() / name};
        for (auto& d : incDirs) tries.push_back(fs::path(d) / name);
        for (auto& p : tries) if (readFile(p, out.text)) { out.name = fs::absolute(p).lexically_normal().generic_string(); return true; }
        return false;
    };
    const asmcore::UpgradeResult u = asmcore::upgradeV24(sources, diskResolver, opt.profile, today());

    // write: every file read (changed or not) and the project's other files, at the same place under DIR
    std::map<std::string, std::string> upgraded;                         // original absolute name -> new absolute name
    std::vector<std::string> notWritten;
    bool io = true;
    auto target = [&](const std::string& abs, fs::path& out) {
        const fs::path rel = fs::path(abs).lexically_relative(base);
        if (rel.empty() || *rel.begin() == "..") return false;
        out = dir / rel;
        return true;
    };
    for (const asmcore::UpgradedFile& f : u.files) {
        fs::path out;
        if (!target(f.name, out)) { if (f.changed) notWritten.push_back(f.name); continue; }
        fs::create_directories(out.parent_path(), ec);
        io &= writeText(out, f.text);
        upgraded[f.name] = out.generic_string();
    }
    for (const std::string& rel : otherFiles) {
        fs::create_directories((dir / rel).parent_path(), ec);
        fs::copy_file(base / rel, dir / rel, fs::copy_options::overwrite_existing, ec);
        if (ec) std::fprintf(stderr, "asmc: cannot write %s: %s\n", (dir / rel).string().c_str(), ec.message().c_str());
        io &= !ec;
    }
    if (!acproj.empty()) {
        fs::copy_file(acproj, dir / fs::path(acproj).filename(), fs::copy_options::overwrite_existing, ec);
        if (ec) std::fprintf(stderr, "asmc: cannot write %s: %s\n", (dir / fs::path(acproj).filename()).string().c_str(), ec.message().c_str());
        io &= !ec;
    }

    // assemble what was written
    std::vector<asmcore::Source> outSources;
    for (const asmcore::Source& s : sources) {
        asmcore::Source o;
        o.name = upgraded.count(s.name) ? upgraded[s.name] : s.name;
        readFile(o.name, o.text);
        outSources.push_back(o);
    }
    std::vector<std::string> outInc;
    for (const std::string& d : incDirs) {
        fs::path o;
        outInc.push_back(target(fs::absolute(d).lexically_normal().generic_string(), o) ? o.string() : d);
    }
    auto outResolver = [&](const std::string& from, const std::string& name, asmcore::Source& out) {
        std::vector<fs::path> tries{fs::path(from).parent_path() / name};
        for (auto& d : outInc) tries.push_back(fs::path(d) / name);
        for (auto& p : tries) if (readFile(p, out.text)) { out.name = p.generic_string(); return true; }
        return false;
    };
    const asmcore::Result r = asmcore::assemble(outSources, outResolver, opt);

    std::string report = u.report("v24 -> v31 upgrade of " + (acproj.empty() ? base.generic_string() : acproj) + " (" + today() + ") into " + dir.generic_string());
    for (const std::string& n : notWritten) report += "\nNOT WRITTEN (outside " + base.generic_string() + "): " + n + " - upgrade it on its own\n";
    report += "\nAssembling the upgraded files: " + std::string(r.ok ? "OK" : "FAILED") + " (" + std::to_string(r.errorCount()) + " error(s), " + std::to_string(r.warningCount()) + " warning(s))\n";
    report += r.diagnosticsText();
    io &= writeText(dir / "V24_UPGRADE_REPORT.txt", report);
    std::fputs(report.c_str(), stdout);
    if (!io) { std::fprintf(stderr, "asmc: could not write everything to %s\n", dir.string().c_str()); return 2; }
    return r.ok && u.count("TODO") == 0 && notWritten.empty() ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
    asmcore::Options opt;
    std::vector<std::string> inputs, incDirs;
    std::string prefix, profilePath, paramsPath;
    std::vector<std::string> paramArgs;
    bool withParams = false;
    asmcore::SimParams params;
    bool profileGaps = false, showReadiness = false;
    std::string upgradeDir;
    bool summary = false, list = false, map = false, dbg = false, hex = false, printProfile = false, artifacts = false, eeprom = false;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto need = [&](const char* what) -> const char* {
            if (i + 1 >= argc) { std::fprintf(stderr, "asmc: %s needs a value\n", what); std::exit(2); }
            return argv[++i];
        };
        if (a == "-h" || a == "--help") { usage(); return 0; }
        else if (a == "-o") prefix = need("-o");
        else if (a == "--call-model") {
            std::string m = need("--call-model");
            if (m == "inline") opt.callModel = asmcore::CallModel::Inline;
            else if (m == "softret") opt.callModel = asmcore::CallModel::SoftRet;
            else { std::fprintf(stderr, "asmc: --call-model must be inline or softret\n"); return 2; }
        }
        else if (a == "--profile") profilePath = need("--profile");
        else if (a == "-I") incDirs.push_back(need("-I"));
        else if (a == "--list") list = true;
        else if (a == "--map") map = true;
        else if (a == "--summary") summary = true;
        else if (a == "--upgrade-v24") upgradeDir = need("--upgrade-v24");
        else if (a == "--dbg") dbg = true;
        else if (a == "--hex") hex = true;
        else if (a == "--eeprom") eeprom = true;
        else if (a == "--artifacts") artifacts = true;
        else if (a == "--wcet") opt.wcetQueries.push_back(need("--wcet"));
        else if (a == "--params") { paramsPath = need("--params"); withParams = true; }
        else if (a == "--param") { paramArgs.push_back(need("--param")); withParams = true; }
        else if (a == "--fetch-time") withParams = true;
        else if (a == "--pad-tables") opt.padTables = true;
        else if (a == "--werror") opt.werror = true;
        else if (a == "--dataflow") {
            std::string m = need("--dataflow");
            if (m == "off") opt.dataflow = asmcore::DataflowMode::Off;
            else if (m == "warn") opt.dataflow = asmcore::DataflowMode::Warn;
            else if (m == "error") opt.dataflow = asmcore::DataflowMode::Error;
            else { std::fprintf(stderr, "asmc: --dataflow must be off, warn or error\n"); return 2; }
        }
        else if (a == "--no-warn") opt.suppress.push_back(need("--no-warn"));
        else if (a == "--print-profile") printProfile = true;
        else if (a == "--profile-gaps") profileGaps = true;
        else if (a == "--readiness") showReadiness = true;
        else if (a == "--explain") {
            std::string code = need("--explain");
            for (auto& ch : code) ch = (char)std::toupper((unsigned char)ch);
            std::string t = asmcore::explainDiagnostic(code);
            if (t.empty()) { std::fprintf(stderr, "asmc: no diagnostic %s (try --list-codes)\n", code.c_str()); return 2; }
            std::fputs(t.c_str(), stdout);
            return 0;
        }
        else if (a == "--list-codes") {
            for (const asmcore::DiagInfo& d : asmcore::allDiagnostics()) std::printf("%-5s %-28s %s\n", d.code, d.specName, d.title);
            return 0;
        }
        else if (!a.empty() && a[0] == '-') { std::fprintf(stderr, "asmc: unknown option %s (try --help)\n", a.c_str()); return 2; }
        else inputs.push_back(a);
    }
    if (!profilePath.empty()) {
        std::string text;
        if (!readFile(profilePath, text)) { std::fprintf(stderr, "asmc: cannot read profile %s\n", profilePath.c_str()); return 2; }
        std::vector<std::string> errs;
        if (!opt.profile.load(text, errs)) { for (auto& e : errs) std::fprintf(stderr, "%s: %s\n", profilePath.c_str(), e.c_str()); return 2; }
    }
    if (!paramsPath.empty()) {                                           // hardware parameters: a file, then the command line
        std::string text;
        std::vector<std::string> errs;
        if (!readFile(paramsPath, text)) { std::fprintf(stderr, "asmc: cannot read %s\n", paramsPath.c_str()); return 2; }
        if (!params.load(text, errs)) { for (auto& e : errs) std::fprintf(stderr, "%s: %s\n", paramsPath.c_str(), e.c_str()); return 2; }
    }
    for (const std::string& pa : paramArgs) {
        const size_t eq = pa.find('=');
        std::string err;
        if (eq == std::string::npos || !params.set(pa.substr(0, eq), pa.substr(eq + 1), err)) {
            std::fprintf(stderr, "asmc: --param %s: %s\n", pa.c_str(), err.empty() ? "expected KEY=VALUE" : err.c_str());
            return 2;
        }
    }
    params.apply(opt.profile.latency);                                   // the cycle model: the parameters win over the profile, as in the simulator
    if (showReadiness) {
        std::fputs(asmcore::readinessText(asmcore::readiness(opt.profile, withParams ? &params : nullptr)).c_str(), stdout);
        return 0;
    }
    if (profileGaps) {
        const std::vector<asmcore::ProfileGap> gaps = asmcore::profileGaps(opt.profile);
        if (gaps.empty()) { std::printf("profile %s: every group that needs confirmation is confirmed\n", opt.profile.profileId.c_str()); return 0; }
        std::printf("profile %s: %zu group(s) are planning values nobody has confirmed against the hardware (images, timing and WCET are planning-only):\n\n", opt.profile.profileId.c_str(), gaps.size());
        for (const asmcore::ProfileGap& g : gaps) {
            std::printf("  %s (%s)\n    %s\n    keys:", g.title.c_str(), g.group.c_str(), g.why.c_str());
            for (const std::string& k : g.keys) std::printf(" %s", k.c_str());
            std::printf("\n\n");
        }
        std::printf("Confirm a group once the hardware owner has checked it: add  confirmed = <group>, ...  to the profile.\n");
        return 0;
    }
    if (printProfile) { std::fputs(opt.profile.dump().c_str(), stdout); return 0; }
    if (inputs.empty()) { usage(); return 2; }
    if (!upgradeDir.empty()) return upgradeV24(inputs, incDirs, profilePath, opt, upgradeDir);

    std::vector<asmcore::Source> sources;
    for (auto& in : inputs) {
        asmcore::Source s;
        s.name = in;
        if (!readFile(in, s.text)) { std::fprintf(stderr, "asmc: cannot read %s\n", in.c_str()); return 2; }
        sources.push_back(s);
    }
    if (prefix.empty()) prefix = fs::path(inputs[0]).replace_extension("").string();

    auto resolver = [&](const std::string& from, const std::string& name, asmcore::Source& out) {
        std::vector<fs::path> tries;
        tries.push_back(fs::path(from).parent_path() / name);
        for (auto& d : incDirs) tries.push_back(fs::path(d) / name);
        for (auto& p : tries) {
            if (readFile(p, out.text)) { out.name = p.string(); return true; }
        }
        return false;
    };

    // --params / --param / --fetch-time: the cycle model and the fetch time of the simulator (what AssemblyCoreIDE builds with)
    asmcore::sim::FetchTimes fetch;
    asmcore::Result r;
    if (withParams) {
        asmcore::sim::SimConfig cfg;
        cfg.params = params;
        r = asmcore::sim::assembleWithFetch(sources, resolver, opt, cfg, &fetch);
    } else r = asmcore::assemble(sources, resolver, opt);
    std::fputs(r.diagnosticsText().c_str(), stderr);
    if (!r.diags.empty()) std::fprintf(stderr, "asmc: 'asmc --explain %s' says what a code means and how to fix it (asmc --list-codes lists them all)\n", r.diags[0].code.c_str());
    if (summary) std::fputs(asmcore::formatSummary(asmcore::buildSummary(r, opt.profile)).c_str(), stdout);
    if (!r.ok) {
        std::fprintf(stderr, "asmc: %d error(s), %d warning(s); nothing written\n", r.errorCount(), r.warningCount());
        return 1;
    }
    // The output files: a missing folder is made (out_file.h). At the first file that cannot be written its name and
    // the reason go to stderr and nothing more is written; "-> FILE" is printed only for files that were written.
    bool io = true;
    auto putFile = [&](const std::string& p, const void* data, size_t n) { if (io) io = writeFile(p, data, n); return io; };
    auto putText = [&](const std::string& p, const std::string& t) { return putFile(p, t.data(), t.size()); };
    for (asmcore::Domain d : {asmcore::Domain::Main, asmcore::Domain::Peri}) {
        const asmcore::DomainImage& im = r.image(d);
        if (!im.present) continue;
        std::string base = prefix + (d == asmcore::Domain::Main ? ".main" : ".peri");
        putFile(base + ".bin", im.bytes.data(), im.bytes.size());
        putText(base + ".layout.json", r.layoutJson(d));                         // the sideband ImageLayout: never inside the .bin
        if (hex) putText(base + ".hex", r.intelHex(d));
        if (io) std::printf("%s: code %u bytes, image %zu bytes -> %s.bin\n", asmcore::domainName(d), im.codeSize, im.bytes.size(), base.c_str());
    }
    if (artifacts) {
        putText(prefix + ".sram.hex", r.sramWordsHex());
        putText(prefix + ".boot.json", r.bootPlanJson());
        putText(prefix + ".memory.json", r.memoryProofJson());
        putText(prefix + ".sections.json", r.sectionMapJson());
        putText(prefix + ".descriptors.json", r.descriptorMapJson());
        putText(prefix + ".services.json", r.servicesJson());
        putText(prefix + ".events.json", r.eventVectorsJson());
        putText(prefix + ".validation.json", r.validationReportJson());
        putText(prefix + ".manifest.json", r.buildManifestJson(sources));
    }
    if (artifacts && io) {
        const std::vector<asmcore::ProfileGap> gaps = asmcore::profileGaps(opt.profile);
        if (!gaps.empty()) std::printf("note: %zu profile group(s) are unconfirmed planning values, so the images and timing are planning-only (asmc --profile-gaps)\n", gaps.size());
    }
    if (eeprom && io) {
        std::vector<uint8_t> image;
        asmcore::EepromMap emap;
        std::string err;
        if (!asmcore::buildEeprom(r, opt.profile, image, emap, err)) { std::fprintf(stderr, "asmc: EEPROM image: %s\n", err.c_str()); return 1; }
        putFile(prefix + ".eeprom.bin", image.data(), image.size());
        putText(prefix + ".eeprom.hex", asmcore::intelHex(image));
        putText(prefix + ".eeprom.json", emap.json());
        putText(prefix + ".eeprom.sym", asmcore::eepromSymbols(r).json());                  // the names (kept apart: the image can be passed on without them)
        if (io) {
            std::printf("EEPROM: %zu bytes -> %s.eeprom.bin (", image.size(), prefix.c_str());
            for (int i = 0; i < asmcore::ER_COUNT; i++) std::printf("%s%s @0x%04X %u", i ? ", " : "", asmcore::eepromRegionName(i), emap.region[i].addr, emap.region[i].size);
            std::printf(")\n");
        }
    }
    if (list) putText(prefix + ".lst", r.listing());
    if (map) putText(prefix + ".map", r.map());
    if (dbg) putText(prefix + ".dbg.json", r.debugJson());
    if (!io) { std::fprintf(stderr, "asmc: could not write an output file; the build stopped there\n"); return 2; }
    for (const asmcore::WcetResult& w : r.wcet)
        std::printf("WCET %s: %s\n", w.name.c_str(), !w.bounded ? "unbounded"
                    : (std::to_string(w.cycles) + " cycles" + (w.fetchCycles ? " (" + std::to_string(w.cycles - w.fetchCycles) + " executing + " + std::to_string(w.fetchCycles) + " fetching the instructions)" : std::string())).c_str());
    {
        const asmcore::Readiness rd = r.readinessSet ? r.readiness : asmcore::readiness(opt.profile);
        if (!r.wcet.empty() && rd.level < 2)
            std::printf("the WCET is planning-only, not a guarantee: readiness is %s (asmc --readiness says what is missing)\n", asmcore::readinessName(rd.level));
        if (artifacts) std::printf("readiness: %s (asmc --readiness)\n", asmcore::readinessName(rd.level));
    }
    if (!fetch.model.empty() && !r.wcet.empty())
        std::printf("fetch time counted as: %s; waiting for the other sequencer (shared bus, arbiters) is not counted\n", fetch.model.c_str());
    if (r.warningCount()) std::printf("%d warning(s)\n", r.warningCount());
    return 0;
}
