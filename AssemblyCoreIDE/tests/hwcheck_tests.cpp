// Tests of acide_hwcheck (tools/hwcheck): the commands run through hwcheckRun with fake adapters -- a listing provider stands in for a vendor
// family, FakeLink for the adapter's bus, ManualHotplug for the operating system, a memory file system for the disk. No hardware, no Qt.
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "adapters/adapter_port.h"
#include "adapters/hotplug_port.h"
#include "adapters/link_registry.h"
#include "fs.h"
#include "hwcheck.h"
#include "live_relay.h"

using namespace acide;

static int g_pass = 0, g_fail = 0;

static void check(bool ok, const std::string& name, const std::string& detail = "") {
    if (ok) g_pass++;
    else { g_fail++; std::printf("  FAIL  %s\n        %s\n", name.c_str(), detail.c_str()); }
}

static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

namespace {

// A vendor family that lists what the test plugged in (a copy of the services tests' ListingProvider, kept apart on purpose).
class ListingProvider : public adapters::IAdapterProvider {
public:
    explicit ListingProvider(std::string t) : t_(std::move(t)) {}
    std::string type() const override { return t_; }
    std::string unavailable() const override { return refuse; }
    bool list(std::vector<adapters::AdapterInfo>& out, std::string& why) override {
        out = plugged;
        if (!refuse.empty()) { why = refuse; out.clear(); return false; }
        return true;
    }
    std::unique_ptr<I2cLink> makeLink(const adapters::AdapterId&, int) override { return nullptr; }
    void plug(int index, const std::string& serial) {
        adapters::AdapterInfo a;
        a.id.type = t_;
        a.id.index = index;
        a.id.serial = serial;
        a.label = t_ + " #" + std::to_string(index);
        plugged.push_back(a);
    }
    std::vector<adapters::AdapterInfo> plugged;
    std::string refuse;
private:
    std::string t_;
};

// A memory disk that counts what is written (a dry run writes nothing).
class CountingFs : public MemoryFileSystem {
public:
    int writes = 0;
    bool write(const std::string& path, const std::string& text) override { writes++; return MemoryFileSystem::write(path, text); }
    bool rename(const std::string& a, const std::string& b) override { writes++; return MemoryFileSystem::rename(a, b); }
    bool makeDir(const std::string& d) override { writes++; return MemoryFileSystem::makeDir(d); }
    bool remove(const std::string& p) override { writes++; return MemoryFileSystem::remove(p); }
};

struct Rig {
    adapters::LinkRegistry reg;
    std::shared_ptr<ListingProvider> ch347 = std::make_shared<ListingProvider>("ch347");
    std::shared_ptr<ListingProvider> ft260 = std::make_shared<ListingProvider>("ft260");
    std::shared_ptr<CountingFs> fs = std::make_shared<CountingFs>();
    std::shared_ptr<adapters::ManualHotplug> hp = std::make_shared<adapters::ManualHotplug>();
    hwcheck::Env env;
    std::string out, err;
    Rig() {
        reg.add(ch347);
        reg.add(ft260);
        env.registry = &reg;
        env.fs = fs;
        env.cwd = "/work";
        env.hotplug = [this] { return std::static_pointer_cast<adapters::IHotplugSource>(hp); };
        env.now = [] { return std::string("2026-12-15 10:00:00"); };
    }
    int run(const std::vector<std::string>& args) {
        std::ostringstream o, e;
        const int code = hwcheck::hwcheckRun(args, o, e, env);
        out = o.str();
        err = e.str();
        return code;
    }
    void useSensorLibrary() {
        std::ifstream f(std::string(ACIDE_SENSOR_DIR) + "/MPU6050.achw", std::ios::binary);
        std::stringstream s;
        s << f.rdbuf();
        fs->write("/lib/sensors/MPU6050.achw", s.str());
        fs->writes = 0;
    }
};

std::shared_ptr<FakeLink> g_fake;
void fakeBus(bool failOpen = false) {
    setLinkMakerForTests([failOpen](const asmcore::HwConnection&, int) {
        g_fake = std::make_shared<FakeLink>("ch347 #0", true);
        g_fake->failOpen = failOpen;
        g_fake->regs[0x48][0x00] = 0x12;                       // something without a known identity
        g_fake->regs[0x68][0x75] = 0x68;                       // an MPU6050: WHO_AM_I (0x75) reads 0x68
        return g_fake;
    });
}

}  // namespace

static void t_usage() {
    std::printf("usage\n");
    Rig r;
    check(r.run({}) == 2 && has(r.err, "no command given") && has(r.err, "usage: acide_hwcheck"), "no command: usage error", r.err);
    check(r.run({"frobnicate"}) == 2 && has(r.err, "unknown command 'frobnicate'"), "unknown command", r.err);
    check(r.run({"--help"}) == 0 && has(r.out, "usage: acide_hwcheck COMMAND") && has(r.out, "exit codes: 0 ok, 2 usage error"), "--help: usage on stdout, exit 0");
    check(r.run({"scan"}) == 2 && has(r.err, "scan needs --type"), "scan without --type", r.err);
    check(r.run({"scan", "--type", "ch347", "--serial", "A", "--index", "1"}) == 2 && has(r.err, "not both"), "--serial and --index together", r.err);
    check(r.run({"scan", "--type", "ch347", "--khz", "123"}) == 2 && has(r.err, "--khz needs one of the speeds of ch347: 100 400"), "--khz not a speed of the type", r.err);
    check(r.run({"scan", "--type", "nosuch"}) == 2 && has(r.err, "unknown connection type 'nosuch' (known: ch347 ft260)"), "unknown connection type", r.err);
    check(r.run({"scan", "--type", "ch347", "--index", "x"}) == 2 && has(r.err, "--index needs a number"), "--index not a number", r.err);
    check(r.run({"list", "--type", "ch347"}) == 2 && has(r.err, "--type is not an option of 'list'"), "an option of another command", r.err);
    check(r.run({"list", "--ch341-driver", "foo"}) == 2 && has(r.err, "library or sdk"), "--ch341-driver value", r.err);
    check(r.run({"list", "--out"}) == 2 && has(r.err, "--out needs a value"), "an option without its value", r.err);
    check(r.run({"watch", "--seconds", "-1"}) == 2 && has(r.err, "--seconds needs a number"), "--seconds not a number", r.err);
    check(r.run({"list", "list"}) == 2 && has(r.err, "unexpected argument 'list'"), "two commands", r.err);
    check(r.run({"scan", "--type", "ch347", "--project", "missing.acproj"}) == 2 && has(r.err, "the project /work/missing.acproj cannot be read"),
          "a project that cannot be read (relative to the working folder)", r.err);
    check(r.run({"scan", "--type", "ch347", "--sensors", "/nowhere"}) == 2 && has(r.err, "the sensor folder /nowhere cannot be read"), "a sensor folder that cannot be read", r.err);
}

static void t_list() {
    std::printf("list\n");
    {
        Rig r;
        r.ch347->plug(0, "SN1");
        r.ch347->plug(1, "");
        r.ft260->refuse = "FT260: the vendor's library (LibFT260.dll) was not found";
        check(r.run({"list"}) == 0, "list: exit 0", r.err);
        check(has(r.out, "acide_hwcheck list, 2026-12-15 10:00:00\n") && has(r.out, "platform: ") && has(r.out, "AutoDetectDevice library: ") &&
                  has(r.out, "CH341 driver: "), "the header", r.out);
        check(has(r.out, "ch347: 2 adapter(s)\n  ch347 #0  type=ch347 index=0 serial=SN1\n  ch347 #1  type=ch347 index=1 serial=-\n"), "the adapters of a type", r.out);
        check(has(r.out, "ft260: cannot be listed -- FT260: the vendor's library (LibFT260.dll) was not found\n"), "a type that cannot be listed, and why", r.out);
        check(has(r.out, "total: 2 adapter(s) listed, 1 type(s) cannot be listed, 2 type(s) registered\n"), "the total", r.out);
        check(r.out.find("ch347:") < r.out.find("ft260:"), "types in the core table's order");
    }
    {
        Rig r;
        check(r.run({"list"}) == 0 && has(r.out, "ch347: none plugged in\n") && has(r.out, "ft260: none plugged in\n") &&
                  has(r.out, "total: 0 adapter(s) listed, 0 type(s) cannot be listed, 2 type(s) registered"), "list with nothing plugged in", r.out);
        adapters::LinkRegistry empty;
        r.env.registry = &empty;
        check(r.run({"list"}) == 0 && has(r.out, "total: 0 adapter(s) listed, 0 type(s) cannot be listed, 0 type(s) registered"), "list with no type registered", r.out);
    }
    {   // --ch341-driver sdk: the CH341 goes through WCH's SDK, whatever the build
        Rig r;
        check(r.run({"list", "--ch341-driver", "sdk"}) == 0 && has(r.out, "CH341 driver: sdk (--ch341-driver sdk)") && has(r.out, "ch341: cannot be listed -- "),
              "--ch341-driver sdk registers the SDK provider; it cannot list", r.out);
        if (!adapters::builtWithAdapterLibrary())
            check(r.run({"list", "--ch341-driver", "library"}) == 0 && has(r.out, "CH341 driver: sdk (--ch341-driver library): this build has no AutoDetectDevice library"),
                  "--ch341-driver library without the library says so", r.out);
    }
    {   // --out
        Rig r;
        r.ch347->plug(0, "SN1");
        check(r.run({"list", "--out", "out/list.txt"}) == 0, "list --out: exit 0", r.err);
        std::string file;
        check(r.fs->read("/work/out/list.txt", file) && file == r.out, "--out writes exactly what was printed (relative to the working folder)", file);
    }
}

static void t_watch() {
    std::printf("watch\n");
    {
        Rig r;
        r.ch347->plug(0, "SN1");
        r.env.onWatching = [&] {
            r.ch347->plug(3, "SN9");
            r.hp->fire();
        };
        check(r.run({"watch", "--seconds", "0"}) == 0, "watch: exit 0", r.err);
        check(has(r.out, "adapters now: 1\n  ch347 #0  type=ch347 index=0 serial=SN1\n") && has(r.out, "plug-in watching: on"), "the list when it starts", r.out);
        check(has(r.out, "2026-12-15 10:00:00  plugged in   ch347 #3  type=ch347 index=3 serial=SN9\n"), "a plug-in, with its time", r.out);
        check(has(r.out, "time is up: 1 plugged in, 0 pulled out\n") && !r.hp->running(), "the end: counts; watching stopped", r.out);
    }
    {
        Rig r;
        r.ch347->plug(0, "SN1");
        r.env.onWatching = [&] {
            r.ch347->plugged.clear();
            r.hp->fire();
        };
        r.env.stopRequested = [] { return true; };
        check(r.run({"watch", "--seconds", "30"}) == 0 && has(r.out, "pulled out   ch347 #0  type=ch347 index=0 serial=SN1\n") &&
                  has(r.out, "stopped: 0 plugged in, 1 pulled out"), "a pull-out; Ctrl+C stops before the time is up", r.out);
    }
    {
        Rig r;
        r.env.hotplug = [] { return std::make_shared<adapters::NullHotplug>("no hot-plug here"); };
        bool called = false;
        r.env.onWatching = [&] { called = true; };
        check(r.run({"watch"}) == 0 && has(r.out, "plug-in watching: off -- no hot-plug here\n") && has(r.out, "nothing to watch") && !called,
              "watching unavailable: says so and why, does not wait", r.out);
    }
}

static void t_scan() {
    std::printf("scan\n");
    {   // no project: planned against an empty description; the MPU6050 found by its identity, 0x48 unknown
        Rig r;
        r.useSensorLibrary();
        r.ch347->plug(0, "SN1");
        fakeBus();
        const int code = r.run({"scan", "--type", "ch347", "--sensors", "/lib/sensors"});
        check(code == 0, "scan: exit 0", r.err + r.out);
        check(has(r.out, "project: (none) -- planned against an empty hardware description") && has(r.out, "sensor library: /lib/sensors  1 definition(s)") &&
                  has(r.out, "  MPU6050  register 0x75 reads 0x68  default address 0x68"), "what it scans with", r.out);
        check(has(r.out, "adapter: ch347 #0  type=ch347 index=0 serial=SN1\n") && has(r.out, "scan of ch347 #0 (serial SN1) at 100 kHz, 2026-12-15 10:00:00\n"),
              "the adapter and the scan's head line", r.out);
        check(has(r.out, "  0x48  ack   00=12  (identity not known)\n") && has(r.out, "  0x68  ack   00=00  MPU6050\n"), "the scan lines (formatScanLines)", r.out);
        check(has(r.out, "plan (dry run: nothing is written)\n  connection ch347_sn1  type=ch347 speed=100 kHz  adapter=serial SN1\n"), "the plan's connection", r.out);
        check(has(r.out, "  device mpu6050  sensor=MPU6050 DeviceMap=0 address=0x68 real=0x68 live over ch347_sn1  (definition from the sensor library)\n"),
              "the plan's device", r.out);
        check(has(r.out, "  unknown 0x48  00=12  (identity not known: listed only)\n") && has(r.out, "  1 device(s), 1 unknown, 0 skipped\n") &&
                  has(r.out, "  check: the changes pass validateHardware\n"), "unknown, counts, check", r.out);
        check(r.fs->writes == 0, "nothing was written", std::to_string(r.fs->writes));
        // --khz and --index
        check(r.run({"scan", "--type", "ch347", "--index", "0", "--khz", "400", "--sensors", "/lib/sensors"}) == 0 && has(r.out, "at 400 kHz"), "--khz and --index", r.out);
    }
    {   // with a project: its device already at 0x68 -> the new one is simulated elsewhere; the project files are not touched
        Rig r;
        r.useSensorLibrary();
        r.ch347->plug(0, "SN1");
        fakeBus();
        const std::string proj = "name = p\nhardware = board.achw\n";
        const std::string achw = "[hardware]\nname = board\n[device mpu6050]\naddr = 0x68\nindex = 0\nkind = virtual\nsensor = MPU6050\n"
                                 "[connection bench]\ntype = ch347\nspeed = 400\n";
        std::ifstream f(std::string(ACIDE_SENSOR_DIR) + "/MPU6050.achw", std::ios::binary);
        std::stringstream lib;
        lib << f.rdbuf();
        std::string text = lib.str();
        const std::string full = achw + text.substr(text.find("[sensor MPU6050]"));
        r.fs->write("/p/p.acproj", proj);
        r.fs->write("/p/board.achw", full);
        r.fs->writes = 0;
        const int code = r.run({"scan", "--type", "ch347", "--project", "/p/p.acproj", "--sensors", "/lib/sensors"});
        check(code == 0 && has(r.out, "project: /p/p.acproj  hardware: /p/board.achw"), "scan with a project", r.err + r.out);
        check(has(r.out, "  device mpu6050_2  sensor=MPU6050 DeviceMap=1 address=0x69 real=0x68 live over ch347_sn1  note: simulated at 0x69: 0x68 is mpu6050's\n"),
              "the plan against the project: next free name, DeviceMap entry and address", r.out);
        std::string p2, a2;
        r.fs->read("/p/p.acproj", p2);
        r.fs->read("/p/board.achw", a2);
        check(r.fs->writes == 0 && p2 == proj && a2 == full, "the project and its description are unchanged; nothing written", std::to_string(r.fs->writes));
        check(r.run({"report", "--project", "/p/p.acproj"}) == 0 && has(r.out, "[project] /p/p.acproj\n  connection bench  type=ch347 adapter=index 0  plugged in\n") &&
                  has(r.out, "(connections are shown with adapter index 0"), "report with a project: its connections", r.out);
    }
    {   // no adapter of that serial / index: exit 3
        Rig r;
        r.ch347->plug(0, "SN1");
        fakeBus();
        check(r.run({"scan", "--type", "ch347", "--serial", "NOPE"}) == 3 && has(r.out, "adapter: no ch347 adapter with serial NOPE is plugged in (1 listed)"),
              "no adapter with that serial: exit 3", r.out);
        check(r.run({"scan", "--type", "ch347", "--index", "2"}) == 3 && has(r.out, "with index 2"), "no adapter with that index: exit 3", r.out);
        check(r.run({"scan", "--type", "ft260"}) == 3 && has(r.out, "adapter: no ft260 adapter is plugged in (0 listed)"), "none of the type: exit 3", r.out);
        r.ft260->refuse = "FT260 cannot list here";
        check(r.run({"scan", "--type", "ft260", "--serial", "X"}) == 3 && has(r.out, "ft260 cannot be listed -- FT260 cannot list here"),
              "a serial on a type that cannot be listed: exit 3", r.out);
        check(!has(r.out, "scan of"), "...and nothing is scanned");
        // a type that cannot be listed, by index: tried without a listing
        check(r.run({"scan", "--type", "ft260", "--index", "1", "--out", "/o/scan.txt"}) == 0 && has(r.out, "  trying index 1 without a listing\n") &&
                  has(r.out, "scan of FT260 #1 at 100 kHz"), "a type that cannot be listed: tried by index", r.out);
        std::string file;
        check(r.fs->read("/o/scan.txt", file) && file == r.out, "scan --out", file);
    }
    {   // the adapter does not open: exit 4
        Rig r;
        r.ch347->plug(0, "SN1");
        fakeBus(true);
        check(r.run({"scan", "--type", "ch347"}) == 4 && has(r.out, "  failed: ") && !has(r.out, "plan (dry run"), "the adapter does not open: exit 4, no plan", r.out);
    }
    setLinkMakerForTests(nullptr);
    {   // the real CH341 link here (Linux: WCH's SDK is Windows only; a test machine has no adapter): the scan fails, exit 4
#ifndef _WIN32
        Rig r;
        check(r.run({"scan", "--type", "ch341", "--ch341-driver", "sdk"}) == 4 && has(r.out, "adapter: ch341 cannot be listed -- ") &&
                  has(r.out, "  trying index 0 without a listing\n") && has(r.out, "  failed: "), "ch341 through the SDK off Windows: exit 4", r.out);
#endif
    }
}

static void t_report() {
    std::printf("report\n");
    Rig r;
    r.ch347->plug(0, "SN1");
    r.ft260->refuse = "FT260: not here";
    check(r.run({"report", "--ch341-driver", "sdk", "--out", "/r.txt"}) == 0, "report: exit 0", r.err);
    check(has(r.out, "USB-I2C adapter report\nprogram: acide_hwcheck\nplatform: " + hwcheck::platformName() + "\n"), "the header", r.out);
    check(has(r.out, "CH341 driver: sdk\n") && has(r.out, "plug-in watching: on\n") && has(r.out, "connection types: ch341 ch347 ft260\n"), "driver, watching, types", r.out);
    check(has(r.out, "[adapters] 1\n  ch347 #0  type=ch347 index=0 serial=SN1 state=free\n"), "the adapters", r.out);
    check(has(r.out, "[types that cannot be listed] 2\n") && has(r.out, "  ft260: FT260: not here\n"), "the types that cannot be listed", r.out);
    check(has(r.out, "[settings]\n  live.ch341_driver = sdk (--ch341-driver sdk)\n") && has(r.out, "[project] (none)\n"), "settings and project", r.out);
    std::string file;
    check(r.fs->read("/r.txt", file) && file == r.out, "report --out", file);
    r.env.hotplug = [] { return std::make_shared<adapters::NullHotplug>("no hot-plug here"); };
    check(r.run({"report"}) == 0 && has(r.out, "plug-in watching: off -- no hot-plug here\n") && has(r.out, "(default; acide_hwcheck reads no IDE settings)"),
          "report: watching unavailable; the default driver", r.out);
}

int main() {
    t_usage();
    t_list();
    t_watch();
    t_scan();
    t_report();
    std::printf("\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
