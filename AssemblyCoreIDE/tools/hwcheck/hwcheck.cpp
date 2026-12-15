// acide_hwcheck: see hwcheck.h.
#include "hwcheck.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <sstream>

#include "adapters/adapter_watch.h"
#include "adapters/lease_book.h"
#include "asmcore/hardware.h"
#include "dispatcher.h"
#include "edge_plan.h"
#include "hardware_link.h"
#include "hw_report.h"
#include "live_relay.h"
#include "project.h"
#include "workspace.h"

namespace acide {
namespace hwcheck {

namespace {

std::string hx(int v) {
    char b[8];
    std::snprintf(b, sizeof b, "0x%02X", v & 0xFF);
    return b;
}
std::string bx(int v) {
    char b[4];
    std::snprintf(b, sizeof b, "%02X", v & 0xFF);
    return b;
}

// Everything printed: to `out` as it comes (watch is live), and kept for --out.
struct Printer {
    std::ostream& out;
    std::ostringstream kept;
    void line(const std::string& s) {
        out << s << "\n";
        out.flush();
        kept << s << "\n";
    }
};

struct Args {
    std::string command;
    std::map<std::string, std::string> opt;                // "--type" -> "ch347"
    bool help = false;
};

bool parseInt(const std::string& s, int& v) {
    if (s.empty() || s.size() > 9) return false;
    for (char c : s) if (c < '0' || c > '9') return false;
    v = std::stoi(s);
    return true;
}

std::string toSlash(std::string p) {
    std::replace(p.begin(), p.end(), '\\', '/');
    return p;
}

std::string absPath(const Env& env, const std::string& p) { return joinPath(env.cwd, toSlash(p)); }

std::string adapterLabel(const adapters::AdapterInfo& a) { return a.label.empty() ? a.id.type + " #" + std::to_string(a.id.index) : a.label; }

std::string adapterLine(const adapters::AdapterInfo& a) {
    std::string l = adapterLabel(a) + "  type=" + a.id.type + " index=" + std::to_string(a.id.index) +
                    " serial=" + (a.id.serial.empty() ? std::string("-") : a.id.serial);
    if (!a.reportsNack) l += " no-nack";
    if (!a.description.empty()) l += "  \"" + a.description + "\"";
    return l;
}

// The registered types: the core table's order first, then any other.
std::vector<std::string> typesOf(adapters::LinkRegistry& reg) {
    std::vector<std::string> v, all = reg.types();
    for (const asmcore::HwConnectionType& t : asmcore::hwConnectionTypes())
        if (std::find(all.begin(), all.end(), t.name) != all.end()) v.push_back(t.name);
    for (const std::string& t : all)
        if (std::find(v.begin(), v.end(), t) == v.end()) v.push_back(t);
    return v;
}

struct Listing {
    std::vector<std::string> types;
    std::map<std::string, std::vector<adapters::AdapterInfo>> byType;
    std::vector<std::pair<std::string, std::string>> problems;    // type -> why it cannot be listed
};

Listing listAll(adapters::LinkRegistry& reg) {
    Listing l;
    l.types = typesOf(reg);
    for (const std::string& t : l.types) {
        std::vector<adapters::AdapterInfo> found;
        std::string why;
        if (!reg.provider(t)->list(found, why)) l.problems.push_back({t, why.empty() ? std::string("it cannot list its adapters") : why});
        else l.byType[t] = found;
    }
    return l;
}

std::string platformLine() { return "platform: " + platformName(); }

std::string libraryLine() {
    return std::string("AutoDetectDevice library: ") + (adapters::builtWithAdapterLibrary() ? "linked" : "not in this build");
}

// The sensor definitions of the library folder (every .achw in it, by name).
std::vector<asmcore::HwSensor> readLibrary(IFileSystem& fs, const std::string& dir, std::vector<std::string>& problems) {
    std::vector<asmcore::HwSensor> v;
    std::vector<std::string> names = fs.list(dir);
    std::sort(names.begin(), names.end());
    for (const std::string& n : names) {
        if (n.size() < 6 || n.compare(n.size() - 5, 5, ".achw") != 0) continue;
        std::vector<asmcore::HwSensor> one;
        std::vector<std::string> errs;
        if (readSensorFile(fs, dir + "/" + n, one, errs)) v.insert(v.end(), one.begin(), one.end());
        else problems.push_back(n + ": " + (errs.empty() ? std::string("cannot be read") : errs[0]));
    }
    return v;
}

// --project: the project file and its hardware description, read only. "" = read (or no --project); otherwise why not.
struct ProjectHw {
    std::string file, hardware;                          // absolute; hardware "" = the project has none
    asmcore::Hardware hw;
};
std::string readProject(Env& env, const std::string& arg, ProjectHw& p) {
    p.file = absPath(env, arg);
    Workspace ws(env.fs);
    std::vector<std::string> errs;
    if (!ws.openProject(p.file, errs)) return "the project " + p.file + " cannot be read: " + (errs.empty() ? std::string("?") : errs[0]);
    const Project& pr = ws.project();
    if (pr.hardware.empty()) return std::string();
    p.hardware = pr.absolute(pr.hardware);
    errs.clear();
    if (!loadHardware(ws, p.hardware, p.hw, errs))
        return "the hardware description " + p.hardware + " cannot be read: " + (errs.empty() ? std::string("?") : errs[0]);
    return std::string();
}

const char* kCommon[] = {"--out", "--ch341-driver"};

bool allowed(const std::string& command, const std::string& o) {
    for (const char* c : kCommon) if (o == c) return true;
    if (command == "watch") return o == "--seconds";
    if (command == "scan") return o == "--type" || o == "--serial" || o == "--index" || o == "--khz" || o == "--project" || o == "--sensors";
    if (command == "report") return o == "--project";
    return false;
}

// ---- the commands ------------------------------------------------------------------------------------------------------------------------
int cmdList(Env& env, adapters::LinkRegistry& reg, Printer& p, const std::string& driver) {
    p.line(env.program + " list, " + (env.now ? env.now() : hwReportNow()));
    p.line(platformLine());
    p.line(libraryLine());
    p.line("CH341 driver: " + driver);
    const Listing l = listAll(reg);
    int total = 0;
    for (const std::string& t : l.types) {
        auto prob = std::find_if(l.problems.begin(), l.problems.end(), [&](const std::pair<std::string, std::string>& x) { return x.first == t; });
        if (prob != l.problems.end()) { p.line(t + ": cannot be listed -- " + prob->second); continue; }
        const std::vector<adapters::AdapterInfo>& v = l.byType.at(t);
        if (v.empty()) { p.line(t + ": none plugged in"); continue; }
        p.line(t + ": " + std::to_string(v.size()) + " adapter(s)");
        for (const adapters::AdapterInfo& a : v) p.line("  " + adapterLine(a));
        total += (int)v.size();
    }
    p.line("total: " + std::to_string(total) + " adapter(s) listed, " + std::to_string(l.problems.size()) + " type(s) cannot be listed, " +
           std::to_string(l.types.size()) + " type(s) registered");
    return ExitOk;
}

int cmdWatch(Env& env, adapters::LinkRegistry& reg, Printer& p, int seconds) {
    auto now = [&] { return env.now ? env.now() : hwReportNow(); };
    p.line(env.program + " watch, " + now());
    p.line(platformLine());
    p.line(libraryLine());
    std::shared_ptr<adapters::IHotplugSource> src = env.hotplug ? env.hotplug() : adapters::makeBuiltInHotplug();
    auto disp = std::make_shared<QueueDispatcher>();
    adapters::LeaseBook book;                                        // this process holds no adapter
    adapters::AdapterWatch w(reg, disp, src, book);
    int arrived = 0, removed = 0;
    w.arrived.connect([&](const adapters::AdapterInfo& a) { arrived++; p.line(now() + "  plugged in   " + adapterLine(a)); });
    w.removed.connect([&](const adapters::AdapterInfo& a) { removed++; p.line(now() + "  pulled out   " + adapterLine(a)); });
    std::string why;
    const bool watching = w.start(why);
    disp->runPending();
    p.line("adapters now: " + std::to_string(w.adapters().size()));
    for (const adapters::AdapterStatus& s : w.adapters()) p.line("  " + adapterLine(s.info));
    for (const auto& pr : w.problems()) p.line("  " + pr.first + ": cannot be listed -- " + pr.second);
    if (!watching) {
        p.line("plug-in watching: off -- " + (why.empty() ? src->unavailable() : why));
        p.line("nothing to watch: plug-ins and pull-outs cannot be seen on this PC (list again with 'acide_hwcheck list')");
        return ExitOk;
    }
    p.line("plug-in watching: on");
    p.line("watching for " + std::to_string(seconds) + " s: plug in or pull out an adapter (Ctrl+C stops)");
    if (env.onWatching) env.onWatching();
    bool stopped = false;
    disp->pumpUntil([&] { return stopped = env.stopRequested && env.stopRequested(); }, seconds * 1000);
    w.stop();
    disp->runPending();
    p.line(std::string(stopped ? "stopped" : "time is up") + ": " + std::to_string(arrived) + " plugged in, " + std::to_string(removed) + " pulled out");
    return ExitOk;
}

int cmdScan(Env& env, adapters::LinkRegistry& reg, Printer& p, std::ostream& err, const Args& a, const std::string& driver) {
    const std::string type = a.opt.at("--type");
    const asmcore::HwConnectionType* ct = asmcore::findHwConnectionType(type);
    if (!ct && !reg.has(type)) {
        std::string known;
        for (const std::string& t : typesOf(reg)) known += (known.empty() ? "" : " ") + t;
        err << "acide_hwcheck: unknown connection type '" << type << "' (known: " << known << ")\n";
        return ExitUsage;
    }
    if (a.opt.count("--serial") && a.opt.count("--index")) {
        err << "acide_hwcheck: give --serial or --index, not both\n";
        return ExitUsage;
    }
    int index = 0, khz = 0;
    if (a.opt.count("--index") && !parseInt(a.opt.at("--index"), index)) {
        err << "acide_hwcheck: --index needs a number (0 = the first adapter of the type)\n";
        return ExitUsage;
    }
    if (a.opt.count("--khz")) {
        bool ok = parseInt(a.opt.at("--khz"), khz) && khz > 0;
        if (ok && ct && !ct->speeds.empty()) ok = std::find(ct->speeds.begin(), ct->speeds.end(), khz) != ct->speeds.end();
        if (!ok) {
            std::string sp;
            if (ct) for (int s : ct->speeds) sp += (sp.empty() ? "" : " ") + std::to_string(s);
            err << "acide_hwcheck: --khz needs one of the speeds of " << type << (sp.empty() ? std::string() : ": " + sp) << "\n";
            return ExitUsage;
        }
    }
    // the project (read only) and the sensor library
    ProjectHw proj;
    if (a.opt.count("--project")) {
        const std::string why = readProject(env, a.opt.at("--project"), proj);
        if (!why.empty()) { err << "acide_hwcheck: " << why << "\n"; return ExitUsage; }
    }
    std::string libDir;
    if (a.opt.count("--sensors")) {
        libDir = absPath(env, a.opt.at("--sensors"));
        if (!env.fs->isDir(libDir) && env.fs->list(libDir).empty()) {
            err << "acide_hwcheck: the sensor folder " << libDir << " cannot be read\n";
            return ExitUsage;
        }
    } else {
        if (!env.acideHome.empty()) libDir = findSensorLibrary(*env.fs, toSlash(env.acideHome));
        if (libDir.empty() && !env.exeDir.empty()) libDir = findSensorLibrary(*env.fs, toSlash(env.exeDir));
    }
    std::vector<std::string> libProblems;
    const std::vector<asmcore::HwSensor> lib = libDir.empty() ? std::vector<asmcore::HwSensor>() : readLibrary(*env.fs, libDir, libProblems);

    p.line(env.program + " scan, " + (env.now ? env.now() : hwReportNow()));
    p.line(platformLine());
    p.line(libraryLine());
    p.line("CH341 driver: " + driver);
    if (proj.file.empty()) p.line("project: (none) -- planned against an empty hardware description");
    else p.line("project: " + proj.file + (proj.hardware.empty() ? std::string("  (no hardware description: planned against an empty one)")
                                                              : "  hardware: " + proj.hardware));
    if (libDir.empty()) p.line("sensor library: not found (looked in ACIDE_HOME and above the program's folder; --sensors DIR names one)");
    else p.line("sensor library: " + libDir + "  " + std::to_string(lib.size()) + " definition(s)");
    for (const std::string& s : libProblems) p.line("  skipped " + s);
    const std::vector<ScanProbe> probes = edgeProbes(proj.hw, lib);
    p.line("identities: " + std::to_string(probes.size()));
    for (const ScanProbe& pr : probes)
        p.line("  " + pr.sensor + "  register " + hx(pr.reg) + " reads " + hx(pr.value) + (pr.addr >= 0 ? "  default address " + hx(pr.addr) : std::string()));

    // which adapter
    adapters::AdapterInfo adapter;
    adapter.id.type = type;
    adapter.id.index = index;
    adapter.reportsNack = ct ? ct->reportsNack : true;
    std::vector<adapters::AdapterInfo> listed;
    std::string why;
    const bool canList = reg.provider(type)->list(listed, why);
    if (canList) {
        const adapters::AdapterInfo* pick = nullptr;
        for (const adapters::AdapterInfo& x : listed) {
            const bool hit = a.opt.count("--serial") ? x.id.serial == a.opt.at("--serial") : a.opt.count("--index") ? x.id.index == index : true;
            if (hit) { pick = &x; break; }                         // neither given: the first one listed
        }
        if (!pick) {
            std::string what = a.opt.count("--serial") ? " with serial " + a.opt.at("--serial") : a.opt.count("--index") ? " with index " + std::to_string(index) : "";
            p.line("adapter: no " + type + " adapter" + what + " is plugged in (" + std::to_string(listed.size()) + " listed)");
            for (const adapters::AdapterInfo& x : listed) p.line("  " + adapterLine(x));
            return ExitNoAdapter;
        }
        adapter = *pick;
        p.line("adapter: " + adapterLine(adapter));
    } else {
        if (a.opt.count("--serial")) {
            p.line("adapter: no " + type + " adapter with serial " + a.opt.at("--serial") + " can be found: " + type + " cannot be listed -- " + why);
            return ExitNoAdapter;
        }
        adapter.label = (ct ? ct->title : type) + " #" + std::to_string(index);
        p.line("adapter: " + type + " cannot be listed -- " + why);
        p.line("  trying index " + std::to_string(index) + " without a listing");
    }

    // the scan
    const EdgePlan shape = planEdge(proj.hw, adapter, {}, lib);         // the connection a plan adds: its type and default speed
    asmcore::HwConnection c = shape.connection;
    if (khz > 0) c.speed = khz;
    HwReport::Scan s;
    s.adapter = adapter;
    s.khz = c.speed;
    s.when = env.now ? env.now() : hwReportNow();
    s.error = scanConnection(c, edgePick(adapter), probes, s.hits);
    for (const std::string& l : formatScanLines(s)) p.line(l);
    if (!s.error.empty()) return ExitScanFailed;

    // the plan the IDE would offer: shown only
    const EdgePlan plan = planEdge(proj.hw, adapter, s.hits, lib);
    p.line("plan (dry run: nothing is written)");
    p.line("  connection " + plan.connection.name + "  type=" + plan.connection.type + " speed=" + std::to_string(plan.connection.speed) +
           " kHz  adapter=" + (plan.adapter.id.serial.empty() ? "index " + std::to_string(plan.adapter.id.index) : "serial " + plan.adapter.id.serial));
    for (const EdgePlan::Device& d : plan.devices) {
        std::string l = "  device " + d.device.name + "  sensor=" + d.device.sensor + " DeviceMap=" + std::to_string(d.device.index) +
                        " address=" + hx(d.device.addr) + " real=" + hx(d.realAddr) + " live over " + plan.connection.name;
        if (d.fromLibrary) l += "  (definition from the sensor library)";
        if (!d.note.empty()) l += "  note: " + d.note;
        p.line(l);
    }
    for (const EdgePlan::Unknown& u : plan.unknown) {
        std::string bytes;
        for (size_t i = 0; i < u.bytes.size(); i++) bytes += (i ? " " : "") + bx((int)i) + "=" + bx(u.bytes[i]);
        p.line("  unknown " + hx(u.addr) + "  " + (bytes.empty() ? std::string("-") : bytes) + "  (identity not known: listed only)");
    }
    for (const EdgePlan::Skipped& k : plan.skipped) p.line("  skipped " + hx(k.addr) + " " + k.sensor + ": " + k.why);
    p.line("  " + std::to_string(plan.devices.size()) + " device(s), " + std::to_string(plan.unknown.size()) + " unknown, " +
           std::to_string(plan.skipped.size()) + " skipped");
    if (!plan.empty()) {
        asmcore::Hardware copy = proj.hw;                                  // checked in memory only
        std::vector<std::string> msgs;
        std::string e;
        p.line(applyEdgePlan(copy, plan, msgs, e) ? "  check: the changes pass validateHardware" : "  check: refused -- " + e);
    } else {
        p.line("  no known sensor: the IDE would offer nothing to add");
    }
    return ExitOk;
}

int cmdReport(Env& env, adapters::LinkRegistry& reg, Printer& p, std::ostream& err, const Args& a, const std::string& driver,
              const std::string& driverNote) {
    HwReport r;
    r.program = env.program;
    r.platform = platformName();
    r.libraryLinked = adapters::builtWithAdapterLibrary();
    r.ch341Driver = driver;
    std::shared_ptr<adapters::IHotplugSource> src = env.hotplug ? env.hotplug() : adapters::makeBuiltInHotplug();
    r.hotplug = src->unavailable();
    const Listing l = listAll(reg);
    r.types = l.types;
    for (const std::string& t : l.types) {
        auto it = l.byType.find(t);
        if (it == l.byType.end()) continue;
        for (const adapters::AdapterInfo& x : it->second) {
            adapters::AdapterStatus s;
            s.info = x;
            r.adapters.push_back(s);
        }
    }
    r.problems = l.problems;
    r.settings.push_back({"live.ch341_driver", driverNote});
    if (a.opt.count("--project")) {
        ProjectHw proj;
        const std::string why = readProject(env, a.opt.at("--project"), proj);
        if (!why.empty()) { err << "acide_hwcheck: " << why << "\n"; return ExitUsage; }
        r.project = proj.file;
        for (const asmcore::HwConnection& c : proj.hw.connections) {
            HwReport::Connection rc;
            rc.name = c.name;
            rc.type = c.type;
            rc.pick = adapters::AdapterPick(0);                            // the IDE's local choice is not known here: the first adapter
            for (const adapters::AdapterStatus& s : r.adapters) rc.found |= adapters::sameAdapter(rc.pick.idOf(c.type), s.info.id);
            r.connections.push_back(rc);
        }
    }
    std::istringstream text(formatHwReport(r));
    for (std::string line; std::getline(text, line);) p.line(line);
    if (!r.connections.empty()) p.line("(connections are shown with adapter index 0: acide_hwcheck does not read the IDE's local settings)");
    return ExitOk;
}

}  // namespace

std::string platformName() {
    std::string os =
#if defined(_WIN32)
        "Windows";
#elif defined(__APPLE__)
        "macOS";
#elif defined(__linux__)
        "Linux";
#else
        "unknown OS";
#endif
    os += sizeof(void*) == 8 ? " x64" : " x86";
#if defined(_MSC_VER)
    os += " (MSVC)";
#elif defined(__clang__)
    os += " (Clang)";
#elif defined(__GNUC__)
    os += " (GCC)";
#endif
    return os;
}

std::string usageText() {
    return
        "usage: acide_hwcheck COMMAND [options]\n"
        "  list                                   the USB-I2C adapters plugged in now, per connection type, and the types that\n"
        "                                         cannot be listed (and why)\n"
        "  watch [--seconds N]                    print each adapter plugged in or pulled out, with the time, for N seconds\n"
        "                                         (default 30; Ctrl+C stops)\n"
        "  scan --type T [--serial S | --index N] [--khz K] [--project X.acproj] [--sensors DIR]\n"
        "                                         scan addresses 0x08..0x77 of one adapter, then show the plan the IDE would make\n"
        "                                         from it (dry run: no file is written)\n"
        "  report [--project X.acproj]            the adapter report (as Help > Adapter Diagnostics in the IDE)\n"
        "common options:\n"
        "  --out FILE                             also write the output to FILE\n"
        "  --ch341-driver library|sdk             which code reaches a CH341 (default: library when this build has it)\n"
        "  --help                                 this text\n"
        "exit codes: 0 ok, 2 usage error, 3 no adapter of that type / serial / index, 4 scan failed or adapter could not be opened\n";
}

int hwcheckRun(const std::vector<std::string>& args, std::ostream& out, std::ostream& err, Env& env) {
    Args a;
    for (size_t i = 0; i < args.size(); i++) {
        const std::string& s = args[i];
        if (s == "--help" || s == "-h" || s == "help") { a.help = true; continue; }
        if (s.size() > 2 && s.compare(0, 2, "--") == 0) {
            if (i + 1 >= args.size()) { err << "acide_hwcheck: " << s << " needs a value\n" << usageText(); return ExitUsage; }
            if (a.opt.count(s)) { err << "acide_hwcheck: " << s << " is given twice\n"; return ExitUsage; }
            a.opt[s] = args[++i];
            continue;
        }
        if (!a.command.empty()) { err << "acide_hwcheck: unexpected argument '" << s << "'\n" << usageText(); return ExitUsage; }
        a.command = s;
    }
    if (a.help) { out << usageText(); return ExitOk; }
    if (a.command.empty()) { err << "acide_hwcheck: no command given\n" << usageText(); return ExitUsage; }
    if (a.command != "list" && a.command != "watch" && a.command != "scan" && a.command != "report") {
        err << "acide_hwcheck: unknown command '" << a.command << "'\n" << usageText();
        return ExitUsage;
    }
    for (const auto& o : a.opt)
        if (!allowed(a.command, o.first)) { err << "acide_hwcheck: " << o.first << " is not an option of '" << a.command << "'\n" << usageText(); return ExitUsage; }
    if (a.command == "scan" && !a.opt.count("--type")) { err << "acide_hwcheck: scan needs --type (e.g. --type ch347)\n"; return ExitUsage; }
    int seconds = 30;
    if (a.opt.count("--seconds") && !parseInt(a.opt.at("--seconds"), seconds)) { err << "acide_hwcheck: --seconds needs a number\n"; return ExitUsage; }
    if (a.opt.count("--ch341-driver") && a.opt.at("--ch341-driver") != "library" && a.opt.at("--ch341-driver") != "sdk") {
        err << "acide_hwcheck: --ch341-driver is library or sdk\n";
        return ExitUsage;
    }
    if (!env.fs) env.fs = std::make_shared<RealFileSystem>();
    adapters::LinkRegistry& reg = env.registry ? *env.registry : adapters::LinkRegistry::instance();

    // which code reaches a CH341
    std::string driver = adapters::builtWithAdapterLibrary() ? "library" : "sdk";
    std::string driverNote = driver + " (default; acide_hwcheck reads no IDE settings)";
    if (a.opt.count("--ch341-driver")) {
        const std::string want = a.opt.at("--ch341-driver");
        driver = adapters::selectCh341Driver(reg, want);
        driverNote = driver + " (--ch341-driver " + want + ")";
        if (driver != want) driverNote += ": this build has no AutoDetectDevice library";
    }
    const std::string driverLine = driverNote;

    Printer p{out, {}};
    int code = ExitOk;
    if (a.command == "list") code = cmdList(env, reg, p, driverLine);
    else if (a.command == "watch") code = cmdWatch(env, reg, p, seconds);
    else if (a.command == "scan") code = cmdScan(env, reg, p, err, a, driverLine);
    else code = cmdReport(env, reg, p, err, a, driver, driverNote);

    if (a.opt.count("--out")) {
        const std::string file = absPath(env, a.opt.at("--out"));
        if (!env.fs->write(file, p.kept.str())) {
            err << "acide_hwcheck: cannot write " << file << "\n";
            if (code == ExitOk) code = ExitUsage;
        }
    }
    return code;
}

}  // namespace hwcheck
}  // namespace acide
