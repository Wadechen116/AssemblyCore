// Tests of the IDE service layer: no Qt, no window.
#include <algorithm>
#include <atomic>
#include <stdexcept>
#include <cstdio>
#include <filesystem>
#include <chrono>
#include <functional>
#include <set>
#include <thread>
#include <string>

#include "artifacts.h"
#include "block_link.h"
#include "project_edit.h"
#include "drafts.h"
#include "v24_upgrade.h"
#include "new_project.h"
// newProgramText() lives in the UI library (ui/templates.cpp, plain C++): compiled in here to check it is the peri_main template
#include "../ui/templates.cpp"
#include <cstdlib>
#include <fstream>
#include <sstream>
#include "auto_debug.h"
#include "auto_fix.h"
#include "exec_values.h"
#include "isa_layout.h"
#include "isa_route.h"
#include "instr_params.h"
#include "asmcore/sim_params.h"
#include "trace_ring.h"
#include "sim_compare.h"
#include "sim_params_store.h"
#include "build.h"
#include "debugger.h"
#include "hardware_link.h"
#include "live_relay.h"
#include "edge_plan.h"
#include "edge_scan.h"
#include "adapters/hotplug_port.h"
#include "adapters/link_registry.h"
#include "adapters/adapter_watch.h"
#include "adapters/ch341_sdk_provider.h"
#include "adapters/xfer_plan.h"
#ifdef ACIDE_HAVE_ADM_HEADERS
#include "adapters/adm/adm_link.h"
#endif
#include "asmcore/profile_info.h"
#include "dispatcher.h"
#include "editing.h"
#include "fs.h"
#include "project.h"
#include "settings.h"
#include "settings_catalog.h"
#include "sim_session.h"
#include "workspace.h"

using namespace acide;

static int g_pass = 0, g_fail = 0;
// The tests below measure the IDE's services, not the EEPROM fetch: they pin it to no bus time (fetch.read_mode = instant) under everything else.
static asmcore::SimParams pinnedWith(asmcore::SimParams p) {                 // (a set of the test's own, with the fetch pinned unless it sets it)
    std::string e;
    if (!p.isSet("fetch.read_mode")) p.set("fetch.read_mode", "instant", e);
    return p;
}
static asmcore::SimParams pinnedBase() {
    asmcore::SimParams p;
    std::string e;
    p.set("fetch.read_mode", "instant", e);
    return p;
}

static void check(bool ok, const std::string& name, const std::string& detail = "") {
    if (ok) g_pass++;
    else { g_fail++; std::printf("  FAIL  %s\n        %s\n", name.c_str(), detail.c_str()); }
}

static const char* kProgram =
    ".main\n"
    "start: MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA\n"
    "h: JMP h\n";

static void t_realfs() {
    std::printf("\nReal file system\n");
    RealFileSystem fs;
    std::string dir = "/tmp/acide_fs_test_" + std::to_string((long long)&dir % 100000);
    std::string f = dir + "/sub/dir/a.txt", back;
    check(fs.write(f, std::string("x\0y", 3)) && fs.read(f, back) && back.size() == 3 && back[1] == '\0', "write creates directories; binary data survives");
    check(fs.exists(f) && fs.modified(f) > 0 && fs.modified(dir + "/none") == -1, "exists / modified");
    auto names = fs.list(dir + "/sub/dir");
    check(names.size() == 1 && names[0] == "a.txt", "list");
    fs.write(dir + "/sub/dir/b.txt", "b");
    check(fs.rename(f, dir + "/sub/dir/c.txt") && !fs.exists(f) && fs.read(dir + "/sub/dir/c.txt", back) && back.size() == 3, "rename");
    check(!fs.rename(dir + "/sub/dir/c.txt", dir + "/sub/dir/b.txt") && !fs.rename(dir + "/none", dir + "/x"), "rename refuses an existing target and a missing file");
    check(fs.makeDir(dir + "/m/n") && fs.exists(dir + "/m/n") && fs.makeDir(dir + "/m/n"), "makeDir (also when it is there)");
    check(fs.isDir(dir + "/m/n") && fs.isDir(dir + "/sub") && !fs.isDir(dir + "/sub/dir/b.txt") && !fs.isDir(dir + "/none"), "isDir: folders, not files or missing paths");
    check(fs.remove(dir + "/sub/dir/c.txt") && !fs.exists(dir + "/sub/dir/c.txt") && fs.remove(dir + "/none") && !fs.remove(dir + "/m"), "remove: a file, a missing one; not a folder");
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
}

static void t_paths() {
    std::printf("\nPaths\n");
    check(dirName("/a/b/c.asm") == "/a/b" && baseName("/a/b/c.asm") == "c.asm", "dirName / baseName");
    check(joinPath("/a/b", "../c/./d.inc") == "/a/c/d.inc", "joinPath collapses . and ..", joinPath("/a/b", "../c/./d.inc"));
    check(joinPath("/a/b", "/x/y") == "/x/y", "an absolute second argument wins");
    check(joinPath("C:/p/q", "../r") == "C:/p/r", "drive letters survive", joinPath("C:/p/q", "../r"));
    check(relativeTo("/a/b", "/a/b/c/d") == "c/d" && relativeTo("/a/b", "/x") == "/x", "relativeTo");
}

static void t_project() {
    std::printf("\nProject file\n");
    Project p;
    std::vector<std::string> errs;
    std::string text = "name = imu\nsource = defs.inc\nsource = main.asm\ninclude_dir = inc\ncall_model = softret\ndataflow = error\nsuppress = W502\nsuppress = W510\nwcet = a:b\nwerror = 1\ndebug_eeprom = burned/x.eeprom.bin\nfuture_key = 7\n";
    check(Project::parse(text, p, errs) && errs.empty(), "parse");
    check(p.name == "imu" && p.sources.size() == 2 && p.callModel == asmcore::CallModel::SoftRet && p.dataflow == asmcore::DataflowMode::Error && p.suppress.size() == 2 && p.werror && p.debugEeprom == "burned/x.eeprom.bin", "fields");
    Project q;
    check(Project::parse(p.serialize(), q, errs) && q.serialize() == p.serialize(), "serialize round trip");
    check(q.extra.size() == 1 && q.extra[0].first == "future_key", "unknown keys are kept");
    Project bad;
    std::vector<std::string> e2;
    check(!Project::parse("call_model = fast\nnonsense\n", bad, e2) && e2.size() == 2, "errors are reported with line numbers", e2.empty() ? "" : e2[0]);
    p.file = "/w/proj/imu.acproj";
    check(p.absolute("../x/y.asm") == "/w/x/y.asm" && p.options().callModel == asmcore::CallModel::SoftRet && p.options().suppress.size() == 2, "absolute() and options()");
}

static std::shared_ptr<MemoryFileSystem> demoFs() {
    auto fs = std::make_shared<MemoryFileSystem>();
    fs->write("/w/imu.acproj", "name = imu\nsource = main.asm\ninclude_dir = inc\n");
    fs->write("/w/main.asm", ".include \"defs.inc\"\n.main\nstart: EXEC_CSR WRITE8 CTRL, 1\nh: JMP h\n");
    fs->write("/w/inc/defs.inc", ".csr CTRL = 0x120\n");
    return fs;
}

// New Project wizard, service side (A5): the templates build cleanly, the samples are found and described, the plan refuses what it must,
// and creating a project writes what the plan said (a sample is copied without its build output, backups and IDE folder).
static void t_new_project() {
    std::printf("\nNew Project wizard (A5)\n");
    // the templates: three, in order, each assembles with no errors and no warnings (dataflow included)
    auto tpl = projectTemplates();
    check(tpl.size() == 3 && tpl[0].id == "minimal" && tpl[1].id == "peri_main" && tpl[2].id == "events", "new project: three templates in order");
    for (auto& t : tpl) {
        std::string text = templateProgramText(t.id, "t");
        asmcore::Options o;
        auto r = asmcore::assemble({asmcore::Source{"main.asm", text}}, nullptr, o);
        std::string first;
        for (auto& d : r.diags) if (d.sev != asmcore::Diagnostic::Note && first.empty()) first = d.code + " " + d.msg;
        check(r.ok && first.empty() && !t.title.empty() && !t.description.empty(), "new project: template " + t.id + " builds with no errors and no warnings", first);
        check(text.compare(0, 6, "; t - ") == 0, "new project: template " + t.id + " starts with its comment header");
        bool ascii = true;
        for (unsigned char c : text) if (c >= 0x80) ascii = false;
        check(ascii, "new project: template " + t.id + " is ASCII");
    }
    check(templateProgramText("nope", "t").empty(), "new project: an unknown template has no text");
    check(newProgramText("p") == templateProgramText("peri_main", "p"), "new project: File > New uses the peri_main template");

    // isDir on the memory file system: made folders and folders of files; not files, not missing paths
    MemoryFileSystem mfs;
    mfs.makeDir("/e/empty");
    mfs.write("/e/f/a.txt", "a");
    check(mfs.isDir("/e/empty") && mfs.isDir("/e") && mfs.isDir("/e/f") && mfs.isDir("/e/f/") && !mfs.isDir("/e/f/a.txt") && !mfs.isDir("/e/fx") && !mfs.isDir("/e/f/a"),
          "new project: isDir (memory)");

    // listSamples
    MemoryFileSystem fs;
    fs.write("/s/01_hello/01_hello.acproj", "name = 01_hello\nsource = hello.asm\n");
    fs.write("/s/01_hello/hello.asm", ".main\nh: JMP h\n");
    fs.write("/s/01_hello/hello.asm.bak", "old");
    fs.write("/s/01_hello/README.md", "intro line\n# 01_hello\n\n## sub\nThe **smallest** program: uses `WRITE8` and\n[the guide](../docs/x.md) to start.\n\nSecond paragraph.\n");
    fs.write("/s/01_hello/sub/inc.inc", std::string("b\0in", 4));
    fs.write("/s/01_hello/out_sample01/x.main.bin", "bin");
    fs.write("/s/01_hello/output/y.txt", "y");
    fs.write("/s/01_hello/.acide/drafts/d.txt", "d");
    fs.write("/s/07_err/07b_two.acproj", "name = 07b_two\n");
    fs.write("/s/07_err/07a_one.acproj", "name = 07a_one\n");
    fs.write("/s/07_err/README.md", "# 07_err\n" + std::string(400, 'w') + " tail\n");
    fs.write("/s/common/defs.inc", "; shared\n");
    fs.write("/s/README.md", "# samples\n");
    auto samples = listSamples(fs, "/s");
    check(samples.size() == 3 && samples[0].id == "01_hello" && samples[1].id == "07a_one" && samples[2].id == "07b_two",
          "new project: samples found and sorted; a folder without .acproj is skipped", std::to_string(samples.size()));
    if (samples.size() == 3) {
        check(samples[0].sample && samples[0].acproj == "/s/01_hello/01_hello.acproj" && samples[0].folder == "/s/01_hello" && samples[0].title == "01 hello",
              "new project: a sample's id, title, .acproj and folder", samples[0].title);
        check(samples[0].description == "The smallest program: uses WRITE8 and the guide to start.", "new project: README description is the first paragraph, plain text",
              samples[0].description);
        check(samples[1].folder == "/s/07_err" && samples[1].description == samples[2].description, "new project: projects of one folder share its README");
        const std::string& d = samples[1].description;
        check(d.size() <= 303 && d.size() > 200 && d.compare(d.size() - 3, 3, "...") == 0, "new project: a long description is shortened", std::to_string(d.size()));
    }
    fs.write("/s/09_none/09_none.acproj", "name = 09_none\n");
    check(listSamples(fs, "/s").size() == 4 && listSamples(fs, "/s")[3].description.empty(), "new project: a sample without README has no description");

    // planNewProject refuses
    NewProjectPlan plan;
    std::string err;
    check(!planNewProject(fs, tpl[0], "/w", "", plan, err) && !err.empty(), "new project: refuses an empty name");
    check(!planNewProject(fs, tpl[0], "/w", "a/b", plan, err) && !err.empty(), "new project: refuses a name with '/'");
    check(!planNewProject(fs, tpl[0], "/w", ".x", plan, err) && !err.empty(), "new project: refuses a name starting with '.'");
    check(!planNewProject(fs, tpl[0], "/w", "a b", plan, err) && !err.empty(), "new project: refuses a name with a space");
    check(!planNewProject(fs, tpl[0], "", "p", plan, err) && !err.empty(), "new project: refuses an empty location");
    fs.write("/w/full/x.txt", "x");
    check(!planNewProject(fs, tpl[0], "/w", "full", plan, err) && err.find("not empty") != std::string::npos, "new project: refuses a folder that is not empty", err);
    fs.write("/w/afile", "x");
    check(!planNewProject(fs, tpl[0], "/w", "afile", plan, err) && !err.empty(), "new project: refuses a path that is a file");
    ProjectStarter unknown;
    unknown.id = "nope";
    check(!planNewProject(fs, unknown, "/w", "p", plan, err) && !err.empty(), "new project: refuses an unknown template");

    // a template into an existing empty folder
    fs.makeDir("/w/empty");
    check(planNewProject(fs, tpl[2], "/w", "empty", plan, err), "new project: accepts an existing empty folder", err);
    check(plan.folder == "/w/empty" && plan.acproj == "/w/empty/empty.acproj" && plan.files.size() == 2 && plan.files[1] == "/w/empty/main.asm", "new project: template plan");
    check(createNewProject(fs, tpl[2], plan, err), "new project: creates from a template", err);
    std::string text;
    check(fs.read("/w/empty/main.asm", text) && text == templateProgramText("events", "empty"), "new project: main.asm holds the template");
    check(fs.isDir("/w/empty/.acide/drafts"), "new project: makes .acide/drafts");
    auto shared = std::make_shared<MemoryFileSystem>();
    check(planNewProject(*shared, tpl[0], "/w", "fresh", plan, err) && createNewProject(*shared, tpl[0], plan, err), "new project: creates into a new folder", err);
    Workspace ws(shared);
    std::vector<std::string> errs;
    check(ws.openProject("/w/fresh/fresh.acproj", errs) && ws.project().name == "fresh" && ws.project().sources.size() == 1 && ws.project().sources[0] == "main.asm",
          "new project: the .acproj opens and lists main.asm");
    check(!createNewProject(*shared, tpl[0], plan, err) && !err.empty(), "new project: creating again refuses the now non-empty folder");

    // a sample: files and sub-folders copied byte for byte; out*/, *.bak and .acide left behind; the sample untouched
    if (samples.empty()) return;
    check(planNewProject(fs, samples[0], "/w", "mine", plan, err), "new project: sample plan", err);
    std::set<std::string> want = {"/w/mine/01_hello.acproj", "/w/mine/hello.asm", "/w/mine/README.md", "/w/mine/sub/inc.inc"};
    check(plan.acproj == "/w/mine/01_hello.acproj" && std::set<std::string>(plan.files.begin(), plan.files.end()) == want && plan.files.size() == want.size(),
          "new project: sample plan lists the files to copy (no out*, *.bak, .acide)");
    check(createNewProject(fs, samples[0], plan, err), "new project: creates from a sample", err);
    std::string a, b;
    check(fs.read("/w/mine/sub/inc.inc", a) && a == std::string("b\0in", 4) && fs.read("/w/mine/hello.asm", a) && fs.read("/s/01_hello/hello.asm", b) && a == b,
          "new project: sample files copied byte for byte");
    check(!fs.exists("/w/mine/out_sample01") && !fs.exists("/w/mine/output") && !fs.exists("/w/mine/hello.asm.bak") && !fs.exists("/w/mine/.acide/drafts/d.txt")
          && fs.isDir("/w/mine/.acide/drafts"), "new project: build output, backups and the sample's .acide are not copied; drafts folder made");
    check(fs.exists("/s/01_hello/out_sample01/x.main.bin") && fs.exists("/s/01_hello/hello.asm.bak") && fs.exists("/s/01_hello/.acide/drafts/d.txt")
          && fs.read("/s/01_hello/01_hello.acproj", a) && a == "name = 01_hello\nsource = hello.asm\n", "new project: the sample is untouched");

    // the real sample tree: every numbered folder with a project, 07_errors as four, sample/common and 15_eeprom_images (no .acproj) skipped
    RealFileSystem rfs;
    auto real = listSamples(rfs, ACIDE_SAMPLE_DIR);
    int n07 = 0;
    bool described = true, noCommon = true;
    for (auto& r : real) { if (r.id.compare(0, 2, "07") == 0) n07++; if (r.description.empty()) described = false; if (r.id == "common" || r.id.compare(0, 2, "15") == 0) noCommon = false; }
    check(!real.empty() && real[0].id == "01_hello_csr" && n07 == 4 && described && noCommon, "new project: the shipped samples are listed, each with a description", std::to_string(real.size()));
    NewProjectPlan rp;
    bool noOut = !real.empty() && planNewProject(rfs, real[0], "/nonexistent_acide_dir", "copy", rp, err);
    for (auto& f : rp.files) if (f.find("/out") != std::string::npos || f.find(".bak") != std::string::npos) noOut = false;
    check(noOut && rp.files.size() >= 3, "new project: the plan for sample 01 leaves out its build output and backups", err);

    // a sample that includes from a folder next to it (include_dir = ../common): the copy takes the folder along and stands alone
    {
        MemoryFileSystem m;
        m.write("/s/common/defs.inc", ".csr C = 0x120\n");
        m.write("/s/common/defs.inc.bak", "old\n");
        m.write("/s/02_x/02_x.acproj", "name = 02_x\nsource = a.asm\ninclude_dir = ../common\n");
        m.write("/s/02_x/a.asm", ".include \"defs.inc\"\n");
        ProjectStarter st;
        for (auto& x : listSamples(m, "/s")) if (x.id == "02_x") st = x;
        NewProjectPlan pl;
        std::string e2, t2;
        check(planNewProject(m, st, "/n", "mine", pl, e2) && createNewProject(m, st, pl, e2), "new project: a sample using ../common is created", e2);
        check(m.read("/n/mine/common/defs.inc", t2) && t2 == ".csr C = 0x120\n" && !m.exists("/n/mine/common/defs.inc.bak"), "new project: the shared include folder is copied into the project");
        check(m.read("/n/mine/02_x.acproj", t2) && t2.find("include_dir = common\n") != std::string::npos && t2.find("../") == std::string::npos,
              "new project: include_dir points at the copy", t2);
        check(m.read("/s/02_x/02_x.acproj", t2) && t2.find("include_dir = ../common") != std::string::npos, "new project: the sample keeps its include_dir");
    }
    // the real sample 01, copied to a scratch folder, builds there
    {
        const std::string tmp = "/tmp/acide_newproj_" + std::to_string((long long)&rfs % 100000);
        std::error_code ec;
        std::filesystem::remove_all(tmp, ec);
        NewProjectPlan pl;
        std::string e2;
        bool made = !real.empty() && planNewProject(rfs, real[0], tmp, "hello", pl, e2) && createNewProject(rfs, real[0], pl, e2);
        auto rfsp = std::make_shared<RealFileSystem>();
        Workspace w(rfsp);
        std::vector<std::string> openErrs;
        bool ok = made && w.openProject(pl.acproj, openErrs);
        asmcore::Result r;
        if (ok) {
            BuildInput in = w.snapshot();
            auto res = [&in](const std::string& from, const std::string& name, asmcore::Source& out) {
                std::vector<std::string> tries{joinPath(dirName(from), name)};
                for (auto& d : in.includeDirs) tries.push_back(joinPath(d, name));
                for (auto& t : tries) if (in.fs->read(t, out.text)) { out.name = t; return true; }
                return false;
            };
            r = asmcore::assemble(in.sources, res, in.options);
        }
        check(ok && r.ok, "new project: sample 01 copied elsewhere builds there (its ../common came along)", e2 + r.diagnosticsText());
        std::filesystem::remove_all(tmp, ec);
    }
}

static void t_v24_upgrade() {
    std::printf("\nUpgrade a project from spec v24 (A9)\n");
    auto fs = std::make_shared<MemoryFileSystem>();
    const std::string mainV24 = ".include \"defs.inc\"\n.main\n    MOV CONST(0x1234, 2) -> MAIN_CSR_DATA_BUF[0..1]\n    EXEC_CSR WRITE_BUF REG_X, len=2, ptr=0\nh:  JMP h\n";
    fs->write("/w/p.acproj", "name = p\nsource = main.asm\nscenario = a.scn\n");
    fs->write("/w/main.asm", mainV24);
    fs->write("/w/defs.inc", ".csr REG_X = 0x120\n");
    fs->write("/w/a.scn", "run 10\n");
    Workspace ws(fs);
    std::vector<std::string> errs;
    check(ws.openProject("/w/p.acproj", errs), "v24 upgrade: the project opens");
    check(defaultUpgradeDir(ws) == "/w_v31", "v24 upgrade: the default folder is next to the project's");
    ProjectUpgrade u;
    std::string err;
    check(!upgradeProjectFromV24(ws, "/w", "T", u, err) && !err.empty(), "v24 upgrade: refuses to write over the project");
    ws.setText("/w/main.asm", mainV24 + "; unsaved line\n");
    check(upgradeProjectFromV24(ws, "/w_v31", "T", u, err), "v24 upgrade: runs", err);
    std::string t, orig;
    check(fs->read("/w_v31/main.asm", t) && t.find("EXEC_CSR WRITE_SP REG_X, len=2, ptr=0") != std::string::npos && t.find("[V31-AUTO U02]") != std::string::npos
          && t.find("; unsaved line") != std::string::npos, "v24 upgrade: the copy of main.asm is converted and marked (from the unsaved buffer)", t);
    check(fs->read("/w/main.asm", orig) && orig == mainV24, "v24 upgrade: the original file is untouched");
    check(fs->exists("/w_v31/defs.inc") && fs->exists("/w_v31/a.scn") && fs->exists("/w_v31/p.acproj") && u.projectFile == "/w_v31/p.acproj", "v24 upgrade: the include, the scenario and the project file are copied");
    check(u.assembles && u.errors == 0 && u.notWritten.empty(), "v24 upgrade: the copy assembles", u.diagnostics);
    check(fs->read("/w_v31/V24_UPGRADE_REPORT.txt", t) && t.find("Assembling the upgraded project: OK") != std::string::npos && t.find("2 AUTO") != std::string::npos, "v24 upgrade: the report", t);
}

static void t_drafts() {
    std::printf("\nDrafts (crash recovery)\n");
    // the file format round-trips, text kept exactly (also a header-looking first line and no final newline)
    {
        std::string rel, text;
        long long at = 0, base = 0;
        check(parseDraft(formatDraft("src/a b.asm", 1700000000, 42, "#---\nx"), rel, at, base, text) && rel == "src/a b.asm" && at == 1700000000 && base == 42 && text == "#---\nx", "drafts 1");
        check(!parseDraft("hello", rel, at, base, text) && !parseDraft("#acide-draft 1\n#file=a\n", rel, at, base, text), "drafts 2");
    }
    auto fs = std::make_shared<MemoryFileSystem>();
    fs->write("/w/p.acproj", "name = p\nsource = main.asm\nsource = sub/util.asm\n");
    fs->write("/w/main.asm", "main\n");
    fs->write("/w/sub/util.asm", "util\n");
    fs->write("/elsewhere/x.asm", "x\n");
    Workspace ws(fs);
    std::vector<std::string> errs;
    check(ws.openProject("/w/p.acproj", errs), "drafts 3");
    check(draftDir(ws.project()) == "/w/.acide/drafts" && !fs->exists("/w/.acide/drafts"), "drafts 4");
    check(saveDrafts(ws, 100) == 0 && !fs->exists("/w/.acide/drafts"), "drafts 5");                 // nothing unsaved: an older project gets no folder
    check(ensureDraftDir(ws) && fs->exists("/w/.acide/drafts"), "drafts 6");
    // unsaved buffers get drafts (not files outside the project, not skipped ones); unchanged ones are not written again
    ws.setText("/w/main.asm", "main 2\n");
    ws.setText("/w/sub/util.asm", "util 2\n");
    ws.setText("/elsewhere/x.asm", "x 2\n");
    check(saveDrafts(ws, 100, {"/w/sub/util.asm"}) == 1, "drafts 7");
    check(saveDrafts(ws, 110) == 1, "drafts 8");                                                     // util now; main unchanged
    check(fs->list("/w/.acide/drafts").size() == 2 && fs->exists("/w/.acide/drafts/sub%2Futil.asm.draft"), "drafts 9");
    check(saveDrafts(ws, 120) == 0, "drafts 10");
    ws.setText("/w/main.asm", "main 3\n");
    check(saveDrafts(ws, 130) == 1, "drafts 11");
    // what a crash leaves: a fresh workspace finds both drafts
    {
        Workspace ws2(fs);
        check(ws2.openProject("/w/p.acproj", errs), "drafts 12");
        std::vector<Draft> v = pendingDrafts(ws2);
        check(v.size() == 2, "drafts 13");
        const Draft* m = nullptr;
        for (const Draft& d : v) if (d.file == "/w/main.asm") m = &d;
        check(m && m->text == "main 3\n" && m->savedAt == 130 && !m->fileChanged, "drafts 14");
        // the file changed on disk after the draft was taken: flagged
        fs->write("/w/sub/util.asm", "util edited elsewhere\n");
        for (const Draft& d : pendingDrafts(ws2)) if (d.file == "/w/sub/util.asm") check(d.fileChanged, "drafts 15");
        // restoring puts the text back as unsaved and deletes that draft
        restoreDraft(ws2, *m);
        const Document* doc = ws2.find("/w/main.asm");
        check(doc && doc->dirty && doc->text == "main 3\n" && pendingDrafts(ws2).size() == 1, "drafts 16");
        std::string disk;
        check(fs->read("/w/main.asm", disk) && disk == "main\n", "drafts 17");                        // the file itself untouched until saved
    }
    // saving drops the draft at the next save of drafts; a draft equal to the file is dropped when listed
    std::string err;
    check(ws.save("/w/main.asm", err), "drafts 18");
    fs->write("/w/.acide/drafts/main.asm.draft", formatDraft("main.asm", 1, 0, "main 3\n"));
    check(pendingDrafts(ws).size() == 1 && !fs->exists("/w/.acide/drafts/main.asm.draft"), "drafts 19");
    saveDrafts(ws, 140);
    check(fs->list("/w/.acide/drafts").size() == 1, "drafts 20");
    removeDraft(ws, "/w/sub/util.asm");
    check(fs->list("/w/.acide/drafts").empty(), "drafts 21");
    ws.setText("/w/main.asm", "main 4\n");
    saveDrafts(ws, 150);
    fs->write("/w/.acide/drafts/notes.txt", "not a draft");
    clearDrafts(ws);
    check(fs->list("/w/.acide/drafts") == std::vector<std::string>({"notes.txt"}) && pendingDrafts(ws).empty(), "drafts 22");
    // the file system pieces
    check(fs->makeDir("/a/b/c") && fs->exists("/a/b") && fs->remove("/w/main.asm") && !fs->exists("/w/main.asm") && fs->remove("/nothing"), "drafts 23");
}

static void t_workspace() {
    std::printf("\nWorkspace\n");
    auto fs = demoFs();
    Workspace ws(fs);
    std::vector<std::string> errs;
    check(ws.openProject("/w/imu.acproj", errs) && ws.project().name == "imu", "open a project");
    int changes = 0;
    ws.documentChanged.connect([&](const std::string&) { changes++; });
    Document* d = ws.open("/w/main.asm");
    check(d && !d->dirty && d->version == 0, "open a document");
    ws.setText("/w/main.asm", d->text + "; edit\n");
    check(ws.find("/w/main.asm")->dirty && ws.find("/w/main.asm")->version == 1 && changes == 1, "editing marks it dirty and notifies");
    ws.setText("/w/main.asm", ws.find("/w/main.asm")->text);
    check(changes == 1, "setting the same text changes nothing");
    BuildInput in = ws.snapshot();
    check(in.sources.size() == 1 && in.sources[0].name == "/w/main.asm" && in.sources[0].text.find("; edit") != std::string::npos, "the snapshot contains the unsaved text");
    std::string disk;
    fs->read("/w/main.asm", disk);
    check(disk.find("; edit") == std::string::npos, "...while the file is untouched");
    std::string err;
    check(ws.save("/w/main.asm", err) && !ws.anyDirty(), "save");
    fs->write("/w/main.asm", "changed outside\n");
    auto ext = ws.externallyChanged();
    check(ext.size() == 1 && ext[0] == "/w/main.asm", "an external change is noticed");
    check(ws.reload("/w/main.asm") && ws.find("/w/main.asm")->text == "changed outside\n", "reload");
    fs->write("/w/main.asm", "again outside\n");
    check(ws.externallyChanged().size() == 1, "a second external change is noticed");
    ws.keepBuffer("/w/main.asm");
    check(ws.externallyChanged().empty() && ws.find("/w/main.asm")->dirty && ws.find("/w/main.asm")->text == "changed outside\n", "keepBuffer: the edits stay, the change is acknowledged");
    ws.setText("/w/new.asm", "x\n");
    check(ws.find("/w/new.asm") && ws.find("/w/new.asm")->dirty, "a new file is a dirty buffer");
    ws.close("/w/new.asm");
    check(!ws.find("/w/new.asm"), "close");
    check(!ws.openProject("/w/none.acproj", errs), "a missing project fails");
    {   // closing a project forgets it and its documents
        Workspace w2(fs);
        std::vector<std::string> e2;
        w2.openProject("/w/imu.acproj", e2);
        w2.open("/w/main.asm");
        int notified = 0;
        auto c = w2.projectChanged.connect([&] { notified++; });
        (void)c;
        w2.closeProject();
        check(!w2.hasProject() && w2.openPaths().empty() && w2.project().sources.empty() && notified == 1, "closeProject: no project, no documents, listeners told once", std::to_string(notified));
        check(w2.snapshot().sources.empty(), "...and a build of it would be empty");
        check(fs->exists("/w/imu.acproj"), "...the project file is untouched");
    }
}

// The sample projects (sample/) opened and built exactly the way the IDE does it: a Workspace over the real file system, buildNow().
static void t_project_edit() {
    std::printf("\nProject panel: add, remove, order, rename (A4)\n");
    auto fs = std::make_shared<MemoryFileSystem>();
    fs->write("/w/p.acproj", "name = p\nsource = defs.inc\nsource = main.asm\ninclude_dir = lib\nscenario = a.scn\nprofile = t.profile\n");
    fs->write("/w/defs.inc", ".csr C = 0x120\n");
    fs->write("/w/main.asm", "  .include \"defs.inc\"\n.include \"lib/util.inc\"\n.main\nh: JMP h\n");
    fs->write("/w/lib/util.inc", ".include \"../defs.inc\"\n");
    fs->write("/w/other.asm", "; no include\n");
    fs->write("/w/t.profile", "");
    fs->write("/w/b.scn", "");
    Workspace ws(fs);
    std::vector<std::string> errs;
    check(ws.openProject("/w/p.acproj", errs), "open");
    Project& p = ws.project();
    std::vector<std::string> skipped;
    check(addProjectFiles(p, ProjectGroup::Sources, {"/w/other.asm", "/w/main.asm", "/elsewhere/x.asm"}, &skipped) == 2 && skipped == std::vector<std::string>{"/w/main.asm"} &&
          p.sources == std::vector<std::string>{"defs.inc", "main.asm", "other.asm", "/elsewhere/x.asm"},
          "add: relative inside the folder, absolute outside it, a file it has is skipped");
    check(addProjectFiles(p, ProjectGroup::Profile, {"/w/u.profile"}) == 1 && p.profile == "u.profile" && addProjectFiles(p, ProjectGroup::Profile, {"/w/u.profile"}) == 0,
          "a one-file group: replaced; the same file again changes nothing");
    check(removeProjectFile(p, ProjectGroup::Sources, "/elsewhere/x.asm") && !removeProjectFile(p, ProjectGroup::Sources, "/w/none.asm") && fs->exists("/w/other.asm"),
          "remove: out of the project, the file stays");
    check(removeProjectFile(p, ProjectGroup::Profile, "/w/u.profile") && p.profile.empty() && !removeProjectFile(p, ProjectGroup::Hardware, "/w/x.achw"), "remove from a one-file group");
    check(moveProjectSource(p, 2, 0) && p.sources == std::vector<std::string>{"other.asm", "defs.inc", "main.asm"} && !moveProjectSource(p, 0, 3) && !moveProjectSource(p, 1, 1),
          "move a source (the assembly order)");
    check(projectGroupFiles(p, ProjectGroup::Scenarios) == std::vector<std::string>{"a.scn"} && projectGroupFiles(p, ProjectGroup::Hardware).empty() &&
          projectGroupExtensions(ProjectGroup::Sources).front() == ".asm" && isListGroup(ProjectGroup::Blocks) && !isListGroup(ProjectGroup::SimParams),
          "the groups");
    std::string err;
    check(ws.saveProject(err), "save");
    // rename: on disk, the open buffer (with its unsaved text), the project; the includes that name it are found, not changed
    ws.open("/w/defs.inc");
    ws.setText("/w/defs.inc", ".csr C = 0x121\n");
    int changed = 0;
    ws.projectChanged.connect([&] { changed++; });
    check(ws.renameFile("/w/defs.inc", "/w/board.inc", err) && !fs->exists("/w/defs.inc") && fs->exists("/w/board.inc") && !ws.find("/w/defs.inc") &&
          ws.find("/w/board.inc") && ws.find("/w/board.inc")->dirty && ws.find("/w/board.inc")->text == ".csr C = 0x121\n" &&
          p.sources == std::vector<std::string>{"other.asm", "board.inc", "main.asm"} && changed == 1, "rename: the file, its buffer and the project", err);
    std::string saved;
    fs->read("/w/p.acproj", saved);
    check(saved.find("source = board.inc") != std::string::npos && saved.find("defs.inc") == std::string::npos, "the project is saved with the new name");
    const std::vector<IncludeUse> uses = includeUses(ws, "defs.inc");
    check(uses.size() == 2 && uses[0].file == "/w/lib/util.inc" && uses[0].line == 1 && uses[1].file == "/w/main.asm" && uses[1].line == 1 && uses[1].text == ".include \"defs.inc\"",
          "the .include lines still naming the old file (sources, include directories)", std::to_string(uses.size()));
    check(!ws.renameFile("/w/board.inc", "/w/main.asm", err) && err.find("exists already") != std::string::npos && fs->exists("/w/board.inc"), "a name that exists is refused");
    check(!ws.renameFile("/w/none.asm", "/w/n2.asm", err), "a file that is nowhere is refused");
    ws.setText("/w/new.asm", "; not saved yet\n");
    check(ws.renameFile("/w/new.asm", "/w/new2.asm", err) && ws.find("/w/new2.asm") && !fs->exists("/w/new2.asm"), "a buffer that was never saved: renamed in the workspace only");
    check(ws.renameFile("/w/b.scn", "/w/c.scn", err) && changed == 1, "a file the project does not name: renamed, the project untouched");
}

static void t_samples() {
#ifdef ACIDE_SAMPLE_DIR
    std::printf("\nSample projects (%s)\n", ACIDE_SAMPLE_DIR);
    auto lang = std::make_shared<const asmcore::lang::Language>(asmcore::lang::Language::defaults());
    RealFileSystem rfs;
    auto fs = std::make_shared<RealFileSystem>();
    int n = 0;
    const std::string root = ACIDE_SAMPLE_DIR;
    for (const std::string& dname : rfs.list(root)) {
        const std::string dir = root + "/" + dname;
        for (const std::string& fname : rfs.list(dir)) {
            if (fname.size() < 7 || fname.compare(fname.size() - 7, 7, ".acproj") != 0) continue;
            const std::string f = dir + "/" + fname;
            Workspace ws(fs);
            std::vector<std::string> errs;
            if (!ws.openProject(f, errs)) { check(false, "opens " + f, errs.empty() ? "" : errs[0]); continue; }
            n++;
            std::string expect = "ok", want;
            for (auto& kv : ws.project().extra) { if (kv.first == "sample_expect") expect = kv.second; if (kv.first == "sample_errors") want = kv.second; }
            SnapshotPtr s = buildNow(ws.snapshot(), *lang);
            const std::string name = ws.project().name;
            if (expect == "fail") {
                bool all = !s->result.ok;
                for (size_t at = 0; at < want.size();) {
                    size_t sp = want.find(' ', at);
                    std::string code = want.substr(at, sp == std::string::npos ? std::string::npos : sp - at);
                    bool found = false;
                    for (auto& d : s->result.diags) if (d.code == code) found = true;
                    all = all && found;
                    if (sp == std::string::npos) break;
                    at = sp + 1;
                }
                check(all, name + ": the build fails with the documented codes (" + want + ")", s->result.diagnosticsText().substr(0, 300));
            } else {
                check(s->result.ok && s->notes.empty(), name + ": builds in the IDE", s->result.diagnosticsText().substr(0, 300) + (s->notes.empty() ? "" : s->notes[0]));
                // the symbol index and the line map work on it (outline, go to definition, listing sync)
                check(s->map != nullptr && !s->index.symbols().empty(), name + ": index and source map exist");
            }
        }
    }
    check(n >= 10, "found the sample projects", std::to_string(n));
#endif
}

// The simulator's hardware parameters in the IDE: the working values, the file, the project's key; and the comparison of two runs.
static void t_sim_params() {
    std::printf("\nSimulator parameters: store, file, project\n");
    auto fs = std::make_shared<MemoryFileSystem>();
    fs->write("/p/prog.acproj", "name = prog\nsource = main.asm\nsimparams = fpga.simparams\n");
    fs->write("/p/fpga.simparams", "[params]\nmain.fetch_cycles = 2\nmain.fetch_cycles.status = measured\nmain.fetch_cycles.note = ILA run 1\nno.such = 1\n");
    Workspace ws(fs);
    std::vector<std::string> errs;
    ws.openProject("/p/prog.acproj", errs);
    check(ws.project().simParams == "fpga.simparams" && ws.project().serialize().find("simparams = fpga.simparams") != std::string::npos, "the project reads and writes `simparams =`");
    SimParamsStore store(ws);
    int changes = 0;
    ConnectionBag bag;
    bag.add(store.changed, [&] { changes++; });
    store.syncWithProject();
    check(store.path() == "/p/fpga.simparams" && store.params().get("main.fetch_cycles") == 2 && store.params().status("main.fetch_cycles") == "measured" && store.params().note("main.fetch_cycles") == "ILA run 1" && !store.dirty(), "the project's file is loaded: values, status and note");
    std::vector<std::string> le;
    store.load("/p/fpga.simparams", le);
    check(le.size() == 1 && le[0].find("no.such") != std::string::npos, "a bad line in the file is reported and the rest is used");
    const int before = changes;
    store.syncWithProject();
    check(changes == before, "the same project again does not reload the file (what was edited stays)");
    std::string err;
    check(store.set("peri.fetch_cycles", "3", err) && store.dirty() && store.params().get("peri.fetch_cycles") == 3 && changes > before, "a change marks the values as different from the file and says so");
    check(!store.set("peri.fetch_cycles", "-5", err) && store.params().get("peri.fetch_cycles") == 3, "a bad value is refused and nothing changes", err);
    check(store.setStatus("peri.fetch_cycles", "measured", err) && !store.setStatus("peri.fetch_cycles", "guess", err), "the status can be set (planning / measured / confirmed)");
    store.setNote("peri.fetch_cycles", "scope");
    check(store.save(err) && !store.dirty(), "save writes the file", err);
    std::string text;
    check(fs->read("/p/fpga.simparams", text) && text.find("peri.fetch_cycles = 3") != std::string::npos && text.find("peri.fetch_cycles.status = measured") != std::string::npos && text.find("peri.fetch_cycles.note = scope") != std::string::npos && text.find("main.fetch_cycles = 2") != std::string::npos, "...with the values, statuses and notes", text);
    store.clear("peri.fetch_cycles");
    check(store.dirty() && !store.params().isSet("peri.fetch_cycles"), "clearing a value goes back to the initial one");
    check(store.saveAs("/p/other.simparams", err) && ws.project().simParams == "other.simparams" && store.path() == "/p/other.simparams", "Save As makes it the project's file", err);
    std::string proj;
    check(fs->read("/p/prog.acproj", proj) && proj.find("simparams = other.simparams") != std::string::npos, "...and the project file is saved");
    store.clearAll();
    check(store.params().size() == 0 && store.dirty(), "clear all goes back to the initial values (and the file differs)");
    store.closeFile();
    check(store.path().empty(), "closing lets go of the file");
    ws.project().simParams.clear();
    store.syncWithProject();
    check(store.path().empty(), "a project without a file has none");
    SimParamsStore loose(ws);
    check(!loose.save(err) && err.find("Save As") != std::string::npos, "values that belong to no file cannot be saved with Save (they need Save As)", err);
}

static asmcore::Result simAssemble(const std::string& text) {
    asmcore::Options o;
    return asmcore::assemble({asmcore::Source{"p.asm", text}}, nullptr, o);
}

// A .simparams file explains itself: above every parameter a comment says what it is for (with its unit, initial value and range), and the file
// reads back to the same values. The words come from whoever writes the file (the core's English ones here; the IDE's in its language).
static void t_sim_params_file_words() {
    std::printf("\nSimulator parameters: the file says what each parameter is for\n");
    asmcore::SimParams p;
    std::string e;
    p.set("latency.alu", "7", e);
    p.set("fetch.source", "frontend", e);
    p.set("datapath.contention", "true", e);
    p.setStatus("latency.alu", "measured", e);
    p.setNote("latency.alu", "ILA run 3");
    check(p.serialize() == "[params]\nlatency.alu = 7\nlatency.alu.status = measured\nlatency.alu.note = ILA run 3\ndatapath.contention = true\nfetch.source = frontend\n"
          || p.serialize().find("; ") == std::string::npos, "without words the file is the bare values, as before", p.serialize());
    const asmcore::SimParams::FileWords w = asmcore::defaultFileWords();
    const std::string text = p.serialize(&w);
    check(text.find("; Hardware parameters of the simulator") == 0 && text.find("\n[params]\n") != std::string::npos, "the header comes first, as comments", text.substr(0, 80));
    check(text.find("; ALU add / sub / compare / logic / shift\n; (unit: ISA cycles; initial value: 1; range: 0 .. 100000)\nlatency.alu = 7\n") != std::string::npos,
          "above latency.alu: what it is for, its unit, initial value and range", text);
    check(text.find("initial value: eeprom; one of: eeprom | sram | frontend)\nfetch.source = frontend\n") != std::string::npos, "a choice lists its options");
    check(text.find("initial value: false; one of: true | false)\ndatapath.contention = true\n") != std::string::npos, "a switch says true | false");
    asmcore::SimParams back;
    std::vector<std::string> errs;
    check(text.find("\nfetch.source = frontend\nfetch.source.note = where the two decoders read the code") != std::string::npos
          && text.find("\nlatency.alu.note = ILA run 3\n") != std::string::npos && text.find("latency.alu.note = ALU add") == std::string::npos,
          "KEY.note is never missing: the user's own note, or -- when there is none -- the purpose");
    check(back.load(text, errs) && errs.empty() && back.get("latency.alu") == 7 && back.text("fetch.source") == "frontend" && back.status("latency.alu") == "measured"
          && back.note("latency.alu") == "ILA run 3" && back.note("fetch.source").find("where the two decoders") == 0,
          "the file reads back: the values, the status, the user's note -- and the purpose notes as they were written", errs.empty() ? "" : errs[0]);
    back.dropNotesThatAre([](const asmcore::ParamDef& d, const std::string& n) { return n == d.help; });
    check(back.serialize() == p.serialize(), "with the purpose notes dropped it is the same set as before: they are the writer's, not the user's", back.serialize());
    // every parameter of the catalog can be described (no empty purpose)
    bool all = true;
    for (const asmcore::ParamDef& d : asmcore::paramCatalog()) all = all && !d.help.empty() && asmcore::describeParam(d).find("initial value:") != std::string::npos;
    check(all, "every parameter of the catalog has a purpose and its facts");
    // the store writes its file with them
    auto fs = std::make_shared<MemoryFileSystem>();
    fs->write("/p/p.acproj", "name = p\nsource = a.asm\n");
    fs->write("/p/a.asm", ".main\nh: JMP h\n");
    Workspace ws(fs);
    std::vector<std::string> oe;
    ws.openProject("/p/p.acproj", oe);
    SimParamsStore st(ws);
    st.set("i2ch.overhead", "4", e);
    check(st.saveAs("/p/x.simparams", e), "the store saves a file", e);
    std::string disk;
    fs->read("/p/x.simparams", disk);
    check(disk.find("; extra cycles from EXEC_XFER to the I2C master starting (the i2ch block)\n") != std::string::npos && disk.find("\ni2ch.overhead = 4\n") != std::string::npos,
          "the saved file carries the purpose of the parameter", disk);
    check(disk.find("\ni2ch.overhead = 4\ni2ch.overhead.note = extra cycles from EXEC_XFER to the I2C master starting (the i2ch block)\n") != std::string::npos,
          "... also as KEY.note, since the user wrote none", disk);
    {
        SimParamsStore again(ws);
        std::vector<std::string> le;
        check(again.load("/p/x.simparams", le) && again.params().get("i2ch.overhead") == 4 && again.params().note("i2ch.overhead").empty() && !again.dirty(),
              "read back, that note is not taken for the user's: the store has no note for it");
        std::string e3;
        again.setNote("i2ch.overhead", "scope capture 12");
        again.save(e3);
        std::string d2;
        fs->read("/p/x.simparams", d2);
        check(d2.find("\ni2ch.overhead.note = scope capture 12\n") != std::string::npos && d2.find("i2ch.overhead.note = extra cycles") == std::string::npos,
              "a note of the user's is written instead of the purpose", d2);
        SimParamsStore third(ws);
        check(third.load("/p/x.simparams", le) && third.params().note("i2ch.overhead") == "scope capture 12", "... and is kept when the file is read");
        again.setNote("i2ch.overhead", "");
        again.save(e3);
    }
    setSimParamsFileWords([] { asmcore::SimParams::FileWords x; x.header = "H"; x.describe = [](const asmcore::ParamDef& d) { return "about " + d.key; }; return x; });
    st.set("i2ch.overhead", "5", e);
    check(ws.find("/p/x.simparams") && ws.find("/p/x.simparams")->text == "; H\n[params]\n; about i2ch.overhead\ni2ch.overhead = 5\n",
          "a front end's own words are used at the next write", ws.find("/p/x.simparams") ? ws.find("/p/x.simparams")->text : "");
    setSimParamsFileWords(nullptr);
}

static void t_sim_compare() {
    std::printf("\nSimulator runs: trace and comparison\n");
    const std::string alus = ".main\ns: ALU ADD unsigned\n ALU ADD unsigned\n ALU ADD unsigned\n ALU ADD unsigned\n ALU ADD unsigned\n ALU ADD unsigned\n ALU ADD unsigned\n ALU ADD unsigned\n ALU ADD unsigned\n ALU ADD unsigned\nh: JMP h\n";
    const asmcore::Result ra = simAssemble(alus);
    check(ra.ok, "(the program of the comparison assembles)", ra.diagnosticsText());
    asmcore::sim::SimConfig cfg; cfg.baseParams = pinnedBase();
    const RunTrace base = recordRun(ra, cfg, 100000);
    check(base.ok() && base.rows.size() == 11 && base.instrs[0] >= 10 && base.rows[0].what.find("ALU") != std::string::npos && base.rows[0].at == 0, "a run is recorded: every instruction with its cycle, mnemonic and pc", std::to_string(base.rows.size()));
    check(base.endOf(0) == base.rows[1].at && base.endOf(10) >= base.rows[10].at, "a row lasts until the next of the same sequencer");
    check(compareTraces(base, recordRun(ra, cfg, 100000)).same, "the same run twice is the same");
    asmcore::sim::SimConfig slow; slow.baseParams = pinnedBase();
    std::string e;
    slow.params.set("main.fetch_cycles", "1", e);
    const TraceDiff d = compareTraces(base, recordRun(ra, slow, 100000));
    check(!d.same && d.endDelta == 10 && d.maxShift[0] == 10 && d.finalShift[0] == 10 && d.firstMoved[0] == 1 && d.moved.size() == 10 && d.matched[0] == 11, "one extra cycle per instruction: the k-th instruction is k cycles late, the end 10", std::to_string(d.endDelta) + "/" + std::to_string(d.maxShift[0]) + "/" + std::to_string(d.moved.size()));
    check(d.moved.size() >= 2 && d.moved[0].delta == 1 && d.moved[1].delta == 2 && d.moved[0].curAt == d.moved[0].baseAt + 1, "the moved instructions are listed with their delta, in time order");
    check(d.maxShift[1] == 0 && d.total[1][0] == 0, "the other sequencer is untouched");
    // another program: the paths part at the first instruction
    const asmcore::Result rc = simAssemble(".main\ns: EXEC_CSR WRITE8 AE, 1\nh: JMP h\n.csr AE = 0x10\n");
    const TraceDiff dv = compareTraces(base, recordRun(rc, cfg, 100000));
    check(!dv.same && dv.diverged[0] == 0 && dv.matched[0] == 0, "different programs: the paths part at the first instruction and nothing is compared after it");
    // Peri: the bus time shows in the next row and in the bus marker
    const std::string prog = ".devmap 0, I2C, 0x68, DEV0\n.main\nh: JMP h\n.peri\ns: EXEC_XFER READ dev=0, addr=0x10, addrlen=1, ptr=0\nq: JMP q\n";
    const asmcore::Result rp = simAssemble(prog);
    asmcore::sim::SimConfig dev; dev.baseParams = pinnedBase();
    dev.env = "[device d]\naddr = 0x68\nreg 0x10 = 0x55\n";
    const RunTrace pb = recordRun(rp, dev, 100000);
    asmcore::sim::SimConfig dev2 = dev;
    dev2.params.set("i2c.stretch", "10", e);
    const TraceDiff dp = compareTraces(pb, recordRun(rp, dev2, 100000));
    check(pb.ok() && dp.total[1][0] == 2 && dp.moved.size() == 1 && dp.moved[0].delta == 40 && dp.markShift == 40, "Peri: 10 cycles of stretch on each of 4 byte phases move the next instruction and the bus marker by 40");
    bool bus = false;
    for (const TraceMarker& m : pb.marks) bus |= m.kind == 'b' && m.what == "i2c.read";
    check(bus, "the end of the I2C transaction is a marker");
    // a bad environment is said, not thrown
    asmcore::sim::SimConfig bad; bad.baseParams = pinnedBase();
    bad.env = "[nonsense]\n";
    check(!recordRun(ra, bad, 1000).ok(), "an environment the simulator refuses is reported as an error of the trace");
    // the limit
    const RunTrace small = recordRun(ra, cfg, 100000, 4);
    check(small.truncated && small.rows.size() == 4, "a run keeps at most the rows it was allowed");
}

// The block programs' bridge: the project lists them, the generated file is a source and a workspace buffer.
static void t_block_link() {
    std::printf("\nBlock programs in the workspace\n");
    auto fs = std::make_shared<MemoryFileSystem>();
    fs->write("/p/prog.acproj", "name = prog\nsource = defs.inc\nblocks = old.acblk\n");
    Workspace ws(fs);
    std::vector<std::string> errs;
    ws.openProject("/p/prog.acproj", errs);
    check(ws.project().blocks.size() == 1 && ws.project().blocks[0] == "old.acblk", "the project reads `blocks =`");
    check(ws.project().serialize().find("blocks = old.acblk") != std::string::npos, "...and writes it back");
    Project older;
    std::vector<std::string> pe;
    Project::parse("name = x\nblock = a.acblk\n", older, pe);
    check(older.blocks.size() == 1 && older.blocks[0] == "a.acblk" && older.serialize().find("blocks = a.acblk") != std::string::npos, "the key an earlier build wrote (`block =`) is still read");
    asmcore::blocks::Document d;
    d.name = "hello";
    check(generatedPathFor("/p/hello.acblk", d) == "/p/hello.generated.asm", "the default name of the generated file");
    d.output = "hello.asm";
    check(generatedPathFor("/p/sub/hello.acblk", d) == "/p/sub/hello.asm" && generatedPathFor("/p/x.acblk", asmcore::blocks::Document()) == "/p/x.generated.asm", "`output` is relative to the program");
    check(generatedHeader("/p/hello.acblk").find("hello.acblk") != std::string::npos, "the header names the program");
    std::string err;
    bool changed = false;
    ws.setText("/p/hello.asm", ".main\nh: JMP h\n");                                            // (only a buffer so far)
    check(!fs->exists("/p/hello.asm"), "the generated file is not on disk yet");
    check(attachBlocks(ws, "/p/hello.acblk", "/p/hello.asm", err, &changed) && changed, "attach", err);
    check(fs->exists("/p/hello.asm") && !ws.find("/p/hello.asm")->dirty, "...and attaching writes it: the project never names a file that is not there");
    check(ws.project().blocks.size() == 2 && ws.project().blocks[1] == "hello.acblk" && ws.project().sources.back() == "hello.asm", "the program is listed and its generated file is a source");
    std::string t;
    check(fs->read("/p/prog.acproj", t) && t.find("blocks = hello.acblk") != std::string::npos, "...and the project file was saved");
    check(attachBlocks(ws, "/p/hello.acblk", "/p/hello.asm", err, &changed) && !changed && ws.project().sources.size() == 2, "attaching twice changes nothing");
    check(attachBlocks(ws, "/elsewhere/z.acblk", "/elsewhere/z.asm", err, &changed) && !changed && ws.project().blocks.size() == 2, "a program outside the project is left alone");
    // which files are generated
    d.output = "hello.asm";
    fs->write("/p/hello.acblk", asmcore::blocks::serializeDocument(d));
    auto gen = generatedFiles(ws);
    check(gen.size() == 1 && gen["/p/hello.asm"] == "/p/hello.acblk", "the generated files of the project (an unreadable program is skipped)");
    check(detachBlocks(ws, "/p/hello.acblk", err) && ws.project().blocks.size() == 1 && ws.project().sources.back() == "hello.asm" && generatedFiles(ws).empty(), "detach: the program goes, the file stays a source and is plain text again", err);
}

// Sensor definitions: export to <NAME>.achw + <NAME>.inc, import back, and find lib/sensors (docs/HARDWARE.md).
static void t_sensor_library() {
    std::printf("\nSensor definitions\n");
    MemoryFileSystem fs;
    asmcore::HwSensor s;
    s.name = "GYRO6";
    s.type = "gyroscope";
    s.unit = "dps";
    s.addr = 0x68;
    s.idReg = 0x75;
    s.idValue = 0x68;
    asmcore::HwSensorField f;
    f.name = "gyro_x";
    f.reg = 0x43;
    f.format = "s16be";
    f.scale = "0.5";
    f.gen = "sine amp=10 period=2700";
    s.fields.push_back(f);
    std::string err;
    check(exportSensor(fs, "/lib/sensors/", s, err), "export a sensor definition", err);
    std::string achw, inc;
    check(fs.read("/lib/sensors/GYRO6.achw", achw) && achw.find("[sensor GYRO6]") != std::string::npos && fs.read("/lib/sensors/GYRO6.inc", inc) && inc.find(".equ GYRO6_GYRO_X = 0x43") != std::string::npos,
          "...writes <NAME>.achw and <NAME>.inc");
    std::vector<asmcore::HwSensor> in;
    std::vector<std::string> errs;
    check(readSensorFile(fs, "/lib/sensors/GYRO6.achw", in, errs) && in.size() == 1 && asmcore::serializeHardware([&] { asmcore::Hardware h; h.name = "GYRO6"; h.sensors = in; return h; }()) == achw,
          "import reads the same definition back");
    fs.write("/x/plain.achw", "[hardware]\nname = plain\n");
    errs.clear();
    check(!readSensorFile(fs, "/x/plain.achw", in, errs) && !errs.empty() && errs[0].find("no [sensor]") != std::string::npos, "a description without a sensor is not a sensor file");
    asmcore::Hardware hw;
    hw.sensors.push_back(s);
    hw.sensors[0].type = "old";
    asmcore::HwSensor other = s;
    other.name = "TEMP1";
    std::vector<std::string> replaced = mergeSensors(hw, {s, other});
    check(hw.sensors.size() == 2 && hw.sensors[0].type == "gyroscope" && replaced.size() == 1 && replaced[0] == "GYRO6", "merging replaces a definition of the same name and adds the others");
    fs.write("/app/lib/sensors/README.md", "x");
    check(findSensorLibrary(fs, "/app/build/AssemblyCoreIDE/ui") == "/app/lib/sensors" && findSensorLibrary(fs, "/app") == "/app/lib/sensors", "lib/sensors is found next to the program or above it (a build tree)");
    check(findSensorLibrary(fs, "/other/bin").empty(), "...and not found where there is none");
}

// The Hardware Designer's bridge: description, generated files and the project are kept in step, and the build uses them unsaved.
static void t_hardware_link() {
    std::printf("\nHardware description\n");
    auto fs = std::make_shared<MemoryFileSystem>();
    fs->write("/p/prog.acproj", "name = prog\nsource = main.asm\n");
    fs->write("/p/main.asm", ".main\nstart: EXEC_CSR WRITE8 AE, 1\nh: JMP h\n");
    Workspace ws(fs);
    std::vector<std::string> errs;
    ws.openProject("/p/prog.acproj", errs);
    std::string err;
    check(createHardware(ws, "/p/board.achw", err), "create a description", err);
    std::string t;
    check(fs->read("/p/board.achw", t) && t.find("name = board") != std::string::npos && fs->exists("/p/board.gen.inc") && fs->exists("/p/board.gen.env.cfg"), "the description and both generated files are written");
    check(ws.project().hardware == "board.achw" && ws.project().sources.size() == 2 && ws.project().sources[0] == "board.gen.inc" && ws.project().environment == "board.gen.env.cfg", "the project uses them: hardware key, generated include FIRST, environment");
    check(fs->read("/p/prog.acproj", t) && t.find("hardware = board.achw") != std::string::npos, "...and the project file was saved");
    // an edit shows up in the build without saving anything
    asmcore::Hardware hw;
    check(loadHardware(ws, "/p/board.achw", hw, errs), "load");
    asmcore::HwCsr c;
    c.name = "AE";
    c.addr = 0x10;
    hw.csrs.push_back(c);
    applyHardware(ws, "/p/board.achw", hw);
    check(ws.find("/p/board.gen.inc") && ws.find("/p/board.gen.inc")->dirty && ws.find("/p/board.gen.inc")->text.find(".csr AE = 0x010") != std::string::npos, "an edit puts the new definitions into the workspace as an unsaved buffer");
    auto lang = std::make_shared<const asmcore::lang::Language>(asmcore::lang::Language::defaults());
    SnapshotPtr s = buildNow(ws.snapshot(), *lang);
    check(s->result.ok, "the program that uses the new CSR builds although nothing was saved", s->result.diagnosticsText());
    fs->read("/p/board.gen.inc", t);
    check(t.find("AE") == std::string::npos, "(the file on disk is still the old one)");
    std::string werr;
    check(ws.saveAll(werr) && fs->read("/p/board.gen.inc", t) && t.find(".csr AE = 0x010") != std::string::npos && fs->read("/p/board.achw", t) && t.find("[csr AE]") != std::string::npos, "Save All writes the description and the generated files", werr);
    // the environment of a debug session is the generated one, also before it exists on disk
    hw.csrs[0].addr = 0x11;
    applyHardware(ws, "/p/board.achw", hw);
    check(ws.find("/p/board.gen.env.cfg")->text.find("addr = 0x011") != std::string::npos, "the generated environment follows the edit");
    // the profile: created, edited without saving, used by the build and the debugger
    check(createProfile(ws, "/p/target.profile", err) && ws.project().profile == "target.profile" && fs->exists("/p/target.profile"), "create a profile for the project", err);
    std::string ptext, ppath;
    check(loadProjectProfile(ws, ptext, ppath) && ppath == "/p/target.profile" && ptext.find("profile_id = target") != std::string::npos && ptext.find("PLANNING") != std::string::npos, "...with the default values and a header");
    ws.setText("/p/target.profile", asmcore::profileUpdateKey(ptext, "main_image_base_word", "9999999"));
    SnapshotPtr sp = buildNow(ws.snapshot(), *lang);
    check((!sp->notes.empty() && sp->notes[0].find("target.profile") != std::string::npos) || !sp->result.ok, "an unsaved profile edit is what the build uses (here: a window that does not fit the SRAM)", sp->result.diagnosticsText());
    ws.setText("/p/target.profile", ptext);
    // adopt existing files: nothing in the project changes, the originals become generated files
    auto fs2 = std::make_shared<MemoryFileSystem>();
    fs2->write("/q/q.acproj", "name = q\nsource = defs.inc\nsource = main.asm\nenvironment = env.cfg\n");
    fs2->write("/q/defs.inc", ".csr AE = 0x010\n.service S = 1, len=2, big\n");
    fs2->write("/q/env.cfg", "[csr AE]\nkind = ram\nreset = 5\n");
    fs2->write("/q/main.asm", ".main\nstart: EXEC_CSR WRITE8 AE, 1\nh: JMP h\n");
    Workspace w2(fs2);
    w2.openProject("/q/q.acproj", errs);
    std::vector<std::string> msgs;
    check(adoptHardware(w2, "/q/q.achw", "/q/defs.inc", "/q/env.cfg", msgs, err), "adopt existing definitions", err);
    asmcore::Hardware h2;
    check(loadHardware(w2, "/q/q.achw", h2, errs) && h2.includeFile == "defs.inc" && h2.envFile == "env.cfg" && h2.csrs.size() == 1 && h2.csrs[0].reset == 5 && h2.services.size() == 1, "the imported description points at the same files", err);
    check(w2.project().sources.size() == 2 && w2.project().sources[0] == "defs.inc" && w2.project().environment == "env.cfg" && w2.project().hardware == "q.achw", "the project's sources and environment are unchanged");
    SnapshotPtr s2 = buildNow(w2.snapshot(), *lang);
    check(s2->result.ok, "and it still builds with the regenerated include in place of the original", s2->result.diagnosticsText());
    std::string orig;
    fs2->read("/q/defs.inc", orig);
    check(orig.find("Generated") == std::string::npos, "(the original file is only replaced when the designer saves)");
}

static void t_build() {
    std::printf("\nBuild\n");
    auto lang = std::make_shared<const asmcore::lang::Language>(asmcore::lang::Language::defaults());
    auto fs = demoFs();
    Workspace ws(fs);
    std::vector<std::string> errs;
    ws.openProject("/w/imu.acproj", errs);
    SnapshotPtr s = buildNow(ws.snapshot(), *lang);
    check(s->result.ok, "the demo project builds (an include found through the file system)", s->result.diagnosticsText());
    check(s->index.find("CTRL") && s->index.find("CTRL")->kind == "csr" && s->index.find("CTRL")->refs.size() == 1, "the index follows .include");
    check(s->map->instrsForLine("/w/main.asm", 3).size() == 1, "source map");
    {
        std::string werr;
        ArtifactOptions ao;
        ao.sources = s->sources;
        auto files = writeArtifacts(*fs, "/w/out/imu", s->result, ao, werr);
        std::string bin, layout, manifest;
        check(werr.empty() && fs->read("/w/out/imu.main.bin", bin) && bin.size() == s->result.main.bytes.size(), "artifacts are written next to each other", werr + std::to_string(files.size()));
        check(!fs->exists("/w/out/imu.peri.bin") && !fs->exists("/w/out/imu.peri.layout.json"), "...only for the domains present");
        check(fs->read("/w/out/imu.main.layout.json", layout) && layout.find("main_move_desc_offset") != std::string::npos, "the sideband ImageLayout is written next to the image (v31: the .bin has none)");
        check(fs->exists("/w/out/imu.sram.hex") && fs->exists("/w/out/imu.boot.json") && fs->exists("/w/out/imu.memory.json") && fs->exists("/w/out/imu.events.json") && fs->exists("/w/out/imu.validation.json"), "the v31 artifact set is written");
        check(fs->read("/w/out/imu.manifest.json", manifest) && manifest.find("\"sources\"") != std::string::npos, "the manifest hashes the sources that were built");
        std::string eep, emap;
        check(fs->read("/w/out/imu.eeprom.bin", eep) && fs->read("/w/out/imu.eeprom.json", emap) && emap.find("main_desc_addr") != std::string::npos && fs->exists("/w/out/imu.eeprom.hex") &&
              eep.size() >= s->result.main.bytes.size(), "the EEPROM image is written too: what is burned, its Intel HEX, and the map of its regions");
        ArtifactOptions plain;
        plain.v31 = false;
        std::string e2;
        auto few = writeArtifacts(*fs, "/w/out/few", s->result, plain, e2);
        check(e2.empty() && fs->exists("/w/out/few.main.layout.json") && !fs->exists("/w/out/few.sram.hex"), "with v31 off only the layout stays (it is not optional)");
    }
    // the unsaved buffer is what gets built, and the included buffer wins over the disk
    ws.setText("/w/main.asm", ".include \"defs.inc\"\n.main\nstart: EXEC_CSR WRITE8 NOPE, 1\nh: JMP h\n");
    s = buildNow(ws.snapshot(), *lang);
    check(!s->result.ok && s->diagnosticsFor("/w/main.asm").size() == 1 && s->diagnosticsFor("/w/main.asm")[0].loc.line == 3, "an error in an unsaved buffer is found, per file", s->result.diagnosticsText());
    check(s->diagnosticsFor("/w/other").empty(), "no diagnostics for another file");
    ws.setText("/w/main.asm", ".include \"defs.inc\"\n.main\nstart: EXEC_CSR WRITE8 CTRL, 1\nh: JMP h\n");
    ws.setText("/w/inc/defs.inc", ".csr CTRL = 0x7FFF\n");
    s = buildNow(ws.snapshot(), *lang);
    check(!s->result.ok, "an edited, unsaved include is used (CTRL out of range)", s->result.diagnosticsText());
    // a profile that does not exist
    ws.project().profile = "missing.ini";
    s = buildNow(ws.snapshot(), *lang);
    check(!s->notes.empty(), "a missing profile is reported as a note");
}

static void t_service() {
    std::printf("\nBuild service (background thread)\n");
    auto lang = std::make_shared<const asmcore::lang::Language>(asmcore::lang::Language::defaults());
    auto disp = std::make_shared<QueueDispatcher>();
    auto fs = demoFs();
    Workspace ws(fs);
    std::vector<std::string> errs;
    ws.openProject("/w/imu.acproj", errs);
    BuildService svc(disp, lang);
    std::vector<uint64_t> got;
    std::vector<bool> oks;
    svc.finished.connect([&](SnapshotPtr s) { got.push_back(s->id); oks.push_back(s->result.ok); });
    uint64_t a = svc.request(ws.snapshot());
    check(disp->pumpUntil([&] { return !got.empty(); }, 5000) && got.back() == a && oks.back(), "a request finishes and is delivered on the pumping thread");
    check(svc.latest() && svc.latest()->id == a, "latest()");
    // many quick requests: only the newest result is delivered
    got.clear();
    uint64_t last = 0;
    for (int i = 0; i < 20; i++) { ws.setText("/w/main.asm", std::string(kProgram) + "; v" + std::to_string(i) + "\n"); last = svc.request(ws.snapshot()); }
    check(disp->pumpUntil([&] { return !got.empty() && got.back() == last; }, 5000), "the newest of 20 requests is delivered");
    for (size_t i = 1; i < got.size(); i++) check(got[i] > got[i - 1], "results arrive in request order");
    check(got.size() < 20, "older requests were coalesced or dropped", std::to_string(got.size()) + " delivered");
    // destroying the service with work in flight must not touch freed memory
    for (int i = 0; i < 5; i++) svc.request(ws.snapshot());
    check(true, "(destruction with pending work follows)");
}

static void t_destroy() {
    auto lang = std::make_shared<const asmcore::lang::Language>(asmcore::lang::Language::defaults());
    auto disp = std::make_shared<QueueDispatcher>();
    auto fs = demoFs();
    Workspace ws(fs);
    std::vector<std::string> errs;
    ws.openProject("/w/imu.acproj", errs);
    int delivered = 0;
    {
        BuildService svc(disp, lang);
        svc.finished.connect([&](SnapshotPtr) { delivered++; });
        for (int i = 0; i < 10; i++) svc.request(ws.snapshot());
    }
    disp->runPending();                                         // posted lambdas outlive the service
    check(true, "posted results after the service is gone are ignored");
}

static void t_settings() {
    std::printf("\nSettings\n");
    Settings s;
    int ev = 0;
    s.changed.connect([&](const std::string&) { ev++; });
    s.set("font.size", "11");
    s.set("font.size", "11");
    check(ev == 1 && s.getInt("font.size") == 11 && s.getInt("none", 5) == 5, "typed access, no event for an unchanged value");
    s.setBool("ui.dark", true);
    check(s.getBool("ui.dark") && !s.getBool("x"), "bool");
    s.pushRecent("recent", "a"); s.pushRecent("recent", "b"); s.pushRecent("recent", "a", 2);
    auto r = s.getList("recent");
    check(r.size() == 2 && r[0] == "a" && r[1] == "b", "most-recently-used list");
    MemoryFileSystem fs;
    s.save(fs, "/s.ini");
    Settings t;
    check(t.load(fs, "/s.ini") && t.getInt("font.size") == 11 && t.getList("recent").size() == 2, "save and load");
}

static void t_settings_catalog() {
    std::printf("\nSettings catalog\n");
    const std::set<std::string> pages = {"general", "editor", "debug"};
    std::set<std::string> keys;
    bool unique = true, onPage = true, defaultsValid = true, bools = true, choicesOk = true, intsOk = true, labelled = true;
    for (const SettingInfo& s : settingCatalog()) {
        if (!keys.insert(s.key).second) unique = false;
        if (!pages.count(s.page)) onPage = false;
        if (!checkSettingValue(s, s.defaultValue).empty()) { defaultsValid = false; std::printf("    bad default %s\n", s.key.c_str()); }
        if (s.label.empty() || s.help.empty()) labelled = false;
        if (s.type == SettingType::Bool && s.defaultValue != "0" && s.defaultValue != "1") bools = false;
        if (s.type == SettingType::Choice) {
            bool found = false;
            for (auto& c : s.choices) if (c.value == s.defaultValue) found = true;
            if (!found || s.choices.size() < 2) choicesOk = false;
        }
        if (s.type == SettingType::Int) {
            const int d = settingDefaultInt(s.key);
            if (s.min > s.max || d < s.min || d > s.max) intsOk = false;
        }
        if (findSetting(s.key) != &s) unique = false;
    }
    check(settingCatalog().size() >= 16 && unique, "every key is unique and found by findSetting");
    check(onPage, "every setting is on a known page");
    check(defaultsValid && labelled, "every default passes checkSettingValue; every setting has a label and help");
    check(bools && choicesOk && intsOk, "Bool defaults are 0/1, Choice defaults are a choice, Int defaults are within the range");
    check(!findSetting("window.geometry") && !findSetting("theme.background") && settingDefault("nope").empty(), "IDE state and colour overrides are not settings");
    check(settingDefault("theme") == "dark" && settingDefault("ui.language") == "auto" && settingDefaultBool("welcome.show") && settingDefaultInt("build.debounceMs") == 300 &&
          settingDefaultInt("recovery.draftSeconds") == 30 && settingDefaultInt("blocks.zoom") == 66 && settingDefault("sim.fetch_default") == "eeprom" &&
          settingDefaultInt("debug.runCycles") == 1000 && !settingDefaultBool("autodebug.auto") && settingDefaultInt("autodebug.cycles") == 200000 &&
          settingDefaultBool("blocks.exec.heat") && settingDefaultBool("simulator.timeline"), "defaults are those the code used before the catalog");

    Settings s;
    check(settingInt(s, "build.debounceMs") == 300 && settingBool(s, "welcome.show") && !settingBool(s, "autodebug.auto") && settingValue(s, "theme") == "dark",
          "a missing value reads as the default");
    s.set("build.debounceMs", "800"); s.setBool("welcome.show", false); s.set("autodebug.auto", "1"); s.set("theme", "light");
    check(settingInt(s, "build.debounceMs") == 800 && !settingBool(s, "welcome.show") && settingBool(s, "autodebug.auto") && settingValue(s, "theme") == "light",
          "stored values are read");
    s.set("build.debounceMs", "abc"); s.set("welcome.show", "maybe"); s.set("theme", "pink"); s.set("blocks.zoom", "1000");
    check(settingInt(s, "build.debounceMs") == 300 && settingBool(s, "welcome.show") && settingValue(s, "theme") == "dark" && settingInt(s, "blocks.zoom") == 300,
          "a bad stored value reads as the default; an Int out of range is clamped");
    s.set("welcome.show", "true"); s.set("execution.live", "false");
    check(settingBool(s, "welcome.show") && !settingBool(s, "execution.live"), "Bool reads 1/0 and true/false (as Settings::getBool)");
    int ev = 0;
    s.changed.connect([&](const std::string&) { ev++; });
    s.remove("theme"); s.remove("theme");
    check(ev == 1 && !s.has("theme") && settingValue(s, "theme") == "dark", "remove() drops a value (one changed event) and the default comes back");

    const SettingInfo* d = findSetting("build.debounceMs");
    const SettingInfo* th = findSetting("theme");
    const SettingInfo* b = findSetting("welcome.show");
    check(d && th && b, "findSetting");
    if (d && th && b) {
        check(checkSettingValue(*d, "0").empty() && checkSettingValue(*d, "5000").empty() && !checkSettingValue(*d, "5001").empty() && !checkSettingValue(*d, "-1").empty(),
              "Int range is checked");
        check(!checkSettingValue(*d, "").empty() && !checkSettingValue(*d, "12x").empty() && !checkSettingValue(*d, "1.5").empty() && !checkSettingValue(*d, " 5").empty(),
              "an Int that is not a whole number is rejected");
        check(checkSettingValue(*th, "light").empty() && !checkSettingValue(*th, "pink").empty() && !checkSettingValue(*th, "").empty(), "an unknown choice is rejected");
        check(checkSettingValue(*b, "1").empty() && checkSettingValue(*b, "0").empty() && !checkSettingValue(*b, "2").empty(), "Bool takes 1 or 0");
        check(settingWarning(*d, "0").empty() && settingWarning(*th, "light").empty(), "no warning for settings without a risky value");
    }
    const SettingInfo* rec = findSetting("recovery.draftSeconds");
    check(rec && !settingWarning(*rec, "0").empty() && settingWarning(*rec, "30").empty() && settingWarning(*rec, "1").empty(), "recovery.draftSeconds = 0 warns, other values do not");

    std::set<std::string> pk;
    bool dataflowOk = false, optDefaults = true;
    for (const ProjectOption& o : projectOptions()) {
        pk.insert(o.key);
        if (o.label.empty() || o.help.empty()) optDefaults = false;
        if (o.type == SettingType::Choice) {
            bool found = false;
            for (auto& c : o.choices) if (c.value == o.defaultValue) found = true;
            if (!found) optDefaults = false;
        }
        if (o.key == "dataflow") dataflowOk = o.defaultValue == "warn" && o.riskyValue == "off" && !o.warning.empty() && o.choices.size() == 3;
        if (o.key == "call_model" && o.defaultValue != "inline") optDefaults = false;
        if (o.key == "werror" && (o.type != SettingType::Bool || o.defaultValue != "0")) optDefaults = false;
        if (o.key == "suppress" && (!o.defaultValue.empty() || !o.riskyValue.empty())) optDefaults = false;
        if (o.key == "output_dir" && o.defaultValue != "out") optDefaults = false;
    }
    check(pk == std::set<std::string>{"call_model", "dataflow", "werror", "suppress", "output_dir"} && projectOptions().size() == 5, "project options: the .acproj keys");
    check(optDefaults, "project options: defaults match Project's");
    check(dataflowOk, "project options: dataflow = off warns");
    Project p;
    check(p.callModel == asmcore::CallModel::Inline && p.dataflow == asmcore::DataflowMode::Warn && !p.werror && p.outputDir == "out" && p.suppress.empty(),
          "project option defaults are those of a new Project");
}

static std::vector<std::string> labels(const std::vector<CompletionItem>& v) {
    std::vector<std::string> r;
    for (auto& i : v) r.push_back(i.label);
    return r;
}
static bool has(const std::vector<CompletionItem>& v, const std::string& l) {
    for (auto& i : v) if (i.label == l) return true;
    return false;
}

static void t_editing() {
    std::printf("\nCompletion, hover, rename\n");
    using asmcore::lang::Dom;
    auto L = asmcore::lang::Language::defaults();
    const char* src =
        ".csr AE_CTRL = 0x120\n.service SA = 1\n.devmap 0, I2C, 0x68, imu\n.equ LIMIT = 5\n"
        ".main\n.proc f\n  RET\n.endp\nstart: CALL f\n  BR.COND PERI_RESULT_VALID, start\nh: JMP h\n"
        ".peri\nstart: EXEC_PUB service=SA, src=0, len=1\n  JMP start\nonlyperi: JMP start\n";
    asmcore::Index ix = asmcore::Index::build({asmcore::Source{"a.asm", src}}, L);
    auto at = [&](const std::string& line, Dom d) { return complete(L, &ix, line, (int)line.size(), d); };
    auto mn = at("  M", Dom::Main);
    check(has(mn, "MOV") && !has(mn, "EXEC_PUB") && !has(mn, "JMP"), "statement start: only mnemonics with that prefix, for the domain", labels(mn).size() ? labels(mn)[0] : "none");
    check(has(at("  EXEC_P", Dom::Peri), "EXEC_PUB") && !has(at("  EXEC_P", Dom::Main), "EXEC_PUB"), "EXEC_PUB is offered in Peri only");
    check(has(at("  .a", Dom::Main), ".ASSUME"), "directives after a dot");
    check(has(at("  MOV ", Dom::Main), "MAIN_SCRATCHPAD") && has(at("  MOV A", Dom::Main), "ALU_OPA") && !has(at("  MOV A", Dom::Main), "MAIN_SCRATCHPAD"), "MOV offers regions, filtered by prefix");
    check(has(at("  BR.COND ", Dom::Main), "ALU_CMP_TRUE") && !has(at("  BR.COND ", Dom::Main), "MOV"), "BR.COND operand 0: conditions");
    auto tg = at("  BR.COND ALWAYS, ", Dom::Main);
    check(has(tg, "start") && has(tg, "h") && !has(tg, "onlyperi"), "BR.COND operand 1: the labels of this domain only", labels(tg).size() ? labels(tg)[0] : "none");
    check(has(at("  CALL ", Dom::Main), "f") && !has(at("  CALL ", Dom::Main), "start"), "CALL: procedures");
    check(has(at("  EXEC_CSR WRITE8 ", Dom::Main), "AE_CTRL"), "EXEC_CSR operand 1: csr symbols");
    check(has(at("  EXEC_CSR ", Dom::Main), "WRITE_SP") && !has(at("  EXEC_CSR ", Dom::Peri), "WRITE_SP"), "EXEC_CSR operand 0: the operations of the domain");
    check(has(at("  ALU ", Dom::Main), "CMP.EQ") && has(at("  ALU ADD ", Dom::Main), "UNSIGNED") && !has(at("  ALU ADD ", Dom::Main), "ADD"), "ALU: operations, then the sign modifier");
    check(has(at("  BR.COND ALWAYS, start, ", Dom::Main), "SAFE") && !has(at("  BR.COND ALWAYS, ", Dom::Main), "SAFE"), "BR.COND offers the safe attribute after the label (event checkpoint)");
    check(has(at("  JMP start, ", Dom::Main), "SAFE") && has(at("  BR.IF_READY p, ", Dom::Peri), "SAFE") && !has(at("  CASCADE_END 0, start, ", Dom::Main), "SAFE"), "JMP and the Peri branches offer safe, CASCADE_END never");
    check(has(at("  BR.E", Dom::Main), "BR.ERET") && has(at("  BR.E", Dom::Peri), "BR.ERET"), "BR.ERET is a mnemonic of both domains");
    check(has(at("  EXEC_PUB ", Dom::Peri), "SERVICE") && has(at("  EXEC_PUB service=", Dom::Peri), "SA"), "EXEC_PUB: argument names, then service symbols");
    check(has(at("  EXEC_XFER ", Dom::Peri), "READ") && has(at("  EXEC_XFER READ ", Dom::Peri), "DEV"), "EXEC_XFER");
    {
        auto it = at("  EXEC_PUB ", Dom::Peri);
        std::string ins;
        for (auto& i : it) if (i.label == "SERVICE") ins = i.insert;
        check(ins == "service=", "an argument name inserts 'name='", ins);
    }
    check(at("  .proc ", Dom::Main).empty(), "a new name: nothing to offer");
    check(has(complete(L, nullptr, "  MOV ", 6, Dom::Main), "MAIN_SCRATCHPAD"), "works without an index");
    check(domainAtLine(L, src, 5) == Dom::None && domainAtLine(L, src, 6) == Dom::Main && domainAtLine(L, src, 13) == Dom::Peri, "domainAtLine");

    std::string h = hoverText(L, &ix, nullptr, "a.asm", 4, ".equ LIMIT = 5", 7, Dom::None);
    check(h.find("equ LIMIT") == 0, "hover on a symbol", h);
    std::string h2 = hoverText(L, &ix, nullptr, "a.asm", 11, "h: JMP h", 4, Dom::Main);
    check(h2.find("JMP label") != std::string::npos, "hover on a mnemonic shows the signature", h2);
    check(hoverText(L, &ix, nullptr, "a.asm", 1, "   ", 1, Dom::Main).empty(), "nothing to say on blanks");

    std::map<std::string, std::string> texts{{"a.asm", src}};
    std::string problem;
    const asmcore::IndexSymbol* st = ix.find("start", "main");
    auto edits = renameEdits(ix, *st, "begin", texts, problem);
    check(problem.empty() && edits.size() == 1 && edits["a.asm"].find("begin: CALL f") != std::string::npos && edits["a.asm"].find("PERI_RESULT_VALID, begin") != std::string::npos,
          "rename changes the definition and the use", edits.empty() ? problem : edits["a.asm"]);
    check(edits["a.asm"].find("start: EXEC_PUB") != std::string::npos && edits["a.asm"].find("JMP start") != std::string::npos, "the label of the same name in the other domain is not renamed");
    check(renameEdits(ix, *st, "MOV", texts, problem).empty() && !problem.empty(), "a keyword is refused");
    std::string edited = src;
    edited.replace(edited.find("start: CALL"), 5, "stArt");   // the buffer changed since the index was built
    texts["a.asm"] = edited;
    check(renameEdits(ix, *st, "begin", texts, problem).empty() && problem.find("changed") != std::string::npos, "a stale index is detected, nothing is edited", problem);
}

// ---- simulator session ---------------------------------------------------------------------------------------------------------------
static SnapshotPtr buildSource(const std::string& src) {
    auto fs = std::make_shared<MemoryFileSystem>();
    fs->write("/p/p.acproj", "name = p\nsource = a.asm\n");
    fs->write("/p/a.asm", src);
    Workspace ws(fs);
    std::vector<std::string> errs;
    ws.openProject("/p/p.acproj", errs);
    auto lang = asmcore::lang::Language::defaults();
    return buildNow(ws.snapshot(), lang);
}

struct SessionRig {
    std::shared_ptr<QueueDispatcher> disp = std::make_shared<QueueDispatcher>();
    SimSession ses;
    std::vector<SimUpdate> ups;
    int loadedCount = 0;
    bool loadedOk = false;
    std::vector<std::string> loadErrors;
    SessionRig() : ses(disp) {
        ses.updated.connect([this](const SimUpdate& u) { ups.push_back(u); });
        ses.loaded.connect([this](bool ok, const std::vector<std::string>& e) { loadedCount++; loadedOk = ok; loadErrors = e; });
    }
    // waits for an update that satisfies `pred`, returns it (or nullptr)
    const SimUpdate* waitFor(const std::function<bool(const SimUpdate&)>& pred, int ms = 5000) {
        size_t seen = 0;
        const SimUpdate* hit = nullptr;
        disp->pumpUntil([&] {
            for (; seen < ups.size(); seen++) if (pred(ups[seen])) { hit = &ups[seen]; return true; }
            return false;
        }, ms);
        return hit;
    }
    const SimUpdate* waitStop(int ms = 5000) { return waitFor([](const SimUpdate& u) { return u.stop.valid; }, ms); }
    void clear() { disp->runPending(); ups.clear(); }
    bool loadSource(const std::string& src, const std::string& env = "") {
        SnapshotPtr prog = buildSource(src);
        if (!prog->result.ok) { std::printf("        build failed: %s\n", prog->result.diagnosticsText().c_str()); return false; }
        ses.load(prog, env, asmcore::Profile(), pinnedBase());
        return disp->pumpUntil([&] { return loadedCount > 0; }, 5000);
    }
};

static const char* kEndless = ".csr MARK = 0x50\n.main\ns: EXEC_CSR WRITE8 MARK, 1\n EXEC_CSR WRITE8 MARK, 2\n JMP s\n";
static const char* kFinite = ".csr MARK = 0x50\n.main\ns: EXEC_CSR WRITE8 MARK, 7\n EXEC_CSR WRITE8 MARK, 8\nh: JMP h\n";

struct DebugRig {
    std::shared_ptr<MemoryFileSystem> fs = std::make_shared<MemoryFileSystem>();
    std::shared_ptr<QueueDispatcher> disp = std::make_shared<QueueDispatcher>();
    Workspace ws;
    Settings settings;
    SimSession ses;
    SnapshotPtr latest;
    Debugger dbg;
    std::vector<SimUpdate> ups;
    std::vector<DebugLocation> stops;
    std::vector<asmcore::sim::StopReason> reasons;
    int loadedCount = 0;
    bool loadedOk = false;
    explicit DebugRig(const std::string& src, const std::string& projectExtra = "")
        : ws(fs), ses(disp), dbg(ses, ws, &settings, [this] { return latest; }) {
        dbg.setBaseParams(pinnedBase());
        fs->write("/p/p.acproj", "name = p\nsource = a.asm\n" + projectExtra);
        fs->write("/p/a.asm", src);
        std::vector<std::string> errs;
        ws.openProject("/p/p.acproj", errs);
        rebuild();
        ses.loaded.connect([this](bool ok, const std::vector<std::string>&) { loadedCount++; loadedOk = ok; });
        dbg.stopped.connect([this](const SimUpdate& u, const DebugLocation& l) { stops.push_back(l); reasons.push_back(u.stop.reason); });
        dbg.updated.connect([this](const SimUpdate& u) { ups.push_back(u); });
    }
    void rebuild() { auto lang = asmcore::lang::Language::defaults(); latest = buildNow(ws.snapshot(), lang); }
    bool begin(std::string& why) {
        if (!dbg.start(why)) return false;
        return disp->pumpUntil([&] { return loadedCount > 0; }, 5000) && loadedOk;
    }
    bool waitStop(size_t n, int ms = 5000) { return disp->pumpUntil([&] { return stops.size() >= n; }, ms); }
};

// The assembler's cycle model follows the simulator's hardware parameters: the WCET and the cycle column of a build are counted with the numbers a
// run uses (BuildInput::params), and a build is asked for again when one of those numbers changes -- and only then.
static void t_build_follows_params() {
    std::printf("\nBuild: WCET follows the hardware parameters\n");
    auto lang = asmcore::lang::Language::defaults();
    const std::string src = ".main\n.wcet T, a, b\na: MOV CONST(1, 2) -> MAIN_SCRATCHPAD[0..1]\n MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA\n"
                            " MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPB\n ALU ADD unsigned\nb: JMP b\n";
    auto aluCycles = [](const SnapshotPtr& s) { for (auto& i : s->result.instrs) if (i.text.find("ALU ADD") != std::string::npos) return i.cycles; return -1; };
    // executing only: what the cycle model gives (the fetch time is looked at on its own below)
    auto wcetOf = [](const SnapshotPtr& s) { return s->result.wcet.empty() ? (int64_t)-1 : (int64_t)(s->result.wcet[0].cycles - s->result.wcet[0].fetchCycles); };
    auto fetchOf = [](const SnapshotPtr& s) { return s->result.wcet.empty() ? (int64_t)-1 : (int64_t)s->result.wcet[0].fetchCycles; };
    {
        auto fs = std::make_shared<MemoryFileSystem>();
        fs->write("/p/p.acproj", "name = p\nsource = a.asm\n");
        fs->write("/p/a.asm", src);
        Workspace ws(fs);
        std::vector<std::string> errs;
        ws.openProject("/p/p.acproj", errs);
        SnapshotPtr plain = buildNow(ws.snapshot(), lang);
        check(plain->result.ok && wcetOf(plain) == 10 && aluCycles(plain) == 1 && plain->cycleOverrides.empty(),
              "without parameters the build counts with the profile (WCET 10, ALU 1 cycle, nothing overridden)", std::to_string(wcetOf(plain)));

        int fired = 0;
        ws.buildParamsChanged.connect([&] { fired++; });
        const uint64_t rev = ws.revision();
        asmcore::SimParams p;
        std::string e;
        p.set("latency.alu", "7", e);
        ws.setBuildParams(p);
        SnapshotPtr slow = buildNow(ws.snapshot(), lang);
        check(fired == 1 && ws.revision() == rev, "a parameter of the cycle model asks for a build; the revision does not move (no text changed)", std::to_string(fired));
        check(slow->result.ok && aluCycles(slow) == 7 && wcetOf(slow) == 16, "latency.alu = 7: the ALU instruction costs 7 and the WCET grows by 6",
              std::to_string(aluCycles(slow)) + " / " + std::to_string(wcetOf(slow)));
        check(slow->cycleOverrides.size() == 1 && slow->cycleOverrides[0] == "latency.alu = 7 (profile: 1)", "the build says which numbers came from the parameters",
              slow->cycleOverrides.empty() ? "" : slow->cycleOverrides[0]);
        check(slow->profile.latency.alu == 7, "the snapshot's profile carries the cycle model it was built with");
        check(slow->result.image(asmcore::Domain::Main).bytes == plain->result.image(asmcore::Domain::Main).bytes, "the image is the same: only the counting changed");

        p.set("sim.speed", "40", e);
        p.set("csr.arbiter_policy", "main_first", e);
        ws.setBuildParams(p);
        check(fired == 1, "parameters outside the cycle model (speed, arbiter) ask for no build", std::to_string(fired));
        p.set("latency.alu", "1", e);
        ws.setBuildParams(p);
        SnapshotPtr same = buildNow(ws.snapshot(), lang);
        check(fired == 2 && same->cycleOverrides.empty() && wcetOf(same) == 10, "set to the profile's own value: built again, nothing listed as overridden", std::to_string(fired));
        ws.setBuildParams(asmcore::SimParams());
        check(fired == 3 && wcetOf(buildNow(ws.snapshot(), lang)) == 10, "all parameters cleared: back to the profile");

        // ---- the time to fetch the instructions is part of the WCET, counted the way the simulator's decoders fetch
        // default: the I2C EEPROM, one read per region, 400 kHz, 2 address bytes. A read of n bytes is 2 + 2 + n byte phases of 9 SCL pulses (607.5 ISA
        // cycles each, rounded up over the read) + 2 cycles: 1 byte 3040, 2 bytes 3647, 4 bytes 4862. The path a..b is MOV const (code 1, descriptor 4,
        // constants 2 = 11549), two MOVs (code 1, descriptor 4 = 7902 each) and the ALU (code 1, descriptor 1 = 6080); the JMP at b is not on it.
        check(fetchOf(plain) == 11549 + 7902 + 7902 + 6080 && plain->result.wcet[0].cycles == 10 + 33433,
              "by default the WCET adds the fetching from the I2C EEPROM (33433 cycles for four instructions)", std::to_string(fetchOf(plain)));
        check(plain->fetchModel == "I2C EEPROM, one read per region, 400000 Hz", "the build says how the fetch time was counted", plain->fetchModel);
        {
            int f0 = -1, c0 = -1;
            for (auto& i : plain->result.instrs) if (i.text.find("ALU ADD") != std::string::npos) { f0 = i.fetchCycles; c0 = i.cycles; }
            check(f0 == 6080 && c0 == 1, "an instruction keeps its execution cycles; the fetching is beside it", std::to_string(c0) + " / " + std::to_string(f0));
        }
        asmcore::SimParams fp;
        fp.set("fetch.read_mode", "instant", e);
        ws.setBuildParams(fp);
        SnapshotPtr inst = buildNow(ws.snapshot(), lang);
        check(fired == 4 && fetchOf(inst) == 0 && inst->result.wcet[0].cycles == 10 && inst->fetchModel.empty(),
              "fetch.read_mode = instant: a build is asked for, and nothing is added", std::to_string(fetchOf(inst)));
        check(inst->result.wcet[0].note.find("placeholders until the real table") != std::string::npos, "... and the note of the WCET is the plain one");
        fp.set("fetch.read_mode", "per_byte", e);
        ws.setBuildParams(fp);
        SnapshotPtr perByte = buildNow(ws.snapshot(), lang);
        check(fired == 5 && fetchOf(perByte) == 3040 * (7 + 5 + 5 + 2), "per_byte: every byte is a read of its own (19 bytes x 3040)", std::to_string(fetchOf(perByte)));
        fp.clear("fetch.read_mode");
        fp.set("clock.i2c_hz", "1000000", e);
        ws.setBuildParams(fp);
        SnapshotPtr fast = buildNow(ws.snapshot(), lang);
        check(fetchOf(fast) < fetchOf(plain) / 2 && fetchOf(fast) > fetchOf(plain) / 3, "a 1 MHz bus: the fetching is 2.5 times shorter",
              std::to_string(fetchOf(fast)));
        asmcore::SimParams fe;
        fe.set("fetch.source", "frontend", e);
        ws.setBuildParams(fe);
        SnapshotPtr front = buildNow(ws.snapshot(), lang);
        check(fetchOf(front) > 0 && fetchOf(front) < 200 && front->fetchModel.find("program SRAM through the Frontend") == 0,
              "fetch.source = frontend: a few cycles per instruction from the program SRAM", std::to_string(fetchOf(front)) + " " + front->fetchModel);
        check(front->result.wcet[0].note.find("waiting for the other sequencer") != std::string::npos, "the note says what is not counted");
        fe.set("frontend.dec_cycles", "5", e);
        ws.setBuildParams(fe);
        check(fetchOf(buildNow(ws.snapshot(), lang)) == fetchOf(front) + 4 * 4, "frontend.dec_cycles 1 -> 5: four more cycles for each of the four instructions");
        asmcore::SimParams sr;
        sr.set("fetch.source", "sram", e);
        sr.set("main.fetch_cycles", "3", e);
        ws.setBuildParams(sr);
        SnapshotPtr extra = buildNow(ws.snapshot(), lang);
        check(fetchOf(extra) == 12 && extra->fetchModel == "main.fetch_cycles / peri.fetch_cycles", "fetch.source = sram with main.fetch_cycles = 3: 3 per instruction",
              std::to_string(fetchOf(extra)) + " " + extra->fetchModel);
        check(front->result.image(asmcore::Domain::Main).bytes == plain->result.image(asmcore::Domain::Main).bytes && plain->result.debugJson().find("\"fetchCycles\":33433") != std::string::npos
              && inst->result.debugJson().find("fetch") == std::string::npos, "the image never depends on it; the debug JSON carries the fetch numbers only when there are any");
        ws.setBuildParams(asmcore::SimParams());
        fired = 5;                                                           // (the profile tests below count from here)

        // the profile is the base, the parameters win over it -- the simulator's order
        fs->write("/p/t.profile", "alu = 3\nmov_byte = 2\n");
        fs->write("/p/p.acproj", "name = p\nsource = a.asm\nprofile = t.profile\n");
        ws.openProject("/p/p.acproj", errs);
        SnapshotPtr prof = buildNow(ws.snapshot(), lang);
        check(prof->result.ok && aluCycles(prof) == 3 && prof->cycleOverrides.empty(), "a profile's [latency] numbers are used when no parameter is set", std::to_string(aluCycles(prof)));
        asmcore::SimParams q;
        q.set("latency.alu", "9", e);
        ws.setBuildParams(q);
        SnapshotPtr over = buildNow(ws.snapshot(), lang);
        check(aluCycles(over) == 9 && over->profile.latency.movByte == 2 && over->cycleOverrides.size() == 1 && over->cycleOverrides[0] == "latency.alu = 9 (profile: 3)",
              "a parameter wins over the profile; the numbers it does not set stay the profile's", over->cycleOverrides.empty() ? "" : over->cycleOverrides[0]);

        // what the build counts is what a run takes
        asmcore::sim::SimConfig cfg;
        cfg.profile = asmcore::Profile();
        std::vector<std::string> pe;
        cfg.profile.load("alu = 3\nmov_byte = 2\n", pe);
        cfg.params = q;
        std::string pin;
        cfg.baseParams.set("fetch.read_mode", "instant", pin);
        asmcore::sim::Simulator sim(over->result, cfg);
        check(sim.params().get("latency.alu") == 9, "the simulator given the same profile and parameters runs with the same number");
    }
    {   // the Debugger owns the parameters and keeps the workspace's copy up to date
        DebugRig r(src);
        int fired = 0;
        r.ws.buildParamsChanged.connect([&] { fired++; });
        std::string e;
        check(r.dbg.simParams().set("latency.mul", "5", e) && fired == 1 && r.ws.buildParams().get("latency.mul") == 5,
              "a value set in the parameter store reaches the builds", e);
        r.rebuild();
        check(r.latest->cycleOverrides.size() == 1 && r.latest->cycleOverrides[0] == "latency.mul = 5 (profile: 2)", "... and the next build uses it",
              r.latest->cycleOverrides.empty() ? "" : r.latest->cycleOverrides[0]);
        check(r.ws.buildParams().isSet("fetch.read_mode"), "the bench's base parameters are part of what the builds get (setBaseParams)");
        r.dbg.simParams().set("sim.speed", "100", e);
        check(fired == 1, "the speed of the run asks for no build", std::to_string(fired));
        r.dbg.simParams().clear("latency.mul");
        r.rebuild();
        check(fired == 2 && r.latest->cycleOverrides.empty(), "cleared: the builds are back on the profile", std::to_string(fired));
    }
}

// The default fetch model is the user's choice (setting sim.fetch_default): "eeprom" (as the hardware was described, the initial choice) or
// "frontend" (as spec v31 has it). It reaches the builds and the simulator; a project that sets fetch.source itself wins; it is not a change
// of the project's parameters.
static void t_fetch_default() {
    std::printf("\nDefault fetch model (the user's setting)\n");
    const std::string src = ".main\n.wcet T, a, b\na: MOV CONST(1, 2) -> MAIN_SCRATCHPAD[0..1]\n MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA\n"
                            " MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPB\n ALU ADD unsigned\nb: JMP b\n";
    auto fetchOf = [](const SnapshotPtr& s) { return s->result.wcet.empty() ? (int64_t)-1 : (int64_t)s->result.wcet[0].fetchCycles; };
    DebugRig r(src);
    r.dbg.setBaseParams(asmcore::SimParams());                              // (this test looks at the fetching: no bench pin on it)
    int builds = 0, changed = 0;
    r.ws.buildParamsChanged.connect([&] { builds++; });
    r.dbg.fetchDefaultChanged.connect([&] { changed++; });
    check(r.dbg.fetchDefault() == "eeprom" && r.dbg.effectiveFetchSource() == "eeprom" && !r.dbg.effectiveParams().isSet("fetch.source"),
          "never chosen: eeprom, the catalog's own initial value (nothing is set)");
    r.rebuild();
    check(r.latest->fetchModel == "I2C EEPROM, one read per region, 400000 Hz" && fetchOf(r.latest) == 33433, "the build counts the EEPROM fetch", r.latest->fetchModel);
    check(!r.dbg.setFetchDefault("sram") && !r.dbg.setFetchDefault("") && r.dbg.fetchDefault() == "eeprom" && changed == 0, "only eeprom and frontend can be the default");

    check(r.dbg.setFetchDefault("frontend") && changed == 1 && builds == 1, "choosing frontend asks for a build");
    check(r.dbg.effectiveFetchSource() == "frontend" && r.settings.get("sim.fetch_default") == "frontend", "it is what the simulator will use, and it is saved in the settings");
    check(!r.dbg.simParams().dirty() && r.dbg.simParams().changedCount() == 0 && !r.dbg.projectSetsFetchSource(), "it is not a change of the project's parameters");
    r.rebuild();
    check(r.latest->fetchModel.find("program SRAM through the Frontend") == 0 && fetchOf(r.latest) > 0 && fetchOf(r.latest) < 200,
          "the build counts the fetch from the program SRAM", r.latest->fetchModel + " " + std::to_string(fetchOf(r.latest)));
    {
        std::string why;
        const bool began = r.begin(why);
        r.disp->pumpUntil([&] { return r.ses.view() && r.ses.view()->frontend[0].active; }, 3000);
        check(began && r.ses.view() && r.ses.view()->frontend[0].active, "a debug session started now runs the Frontend model", why);
        r.dbg.stop();
    }
    check(r.dbg.setFetchDefault("frontend") && changed == 1, "choosing it again changes nothing");

    // a project that says where it fetches from is left alone
    std::string e;
    r.dbg.simParams().set("fetch.source", "eeprom", e);
    check(r.dbg.projectSetsFetchSource() && r.dbg.effectiveFetchSource() == "eeprom", "the project's own fetch.source wins over the default");
    r.rebuild();
    check(r.latest->fetchModel.find("I2C EEPROM") == 0, "... also in the build", r.latest->fetchModel);
    r.dbg.simParams().clear("fetch.source");
    check(r.dbg.effectiveFetchSource() == "frontend", "cleared: the default is back");

    // the setting is the user's: the next Debugger (the next start of the IDE) has it
    {
        auto fs = std::make_shared<MemoryFileSystem>();
        auto disp = std::make_shared<QueueDispatcher>();
        Workspace ws(fs);
        SimSession ses(disp);
        Debugger again(ses, ws, &r.settings, [] { return SnapshotPtr(); });
        check(again.fetchDefault() == "frontend" && again.effectiveFetchSource() == "frontend" && ws.buildParams().text("fetch.source") == "frontend",
              "a new Debugger with the same settings starts with frontend, builds included");
    }
    check(r.dbg.setFetchDefault("eeprom") && r.settings.get("sim.fetch_default") == "eeprom" && r.dbg.effectiveFetchSource() == "eeprom" && !r.dbg.effectiveParams().isSet("fetch.source"),
          "back to eeprom");
}

static void t_debugger() {
    std::printf("\nDebugger (lines, locations, stale)\n");
    using namespace asmcore;
    // line numbers:  1 .csr  2 .main  3 .proc  4 write  5 RET  6 .endp  7 start: CALL  8 CALL  9 done
    const std::string prog =
        ".csr MARK = 0x50\n.main\n.proc leaf\n EXEC_CSR WRITE8 MARK, 1\n RET\n.endp\nstart: CALL leaf\n CALL leaf\ndone: JMP done\n";
    {
        DebugRig r(prog);
        check(r.latest->result.ok, "setup builds", r.latest->result.diagnosticsText());
        check(r.dbg.toggleLineBreakpoint("/p/a.asm", 4) == 4 && r.dbg.hasLineBreakpoint("/p/a.asm", 4), "a breakpoint on a code line");
        check(r.dbg.toggleLineBreakpoint("/p/a.asm", 4) == 4 && !r.dbg.hasLineBreakpoint("/p/a.asm", 4), "toggling again removes it");
        check(r.dbg.toggleLineBreakpoint("/p/a.asm", 6) == 7 && r.dbg.hasLineBreakpoint("/p/a.asm", 7), "a breakpoint on a line without code moves to the next line with code (.endp -> line 7)");
        check(r.dbg.toggleLineBreakpoint("/p/a.asm", 6) == 7 && !r.dbg.hasLineBreakpoint("/p/a.asm", 7), "...and toggling the same spot again removes that one");
        check(r.dbg.toggleLineBreakpoint("/p/a.asm", 99) == 0 && r.dbg.lineBreakpoints().empty(), "a line past the last code line gets none");
        std::string why;
        DebugRig bad(".main\nx: JMP nowhere\n");
        check(!bad.dbg.start(why) && !why.empty(), "start() refuses a program with errors", why);
        DebugRig none(prog);
        none.latest.reset();
        check(!none.dbg.start(why), "start() refuses when nothing has been built");
    }
    {   // an inline CALL expands line 4 at two places: one line, two addresses, two stops
        DebugRig r(prog);
        std::string why;
        r.dbg.toggleLineBreakpoint("/p/a.asm", 4);
        check(r.begin(why), "start", why);
        r.dbg.run();
        check(r.waitStop(1) && r.reasons.back() == asmcore::sim::StopReason::Breakpoint && r.stops.back().valid && r.stops.back().line == 4 && r.stops.back().file == "/p/a.asm", "the run stops at the breakpoint and reports the source line");
        check(!r.stops.back().frames.empty() && r.stops.back().frames.back().callSite.line == 7, "...with the call chain (called from line 7)");
        r.dbg.run();
        check(r.waitStop(2) && r.reasons.back() == asmcore::sim::StopReason::Breakpoint && r.stops.back().frames.back().callSite.line == 8, "the second expansion of the same line stops as well (called from line 8)");
        auto lb = r.dbg.lineBreakpoints();
        check(lb.size() == 1 && lb[0].hits == 2 && lb[0].resolved, "the hits of both addresses are added up for the line", lb.empty() ? "" : std::to_string(lb[0].hits));
        check(r.dbg.location(Domain::Main).valid && r.dbg.location(Domain::Main).line == 4, "location() maps the current pc to a line");
        check(!r.dbg.stale(), "the program is not stale right after a build");
        r.ws.setText("/p/other.simparams", "[params]\nsim.speed = 5\n");
        check(!r.dbg.stale(), "a change of some other text (a parameter file) does not make it stale: the program is the same");
        r.ws.setText("/p/a.asm", prog + "; edit\n");
        check(r.dbg.stale(), "an edit makes the program being debugged stale");
        r.dbg.stepOut();
        check(r.waitStop(3) && r.reasons.back() == asmcore::sim::StopReason::InstrLimit && r.stops.back().line == 9, "stepOut returns to the caller (line 9 after the last CALL)", std::to_string(r.stops.empty() ? -1 : r.stops.back().line));
        r.dbg.stepInto();
        check(r.waitStop(4) && r.stops.back().line == 9, "stepInto on the final loop stays on its line");
    }
    {   // run to line, restart, conditions, enable/disable
        DebugRig r(prog);
        std::string why;
        check(r.begin(why), "start", why);
        check(!r.dbg.runToLine("/p/a.asm", 6, why) && !why.empty(), "runToLine refuses a line without code", why);
        check(r.dbg.runToLine("/p/a.asm", 8, why), "runToLine accepts a line with code");
        bool got = r.waitStop(1);
        check(got && r.stops.back().line == 8, "...and stops there (line 8)", "got=" + std::to_string(got) + " stops=" + std::to_string(r.stops.size()) + (r.stops.empty() ? "" : " line=" + std::to_string(r.stops.back().line) + " pc=" + std::to_string(r.stops.back().pc) + " reason=" + std::to_string((int)r.reasons.back())));
        r.dbg.restart();
        r.disp->pumpUntil([&] { return r.dbg.location(Domain::Main).valid && r.dbg.location(Domain::Main).pc == 0 && r.ses.view() && r.ses.view()->cycle == 0; }, 3000);
        check(r.ses.view() && r.ses.view()->cycle == 0, "restart goes back to power-on");
        r.dbg.toggleLineBreakpoint("/p/a.asm", 4);
        r.dbg.setCondition("/p/a.asm", 4, "csr[0x50] == 99");
        r.stops.clear();
        r.dbg.run();
        check(r.waitStop(1) && r.reasons.back() == asmcore::sim::StopReason::Idle, "a breakpoint with a false condition does not stop");
        r.dbg.restart();
        r.dbg.setCondition("/p/a.asm", 4, "");
        r.dbg.setEnabled("/p/a.asm", 4, false);
        r.stops.clear();
        r.dbg.run();
        check(r.waitStop(1) && r.reasons.back() == asmcore::sim::StopReason::Idle && r.dbg.hasLineBreakpoint("/p/a.asm", 4), "a disabled breakpoint stays in the list but does not stop");
    }
    {   // lines shifting, persistence
        DebugRig r(prog);
        r.dbg.toggleLineBreakpoint("/p/a.asm", 4);
        r.dbg.toggleLineBreakpoint("/p/a.asm", 7);
        r.dbg.setCondition("/p/a.asm", 7, "pc(main) > 1");
        r.dbg.linesShifted("/p/a.asm", 5, 2);
        check(r.dbg.hasLineBreakpoint("/p/a.asm", 4) && r.dbg.hasLineBreakpoint("/p/a.asm", 9) && !r.dbg.hasLineBreakpoint("/p/a.asm", 7), "inserting two lines above line 7 moves that breakpoint to 9; the one above stays");
        r.dbg.linesShifted("/p/a.asm", 1, -3);
        check(!r.dbg.hasLineBreakpoint("/p/a.asm", 4) && r.dbg.hasLineBreakpoint("/p/a.asm", 1), "deleting lines moves breakpoints up (and one that falls above line 1 is dropped)", std::to_string(r.dbg.lineBreakpoints().size()));
        r.dbg.linesShifted("/p/a.asm", 0, 3);
        r.dbg.saveBreakpoints();
        Debugger& d = r.dbg;
        d.clearLineBreakpoints();
        check(d.lineBreakpoints().empty(), "clear");
        d.loadBreakpoints();
        auto lb = d.lineBreakpoints();
        check(lb.size() == 2 && lb[0].line == 4 && lb[1].line == 9 && lb[1].condition == "pc(main) > 1", "breakpoints, with conditions, are saved per project and loaded again", std::to_string(lb.size()));
    }
    {   // environment and profile files of the project are used; a missing one is reported
        DebugRig r(prog, "environment = e.env\n");
        std::string why;
        check(!r.dbg.start(why) && why.find("environment") != std::string::npos, "a missing environment file is reported", why);
        r.fs->write("/p/e.env", "[csr X]\nkind = banana\n");
        check(r.dbg.start(why), "start with an environment file");
        r.disp->pumpUntil([&] { return r.ses.state() == SimState::Failed; }, 3000);
        check(r.ses.state() == SimState::Failed, "an environment file with errors fails the session");
        r.fs->write("/p/e.env", "");
        DebugRig q(prog, "environment = e.env\n");
        q.fs->write("/p/e.env", "");
        check(q.begin(why), "an empty environment file is fine", why);
        q.ws.setText("/p/e.env", "[csr X]\nkind = banana\n");
        q.dbg.stop();
        check(q.dbg.start(why), "an unsaved edit of the environment file is what gets used");
        q.disp->pumpUntil([&] { return q.ses.state() == SimState::Failed; }, 3000);
        check(q.ses.state() == SimState::Failed, "...(the unsaved text has the error)");
    }
}

// SimView::devices (the ISA Top device cards): every I2C device of the environment with its counts, its last transaction and, for a virtual one, its fields.
static void t_session_devices() {
    std::printf("\nsimulator session: device status\n");
    SessionRig r;
    const char* src = ".devmap 0, I2C, 0x48, DEV_T\n.main\nh: JMP h\n.peri\nl: EXEC_XFER READ dev=DEV_T, len=2, ptr=0, ext=[0x00]\n JMP l\n";
    const char* env = "[device tmp]\naddr = 0x48\nkind = virtual\nfield temp = 0x00 s16be scale=0.0625 unit=C\ngen temp = fixed value=25\n";
    check(r.loadSource(src, env), "a program with a virtual device loads");
    RunSpec spec;
    spec.maxCycles = 20000;
    spec.stopOnIdle = false;
    r.clear();
    r.ses.run(spec);
    const SimUpdate* u = r.waitStop(10000);
    check(u && u->view && u->view->devices.size() == 1, "the view carries the devices of the environment");
    if (!u || !u->view || u->view->devices.size() != 1) return;
    const asmcore::sim::DeviceStatus& d = u->view->devices[0];
    check(d.name == "tmp" && d.kind == "virtual" && d.addr == 0x48 && d.xfers > 0 && d.last.valid && d.last.read && d.last.data == std::vector<uint8_t>{0x01, 0x90},
          "name, kind, address, counts and the last transaction (25 / 0.0625 = 400 = 0x0190)");
    check(d.fields.size() == 1 && d.fields[0].valid && d.fields[0].value == 25 && d.fields[0].unit == "C", "the field: what a read now would give, with its unit");
}

// Live relay (docs/EDGE_SENSORS.md W-9g): a device answers from a real sensor over a connection (here a FakeLink in place of the CH341).
static void t_live_relay() {
    std::printf("\nlive relay\n");
    using namespace asmcore;
    // the .achw sections
    {
        const char* text = "[hardware]\nname = t\n[device imu]\naddr = 0x68\nindex = 0\nkind = virtual\n[device tmp]\naddr = 0x48\nindex = 1\n"
                           "[connection bench]\ntype = ch341\nspeed = 400\n[datasource]\nimu = live bench\ntmp = live bench addr=0x49\n";
        Hardware hw;
        std::vector<std::string> errs;
        check(parseHardware(text, hw, errs) && hw.connections.size() == 1 && hw.connections[0].speed == 400 && hw.dataSources.size() == 2 &&
              hw.dataSources[1].addr == 0x49 && hw.dataSources[0].addr == -1, "[connection] and [datasource] parse", errs.empty() ? "" : errs[0]);
        Hardware back;
        check(parseHardware(serializeHardware(hw), back, errs) && serializeHardware(back) == serializeHardware(hw), "they are written out again unchanged");
        check(generateEnv(hw).find("bench") == std::string::npos && generateInc(hw).find("bench") == std::string::npos, "the generated files do not contain them (H-b)");
        int errors = 0;
        for (const HwProblem& p : validateHardware(hw)) if (p.error && p.where.find("datasource") == 0) errors++;
        check(errors == 0, "a valid description has no data source errors");
        hw.dataSources[1].addr = 0x68;
        bool dup = false;
        for (const HwProblem& p : validateHardware(hw)) if (p.error && p.message.find("already used by imu") != std::string::npos) dup = true;
        check(dup, "M-4: two devices at one address on one connection is an error");
        hw.dataSources[1].connection = "nope";
        bool missing = false;
        for (const HwProblem& p : validateHardware(hw)) if (p.error && p.message.find("no connection named nope") != std::string::npos) missing = true;
        check(missing, "a data source naming an unknown connection is an error");
        hw.connections[0].speed = 300;
        bool speed = false;
        for (const HwProblem& p : validateHardware(hw)) if (p.error && p.where == "connection bench" && p.message.find("750") != std::string::npos) speed = true;
        check(speed, "a CH341 speed other than 20 / 100 / 400 / 750 kHz is an error");
        std::vector<std::string> e2;
        Hardware bad;
        check(!parseHardware("[datasource]\nimu = live\n", bad, e2), "a [datasource] line without a connection does not parse");
        // replay (W-9a) and on_mismatch
        Hardware rp;
        const char* rt = "[hardware]\nname = t\n[device imu]\naddr = 0x68\nindex = 0\n[device tmp]\naddr = 0x48\nindex = 1\n[connection bench]\ntype = ch341\n"
                         "[datasource]\nimu = replay \"rec/bench 1.rec\" on_mismatch=virtual\ntmp = live bench on_mismatch=live\n";
        check(parseHardware(rt, rp, e2) && rp.dataSources.size() == 2 && rp.dataSources[0].source == "replay" && rp.dataSources[0].file == "rec/bench 1.rec" &&
              rp.dataSources[0].onMismatch == "virtual" && rp.dataSources[1].onMismatch == "live", "DEVICE = replay \"FILE\" on_mismatch=..., live ... on_mismatch=live", e2.empty() ? "" : e2[0]);
        Hardware rb;
        check(parseHardware(serializeHardware(rp), rb, e2) && serializeHardware(rb) == serializeHardware(rp) && serializeHardware(rp).find("\"rec/bench 1.rec\"") != std::string::npos,
              "written out again unchanged (a file name with a space stays quoted)");
        int rerr = 0;
        for (const HwProblem& p : validateHardware(rp)) if (p.error && p.where.find("datasource") == 0) rerr++;
        check(rerr == 0, "a valid replay and a live device with on_mismatch=live have no errors");
        rp.dataSources[0].onMismatch = "live";
        rp.dataSources[1].onMismatch = "maybe";
        int replayLive = 0, liveMaybe = 0;
        for (const HwProblem& p : validateHardware(rp)) {
            if (p.error && p.message.find("on_mismatch of a replay is stop or virtual") != std::string::npos) replayLive++;
            if (p.error && p.message.find("on_mismatch of a live device is stop, virtual or live") != std::string::npos) liveMaybe++;
        }
        check(replayLive == 1 && liveMaybe == 1, "on_mismatch: a replay cannot go live; an unknown value is an error");
    }
    // the relay in a simulator
    const char* hwText = "[hardware]\nname = t\n[device imu]\naddr = 0x68\nindex = 0\nkind = virtual\nfield gx = 0x43 s16be scale=0.5 unit=dps\ngen gx = fixed value=7\n"
                         "[connection bench]\ntype = ch341\nspeed = 400\n[datasource]\nimu = live bench addr=0x69\n";
    Hardware hw;
    std::vector<std::string> errs;
    parseHardware(hwText, hw, errs);
    std::shared_ptr<FakeLink> fake;
    setLinkMakerForTests([&](const HwConnection&, int index) {
        fake = std::make_shared<FakeLink>("CH341 #" + std::to_string(index), false);
        fake->regs[0x69][0x43] = 0x00;
        fake->regs[0x69][0x44] = 0x28;                                 // 40 * 0.5 = 20 dps
        return fake;
    });
    const char* src = ".devmap 0, I2C, 0x68, DEV_IMU\n.main\nh: JMP h\n.peri\n EXEC_XFER WRITE dev=DEV_IMU, addr=0x6B, addrlen=1, data=0x00\n"
                      "l: EXEC_XFER READ dev=DEV_IMU, len=2, ptr=0, ext=[0x43]\n JMP l\n";
    const std::string env = generateEnv(hw);
    {
        std::shared_ptr<LiveRelay> relay = LiveRelay::fromHardware(hw, [](const std::string&) { return 2; });
        check(relay && relay->devices().size() == 1 && relay->devices()[0].addr == 0x69 && relay->connections()[0]->index == 2, "the relay: one device on bench, at its real address, adapter index from the local setting");
        if (!relay) { setLinkMakerForTests(nullptr); return; }
        check(relay->openAll().empty() && fake && fake->isOpen(), "its connection opens");
        auto hooks = std::make_shared<DeviceHooks>();
        relay->install(hooks->ext, hooks->kinds);
        check(hooks->kinds.size() == 1 && hooks->kinds["imu"] == "live", "the device is built as kind live (the environment file is not changed)");
        SessionRig r;
        SnapshotPtr prog = buildSource(src);
        r.ses.load(prog, env, asmcore::Profile(), pinnedBase(), nullptr, hooks);
        check(r.disp->pumpUntil([&] { return r.loadedCount > 0; }, 5000) && r.loadedOk, "a simulator with the relayed device loads", r.loadErrors.empty() ? "" : r.loadErrors[0]);
        RunSpec spec;
        spec.maxCycles = 30000;
        spec.stopOnIdle = false;
        r.clear();
        r.ses.run(spec);
        const SimUpdate* u = r.waitStop(10000);
        check(fake->log.size() >= 2 && fake->log[0] == "W 69 6B 00" && fake->log[1] == "R 69 43 /2", "Peri's transactions reach the link: write 0x6B = 0, read 2 bytes from 0x43 (at 0x69)",
              fake->log.empty() ? "" : fake->log[0] + " | " + (fake->log.size() > 1 ? fake->log[1] : ""));
        const asmcore::sim::DeviceStatus* d = u && u->view && u->view->devices.size() == 1 ? &u->view->devices[0] : nullptr;
        check(d && d->kind == "live" && d->source == "CH341 #2" && !d->reportsNack && d->last.data == std::vector<uint8_t>{0x00, 0x28}, "the card: source CH341 #2, no NACK reporting, the bytes the sensor gave");
        check(d && d->fields.size() == 1 && d->fields[0].valid && d->fields[0].value == 20 && d->fields[0].generator == "live" && d->last.touched == std::vector<std::string>{"gx"},
              "the field is decoded from the bytes read (40 * 0.5 = 20 dps), not generated (7); the read touched gx");
        // the session recording (W-9a / W-9f): what the sensor answered is kept; a restart goes over it again from the recording
        const size_t sent = fake->log.size();
        check(relay->recordedCount() == sent && relay->recordedOf("imu", 2).size() == 2 && relay->recordedOf("imu", 2)[1].data == std::vector<uint8_t>{0x00, 0x28} &&
              relay->recordedOf("imu", 1)[0].source == "CH341 #2", "every transaction the sensor answered is in the session recording", std::to_string(relay->recordedCount()) + " / " + std::to_string(sent));
        asmcore::sim::Recording back;
        std::string rerr;
        check(asmcore::sim::parseRecording(relay->recordingText({{"version", "1"}}), back, rerr) && back.xfers.size() == sent && back.info.size() == 2 && back.info[1].second.find("imu addr=0x69 connection=bench") == 0,
              "as a .rec file it reads back: the transactions and the device line", rerr);
        r.clear();
        r.ses.reset();
        r.waitFor([](const SimUpdate& x) { return x.eventsReset; });
        r.clear();
        r.ses.run(spec);
        u = r.waitStop(10000);
        d = u && u->view && u->view->devices.size() == 1 ? &u->view->devices[0] : nullptr;
        check(fake->log.size() == sent && u && u->stop.reason == asmcore::sim::StopReason::CycleLimit && d && d->xfers == sent && d->fields.size() == 1 && d->fields[0].value == 20,
              "restarted and run as far again: every transaction comes from the recording, none reaches the sensor; the card shows the recorded values",
              std::to_string(fake->log.size()) + " / " + std::to_string(sent));
        r.clear();
        r.ses.run(spec);
        u = r.waitStop(10000);
        check(fake->log.size() > sent && relay->recordedCount() == fake->log.size(), "past the end of the recording the sensor answers again, and the recording grows");
        // the link fails in the middle of the run: a NACK, the run stops with DeviceLink
        fake->failAfter = fake->transfers + 1;
        r.clear();
        r.ses.run(spec);
        u = r.waitStop(10000);
        check(u && u->stop.reason == asmcore::sim::StopReason::DeviceLink && u->stop.detail.find("imu: connection bench (CH341 #2): USB error") == 0, "a failed transfer stops the run (DeviceLink) and says which device and connection",
              u ? u->stop.detail : "");
        check(u && u->view && u->view->devices[0].nacks == 1, "...and the transaction counts as a NACK");
        // the person chose the virtual module: the device answers from it (the generator: 7 dps)
        relay->useVirtual("bench", "");
        const size_t before = fake->log.size();
        r.clear();
        r.ses.run(spec);
        u = r.waitStop(10000);
        d = u && u->view && u->view->devices.size() == 1 ? &u->view->devices[0] : nullptr;
        check(d && fake->log.size() == before && d->source == "virtual (CH341 #2 failed)" && d->reportsNack && d->fields.size() == 1 && d->fields[0].value == 7,
              "after useVirtual the link is not used again; the virtual module answers and the card says so", d ? d->source : "");
        check(!relay->anyLive(), "no device is live any more");
    }
    // a run that goes another way than the recording: on_mismatch = stop (default) | virtual | live
    for (const char* mode : {"", "virtual", "live"}) {
        Hardware h2 = hw;
        h2.dataSources[0].onMismatch = mode;
        setLinkMakerForTests([&](const HwConnection&, int) {
            fake = std::make_shared<FakeLink>("CH341 #0", false);
            fake->regs[0x69][0x43] = 0x00;
            fake->regs[0x69][0x44] = 0x28;
            return fake;
        });
        std::shared_ptr<LiveRelay> relay = LiveRelay::fromHardware(h2, nullptr);
        relay->openAll();
        auto hooks = std::make_shared<DeviceHooks>();
        relay->install(hooks->ext, hooks->kinds);
        SessionRig r;
        r.ses.load(buildSource(src), env, asmcore::Profile(), pinnedBase(), nullptr, hooks);
        r.disp->pumpUntil([&] { return r.loadedCount > 0; }, 5000);
        RunSpec spec;
        spec.maxCycles = 30000;
        spec.stopOnIdle = false;
        r.clear();
        r.ses.run(spec);
        r.waitStop(10000);
        // as if the program had read another register the first time: the recorded read is of 0x45
        asmcore::sim::RecordedXfer x;
        relay->recordedAt("imu", 1, x);
        x.reg = 0x45;
        const size_t n = relay->recordedCount();
        std::vector<asmcore::sim::RecordedXfer> rest = relay->recordedOf("imu", n);
        relay->dropRecordedFrom("imu", 1);
        relay->appendRecorded(x);
        for (size_t i = 2; i < rest.size(); i++) relay->appendRecorded(rest[i]);
        const size_t sent = fake->log.size();
        r.clear();
        r.ses.reset();
        r.waitFor([](const SimUpdate& v) { return v.eventsReset; });
        r.clear();
        r.ses.run(spec);
        const SimUpdate* u = r.waitStop(10000);
        const asmcore::sim::DeviceStatus* d = u && u->view && u->view->devices.size() == 1 ? &u->view->devices[0] : nullptr;
        bool noted = false;
        if (u) for (const std::string& m : u->messages) noted |= m.find("transaction 2 recorded from the sensor this session is R 0x45/1 len 2") != std::string::npos;
        for (const SimUpdate& v : r.ups)
            for (const auto& e : v.events) noted |= e.type == asmcore::sim::EventType::Note && e.text.find("transaction 2 recorded from the sensor this session is R 0x45/1 len 2") != std::string::npos;
        if (std::string(mode).empty())
            check(u && u->stop.reason == asmcore::sim::StopReason::ReplayMismatch && u->stop.detail.find("imu: transaction 2 recorded from the sensor this session is R 0x45/1 len 2") == 0 &&
                  u->stop.detail.find("now sends R 0x43/1 len 2") != std::string::npos && fake->log.size() == sent,
                  "on_mismatch = stop (default): the run stops and names both transactions; nothing reaches the sensor", u ? u->stop.detail : "");
        else if (std::string(mode) == "virtual")
            check(u && u->stop.reason == asmcore::sim::StopReason::CycleLimit && fake->log.size() == sent && d && d->source == "virtual (CH341 #0: left the recording)" && d->fields[0].value == 7 && noted,
                  "on_mismatch = virtual: the virtual module answers from there on (7 dps), a note says why, the sensor is not used", d ? d->source : "");
        else
            check(u && u->stop.reason == asmcore::sim::StopReason::CycleLimit && fake->log.size() > sent && fake->log[sent] == "R 69 43 /2" && noted &&
                  relay->recordedOf("imu", 2)[1].reg == 0x43, "on_mismatch = live: the sensor answers from there on, the rest of the recording is replaced by what it says now",
                  fake->log.size() > sent ? fake->log[sent] : "");
    }
    {   // scanning a connection (W-9e)
        Hardware sh;
        std::vector<std::string> se;
        parseHardware("[hardware]\nname = t\n[sensor MPU6050]\naddr = 0x68\nid = 0x75:0x68\n[sensor BMX]\naddr = 0x77\nid = 0x0F:0xBC\n[sensor NOID]\naddr = 0x40\n"
                      "[connection bench]\ntype = ch341\n", sh, se);
        const std::vector<ScanProbe> probes = scanProbesOf(sh);
        check(probes.size() == 2 && probes[0].sensor == "MPU6050" && probes[0].reg == 0x75 && probes[0].value == 0x68 && probes[1].addr == 0x77,
              "the probes: the sensor definitions that have an identity");
        for (bool nack : {false, true}) {
            setLinkMakerForTests([&](const HwConnection&, int) {
                fake = std::make_shared<FakeLink>("CH341 #0", nack);
                fake->regs[0x48][0x00] = 0x12;                                  // a sensor without an identity
                fake->regs[0x48][0x01] = 0x34;
                fake->regs[0x68][0x75] = 0x68;                                  // an MPU6050 (0x00 reads 0)
                fake->regs[0x77][0x00] = 0xFF;                                  // reads 0xFF at 0x00 / 0x01: only its identity finds it (without NACK)
                fake->regs[0x77][0x01] = 0xFF;
                fake->regs[0x77][0x0F] = 0xBC;
                return fake;
            });
            std::vector<ScanHit> hits;
            const std::string err = scanConnection(sh.connections[0], 0, probes, hits);
            std::string seen;
            for (const ScanHit& h : hits) seen += std::to_string(h.addr) + (h.matches.empty() ? "" : "=" + h.matches[0]) + " ";
            bool writes = false;
            for (const std::string& l : fake->log) writes |= l.compare(0, 2, "W ") == 0;
            check(err.empty() && hits.size() == 3 && hits[0].addr == 0x48 && hits[0].matches.empty() && hits[1].addr == 0x68 && hits[1].matches == std::vector<std::string>{"MPU6050"} &&
                  hits[2].addr == 0x77 && hits[2].matches == std::vector<std::string>{"BMX"} && hits[0].byAck == nack && !writes && !fake->isOpen(),
                  nack ? "a link that reports NACK: what acknowledges; identities name the sensors; nothing is written; closed again"
                       : "a CH341 (no NACK): what does not read 0xFF, and the one found only by its identity", err + " | " + seen);
            check(nack ? hits[0].bytes == std::vector<uint8_t>{0x12} : hits[0].bytes == std::vector<uint8_t>{0x12, 0x34}, "the bytes read at register 0x00 are kept");
        }
        std::vector<ScanHit> part;
        int calls = 0;
        scanConnection(sh.connections[0], 0, {}, part, [&](int a) { calls++; return a < 0x50; });
        check(calls == 0x50 - 0x08 + 1 && part.size() == 1 && part[0].addr == 0x48, "progress can stop the scan; what was found so far is kept");
        fake->failAfter = 0;
        setLinkMakerForTests([&](const HwConnection&, int) { fake = std::make_shared<FakeLink>("CH341 #0", false); fake->failOpen = true; return fake; });
        check(scanConnection(sh.connections[0], 0, probes, part).find("no CH341 #0") == 0, "an adapter that does not open: the scan says why");
    }
    {   // a connection that does not open: Debugger::start asks; without an answer it does not start
        setLinkMakerForTests([&](const HwConnection&, int) {
            fake = std::make_shared<FakeLink>("CH341 #0", false);
            fake->failOpen = true;
            return fake;
        });
        std::shared_ptr<LiveRelay> relay = LiveRelay::fromHardware(hw, nullptr);
        const auto failed = relay->openAll();
        check(failed.size() == 1 && failed[0].first == "bench" && failed[0].second.find("no CH341 #0") == 0, "openAll reports the connection that failed and why", failed.empty() ? "" : failed[0].second);
    }
    setLinkMakerForTests(nullptr);
    std::vector<uint8_t> out;
    HwConnection c;
#ifndef _WIN32
    check(testLinkRead(c, 0, 0x68, 0x75, 1, out).find("Windows only") != std::string::npos, "the CH341 test read says the platform is not supported (Linux)");
#endif
}

// The adapter layer (P1 of the Edge auto-detection plan, AssemblyCoreIDE/docs/IDE_PLAN.md): connection types reach a link only through the
// registry; a type nobody serves gets a NullProvider; the core's type table and the registry agree; the checks say what they said before.
namespace {
class CountingProvider : public adapters::IAdapterProvider {
public:
    explicit CountingProvider(std::string t) : t_(std::move(t)) {}
    std::string type() const override { return t_; }
    std::string unavailable() const override { return std::string(); }
    bool list(std::vector<adapters::AdapterInfo>& out, std::string&) override {
        out.clear();
        adapters::AdapterInfo a;
        a.id.type = t_;
        a.id.index = 1;
        a.label = "fake #1";
        out.push_back(a);
        return true;
    }
    std::unique_ptr<I2cLink> makeLink(const adapters::AdapterId& id, int) override {
        made++;
        lastIndex = id.index;
        auto* l = new FakeLink("fake #" + std::to_string(id.index), true);
        l->regs[0x48][0x00] = 0x12;
        return std::unique_ptr<I2cLink>(l);
    }
    int made = 0, lastIndex = -1;
private:
    std::string t_;
};
}  // namespace

static void t_adapter_layer() {
    using namespace adapters;
    using namespace asmcore;
    // the IDE's registry serves exactly the types the core knows
    LinkRegistry& reg = LinkRegistry::instance();
    std::vector<std::string> core;
    for (const HwConnectionType& t : hwConnectionTypes()) core.push_back(t.name);
    std::sort(core.begin(), core.end());
    check(reg.types() == core, "the link registry serves exactly the connection types of the core's table");
    check(reg.has("ch341") && reg.provider("ch341")->type() == "ch341", "ch341 is served by its provider");
    // a type nobody serves: a NullProvider that says so, no null anywhere
    std::shared_ptr<IAdapterProvider> none = reg.provider("serial");
    std::vector<AdapterInfo> found;
    std::string why;
    check(none && none->unavailable() == "connection type 'serial' is not supported" && !none->list(found, why) && found.empty() &&
              why == none->unavailable(), "an unknown type gets a NullProvider that says it is not supported");
    AdapterId sid;
    sid.type = "serial";
    check(!none->makeLink(sid, 100), "a NullProvider makes no link");
    why.clear();
    check(!reg.makeLink("serial", 0, 100, &why) && why == "connection type 'serial' is not supported", "makeLink of an unknown type: null and why");
    // the CH341 SDK provider: same link as before, behind the port (the registry's default for ch341 is the library where the build has it)
    std::shared_ptr<IAdapterProvider> ch = std::make_shared<Ch341SdkProvider>();
    AdapterId cid;
    cid.type = "ch341";
    cid.index = 2;
    std::unique_ptr<I2cLink> cl = ch->makeLink(cid, 400);
    check(cl && cl->label() == "CH341 #2" && !cl->reportsNack() && !cl->isOpen(), "the CH341 provider makes a closed CH341 link that reports no NACK");
    AdapterId wrong = cid;
    wrong.type = "ft4222";
    check(!ch->makeLink(wrong, 400), "a provider makes no link for another type");
    check(!ch->list(found, why) && found.empty() && why.find("not offered") != std::string::npos, "the CH341 provider does not list (it would open every index)");
    check(ch->unavailable() == ch341Unavailable(), "the CH341 provider's availability is the CH341 driver's");
#ifndef _WIN32
    check(ch->unavailable().find("Windows only") != std::string::npos, "off Windows the CH341 is unavailable, and says why");
#endif
    // a registry of its own: add, replace, remove
    LinkRegistry own;
    registerBuiltInProviders(own);
    check(own.types() == reg.types(), "registerBuiltInProviders builds the IDE's set");
    auto p1 = std::make_shared<CountingProvider>("fake");
    auto p2 = std::make_shared<CountingProvider>("fake");
    check(!own.add(p1) && own.add(p2) == p1 && own.provider("fake") == p2, "add returns the provider it replaced");
    std::unique_ptr<I2cLink> fl = own.makeLink("fake", 3, 100);
    check(fl && p2->made == 1 && p2->lastIndex == 3 && fl->label() == "fake #3", "makeLink passes the index to the provider");
    own.remove("fake");
    check(!own.has("fake") && !own.makeLink("fake", 0, 100), "a removed type is not served");
    AdapterId k1, k2;
    k1.type = k2.type = "ch347";
    k1.index = 0;
    k2.index = 1;
    check(k1.key() == "ch347:#0" && k1 != k2, "an adapter without a serial is known by its index");
    k1.serial = k2.serial = "A1B2";
    check(k1.key() == "ch347:A1B2" && k1 == k2, "with a serial, the serial identifies it whatever the index");
    // the relay's scan and test read reach a provider through the registry
    auto fp = std::make_shared<CountingProvider>("fake");
    reg.add(fp);
    HwConnection fc;
    fc.name = "bench";
    fc.type = "fake";
    fc.speed = 100;
    std::vector<uint8_t> out;
    const std::string e = testLinkRead(fc, 1, 0x48, 0x00, 1, out);
    check(e.empty() && out.size() == 1 && out[0] == 0x12 && fp->made == 1 && fp->lastIndex == 1, "testLinkRead goes through the registry to the provider");
    reg.remove("fake");
    fc.type = "nope";
    check(testLinkRead(fc, 0, 0x48, 0, 1, out) == "connection type 'nope' is not supported", "an unserved type: the same message as before");
    // hot-plug ports
    NullHotplug nh;
    check(!nh.unavailable().empty() && !nh.start([] {}), "NullHotplug never starts and says why");
    ManualHotplug mh;
    int fired = 0;
    check(mh.start([&] { fired++; }) && mh.running(), "ManualHotplug starts");
    mh.fire();
    mh.stop();
    mh.fire();
    check(fired == 1 && !mh.running(), "ManualHotplug calls back until stopped, not after");
    // the core's table and the checks (messages unchanged)
    const HwConnectionType* t = findHwConnectionType("ch341");
    check(t && t->title == "CH341" && t->speeds == std::vector<int>({20, 100, 400, 750}) && !t->reportsNack && t->maxIndex == 3 && !findHwConnectionType("x"),
          "the core's table: ch341 at 20/100/400/750 kHz, no NACK, index 0..3");
    auto problems = [](const char* text) {
        Hardware h;
        std::vector<std::string> errs;
        parseHardware(text, h, errs);
        std::vector<std::string> v;
        for (const HwProblem& p : validateHardware(h)) if (p.where.rfind("connection", 0) == 0) v.push_back((p.error ? "E " : "W ") + p.message);
        return v;
    };
    const std::string base = "[hardware]\nname = t\n[connection bench]\n";
    std::vector<std::string> v = problems((base + "type = ch341\nspeed = 400\n").c_str());
    check(v == std::vector<std::string>({"W a CH341 does not report NACK: a device that is not connected reads 0xFF (docs/EDGE_SENSORS.md R-13)"}),
          "a ch341 connection: the R-13 warning only");
    v = problems((base + "type = ch341\nspeed = 300\n").c_str());
    check(v.size() == 2 && v[0] == "E a CH341 runs at 20, 100, 400 or 750 kHz", "a CH341 speed it cannot run: the same error as before");
    v = problems((base + "type = serial\n").c_str());
    check(v == std::vector<std::string>({"E type 'serial' is not supported (ch341, ch347, ftdi, ft4222, cp2112, mcp2221, ft260)"}),
          "an unknown type: an error that lists the types, nothing else");
}

// P2 of the Edge auto-detection plan: the AutoDetectDevice library behind the adapter layer. The link is tested against a stand-in of the
// library's adapter interface (adm::IUsbI2cAdapter, a public header of the release package), so no hardware and no vendor DLL is needed
// and it runs on every platform; the providers themselves exist only in the Windows build with the library.
#ifdef ACIDE_HAVE_ADM_HEADERS
namespace {
class StandInAdapter : public adm::IUsbI2cAdapter {
public:
    explicit StandInAdapter(adm::Family f) : f_(f) {}
    adm::Family family() const override { return f_; }
    std::string name() const override { return "stand-in"; }
    bool open(uint8_t) override { open_ = true; return true; }
    void close() override { open_ = false; closed++; }
    bool isOpen() const override { return open_; }
    bool setSpeed(uint32_t khz) override { speed = khz; return true; }
    bool readByte(uint8_t, uint16_t, uint8_t&, bool) override { return false; }
    bool writeByte(uint8_t, uint16_t, uint8_t, bool) override { return false; }
    bool burstRead(uint8_t a, uint16_t reg, uint8_t* data, uint16_t count, bool wide) override {
        if (throwNext) { throwNext = false; throw std::runtime_error("vendor"); }
        log.push_back("R " + hexs(a) + " " + hexs(reg) + (wide ? "/16" : "/8") + " n" + std::to_string(count));
        if (fail != adm::AdapterError::None) { err = fail; return false; }
        for (uint16_t i = 0; i < count; i++) data[i] = (uint8_t)(0x10 + i);
        return true;
    }
    bool burstWrite(uint8_t a, uint16_t reg, const uint8_t* data, uint16_t count, bool wide) override {
        std::string t = "W " + hexs(a) + " " + hexs(reg) + (wide ? "/16" : "/8");
        for (uint16_t i = 0; i < count; i++) t += " " + hexs(data[i]);
        log.push_back(t);
        if (fail != adm::AdapterError::None) { err = fail; return false; }
        return true;
    }
    bool readByte(uint8_t, uint16_t, uint8_t&) override { return false; }
    bool writeByte(uint8_t, uint16_t, uint8_t) override { return false; }
    bool detectSlave(uint8_t) override { return false; }
    bool readEEPROM(uint8_t, uint32_t, uint8_t*, uint32_t, bool, uint32_t) override { return false; }
    bool writeEEPROM(uint8_t, uint32_t, const uint8_t*, uint32_t, bool, uint8_t, uint32_t) override { return false; }
    bool verifyEEPROM(uint8_t, uint32_t, const uint8_t*, uint32_t, uint32_t&, bool, uint32_t) override { return false; }
    bool eraseEEPROM(uint8_t, uint32_t, uint32_t, bool, uint32_t) override { return false; }
    std::vector<uint8_t> scanBus() override { return {}; }
    std::vector<adm::SlaveInfo> scanBusDetailed() override { return {}; }
    adm::EepromProfile detectEeprom(uint8_t) override { return adm::EepromProfile(); }
    bool isConnected() override { return connected; }
    void setTimeout(uint32_t) override {}
    uint32_t timeout() const override { return 0; }
    adm::AdapterError lastError() const override { return err; }
    std::string lastErrorString() const override { return err == adm::AdapterError::None ? std::string() : "vendor said no"; }
    void clearError() override { err = adm::AdapterError::None; }
    static std::string hexs(int v) { char b[8]; std::snprintf(b, sizeof b, "%02X", v & 0xFFFF); return b; }
    adm::Family f_;
    bool open_ = true, connected = true, throwNext = false;
    uint32_t speed = 0;
    int closed = 0;
    adm::AdapterError fail = adm::AdapterError::None, err = adm::AdapterError::None;
    std::vector<std::string> log;
};
}  // namespace
#endif

static void t_adm_layer() {
    using namespace adapters;
    using namespace asmcore;
    // how a transaction maps onto a register API
    XferPlan p = planRegisterXfer({0x43}, 2);
    check(p.kind == XferPlan::Read8 && p.reg == 0x43 && p.readLen == 2, "write [reg] + read n: an 8-bit register read");
    p = planRegisterXfer({0x01, 0x02}, 4);
    check(p.kind == XferPlan::Read16 && p.reg == 0x0102 && p.readLen == 4, "write [hi lo] + read n: a 16-bit register read");
    p = planRegisterXfer({0x6B, 0x00, 0x01}, 0);
    check(p.kind == XferPlan::Write && p.reg == 0x6B && p.data == std::vector<uint8_t>({0x00, 0x01}), "a write: register = first byte, data = the rest");
    p = planRegisterXfer({0x6B}, 0);
    check(p.kind == XferPlan::Unsupported && p.why.find("register address alone") != std::string::npos, "a write of the register address alone is refused, with why");
    p = planRegisterXfer({}, 1);
    check(p.kind == XferPlan::Unsupported && p.why.find("current-address read") != std::string::npos, "a read without a register address is refused");
    p = planRegisterXfer({1, 2, 3}, 1);
    check(p.kind == XferPlan::Unsupported && p.why.find("3 address bytes") != std::string::npos, "3 address bytes before a read are refused");
    check(planRegisterXfer({}, 0).kind == XferPlan::Unsupported && planRegisterXfer({1}, 70000).kind == XferPlan::Unsupported, "address-only and over-long reads are refused");

#ifdef ACIDE_HAVE_ADM_HEADERS
    // the link over a stand-in adapter (only where the library's headers are: they are not in this repository)
    StandInAdapter* last = nullptr;
    std::string openWhy;
    auto opener = [&](adm::Family f) {
        return [&, f](std::string& why) -> std::unique_ptr<adm::IUsbI2cAdapter> {
            if (!openWhy.empty()) { why = openWhy; return nullptr; }
            last = new StandInAdapter(f);
            return std::unique_ptr<adm::IUsbI2cAdapter>(last);
        };
    };
    AdmLink l("CH347 #0", adm::Family::CH347, 400, true, opener(adm::Family::CH347));
    std::string e;
    check(!l.isOpen() && l.open(e) && l.isOpen() && last && last->speed == 400, "it opens through its opener and sets the speed");
    std::vector<uint8_t> rd;
    bool ack = false;
    check(l.xfer(0x48, {0x00}, 2, rd, ack, e) && ack && rd == std::vector<uint8_t>({0x10, 0x11}) && last->log.back() == "R 90 00/8 n2",
          "a register read: 8-bit address 0x48 -> 0x90, register 0x00, 2 bytes");
    check(l.xfer(0x50, {0x01, 0x02}, 1, rd, ack, e) && last->log.back() == "R A0 102/16 n1", "a 16-bit register read");
    check(l.xfer(0x68, {0x6B, 0x00}, 0, rd, ack, e) && last->log.back() == "W D0 6B/8 00", "a write");
    const size_t calls = last->log.size();
    check(!l.xfer(0x68, {0x6B}, 0, rd, ack, e) && e.find("CH347 #0 cannot send a write of the register address alone") == 0 && last->log.size() == calls,
          "a pointer-only write fails with why, nothing reaches the adapter");
    last->fail = adm::AdapterError::AckError;
    check(l.xfer(0x49, {0x00}, 2, rd, ack, e) && !ack && rd == std::vector<uint8_t>({0xFF, 0xFF}), "AckError while still connected: a NACK (the transfer itself worked)");
    last->connected = false;
    check(!l.xfer(0x49, {0x00}, 2, rd, ack, e) && e == "CH347 #0 is gone (unplugged?)", "AckError and no longer connected: the adapter is gone");
    last->connected = true;
    last->fail = adm::AdapterError::TransferFailed;
    check(!l.xfer(0x48, {0x00}, 1, rd, ack, e) && e == "CH347 #0: the transfer failed (vendor said no)", "another error: a failed transfer, in the library's words");
    last->fail = adm::AdapterError::None;
    last->throwNext = true;
    check(!l.xfer(0x48, {0x00}, 1, rd, ack, e) && e.find("the adapter library failed") != std::string::npos, "an exception from the library never leaves the link");
    check(l.xfer(0x48, {0x00}, 1, rd, ack, e) && ack, "and the link still works after it");
    StandInAdapter* was = last;
    l.close();
    check(!l.isOpen() && !l.xfer(0x48, {0x00}, 1, rd, ack, e) && e == "CH347 #0 is not open", "closed: no transfer");
    (void)was;
    // a CH341 cannot see a NACK: its AckError is a failed transfer, never a missing device
    AdmLink c("CH341 #1", adm::Family::CH341, 100, false, opener(adm::Family::CH341));
    check(c.open(e) && !c.reportsNack(), "a CH341 link reports no NACK");
    last->fail = adm::AdapterError::AckError;
    check(!c.xfer(0x48, {0x00}, 1, rd, ack, e) && ack && e.find("the transfer failed") != std::string::npos, "a CH341 AckError is a failed transfer");
    openWhy = "no CH347 #3 is plugged in";
    AdmLink m("CH347 #3", adm::Family::CH347, 100, true, opener(adm::Family::CH347));
    check(!m.open(e) && e == "CH347 #3: no CH347 #3 is plugged in", "an adapter that cannot be opened: the opener's reason");
#else
    std::printf("  (AutoDetectDevice headers not found: the AdmLink contract tests are skipped)\n");
#endif

    // the registry: what this build serves
    LinkRegistry& reg = LinkRegistry::instance();
    std::vector<std::string> core;
    for (const HwConnectionType& t : hwConnectionTypes()) core.push_back(t.name);
    std::sort(core.begin(), core.end());
    check(core.size() == 7 && reg.types() == core, "7 connection types, every one registered");
    for (const HwConnectionType& t : hwConnectionTypes())
        check(t.speeds.size() >= 2 && t.maxIndex >= 3 && t.reportsNack == (t.name != "ch341"), "type " + t.name + ": speeds, index range, NACK");
    HwConnection c347;
    c347.name = "bench";
    c347.type = "ch347";
    c347.speed = 400;
    std::vector<uint8_t> out;
    if (!builtWithAdapterLibrary()) {
        const std::string u = reg.provider("ch347")->unavailable();
        check(u.find("CH347 needs the Windows build of the IDE with the AutoDetectDevice library") == 0, "without the library: ch347 says what it needs");
        check(testLinkRead(c347, 0, 0x48, 0, 1, out) == u, "... and the designer's test read shows that");
        check(selectCh341Driver(reg, "library") == "sdk" && reg.provider("ch341")->makeLink(AdapterId{"ch341", "", 0}, 100) != nullptr,
              "without the library a CH341 goes through the SDK");
    } else {
        check(reg.provider("ch347")->makeLink(AdapterId{"ch347", "", 0}, 400) != nullptr, "with the library: a ch347 link can be made");
        check(selectCh341Driver(reg, "sdk") == "sdk", "the CH341 can be switched to WCH's SDK");
        std::vector<AdapterInfo> found;
        std::string why;
        check(!reg.provider("ch341")->list(found, why) && why.find("not offered") != std::string::npos, "... (the SDK provider, which does not list)");
        check(selectCh341Driver(reg, "library") == "library" && selectCh341Driver(reg, "nonsense") == "library", "and back to the library (the default)");
    }
}

// P3 of the Edge auto-detection plan: which adapters are plugged in, who uses them, and what a debug session does when one is pulled out
// (docs/EDGE_SENSORS.md 10.18). No hardware: a listing provider stands in for a vendor family, ManualHotplug for the operating system.
namespace {
class ListingProvider : public adapters::IAdapterProvider {
public:
    explicit ListingProvider(std::string t) : t_(std::move(t)) {}
    std::string type() const override { return t_; }
    std::string unavailable() const override { return std::string(); }
    bool list(std::vector<adapters::AdapterInfo>& out, std::string& why) override {
        lists++;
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
    void pull(const std::string& serial) {
        plugged.erase(std::remove_if(plugged.begin(), plugged.end(), [&](const adapters::AdapterInfo& a) { return a.id.serial == serial; }), plugged.end());
    }
    std::vector<adapters::AdapterInfo> plugged;
    std::string refuse;
    int lists = 0;
private:
    std::string t_;
};
}  // namespace

static void t_adapter_watch() {
    using namespace adapters;
    using namespace asmcore;
    // ids and picks
    AdapterId a{"ch347", "SN1", 0}, b{"ch347", "SN1", 3}, c{"ch347", "", 0}, d{"ch347", "SN2", 0}, e{"ft260", "SN1", 0};
    check(sameAdapter(a, b) && sameAdapter(a, c) && !sameAdapter(a, d) && !sameAdapter(a, e), "same adapter: by serial when both have one, else by index; never across types");
    AdapterPick pk = 3;
    check(pk.index == 3 && pk.serial.empty() && AdapterPick(1, "X").idOf("cp2112").key() == "cp2112:X", "a pick: an index alone, or a serial number");

    // the lease book
    {
        LeaseBook book;
        int fired = 0;
        const int h = book.onChange([&] { fired++; });
        LeaseBook::LeasePtr l1 = book.take(a, "debug", "CH347 SN1");
        LeaseBook::LeasePtr l2 = book.take(c, "test");
        LeaseBook::LeasePtr l3 = book.take(c, "test");
        check(fired == 3 && book.held().size() == 1 && book.held()[0].id.serial == "SN1" && book.holdersOf(c) == "debug, test",
              "leases of one adapter are merged: the more exact id, each holder once");
        l2.reset();
        check(book.holdersOf(a) == "debug, test", "a holder with two leases still holds it after giving one back");
        l3.reset();
        l1.reset();
        check(book.held().empty() && fired == 6 && book.holdersOf(a).empty(), "given back when the last copy goes; every change is told");
        book.removeOnChange(h);
        LeaseBook::LeasePtr l4 = book.take(d, "scan");
        check(fired == 6, "a removed hook is not called");
    }

    // the adapter list
    LinkRegistry reg;
    auto p347 = std::make_shared<ListingProvider>("ch347");
    auto p260 = std::make_shared<ListingProvider>("ft260");
    reg.add(p347);
    reg.add(p260);
    p347->plug(0, "SN1");
    auto disp = std::make_shared<QueueDispatcher>();
    auto hp = std::make_shared<ManualHotplug>();
    LeaseBook book;
    {
        AdapterWatch w(reg, disp, hp, book);
        std::vector<std::string> ev;
        int changed = 0;
        w.arrived.connect([&](const AdapterInfo& x) { ev.push_back("+" + x.id.key()); });
        w.removed.connect([&](const AdapterInfo& x) { ev.push_back("-" + x.id.key()); });
        w.changed.connect([&] { changed++; });
        std::string why;
        check(w.start(why) && why.empty() && w.watching() && hp->running() && w.scanned(), "it starts: the first list is made and plug-ins are followed");
        check(w.adapters().size() == 1 && w.adapters()[0].state == AdapterState::Free && ev.empty() && changed == 1,
              "the first list: what is plugged in, free; no 'arrived' for what was already there");
        p347->plug(1, "SN9");
        p260->plug(0, "F1");
        hp->fire();
        check(w.adapters().size() == 1, "a report is listed on the source's thread and applied on the owner's (nothing yet)");
        disp->runPending();
        check(w.adapters().size() == 3 && ev == std::vector<std::string>({"+ch347:SN9", "+ft260:F1"}) && changed == 2,
              "after the owner's turn: two adapters arrived, in the core table's order", std::to_string(ev.size()));
        check(w.adapters()[0].info.id.key() == "ch347:SN1" && w.adapters()[1].info.id.key() == "ch347:SN9" && w.adapters()[2].info.id.type == "ft260",
              "listed by type (the core table's order), then index");
        check(w.adaptersOf("ch347").size() == 2 && w.find(AdapterId{"ft260", "F1", 7}) != nullptr, "per type; found by serial whatever the index");
        // a debug session takes one
        LeaseBook::LeasePtr dbg = book.take(AdapterId{"ch347", "SN1", 0}, "debug", "CH347 SN1");
        disp->runPending();
        const AdapterStatus* st = w.find(AdapterId{"ch347", "SN1", 0});
        check(st && st->state == AdapterState::InUse && st->holders == "debug" && changed == 3, "in use: the lease book says who holds it");
        // pulled out while in use, then plugged back in
        ev.clear();
        p347->pull("SN1");
        hp->fire();
        disp->runPending();
        st = w.find(AdapterId{"ch347", "SN1", 0});
        check(ev == std::vector<std::string>({"-ch347:SN1"}) && st && st->state == AdapterState::Unplugged && st->info.label == "CH347 SN1" && st->holders == "debug",
              "pulled out while in use: removed, and kept in the list as unplugged with the holder's label");
        p347->plug(2, "SN1");
        hp->fire();
        disp->runPending();
        st = w.find(AdapterId{"ch347", "SN1", 0});
        check(ev.back() == "+ch347:SN1" && st && st->state == AdapterState::InUse && st->info.id.index == 2, "plugged back in (another index): the same adapter, in use again");
        dbg.reset();
        disp->runPending();
        st = w.find(AdapterId{"ch347", "SN1", 0});
        check(st && st->state == AdapterState::Free, "given back: free");
        // pulled out while nobody uses it: gone from the list
        p260->pull("F1");
        hp->fire();
        disp->runPending();
        check(!w.find(AdapterId{"ft260", "F1", 0}) && w.adapters().size() == 2, "pulled out while free: gone");
        // a type that cannot list: a problem, and an adapter of it held is not called unplugged (its presence is unknown)
        p260->refuse = "FT260: the vendor's library (LibFT260.dll) was not found next to the IDE";
        LeaseBook::LeasePtr t = book.take(AdapterId{"ft260", "", 0}, "test");
        w.rescan();
        disp->runPending();
        check(w.problems().count("ft260") && w.problems().at("ft260").find("LibFT260.dll") != std::string::npos && !w.find(AdapterId{"ft260", "", 0}),
              "a type that cannot be listed is a problem; its held adapter is not shown as pulled out");
        t.reset();
        p260->refuse.clear();
        // stopped: reports are no longer followed
        w.stop();
        check(!w.watching() && !hp->running(), "stopped: the source is stopped");
        const int lists = p347->lists;
        hp->fire();
        disp->runPending();
        check(p347->lists == lists, "a report after stop() lists nothing");
        w.rescan();
        check(p347->lists == lists + 1, "the list is still made by hand");
        // a report already on its way when the list goes away: nothing runs on a destroyed list
        std::string w2;
        w.start(w2);
        hp->fire();
    }
    disp->runPending();
    check(true, "a report applied after the list was destroyed does nothing");
    {
        auto none = std::make_shared<NullHotplug>("no hot-plug here");
        AdapterWatch w(reg, disp, none, book);
        std::string why;
        check(!w.start(why) && why == "no hot-plug here" && !w.watching() && w.scanned() && w.adapters().size() == 2,
              "without hot-plug: start says why, the list is made anyway");
    }
    const std::string hw = makeBuiltInHotplug()->unavailable();
    check(builtWithAdapterLibrary() ? hw.empty() : hw.find("needs the Windows build of the IDE with the AutoDetectDevice library") != std::string::npos,
          "the IDE's hot-plug source: the library's watcher, or one that says what it needs");

    // the links the IDE hands out carry leases
    {
        Hardware h;
        std::vector<std::string> errs;
        parseHardware("[hardware]\nname = t\n[device imu]\naddr = 0x68\nindex = 0\nkind = virtual\nfield gx = 0x43 s16be\ngen gx = fixed value=7\n"
                      "[connection bench]\ntype = ch347\nspeed = 400\n[datasource]\nimu = live bench\n", h, errs);
        std::shared_ptr<FakeLink> fake = std::make_shared<FakeLink>("CH347 SN1", true);
        fake->regs[0x68][0x75] = 0x68;
        setLinkMakerForTests([&](const HwConnection&, int) { return fake; });
        LeaseBook& ide = LeaseBook::instance();
        const AdapterId id{"ch347", "SN1", 0};
        std::shared_ptr<LiveRelay> relay = LiveRelay::fromHardware(h, [](const std::string&) { return AdapterPick(0, "SN1"); });
        check(relay && relay->connections()[0]->serial == "SN1" && relay->connections()[0]->adapter().key() == "ch347:SN1" && ide.holdersOf(id) == "debug",
              "a debug session's relay binds the connection to the serial number and holds the adapter");
        std::vector<uint8_t> out;
        check(relay && relay->connections()[0]->link.get() == fake.get(), "the relay's link is the shared link itself");
        check(testLinkRead(h.connections[0], AdapterPick(0, "SN1"), 0x68, 0x75, 1, out).empty() && out.size() == 1 && out[0] == 0x68 && ide.holdersOf(id) == "debug",
              "a test read holds it only while it reads");
        check(relay && relay->adapterRemoved(AdapterId{"ch347", "SN2", 0}).empty() && !relay->connections()[0]->unplugged, "another adapter pulled out: nothing changes");
        check(relay && relay->adapterRemoved(AdapterId{"ch347", "SN1", 5}) == std::vector<std::string>({"bench"}) && relay->connections()[0]->unplugged &&
                  relay->adapterRemoved(id).empty(), "its adapter pulled out: the connection is marked once");
        relay.reset();
        check(ide.holdersOf(id).empty(), "the relay gone: the adapter is given back");
        setLinkMakerForTests(nullptr);
    }

    // the local settings: serial number and index
    {
        DebugRig r(kFinite);
        r.dbg.setLivePick("bench", AdapterPick(2, "SN7"));
        check(r.dbg.livePick("bench").serial == "SN7" && r.dbg.livePick("bench").index == 2 && r.settings.get(liveSerialKey("/p/p.acproj", "bench")) == "SN7",
              "a connection bound to a serial number (and the index it had)");
        r.dbg.setLiveIndex("bench", 1);
        check(r.dbg.livePick("bench").serial.empty() && r.dbg.liveIndex("bench") == 1 && !r.settings.has(liveSerialKey("/p/p.acproj", "bench")),
              "set by index alone: the serial number is forgotten");
        AdapterWatch w(reg, r.disp, hp, book);
        r.dbg.setAdapterWatch(&w);
        check(r.dbg.adapterWatch() == &w, "the debugger follows the adapter list");
        r.dbg.setAdapterWatch(nullptr);
    }
}

static void t_session() {
    std::printf("\nSimulator session\n");
    using namespace asmcore;
    using namespace asmcore::sim;
    {
        SessionRig r;
        check(r.loadSource(kFinite) && r.loadedOk, "load a program: the simulator starts on the worker thread", r.loadErrors.empty() ? "" : r.loadErrors[0]);
        const SimUpdate* u = r.waitFor([](const SimUpdate& x) { return x.view && x.state == SimState::Paused; });
        check(u && u->view->pc[0] == 0 && u->view->cycle == 0 && u->view->regions.count("scratch") && !u->view->regions.count("const") && u->eventsReset, "the first view: pc 0, regions present, events reset");
        check(u && u->view->csrs.size() == 1 && u->view->csrs[0].first == "MARK", "the program's .csr names are listed", u ? std::to_string(u->view->csrs.size()) : "");
        r.clear();
        r.ses.step(Domain::Main);
        u = r.waitStop();
        check(u && u->stop.reason == StopReason::InstrLimit && u->view->pc[0] == 2 && u->view->csrs[0].second == 7, "step: one instruction, state updated", u ? std::to_string(u->view->pc[0]) : "none");
        check(u && !u->events.empty(), "events of the step arrive with the update");
        r.clear();
        r.ses.stepOver(Domain::Main);
        u = r.waitStop();
        check(u && u->stop.reason == StopReason::InstrLimit && u->view->csrs[0].second == 8, "stepOver");
        r.clear();
        r.ses.run();
        u = r.waitStop();
        check(u && u->stop.reason == StopReason::Idle && u->state == SimState::Paused && u->view->halted[0], "run to the end of a finite program: Idle, halted");
        check(r.ses.state() == SimState::Paused && r.ses.view() && r.ses.view()->halted[0], "the owner-thread mirror follows the updates");
        r.clear();
        r.ses.reset();
        u = r.waitFor([](const SimUpdate& x) { return x.eventsReset; });
        check(u && u->view->pc[0] == 0 && u->view->cycle == 0 && u->view->csrs[0].second == 0, "reset: power-on state and the event list starts afresh");
    }
    {   // breakpoints
        SessionRig r;
        r.loadSource(kFinite);
        r.waitFor([](const SimUpdate& x) { return x.view != nullptr; });
        r.ses.setBreakpoints({BreakpointSpec{Domain::Main, 2, ""}});
        r.clear();
        r.ses.run();
        const SimUpdate* u = r.waitStop();
        check(u && u->stop.reason == StopReason::Breakpoint && u->view->pc[0] == 2 && u->view->breakpoints.size() == 1 && u->view->breakpoints[0].hits == 1 && u->stop.id == u->view->breakpoints[0].id,
              "a breakpoint stops the run; its id and hit count are in the view");
        r.ses.setBreakpoints({});
        r.clear();
        r.ses.run();
        u = r.waitStop();
        check(u && u->stop.reason == StopReason::Idle, "after removing it the run goes on");
        r.ses.reset();
        r.ses.setBreakpoints({BreakpointSpec{Domain::Main, 2, "csr[0x50] == 99"}});
        r.clear();
        r.ses.run();
        u = r.waitStop();
        check(u && u->stop.reason == StopReason::Idle, "a conditional breakpoint whose condition is false does not stop");
        r.ses.reset();
        r.clear();                                                       // before the call: a fast build may stop before clear() runs
        r.ses.runToPc(Domain::Main, 2);
        u = r.waitStop();
        check(u && u->stop.reason == StopReason::Breakpoint && u->view->pc[0] == 2 && u->view->breakpoints.size() == 1, "runToPc stops there and leaves only the user's breakpoints", u ? std::to_string(u->view->breakpoints.size()) : "");
    }
    {   // run-away protection
        SessionRig r;
        r.loadSource(kEndless);
        r.waitFor([](const SimUpdate& x) { return x.view != nullptr; });
        RunSpec cyc;
        cyc.maxCycles = 5000;
        cyc.stopOnIdle = false;
        r.clear();
        r.ses.run(cyc);
        const SimUpdate* u = r.waitStop();
        check(u && u->stop.reason == StopReason::CycleLimit, "the cycle budget ends an endless program", u ? std::to_string((int)u->stop.reason) : "none");
        RunSpec wall;
        wall.maxCycles = 0;
        wall.maxMillis = 150;
        wall.stopOnIdle = false;
        r.clear();
        auto t0 = std::chrono::steady_clock::now();
        r.ses.run(wall);
        u = r.waitStop();
        long ms = (long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
        check(u && u->stop.reason == StopReason::TimeLimit && ms < 3000, "the wall-clock budget ends it too", std::to_string(ms) + " ms");
        // pause
        RunSpec forever;
        forever.maxCycles = 0;
        forever.maxMillis = 0;
        forever.stopOnIdle = false;
        r.clear();
        r.ses.run(forever);
        const SimUpdate* running = r.waitFor([](const SimUpdate& x) { return x.state == SimState::Running && x.view && x.view->cycle > 0; });
        check(running != nullptr, "while running, fresh states keep arriving (the UI can show progress)");
        size_t before = r.ups.size();
        r.disp->pumpUntil([&] { return r.ups.size() > before + 2; }, 3000);
        check(r.ups.size() > before + 2, "...several of them");
        r.ses.pause();
        u = r.waitStop(3000);
        check(u && u->stop.reason == StopReason::Cancelled && u->state == SimState::Paused, "pause() interrupts an unlimited run");
        r.clear();
        r.ses.step(Domain::Main);
        u = r.waitStop();
        check(u && u->stop.reason == StopReason::InstrLimit, "the session is usable again after a pause");
    }
    {   // watch expressions, pokes, injection, signals
        SessionRig r;
        r.loadSource(kFinite);
        r.waitFor([](const SimUpdate& x) { return x.view != nullptr; });
        r.ses.setWatchExprs({"csr[0x50]", "scratch[0] +", "pc(main)"});
        const SimUpdate* u = r.waitFor([](const SimUpdate& x) { return x.view && x.view->watches.size() == 3; });
        check(u && u->view->watches[0].ok && u->view->watches[0].value == 0 && !u->view->watches[1].ok && !u->view->watches[1].error.empty(), "watch expressions: a value, and a bad expression with its error");
        r.clear();
        r.ses.writeRegion("scratch", 4, {0xAB, 0xCD});
        u = r.waitFor([](const SimUpdate& x) { return x.view && x.view->regions.count("scratch") && x.view->regions.at("scratch")[4] == 0xAB; });
        check(u && u->view->regions.at("scratch")[5] == 0xCD, "poke a region");
        r.clear();
        r.ses.writeRegion("nonsense", 0, {1});
        u = r.waitFor([](const SimUpdate& x) { return !x.messages.empty(); });
        check(u != nullptr, "a bad poke is reported as a message");
        r.clear();
        r.ses.command("csr 0x50=0x42");
        u = r.waitFor([](const SimUpdate& x) { return x.view && x.view->csrs.size() == 1 && x.view->csrs[0].second == 0x42; });
        check(u != nullptr, "an injected CSR write takes effect at once");
        r.clear();
        r.ses.command("frobnicate");
        u = r.waitFor([](const SimUpdate& x) { return !x.messages.empty(); });
        check(u != nullptr, "a bad command is reported");
        r.clear();
        r.ses.setDataWatches({"scratch[8..9]", "not an expression ("});
        u = r.waitFor([](const SimUpdate& x) { return !x.messages.empty(); });
        check(u != nullptr, "a bad data watch is reported while a good one is kept");
    }
    {   // trace export and rewind
        SessionRig r;
        r.loadSource(kEndless);
        r.waitFor([](const SimUpdate& x) { return x.view != nullptr; });
        RunSpec spec;
        spec.maxCycles = 60000;
        spec.stopOnIdle = false;
        r.clear();
        r.ses.run(spec);
        r.waitStop();
        std::string text, vcd, csv;
        bool d1 = false, d2 = false, d3 = false;
        r.ses.exportTrace("text", [&](const std::string& s) { text = s; d1 = true; });
        r.ses.exportTrace("vcd", [&](const std::string& s) { vcd = s; d2 = true; });
        r.ses.exportTrace("csv", [&](const std::string& s) { csv = s; d3 = true; });
        r.disp->pumpUntil([&] { return d1 && d2 && d3; }, 5000);
        check(d1 && !text.empty() && d3 && !csv.empty(), "trace export: text and csv");
        check(d2 && vcd.find("$timescale") != std::string::npos, "trace export: vcd", vcd.substr(0, 40));
        r.clear();
        r.ses.rewindTo(20000);
        const SimUpdate* u = r.waitFor([](const SimUpdate& x) { return x.eventsReset; });
        check(u && u->view->cycle == 20000, "rewind to an earlier cycle", u ? std::to_string(u->view->cycle) : "none");
    }
    {   // bad inputs
        SessionRig r;
        r.ses.load(buildSource(".main\nx: JMP nowhere\n"), "", asmcore::Profile(), pinnedBase());
        r.disp->pumpUntil([&] { return r.loadedCount > 0; }, 3000);
        check(r.loadedCount == 1 && !r.loadedOk && !r.loadErrors.empty() && r.ses.state() == SimState::Failed, "a program with errors cannot be simulated");
        SessionRig e;
        e.ses.load(buildSource(kFinite), "[csr X]\nkind = banana\n", asmcore::Profile(), pinnedBase());
        e.disp->pumpUntil([&] { return e.loadedCount > 0; }, 3000);
        check(e.loadedCount == 1 && !e.loadedOk && !e.loadErrors.empty(), "an environment file with errors is reported", e.loadErrors.empty() ? "" : e.loadErrors[0]);
        e.ses.run();                                            // commands without a simulator are ignored
        e.ses.step(asmcore::Domain::Main);
        e.disp->runPending();
        check(true, "(commands without a simulator are ignored)");
    }
    {   // destroying a session in the middle of an unlimited run
        auto disp = std::make_shared<QueueDispatcher>();
        {
            SimSession ses(disp);
            ses.load(buildSource(kEndless), "", asmcore::Profile(), pinnedBase());
            RunSpec forever;
            forever.maxCycles = 0;
            forever.maxMillis = 0;
            forever.stopOnIdle = false;
            ses.run(forever);
            disp->pumpUntil([&] { return ses.state() == SimState::Running; }, 2000);
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        disp->runPending();
        check(true, "destroying a session that is running returns promptly and leaves nothing behind");
    }
}

static void t_live_run() {
    std::printf("\nLive run (paced, goes on until a breakpoint or Pause)\n");
    using namespace asmcore;
    using namespace asmcore::sim;
    auto cycleNow = [](SessionRig& r) { return r.ses.view() ? (long long)r.ses.view()->cycle : -1LL; };
    auto wait = [](SessionRig& r, int ms) { auto t0 = std::chrono::steady_clock::now(); r.disp->pumpUntil([&] { return std::chrono::steady_clock::now() - t0 > std::chrono::milliseconds(ms); }, ms + 1000); };
    SimParams slow;
    std::string err;
    slow.set("sim.speed", "2000", err);
    RunSpec live;
    live.live = true;
    live.maxCycles = 0;
    live.maxMillis = 0;
    live.stopOnIdle = false;
    {   // the pace
        SessionRig r;
        r.ses.load(buildSource(kEndless), "", Profile(), pinnedWith(slow));
        r.disp->pumpUntil([&] { return r.ses.view() != nullptr; }, 3000);
        r.ses.run(live);
        wait(r, 500);
        const long long c = cycleNow(r);
        check(r.ses.state() == SimState::Running, "a live run goes on (no budget ends it)");
        check(c > 300 && c < 2000, "it follows sim.speed: about 2000 cycles per second", "cycle " + std::to_string(c) + " after 0.5 s");
        // a new speed acts at once, without stopping
        SimParams full = slow;
        full.set("sim.speed", "0", err);
        r.ses.setParams(full);
        wait(r, 300);
        const long long c2 = cycleNow(r);
        check(r.ses.state() == SimState::Running && c2 > c + 5000, "a parameter changed while it runs acts at once: speed 0 is full speed", "cycle " + std::to_string(c2));
        SimParams crawl = slow;
        crawl.set("sim.speed", "10", err);
        r.ses.setParams(crawl);
        wait(r, 100);
        const long long c3 = cycleNow(r);
        wait(r, 500);
        const long long c4 = cycleNow(r);
        check(c4 - c3 < 40, "...and slow motion again: 10 cycles per second", std::to_string(c4 - c3) + " cycles in 0.5 s");
        r.clear();
        auto t0 = std::chrono::steady_clock::now();
        r.ses.pause();
        const SimUpdate* u = r.waitStop(3000);
        const long ms = (long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
        check(u && u->stop.reason == StopReason::Cancelled && u->state == SimState::Paused && ms < 500, "Pause stops it at once, also in slow motion", std::to_string(ms) + " ms");
        const long long frozen = cycleNow(r);
        wait(r, 200);
        check(cycleNow(r) == frozen, "...and the state stays where it stopped");
    }
    {   // a breakpoint set while it runs
        SessionRig r;
        r.ses.load(buildSource(kEndless), "", Profile(), pinnedWith(slow));
        r.disp->pumpUntil([&] { return r.ses.view() != nullptr; }, 3000);
        r.ses.run(live);
        wait(r, 150);
        check(r.ses.state() == SimState::Running, "running");
        const auto& instrs = r.ses.program()->result.instrs;
        check(instrs.size() >= 3, "the program has instructions");
        BreakpointSpec bp;
        bp.domain = instrs[2].domain;
        bp.pc = instrs[2].pc;
        r.clear();
        r.ses.setBreakpoints({bp});
        const SimUpdate* u = r.waitStop(5000);
        check(u && u->stop.reason == StopReason::Breakpoint && u->state == SimState::Paused, "a breakpoint added while it runs stops it there");
        check(r.ses.view() && r.ses.view()->pc[0] == bp.pc, "...at that instruction");
    }
    {   // pause at once, even while waiting for the pace
        SessionRig r;
        SimParams one = slow;
        one.set("sim.speed", "1", err);
        r.ses.load(buildSource(kEndless), "", Profile(), pinnedWith(one));
        r.disp->pumpUntil([&] { return r.ses.view() != nullptr; }, 3000);
        r.ses.run(live);
        wait(r, 100);
        r.clear();
        r.ses.pause();
        check(r.waitStop(2000) != nullptr, "at 1 cycle per second Pause still answers at once");
    }
}

static void t_auto_debug() {
    std::printf("\nAuto debug\n");
    using namespace asmcore;
    auto run = [&](const std::string& src, const std::string& env, const SimParams& p, asmcore::sim::Cycle cycles = 60000) {
        SnapshotPtr prog = buildSource(src);
        AutoDebugReport r;
        if (!prog->result.ok) { r.error = "build: " + prog->result.diagnosticsText(); return r; }
        sim::SimConfig cfg; cfg.baseParams = pinnedBase();
        cfg.env = env;
        cfg.params = p;
        AutoDebugOptions o;
        o.maxCycles = cycles;
        return autoDebug(prog->result, cfg, o);
    };
    auto has = [](const AutoDebugReport& r, const char* code) { for (const AutoFinding& f : r.findings) if (f.code == code) return true; return false; };
    auto get = [](const AutoDebugReport& r, const char* code) -> const AutoFinding* { for (const AutoFinding& f : r.findings) if (f.code == code) return &f; return nullptr; };
    SimParams none;
    std::string err;
    {   // a program that is fine
        AutoDebugReport r = run(kFinite, "", none);
        check(r.ok() && r.findings.empty(), "a program with nothing wrong has no findings", r.error + (r.findings.empty() ? "" : r.findings[0].code));
    }
    {   // Main waits for a result that never comes
        AutoDebugReport r = run(".main\nstart: BR.COND PERI_RESULT_VALID, take\n JMP start\ntake: JMP start\n", "", none);
        const AutoFinding* f = get(r, "AD-STUCK");
        check(f && f->domain == 0 && f->sev == AutoFinding::Warning, "a wait for something that never comes is found: Main is stuck", r.error);
        check(f && f->detail.find("PERI_RESULT_VALID") != std::string::npos, "...and it says what Main waits for");
        check(f && f->line == 2 && f->file.size() > 0, "...and where (the BR.COND line)", f ? std::to_string(f->line) : "");
        check(f && f->at < 200, "...since when", f ? std::to_string(f->at) : "");
        check(has(r, "AD-UNREACHED"), "the code behind the wait never ran: a note");
    }
    {   // a loop that does not wait for anything is not stuck
        AutoDebugReport r = run(kEndless, "", none);
        check(!has(r, "AD-STUCK"), "an endless loop that works (no conditional branch) is not reported as stuck");
    }
    {   // Peri publishes and Main never takes: slot overrun and results untaken
        AutoDebugReport r = run(".service S = 1, len=1\n.main\nm: JMP m\n.peri\np: EXEC_PUB service=S, src=0, len=1\n JMP p\n", "", none, 5000);
        check(has(r, "AD-OVERRUN") && get(r, "AD-OVERRUN")->sev == AutoFinding::Error, "Peri publishing over a result nobody took is an overrun (an error)", r.error);
        check(get(r, "AD-OVERRUN") && get(r, "AD-OVERRUN")->count > 1 && get(r, "AD-OVERRUN")->line == 5, "...with how often and the line of the EXEC_PUB", get(r, "AD-OVERRUN") ? std::to_string(get(r, "AD-OVERRUN")->count) + " line " + std::to_string(get(r, "AD-OVERRUN")->line) : "none");
        check(has(r, "AD-UNTAKEN"), "...and the results Main never takes");
        check(r.publishes > 0 && r.consumes == 0, "the counts are in the report");
    }
    {   // a fault
        SimParams p;
        p.set("sim.unmapped_csr", "fault", err);
        AutoDebugReport r = run(kFinite, "", p);
        const AutoFinding* f = get(r, "AD-FAULT");
        check(f && f->sev == AutoFinding::Error && f->domain == 0 && f->line == 3, "a fault is an error at the instruction that faulted", r.error + (r.findings.empty() ? "" : r.findings[0].code));
        check(r.findings.size() && r.findings[0].code == "AD-FAULT", "errors come first");
    }
    {   // the commit that cannot fit
        SimParams p;
        p.set("frame.wcet_pgl", "1000", err);
        AutoDebugReport r = run(kFinite, "[timing]\nframe_cycles = 4000\nvblank_start = 3000\nvblank_len = 900\n", p);
        const AutoFinding* f = get(r, "AD-WCET");
        check(f && f->sev == AutoFinding::Error && f->detail.find("1000") != std::string::npos && f->detail.find("900") != std::string::npos, "a WCET longer than the blanking window is an error with both numbers", r.error);
        p.set("frame.wcet_pgl", "120", err);
        check(!has(run(kFinite, "[timing]\nframe_cycles = 4000\nvblank_start = 3000\nvblank_len = 900\n", p), "AD-WCET"), "...and 120 fits");
    }
    {   // an I2C device that is not there
        AutoDebugReport r = run(".devmap 0, I2C, 0x68, DEV\n.main\nm: JMP m\n.peri\np: EXEC_XFER READ dev=DEV, len=1, ptr=0, ext=[0x10]\n JMP p\n", "", none, 3000);
        check(has(r, "AD-NACK") || !r.ok(), "a device that does not answer is reported", r.error);
    }
    std::string sampleDir;
#ifdef _MSC_VER
    {
        char* v = nullptr;
        size_t n = 0;
        if (_dupenv_s(&v, &n, "ACIDE_SAMPLE_DIR") == 0 && v) { sampleDir = v; free(v); }
    }
#else
    if (const char* v = std::getenv("ACIDE_SAMPLE_DIR")) sampleDir = v;
#endif
    if (!sampleDir.empty()) {
        const char* dir = sampleDir.c_str();   // (the shipped example, when the tests are told where it is)
        auto slurp = [](const std::string& path) { std::ifstream f(path, std::ios::binary); std::stringstream ss; ss << f.rdbuf(); return ss.str(); };
        const std::string d = std::string(dir) + "/14_main_peri_sim/";
        auto fs = std::make_shared<MemoryFileSystem>();
        fs->write("/p/p.acproj", "name = p\nsource = main_peri.asm\ninclude_dir = common\n");
        fs->write("/p/main_peri.asm", slurp(d + "main_peri.asm"));
        fs->write("/p/common/defs.inc", slurp(std::string(dir) + "/common/defs.inc"));
        Workspace ws(fs);
        std::vector<std::string> errs;
        ws.openProject("/p/p.acproj", errs);
        auto lang = asmcore::lang::Language::defaults();
        SnapshotPtr prog = buildNow(ws.snapshot(), lang);
        check(prog->result.ok, "the shipped example builds", prog->result.diagnosticsText());
        sim::SimConfig cfg; cfg.baseParams = pinnedBase();
        cfg.env = slurp(d + "main_peri_env.cfg");
        AutoDebugOptions o;
        AutoDebugReport good = autoDebug(prog->result, cfg, o);
        for (const AutoFinding& f : good.findings) std::printf("        sample14: %s %s line %d at %llu\n", f.code.c_str(), f.title.c_str(), f.line, (unsigned long long)f.at);
        check(good.ok() && good.count(AutoFinding::Error) == 0, "sample 14 with its own parameters has no error", good.error);
        cfg.params.set("frame.wcet_pgl", "1000", err);
        AutoDebugReport bad = autoDebug(prog->result, cfg, o);
        for (const AutoFinding& f : bad.findings) std::printf("        sample14/wcet1000: %s %s line %d at %llu\n", f.code.c_str(), f.title.c_str(), f.line, (unsigned long long)f.at);
        check(has(bad, "AD-WCET") && has(bad, "AD-STUCK"), "...and with a WCET of 1000 it names the cause (AD-WCET) and the symptom (Main stuck)");
    }
    {   // an environment with errors
        AutoDebugReport r = run(kFinite, "[nonsense\n", none);
        check(!r.ok() && !r.error.empty(), "an environment file with errors is an error of the report, not a crash");
    }
}

static void t_auto_fix() {
    std::printf("\nAuto fix\n");
    auto fixIt = [&](const std::string& src, bool wordsOnly = false) {
        auto fs = std::make_shared<MemoryFileSystem>();
        fs->write("/p/p.acproj", "name = p\nsource = a.asm\n");
        fs->write("/p/a.asm", src);
        Workspace ws(fs);
        std::vector<std::string> errs;
        ws.openProject("/p/p.acproj", errs);
        auto lang = asmcore::lang::Language::defaults();
        AutoFixOptions o;
        o.wordsOnly = wordsOnly;
        return autoFix(ws.snapshot(), lang, o);
    };
    auto text = [](const AutoFixResult& r) { auto it = r.texts.find("/p/a.asm"); return it == r.texts.end() ? std::string("<unchanged>") : it->second; };
    auto has = [](const std::string& hay, const std::string& needle) { return hay.find(needle) != std::string::npos; };
    check(closestWord("MVO", {"MOV", "ALU", "JMP", "EXEC_CSR"}) == "MOV", "a swapped pair of letters finds its word");
    check(closestWord("PERI_RESULT_VALD", {"PERI_RESULT_VALID", "PERI_RESULT_META"}) == "PERI_RESULT_VALID", "a missing letter finds its word");
    check(closestWord("XYZ", {"MOV", "ALU"}).empty(), "nothing close: no guess");
    check(closestWord("JM", {"JMP", "JMN"}).empty(), "two equally close: no guess");
    {
        AutoFixResult r = fixIt(kFinite);
        check(r.clean() && r.steps.empty() && r.texts.empty(), "a program without errors is left alone");
    }
    {   // one problem only (the editor's "Fix" entry): the line that was asked for is mended, the other problem stays
        const std::string two = ".main\ns: MVO CONST(1,1) -> MAIN_SCRATCHPAD[0..0]\n JMP strat\nstart: JMP s\n";
        auto one = [&](const std::string& src, int line, const std::string& code) {
            auto fs = std::make_shared<MemoryFileSystem>();
            fs->write("/p/p.acproj", "name = p\nsource = a.asm\n");
            fs->write("/p/a.asm", src);
            Workspace ws(fs);
            std::vector<std::string> errs;
            ws.openProject("/p/p.acproj", errs);
            auto lang = asmcore::lang::Language::defaults();
            AutoFixOptions o;
            o.onlyFile = "/p/a.asm";
            o.onlyLine = line;
            o.onlyCode = code;
            return autoFix(ws.snapshot(), lang, o);
        };
        AutoFixResult r = one(two, 2, "");
        check(r.steps.size() == 1 && r.steps[0].line == 2 && r.steps[0].code == "E101" && has(text(r), "MOV CONST(1,1)") && has(text(r), "JMP strat"), "one problem asked for: only its line is mended",
              r.steps.empty() ? "no step" : r.steps[0].what);
        check(!r.clean() && !r.remaining.empty(), "...and what is left is still reported");
        // (the assembler says the undefined target only once the instruction above it is one it knows: the second problem shows after the first repair)
        AutoFixResult r3 = one(text(r), 3, "E301");
        check(r3.steps.size() == 1 && r3.steps[0].line == 3 && has(text(r3), "JMP start") && r3.clean(), "then the other line, by its code: nothing is left and the program builds",
              r3.remaining.empty() ? "" : r3.remaining[0].code + " " + r3.remaining[0].msg);
        AutoFixResult none = one(two, 2, "E999");
        check(none.steps.empty() && none.texts.empty(), "a code that is not on the line: nothing is done");
        AutoFixResult all = fixIt(two);
        check(all.clean() && all.steps.size() == 2, "(without the limit both are mended and the program builds)");
    }
    {
        AutoFixResult r = fixIt(".main\ns: MVO CONST(1,1) -> MAIN_SCRATCHPAD[0..0]\n JMP s\n");
        check(r.clean() && has(text(r), "MOV CONST(1,1)") && r.steps.size() == 1 && r.steps[0].code == "E101" && r.steps[0].line == 2, "a misspelt instruction becomes the closest one", r.steps.empty() ? "no step" : r.steps[0].what);
        check(r.steps.size() == 1 && r.steps[0].words.size() == 1 && r.steps[0].words[0].first == "MVO" && r.steps[0].words[0].second == "MOV", "...and the step says which word became which (for blocks)");
    }
    {
        AutoFixResult r = fixIt(".equ LIMIT = 4\n.main\ns: MOV CONST(LIMT,1) -> MAIN_SCRATCHPAD[0..0]\n JMP s\n");
        check(r.clean() && has(text(r), "CONST(LIMIT,1)"), "an undefined symbol becomes the defined one that is closest", r.remaining.empty() ? "" : r.remaining[0].msg);
    }
    {
        AutoFixResult r = fixIt(".main\nstart: MOV CONST(1,1) -> MAIN_SCRATCHPAD[0..0]\n JMP strat\n");
        check(r.clean() && has(text(r), "JMP start"), "an undefined branch target becomes the label that is closest");
    }
    {
        AutoFixResult r = fixIt(".main\ns: BR.COND PERI_RESULT_VALD, s\n JMP s\n");
        check(r.clean() && has(text(r), "PERI_RESULT_VALID"), "an unknown branch condition becomes the closest condition", r.remaining.empty() ? "" : r.remaining[0].msg);
    }
    {
        AutoFixResult r = fixIt(".peri\ns: EXEC_PUB service=0, src=0, len=2\n JMP s\n.main\nm: JMP m\n");
        check(has(text(r), "service=1"), "a service id of 0 becomes the nearest legal one (1)", text(r));
    }
    {
        AutoFixResult r = fixIt(".main\ns: MOV CONST(1,2) -> MAIN_SCRATCHPAD[30..31]\n MOV CONST(5,2) -> MAIN_SCRATCHPAD[31..32]\n JMP s\n");
        check(has(text(r), "[30..31]") && has(text(r), "[30..31]\n JMP") , "a scratchpad range that runs past the end slides back to fit", text(r));
    }
    {
        AutoFixResult r = fixIt(".csr X = 0x1230\n.main\ns: EXEC_CSR WRITE8 X, 1\n JMP s\n");
        check(r.clean() && has(text(r), "0x230"), "a CSR address wider than 12 bits is cut to 12", text(r));
    }
    {
        AutoFixResult r = fixIt(".csr X = 0x10\n.main\ns: EXEC_CSR WRITE_BUF X, len=1, ptr=0\n JMP s\n");
        check(has(text(r), "WRITE_SP") && !has(text(r), "WRITE_BUF"), "WRITE_BUF is renamed WRITE_SP", text(r));
    }
    {
        AutoFixResult r = fixIt(".main\ns: MOV CONST(5,2) -> ALU_OPA\n MOV CONST(3,2) -> ALU_OPB\n ALU ADD unsigned\n JMP s\n");
        check(r.clean(), "a constant moved straight into the ALU goes through the scratchpad: the build is clean", r.remaining.empty() ? "" : r.remaining[0].msg);
        check(has(text(r), "MAIN_SCRATCHPAD[30..31] -> ALU_OPA") && has(text(r), "MAIN_SCRATCHPAD[28..29] -> ALU_OPB"), "...through a free pair each, from the top of the scratchpad", text(r));
        check(has(text(r), "s: MOV CONST(5,2) -> MAIN_SCRATCHPAD[30..31]\n MOV MAIN_SCRATCHPAD[30..31] -> ALU_OPA"), "...the label stays on the first of the two lines", text(r));
    }
    {
        AutoFixResult r = fixIt(".main\ns: MOV CONST(1,1) -> MAIN_SCRATCHPAD[0..0]\n");
        check(r.clean() && has(text(r), "JMP s"), "code that runs off its end is closed with a jump to the first label", text(r));
        AutoFixResult w = fixIt(".main\ns: MOV CONST(1,1) -> MAIN_SCRATCHPAD[0..0]\n", true);
        check(w.clean() && w.steps.size() == 1 && w.steps[0].closingJump && w.steps[0].domain == "main" && w.steps[0].label == "s", "...for blocks the step says domain and target instead");
    }
    {
        AutoFixResult r = fixIt(".main\ns: ALU AND signed\n JMP s\n");
        check(has(text(r), "ALU AND\n") && !has(text(r), "signed"), "signed on a LOGIC operation is dropped", text(r));
    }
    {   // several mistakes at once, and the ones that need a decision stay
        AutoFixResult r = fixIt(".equ LIMIT = 4\n.main\nstart: MVO CONST(LIMT,1) -> MAIN_SCRATCHPAD[0..0]\n BR.COND PERI_RESULT_VALD, strat\n");
        check(r.clean() && r.steps.size() >= 4 && has(text(r), "MOV CONST(LIMIT,1)") && has(text(r), "PERI_RESULT_VALID, start") && has(text(r), "JMP start"), "a program with a typo in the instruction, the symbol, the condition and the label, and no closing jump: all mended together", text(r) + (r.remaining.empty() ? "" : r.remaining[0].msg));
    }
    {   // the ALU operands
        AutoFixResult r = fixIt(".main\ns: ALU ADD unsigned\n JMP s\n");
        check(r.clean(), "an ALU operation whose operands nothing ever loads: the build is clean after the repair", r.remaining.empty() ? text(r) : r.remaining[0].msg);
        check(has(text(r), "s: MOV CONST(0, 2) -> MAIN_SCRATCHPAD[") && has(text(r), "-> ALU_OPA") && has(text(r), "-> ALU_OPB") && has(text(r), "\n ALU ADD unsigned"), "...both operands are loaded in front of it, the label moved to the first line (a jump to it runs them all)", text(r));
        bool check2 = false;
        for (const FixStep& st : r.steps) check2 |= st.needsCheck && st.code == "W501";
        check(check2, "...and the step says it is a guess to look at (the value 0 was chosen)");
        AutoFixResult mul = fixIt(".main\ns: ALU MUL unsigned\n JMP s\n");
        check(has(text(mul), "CONST(1, 2)"), "the neutral value is the one of the operation: 1 for MUL", text(mul));
        AutoFixResult andr = fixIt(".main\ns: ALU AND\n JMP s\n");
        check(has(text(andr), "CONST(0xFFFF, 2)"), "...0xFFFF for AND", text(andr));
    }
    {
        AutoFixResult r = fixIt(".main\ns: MOV CONST(1,2) -> MAIN_SCRATCHPAD[0..1]\n MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA\n ALU ADD unsigned\n JMP s\n");
        check(r.clean() && has(text(r), "CONST(0, 2) -> MAIN_SCRATCHPAD[30..31]") && has(text(r), "-> ALU_OPB\n ALU ADD"), "only the operand that nothing loads is loaded (OPA was)", text(r));
        AutoFixResult f = fixIt(".main\ns: MOV CONST(7,2) -> MAIN_SCRATCHPAD[4..5]\n ALU ADD unsigned\n JMP s\n");
        check(has(text(f), "MOV MAIN_SCRATCHPAD[4..5] -> ALU_OPA") && has(text(f), "CONST(0, 2)"), "an operand takes the last 2-byte value written just before (the other gets the neutral one)", text(f));
    }
    {   // an operand that IS loaded on some path is not touched: which value belongs on the other path is for the user
        const std::string prog = ".main\ns: MOV CONST(1,2) -> MAIN_SCRATCHPAD[0..1]\n BR.COND ALWAYS, other\n MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA\n MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPB\nother: ALU ADD unsigned\n JMP s\n";
        AutoFixResult r = fixIt(prog);
        check(!has(text(r), "CONST(0, 2) -> MAIN_SCRATCHPAD[30"), "an operand loaded on another path is left alone", text(r));
    }
    {
        AutoFixResult r = fixIt(".main\ns: MOV CONST(1,2) -> MAIN_SCRATCHPAD[0..1]\n MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA\n MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPB\n ALU ADD unsigned\n ALU SUB unsigned\n JMP s\n");
        check(r.clean() && has(text(r), "MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[30..31]\n ALU SUB"), "an ALU result that the next operation overwrites is saved first", text(r) + (r.remaining.empty() ? "" : r.remaining[0].msg));
        AutoFixResult t = fixIt(".main\ns: MOV CONST(1,2) -> MAIN_SCRATCHPAD[0..1]\n MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA\n MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPB\n ALU ADD unsigned\nnext: ALU SUB unsigned\n JMP s\n");
        check(has(text(t), "next: MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[30..31]\n ALU SUB"), "a label on the second operation moves to the saving line (whoever jumps there saves first)", text(t));
        AutoFixResult b = fixIt(".main\ns: MOV CONST(1,2) -> MAIN_SCRATCHPAD[0..1]\n MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA\n MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPB\n ALU ADD unsigned\nmid: MOV CONST(1,1) -> MAIN_SCRATCHPAD[8..8]\n ALU SUB unsigned\n JMP s\n");
        check(!has(text(b), "MOV ALU_OUT"), "...but nothing is saved when a label stands between the two (the path to the second one is not the first one's)", text(b));
    }
    {
        AutoFixResult r = fixIt(".main\ns: MOV MAIN_SCRATCHPAD[4..5] -> ALU_OPA\n JMP s\n");
        check(has(text(r), "MOV CONST(0, 2) -> MAIN_SCRATCHPAD[4..5]"), "scratchpad bytes that are read and never written anywhere are set to 0 first", text(r));
        AutoFixResult w = fixIt(".main\ns: MOV MAIN_SCRATCHPAD[4..5] -> ALU_OPA\n MOV CONST(1,2) -> MAIN_SCRATCHPAD[4..5]\n JMP s\n");
        check(!has(text(w), "CONST(0, 2)"), "...but bytes that something writes (later, on the loop's next round) are left alone", text(w));
    }
    {
        AutoFixResult r = fixIt(".main\ns: ALU ADDD unsigned\n JMP s\n");
        check(has(text(r), "ALU ADD unsigned"), "an unknown ALU operation becomes the closest one", text(r));
        AutoFixResult d = fixIt(".main\ns: JMP s\ns: JMP s\n");
        check(r.steps.size() >= 1 && has(text(d), "s_2: JMP s") && d.clean(), "a label defined twice: the second one gets a new name", text(d));
        AutoFixResult e = fixIt("MOV CONST(1,1) -> MAIN_SCRATCHPAD[0..0]\n.main\ns: JMP s\n");
        check(has(text(e), ".main\nMOV CONST(1,1)") , "an instruction in front of any .main gets the directive in front of it", text(e));
        AutoFixResult p = fixIt("EXEC_XFER READ dev=0, len=1, ptr=0, ext=[0x10]\n");
        check(has(text(p), ".peri\nEXEC_XFER"), "...and .peri for a Peri-only instruction", text(p));
    }
    {
        AutoFixResult r = fixIt(".main\ns: XQZWV CONST(1,1)\n JMP s\n");
        check(!r.clean() && r.remaining.size() >= 1 && r.texts.empty(), "what has no sure repair is left as it is, with its diagnostic");
    }
}

static void t_isa_layout() {
    std::printf("\nISA Top layout\n");
    IsaLayout L = parseIsaLayout(defaultIsaLayoutText());
    check(L.errors.empty(), "the built-in layout has no errors", L.errors.empty() ? "" : L.errors[0]);
    check(L.boxes.size() >= 20 && L.wires.size() >= 15, "it has the boxes and wires of the drawing", std::to_string(L.boxes.size()) + " boxes " + std::to_string(L.wires.size()) + " wires");
    for (const char* id : {"main_dec", "peri_dec", "alu", "scratch", "slot", "csr", "arb", "xfer", "i2ch", "i2cm", "dev", "frame", "main_timer", "peri_timer", "flags", "poll", "rx", "csrbuf"})
        check(L.box(id) != nullptr, std::string("the box ") + id + " exists");
    bool inside = true;
    for (const IsaBox& b : L.boxes) inside &= b.x >= 0 && b.y >= 0 && b.x + b.w <= L.width && b.y + b.h <= L.height;
    for (const IsaWire& w : L.wires) for (const auto& p : w.points) inside &= p.first >= 0 && p.first <= L.width && p.second >= 0 && p.second <= L.height;
    check(inside, "every box and wire lies on the canvas");
    {   // the device cards' area (docs/EDGE_SENSORS.md 10.13)
        const IsaDevSlot& D = L.devslot;
        check(D.present && D.cols == 4 && D.y >= L.height && D.cardX(3) + D.w <= L.width && D.cardY(4) == D.y + D.h + IsaDevSlot::kGap,
              "the built-in layout puts the device cards under the diagram, four in a row");
        IsaLayout a = parseIsaLayout("canvas 400 300\ndevslot 10 320 150 90 cols=2 \"Cards\"\n");
        check(a.errors.empty() && a.devslot.present && a.devslot.cols == 2 && a.devslot.caption == "Cards" && a.devslot.cardX(1) == 170 && a.devslot.cardY(2) == 420,
              "devslot X Y W H cols=N \"Caption\"", a.errors.empty() ? "" : a.errors[0]);
        IsaLayout b = parseIsaLayout("canvas 400 300\ndevslot 10 320 50 90\ndevslot 1 1 200 100 cols=9\ndevslot 1 1 200 100 x y\n");
        check(b.errors.size() == 3 && !b.devslot.present, "a card too small, cols out of range and extra words are errors");
        check(D.from == "i2cm", "the built-in cards' line starts at i2cm_top");
        IsaLayout f = parseIsaLayout("canvas 400 300\nbox a 0 0 100 50 data \"A\"\ndevslot 10 320 150 90 from=a\ndevslot 10 320 150 90 from=nobox\n");
        check(f.devslot.from == "a" && f.errors.size() == 1, "devslot from=BOX; only the first devslot counts, the second is an error");
        IsaLayout g = parseIsaLayout("canvas 400 300\ndevslot 10 320 150 90 from=nobox\n");
        check(g.errors.size() == 1 && g.devslot.present && g.devslot.from.empty(), "from= an unknown box: an error, the cards stay without a line");
        {
            const auto ds = environmentDevices("; c\n[csr X]\naddr = 0x10\n[device imu]\naddr = 0x68\nkind = Virtual\nfield gx = 0x43 s16be scale=0.5 unit=dps\n"
                                               "gen gx = sine center=0 amp=1 period=10 + noise amp=1\nfield id = 0x75 u8\n[device plain]\naddr = 80\nreg 1 = 2\n[device bad]\nkind = virtual\n");
            check(ds.size() == 2 && ds[0].name == "imu" && ds[0].kind == "virtual" && ds[0].addr == 0x68 && ds[1].name == "plain" && ds[1].kind == "scripted" && ds[1].addr == 80,
                  "environmentDevices: the [device] sections, their address and kind (one without addr is left out)");
            check(ds.size() == 2 && ds[0].fields.size() == 2 && ds[0].fields[0].unit == "dps" && ds[0].fields[0].generator == "sine + noise" && ds[0].fields[1].generator == "registers" && ds[1].fields.empty(),
                  "...and the fields of a virtual one with their unit and generator");
        }
        IsaLayout c = parseIsaLayout("canvas 400 300\nbox a 0 0 100 50 data \"A\"\n");
        check(c.errors.empty() && !c.devslot.present, "a layout without devslot: no cards, no error");
    }
    // no two boxes overlap
    bool overlap = false;
    for (size_t i = 0; i < L.boxes.size(); i++)
        for (size_t j = i + 1; j < L.boxes.size(); j++) {
            const IsaBox &a = L.boxes[i], &b = L.boxes[j];
            if (a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h) { overlap = true; std::printf("        overlap: %s / %s\n", a.id.c_str(), b.id.c_str()); }
        }
    check(!overlap, "no two boxes overlap");
    // each row fits its box (a title bar of 24 and 20 per row)
    bool fits = true;
    for (const IsaBox& b : L.boxes) if (24 + 20 * (double)b.rows.size() + 6 > b.h) { fits = false; std::printf("        too many rows: %s\n", b.id.c_str()); }
    check(fits, "the rows of every box fit in it");
    check(L.wiresFor(0, "MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]").size() == 3, "a MOV lights its path");
    check(L.wiresFor(1, "EXEC_XFER READ dev=0, len=1, ptr=0, ext=[0x10]").size() >= 6, "an EXEC_XFER lights the way to the device");
    check(L.wiresFor(0, "BR.COND PERI_RESULT_VALID, take, safe") == L.wiresFor(0, "BR.IF_X"), "BR.COND and BR.* share the BR path (the longest mnemonic that starts the text)");
    check(L.wiresFor(0, "MAIN_NOTHING").empty() && L.wiresFor(1, "ALU ADD").empty(), "an instruction of no path (or of the other side) lights nothing");
    {   // every box that holds data or does work is connected: a wire ends on its edge (MAIN_CSR_DATA_BUF had none until 2026-12-10)
        auto touches = [](const IsaWire& w, const IsaBox& b) {
            for (const auto* p : {&w.points.front(), &w.points.back()})
                if (p->first >= b.x - 0.5 && p->first <= b.x + b.w + 0.5 && p->second >= b.y - 0.5 && p->second <= b.y + b.h + 0.5) return true;
            return false;
        };
        std::string lonely;
        for (const IsaBox& b : L.boxes) {
            bool any = false;
            for (const IsaWire& w : L.wires) any |= !w.points.empty() && touches(w, b);
            if (!any && b.id != "dev") lonely += " " + b.id;            // dev: the device cards' line starts at i2cm_top, its bus comes from i2cm (w_i2cm_dev ends on it)
        }
        check(lonely.empty(), "every box has a wire ending on it", lonely);
        const IsaBox* buf = L.box("csrbuf");
        const IsaWire *read = L.wire("w_csr_buf"), *mov = L.wire("w_buf_scr");
        check(buf && read && mov && touches(*read, *buf) && touches(*read, *L.box("arb")) && touches(*mov, *buf) && touches(*mov, *L.box("scratch")),
              "MAIN_CSR_DATA_BUF: a READ wire from the arbiter and a MOV wire to the scratchpad");
        auto has = [](const std::vector<std::string>& v, const char* id) { return std::find(v.begin(), v.end(), id) != v.end(); };
        const auto r8 = L.wiresFor(0, "EXEC_CSR READ8 MODE -> MAIN_CSR_DATA_BUF[0]"), rb = L.wiresFor(0, "EXEC_CSR READ_BUF C, len=4, ptr=0"),
                   w8 = L.wiresFor(0, "EXEC_CSR WRITE8 C, 1"), ws = L.wiresFor(0, "EXEC_CSR WRITE_SP C, len=2, ptr=0");
        check(has(r8, "w_csr_buf") && r8 == rb && has(r8, "w_arb_csr") && !has(w8, "w_csr_buf") && w8 == ws,
              "EXEC_CSR READ8 / READ_BUF light the way back into the buffer; a write does not");
        const auto m1 = L.wiresFor(0, "MOV MAIN_CSR_DATA_BUF[0..0] -> MAIN_SCRATCHPAD[0..0]"), m2 = L.wiresFor(0, "MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA");
        check(has(m1, "w_buf_scr") && !has(m2, "w_buf_scr") && has(m2, "w_main_scr"), "a MOV out of MAIN_CSR_DATA_BUF lights its wire; other MOVs do not");
        check(has(L.boxesFor(0, "EXEC_CSR READ_BUF C, len=4, ptr=0"), "csrbuf") && !has(L.boxesFor(0, "EXEC_CSR WRITE_SP C, len=2, ptr=0"), "csrbuf"),
              "READ_BUF flashes the buffer too (its text does not name it)");
        IsaLayout m = parseIsaLayout("canvas 400 300\nbox a 0 0 100 50 data \"A\"\nwire w \"\" 1,1 2,2\npath main EXEC_CSR  READ = w\ntouch main MOV X = a\npath main = w\n");
        check(m.errors.size() == 1 && m.wiresFor(0, "EXEC_CSR READ8 C") == std::vector<std::string>{"w"} && m.boxesFor(0, "MOV X[0..0] -> Y").size() == 1,
              "a path / touch mnemonic of several words; a path without one is an error", m.errors.empty() ? "" : m.errors[0]);
    }
    {   // the units an instruction uses (they flash with it)
        auto has = [](const std::vector<std::string>& v, const char* id) { return std::find(v.begin(), v.end(), id) != v.end(); };
        const auto alu = L.boxesFor(0, "ALU ADD unsigned"), cmp = L.boxesFor(0, "ALU CMP.EQ unsigned");
        check(has(alu, "alu") && has(alu, "flags") && !has(alu, "scratch") && alu == cmp, "an ALU operation uses the ALU and the Status Flag");
        const auto in = L.boxesFor(0, "MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA"), out = L.boxesFor(0, "MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[4..5]"), k = L.boxesFor(0, "MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]");
        check(has(in, "scratch") && has(in, "alu") && has(out, "alu") && has(out, "scratch") && has(k, "scratch") && !has(k, "alu"), "a MOV uses the boxes of the regions it reads and writes");
        check(has(L.boxesFor(0, "EXEC_CSR WRITE8 C, 1"), "csr") && has(L.boxesFor(0, "EXEC_CSR READ8 C -> MAIN_CSR_DATA_BUF[0]"), "csrbuf") && has(L.boxesFor(0, "BR.COND ALU_CMP_TRUE, x"), "flags"),
              "EXEC_CSR uses the arbiter and the CSRs (a read also its buffer), a branch the Status Flag");
        check(has(L.boxesFor(1, "EXEC_XFER READ dev=0, addr=0, addrlen=1, ptr=0"), "dev") && has(L.boxesFor(1, "EXEC_PUB service=1, src=0, len=1"), "slot") && L.boxesFor(1, "ALU ADD").empty(),
              "Peri: a transfer reaches the device, a publish the result slot; Peri has no ALU");
        IsaLayout bad = parseIsaLayout("canvas 400 300\nbox a 0 0 10 10 data \"A\"\ntouch main ALU = nothere\n");
        check(!bad.errors.empty() && bad.errors[0].find("unknown box") != std::string::npos, "a touch that names a box the layout does not have is reported", bad.errors.empty() ? "" : bad.errors[0]);
    }
    // the parser reports what is wrong and keeps the rest
    IsaLayout bad = parseIsaLayout("canvas 500 400\nbox a 0 0 100 50 data \"A\"\nbox b 0 0 100 50 blob \"B\"\nrow a \"x\" pc nowhere\nrow z \"y\" cycle\nrow a \"ok\" cycle\nwire w \"\" 1,1\npath main MOV = ghost\nfoo\n");
    check(bad.boxes.size() == 1 && bad.boxes[0].rows.size() == 1, "a bad box / row is left out, the rest stays");
    check(bad.errors.size() >= 6, "...and each problem is reported with its line", std::to_string(bad.errors.size()));
    check(!bad.errors.empty() && bad.errors[0].find("line 3") == 0, "...", bad.errors.empty() ? "" : bad.errors[0]);
    // values
    SimView v;
    v.cycle = 1234;
    v.pc[0] = 0x12; v.pc[1] = 0x3;
    v.instrs[0] = 77;
    v.regions["scratch"] = {1, 2, 0xAB, 4};
    v.signalValues = {{"slot.valid", 1}, {"timer_period", 600}, {"main_timer.done", 0}};
    v.csrs = {{"MARK", (uint8_t)0x7F}};
    auto at = [](int d, uint32_t pc) { return d == 0 && pc == 0x12 ? std::string("ALU ADD unsigned") : std::string(); };
    auto val = [&](const char* row, const char* box) { for (const IsaBox& b : L.boxes) if (b.id == box) for (const IsaRow& r : b.rows) if (r.label == row) return isaValue(r.src, &v, at); return std::string("<none>"); };
    check(val("PC", "main_dec") == "0x0012" && val("next", "main_dec") == "ALU ADD unsigned" && val("executed", "main_dec") == "77", "pc, the instruction at it and the count");
    check(val("next", "peri_dec") == "-", "an instruction that is not known shows -");
    check(val("[0..7]", "scratch") == "01 02 AB 04", "a region shows its bytes as hex (as many as there are)");
    check(val("valid", "slot") == "\xE2\x97\x8F on" && val("done", "main_timer") == "\xE2\x97\x8B off", "a flag is a lamp");
    check(val("period", "peri_timer") == "600" && val("restarts", "peri_timer") == "-", "a signal is a number, an unknown one is -");
    check(val("", "csr") == "MARK=0x7F", "the CSRs the program names", val("", "csr"));
    check(val("cycle", "dev") == "1234", "the cycle");
    check(isaValue(L.boxes[0].rows[0].src, nullptr, at) == "-" && isaValue(L.box("main_code")->rows[1].src, nullptr, at) == "tables + pool", "without a view every value is -, static text stays");
}

// Edit layout: what the wires connect, routing them around moved boxes, positions, export (services/isa_route.h)
static std::string joinIds(const std::vector<std::string>& v) {
    std::string s;
    for (const std::string& x : v) s += (s.empty() ? "" : ", ") + x;
    return s;
}
static void t_isa_route() {
    std::printf("\nISA Top: edit layout (routing)\n");
    const IsaLayout base = parseIsaLayout(defaultIsaLayoutText());
    const IsaEnds ends = isaWireEnds(base);
    {   // what every wire connects, read from where its ends are
        bool all = ends.size() == base.wires.size();
        std::string loose;
        for (const auto& kv : ends)
            for (const IsaEnd* e : {&kv.second.from, &kv.second.to}) if (e->kind == IsaEnd::Point) { all = false; loose += kv.first + " "; }
        check(all, "every built-in wire is attached at both ends (a box, a wire, or a junction)", loose);
        const IsaWireEnds& cb = ends.at("w_csr_buf");
        check(cb.from.kind == IsaEnd::Box && cb.from.id == "arb" && cb.from.side == 'B' && cb.to.kind == IsaEnd::Box && cb.to.id == "csrbuf" && cb.to.side == 'T',
              "w_csr_buf runs from the bottom of the arbiter to the top of the buffer");
        check(ends.at("w_mtimer").to.kind == IsaEnd::Wire && ends.at("w_mtimer").to.id == "w_frame_flags", "w_mtimer joins the frame wire");
        check(ends.at("w_peri_bus").to.kind == IsaEnd::Junction, "w_peri_bus ends in a junction");
        check(ends.at("w_bus_arb").from.kind == IsaEnd::Wire && ends.at("w_bus_arb").from.id == "w_peri_bus" &&
              ends.at("w_bus_xfer").from.kind == IsaEnd::Wire && ends.at("w_bus_xfer").from.id == "w_peri_bus", "the arbiter and Data Xfer branches leave w_peri_bus");
        const std::vector<std::string> p = isaWireProblems(base, ends);
        check(p.empty(), "the built-in wires go through no box and end where they are attached", joinIds(p));
    }
    {   // nothing moved: nothing changes
        IsaLayout L = base;
        check(applyIsaPositions(L, ends, isaPositionsOf(L)).empty() && formatIsaLayout(L) == formatIsaLayout(base), "applying the positions it already has changes nothing");
    }
    {   // every wire routed by the router
        IsaLayout L = base, M = base;
        const std::vector<std::string> f = routeAllIsaWires(L, ends);
        check(f.empty(), "every built-in wire can be routed", joinIds(f));
        const std::vector<std::string> p = isaWireProblems(L, ends);
        check(p.empty(), "routed, no wire goes through a box and each ends where it belongs", joinIds(p));
        routeAllIsaWires(M, ends);
        check(formatIsaLayout(L) == formatIsaLayout(M), "routing is the same every time");
        bool straight = true;
        for (const IsaWire& w : L.wires) for (size_t k = 0; k + 1 < w.points.size(); k++)
            straight &= std::abs(w.points[k].first - w.points[k + 1].first) < 1e-6 || std::abs(w.points[k].second - w.points[k + 1].second) < 1e-6;
        check(straight, "routed wires are horizontal and vertical lines");
        check(L.devslot.trunk.size() >= 2 && std::abs(L.devslot.trunk.back().second - isaDevslotBusY(L)) < 1e-6, "the cards' line is routed down to the bus");
    }
    {   // a moved box takes its wires with it; the others stay
        IsaLayout L = base;
        IsaPositions p;
        p["csrbuf"] = {600, 400};
        const std::vector<std::string> f = applyIsaPositions(L, ends, p);
        check(f.empty() && L.box("csrbuf")->x == 600 && L.box("csrbuf")->y == 400, "the buffer moves", joinIds(f));
        const std::vector<std::string> pr = isaWireProblems(L, ends);
        check(pr.empty(), "its wires follow it and go through no box", joinIds(pr));
        check(L.wire("w_csr_buf")->points != base.wire("w_csr_buf")->points && L.wire("w_buf_scr")->points != base.wire("w_buf_scr")->points, "both of its wires were routed again");
        check(L.wire("w_main_alu")->points == base.wire("w_main_alu")->points && L.wire("w_rx_slot")->points == base.wire("w_rx_slot")->points, "wires it has nothing to do with keep their course");
        const IsaWire* rd = L.wire("w_csr_buf");
        const IsaBox* arb = L.box("arb");
        const IsaBox* cb = L.box("csrbuf");
        auto onEdge = [](const IsaBox* b, std::pair<double, double> q) {
            return (std::abs(q.first - b->x) < 0.01 || std::abs(q.first - b->x - b->w) < 0.01 || std::abs(q.second - b->y) < 0.01 || std::abs(q.second - b->y - b->h) < 0.01) &&
                   q.first >= b->x - 0.01 && q.first <= b->x + b->w + 0.01 && q.second >= b->y - 0.01 && q.second <= b->y + b->h + 0.01;
        };
        check(onEdge(arb, rd->points.front()) && onEdge(cb, rd->points.back()), "READ still runs from the arbiter's edge to the buffer's edge (the arrow at the buffer)");
    }
    {   // a box put on a wire's course: that wire goes around it
        const IsaLayout& L = base;
        const std::vector<std::string> touch0 = isaWiresTouching(L, ends, {});
        check(touch0.empty(), "no box moved: no wire is touched");
        // a test layout of its own: two boxes and a wire, then a third box dropped on the wire
        IsaLayout S = parseIsaLayout("canvas 600 400\nbox a 20 150 100 60 data \"A\"\nbox b 460 150 100 60 data \"B\"\nbox c 20 20 100 60 data \"C\"\nwire w \"W\" 120,180 460,180\n");
        const IsaEnds se = isaWireEnds(S);
        IsaPositions q;
        q["c"] = {240, 150};
        const std::vector<std::string> f = applyIsaPositions(S, se, q);
        const std::vector<std::string> pr = isaWireProblems(S, se);
        check(f.empty() && pr.empty() && S.wire("w")->points.size() >= 4, "a box dropped on a wire: the wire goes around it", joinIds(f) + " / " + joinIds(pr));
    }
    {   // the junction: moving the Peri decoder takes the bus and both branches
        IsaLayout L = base;
        IsaPositions p;
        p["peri_dec"] = {250, 470};
        p["peri_code"] = {20, 470};
        p["rx"] = {250, 660};
        p["peri_timer"] = {20, 590};
        const std::vector<std::string> touched = [&] {
            IsaLayout c = base;
            for (IsaBox& b : c.boxes) { const auto it = p.find(b.id); if (it != p.end()) { b.x = it->second.first; b.y = it->second.second; } }
            return isaWiresTouching(c, ends, {"peri_dec", "peri_code", "rx", "peri_timer"});
        }();
        bool hasAll = true;
        for (const char* id : {"w_peri_bus", "w_bus_arb", "w_bus_xfer", "w_pcode", "w_peri_rx", "w_ptimer", "w_poll_peri"})
            hasAll &= std::find(touched.begin(), touched.end(), std::string(id)) != touched.end();
        check(hasAll, "moving the Peri decoder touches its wires and the branches of its bus", joinIds(touched));
        const std::vector<std::string> f = applyIsaPositions(L, ends, p);
        const std::vector<std::string> pr = isaWireProblems(L, ends);
        check(f.empty() && pr.empty(), "after the move every wire is attached and clear of the boxes", joinIds(f) + " / " + joinIds(pr));
    }
    {   // many random arrangements of the built-in boxes
        unsigned seed = 12345;
        auto rnd = [&](int n) { seed = seed * 1103515245u + 12345u; return (int)((seed >> 8) % (unsigned)n); };
        int good = 0, tried = 0;
        std::string first;
        for (int t = 0; t < 12; t++) {                                // (every box moves: every wire is routed; 12 keep the test quick unoptimised)
            IsaLayout L = base;
            IsaPositions p;
            p["devslot"] = {20, 1160};                              // (the cards go below the whole area)
            L.devslot.y = 1160;
            bool placed = true;
            for (IsaBox& b : L.boxes) b.x = b.y = -1000;            // (placed one by one, each clear of those before it)
            for (IsaBox& b : L.boxes) {
                const IsaBox& orig = *base.box(b.id);
                int k = 0;
                for (; k < 400; k++) {
                    const double x = 20 + 10 * rnd(130), y = 20 + 10 * rnd(95);
                    if (isaPlacementOk(L, b.id, x, y) && x + orig.w < 1500 && y + orig.h < 1080) { b.x = x; b.y = y; p[b.id] = {x, y}; break; }
                }
                if (k == 400) { placed = false; break; }
            }
            if (!placed) continue;
            tried++;
            IsaLayout R = base;
            const std::vector<std::string> f = applyIsaPositions(R, ends, p);
            const std::vector<std::string> pr = isaWireProblems(R, ends);
            if (pr.empty() && f.empty()) good++;
            else if (first.empty()) first = "arrangement " + std::to_string(t) + ": " + joinIds(pr);
        }
        check(tried >= 10 && good == tried, "random arrangements of the boxes: every wire routed clear of every box (" + std::to_string(good) + "/" + std::to_string(tried) + ")", first);
    }
    {   // placement rules
        check(!isaPlacementOk(base, "csrbuf", 830, 220), "a box may not be put on another");
        check(!isaPlacementOk(base, "csrbuf", 820, 310), "... nor closer than 20 to one");
        check(isaPlacementOk(base, "csrbuf", 820, 332), "where it is now is fine");
        check(!isaPlacementOk(base, "csrbuf", -10, 332), "not off the left edge");
        check(!isaPlacementOk(base, "csrbuf", 100, 820), "not in the cards' area");
    }
    {   // positions as a setting
        IsaPositions p, q;
        p["alu"] = {540, 20};
        p["devslot"] = {20, 800.5};
        check(formatIsaPositions(p) == "alu=540,20;devslot=20,800.5" && parseIsaPositions(formatIsaPositions(p), q) && q == p, "positions are written and read back");
        check(!parseIsaPositions("alu=5", q) && q == p, "a broken setting is refused and changes nothing");
    }
    {   // export: the same layout read back
        IsaLayout L = base;
        IsaPositions p;
        p["csrbuf"] = {600, 400};
        p["devslot"] = {40, 820};
        applyIsaPositions(L, ends, p);
        const std::string text = formatIsaLayout(L);
        const IsaLayout back = parseIsaLayout(text);
        check(back.errors.empty() && formatIsaLayout(back) == text, "an exported layout reads back to the same layout", back.errors.empty() ? "" : back.errors[0]);
        check(back.devslot.trunk == L.devslot.trunk && back.devslot.trunk.size() >= 2, "... with the cards' line routed around the boxes");
        check(back.paths[0].size() == base.paths[0].size() && back.touches[1].size() == base.touches[1].size() && back.box("csr")->params == base.box("csr")->params &&
              back.box("slot")->rows.size() == base.box("slot")->rows.size(), "... with every path, touch, parameter and row");
        const IsaLayout b0 = parseIsaLayout(formatIsaLayout(base));
        check(b0.wiresFor(0, "EXEC_CSR READ8 X -> MAIN_CSR_DATA_BUF[0]") == base.wiresFor(0, "EXEC_CSR READ8 X -> MAIN_CSR_DATA_BUF[0]"), "... and lights the same wires");
    }
    {   // the local edits: kept as one line, put back exactly; what no longer fits is routed again
        IsaLayout L = base;
        IsaPositions p;
        p["csrbuf"] = {1220, 330};
        p["devslot"] = {40, 840};
        applyIsaPositions(L, ends, p);
        const std::string kept = formatIsaEdits(base, L);
        check(formatIsaEdits(base, base).empty() && kept.find("b:csrbuf=1220,330") != std::string::npos && kept.find("w:w_csr_buf=") != std::string::npos &&
              kept.find("d=40,840") != std::string::npos && kept.find("t=") != std::string::npos && kept.find('\n') == std::string::npos,
              "the edits are one line: moved boxes, their wires' courses, the cards", kept);
        IsaLayout R = base;
        check(restoreIsaEdits(R, ends, kept) && formatIsaLayout(R) == formatIsaLayout(L), "put back on the layout they were made on, the edits give the same layout");
        IsaLayout B = base;
        check(!restoreIsaEdits(B, ends, "b:csrbuf=12") && formatIsaLayout(B) == formatIsaLayout(base), "a broken line is refused and changes nothing");
        IsaLayout G = base;                                         // a course that goes through a box now (the base changed since): routed again
        check(restoreIsaEdits(G, ends, "w:w_main_alu=490,86/600,86/600,250/700,250;w:w_gone=1,1/2,2") && isaWireProblems(G, ends).empty(),
              "a kept course that no longer fits is routed again; a wire that is gone is dropped", joinIds(isaWireProblems(G, ends)));
        IsaLayout M = base;                                         // a box kept moved, but none of its wires' courses kept: they follow it
        check(restoreIsaEdits(M, ends, "b:csrbuf=1220,330") && isaWireProblems(M, ends).empty() && M.wire("w_csr_buf")->points != base.wire("w_csr_buf")->points,
              "a box kept moved without its wires: they are routed to it");
    }
    {   // names on the wires
        const auto lab = isaLabelPlaces(base);
        for (const char* id : {"w_csr_buf", "w_buf_scr", "w_main_csr", "w_frame_flags", "w_slot_main", "w_bus_arb"})
            check(lab.count(id) == 1, std::string("the name of ") + id + " is shown");
        bool clear = true;
        std::string hit;
        for (const auto& kv : lab)
            for (const IsaBox& b : base.boxes)
                if (kv.second.x < b.x + b.w && b.x < kv.second.x + kv.second.w && kv.second.y < b.y + b.h && b.y < kv.second.y + kv.second.h) { clear = false; hit = kv.first + " on " + b.id; }
        check(clear, "no name is written over a box", hit);
    }
}


// Where each simulator parameter is set: a box of the ISA Top diagram (right button), an instruction (the right button on a block), or the overall ones.
// Every parameter has at least one place; every key named there is a parameter.
static void t_param_places() {
    std::printf("\n== where the parameters are set (ISA Top boxes, instructions, overall)\n");
    const IsaLayout L = parseIsaLayout(defaultIsaLayoutText());
    check(L.errors.empty(), "the default diagram reads without errors", L.errors.empty() ? "" : L.errors[0]);
    std::set<std::string> boxes, instr, global(globalParamKeys().begin(), globalParamKeys().end()), unknown;
    int boxesWith = 0;
    for (const IsaBox& b : L.boxes) {
        if (!b.params.empty()) boxesWith++;
        for (const std::string& k : b.params) { boxes.insert(k); if (!asmcore::findParam(k)) unknown.insert(b.id + ":" + k); }
    }
    const char* lines[] = {"MOV CONST(1, 1) -> MAIN_SCRATCHPAD[0..0]", "MOV PERI_RESULT_SLOT[0..3] -> MAIN_SCRATCHPAD[0..3]", "ALU ADD unsigned", "ALU MUL unsigned",
                           "EXEC_CSR WRITE8 A, 1", "EXEC_CSR WRITE_SP A, len=2, ptr=0", "EXEC_PUB service=1, src=0, len=2", "EXEC_XFER READ dev=0, addr=0x10, addrlen=1, ptr=0",
                           "BR.COND PERI_RESULT_VALID, x, safe", "BR.IF_TIMER_DONE d", "JMP x", "CALL p", "RET", "BR.ERET", "CASCADE_BEGIN 0", "CASCADE_END 0"};
    for (int d = 0; d < 2; d++)
        for (const char* l : lines) {
            const InstrParams p = instructionParams(l, d);
            for (const std::string& k : p.own) { instr.insert(k); if (!asmcore::findParam(k)) unknown.insert(std::string(l) + ":" + k); }
            for (const std::string& k : p.related) { instr.insert(k); if (!asmcore::findParam(k)) unknown.insert(std::string(l) + ":" + k); }
        }
    for (const std::string& k : global) if (!asmcore::findParam(k)) unknown.insert("global:" + k);
    std::string bad;
    for (const std::string& u : unknown) bad += u + " ";
    check(unknown.empty(), "every key a box, an instruction or the overall list names is a parameter", bad);
    std::string missing;
    int total = 0, onlyInstr = 0, onlyBox = 0, both = 0;
    for (const asmcore::ParamDef& d : asmcore::paramCatalog()) {
        total++;
        const bool b = boxes.count(d.key) != 0, i = instr.count(d.key) != 0, g = global.count(d.key) != 0;
        if (!b && !i && !g) missing += d.key + " ";
        if (i && !b) onlyInstr++;
        if (b && !i) onlyBox++;
        if (b && i) both++;
    }
    check(missing.empty(), "every parameter can be set somewhere (a box, a block or the overall ones)", missing);
    std::printf("        %d parameters: on the blocks %zu (only there %d), in %d boxes of the diagram %zu (only there %d), in both %d, overall %zu\n",
                total, instr.size(), onlyInstr, boxesWith, boxes.size(), onlyBox, both, global.size());
    // the instruction of a line, the rest of the line
    const InstrParams mv = instructionParams("loop:  MOV CONST(1, 1) -> MAIN_SCRATCHPAD[0..0]   ; a comment", 0);
    check(mv.own == std::vector<std::string>{"latency.mov_setup", "latency.mov_byte"} && mv.mnemonics == std::vector<std::string>{"MOV"}, "a label in front and a comment after: MOV, its setup and per-byte cycles");
    check(instructionParams("EXEC_CSR WRITE8 A, 1", 1).own == std::vector<std::string>{"latency.csr_access", "csr.access_peri"}, "a Peri EXEC_CSR: the access as Peri's decoder sees it");
    check(instructionParams(".csr A = 0x50", 0).empty() && instructionParams("; only a comment", 0).empty() && instructionParams("x:", 0).empty(), "a directive, a comment, a lone label: nothing");
    const InstrParams br = instructionParams("BR.COND MAIN_TIMER_DONE, go", 0), jmp = instructionParams("JMP go", 0);
    auto hasKey = [](const std::vector<std::string>& v, const char* k) { return std::find(v.begin(), v.end(), k) != v.end(); };
    check(hasKey(br.related, "flag.sample_delay_main") && !hasKey(jmp.related, "flag.sample_delay_main"), "a conditional branch also shows what decides what it sees (the Status Flag); JMP does not");
    const InstrParams two = instructionParams(std::vector<std::string>{"MOV CONST(1, 1) -> MAIN_SCRATCHPAD[0..0]", "ALU ADD unsigned", "MOV CONST(2, 1) -> MAIN_SCRATCHPAD[1..1]"}, 0);
    check(two.mnemonics == std::vector<std::string>{"MOV", "ALU"} && two.own.size() == 3, "the lines of one block: merged, once each");
}

static void t_exec_values() {
    std::printf("\nWhat an instruction just did\n");
    SimView v;
    v.regions["scratch"] = {1, 2, 0xAB, 4, 5};
    v.regions["opa"] = {5, 0};
    v.regions["out"] = {0x0A, 0};
    v.regions["slot"] = {9, 8, 7};
    v.regions["rx"] = {0x55, 0x66};
    v.signalValues = {{"alu.cmp_true", 1}, {"alu.zero", 0}, {"alu.negative", 0}, {"slot.service_id", 3}};
    v.csrs = {{"MARK", (uint8_t)0x7F}};
    v.conditions[0] = {{"PERI_RESULT_VALID", false}, {"ALWAYS", true}};
    v.conditions[1] = {{"IF_READY", true}};
    check(instructionResult("MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]", 0, v) == "scratch[0..1] = 01 02", "a MOV shows the bytes it wrote", instructionResult("MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]", 0, v));
    check(instructionResult("MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA", 0, v) == "OPA = 05 00", "...a register by its name");
    check(instructionResult("MOV X -> MAIN_SCRATCHPAD[4..4]", 0, v) == "scratch[4] = 05", "...one byte");
    check(instructionResult("ALU ADD unsigned", 0, v) == "OUT 0A 00 cmp", "an ALU operation shows OUT and the flags that are set");
    check(instructionResult("EXEC_CSR WRITE8 MARK, 1", 0, v) == "MARK=0x7F", "an EXEC_CSR shows the CSR");
    check(instructionResult("EXEC_PUB service=S, src=0, len=3", 1, v) == "slot svc 3 : 09 08 07", "an EXEC_PUB shows the slot");
    check(instructionResult("EXEC_XFER READ dev=0, len=2, ptr=0, ext=[0x10]", 1, v) == "rx 55 66", "an EXEC_XFER shows what came in");
    check(instructionResult("BR.COND PERI_RESULT_VALID, take, safe", 0, v) == "PERI_RESULT_VALID \xE2\x97\x8B false", "BR.COND shows whether the condition holds", instructionResult("BR.COND PERI_RESULT_VALID, take, safe", 0, v));
    check(instructionResult("BR.IF_READY read_data", 1, v) == "IF_READY \xE2\x97\x8F true", "a Peri BR names its condition by itself");
    check(instructionResult("JMP start", 0, v).empty() && instructionResult("MOV X -> NOWHERE", 0, v).empty(), "what has nothing to show shows nothing");
}

static void t_trace_ring() {
    std::printf("\nTrace ring (the recent past of the session)\n");
    using namespace asmcore::sim;
    auto issue = [](Cycle t, int domain, uint32_t pc, const char* what) { Event e; e.t = t; e.type = EventType::Issue; e.domain = domain; e.pc = pc; e.what = what; e.a = 1; return e; };
    auto marker = [](Cycle t, EventType ty, int domain) { Event e; e.t = t; e.type = ty; e.domain = domain; return e; };
    auto update = [](std::vector<Event> ev, Cycle now, size_t dropped = 0) { SimUpdate u; u.events = std::move(ev); u.droppedEvents = dropped; u.view = std::make_shared<SimView>(); const_cast<SimView&>(*u.view).cycle = now; return u; };
    {
        TraceRing r(1000);
        r.feed(update({issue(0, 0, 0, "MOV"), issue(2, 1, 0, "EXEC_CSR"), marker(3, EventType::Publish, 1), issue(4, 0, 1, "JMP s"), marker(5, EventType::Retire, 0)}, 7));
        const RunTrace& t = r.trace();
        check(t.rows.size() == 3 && t.marks.size() == 1 && t.instrs[0] == 2 && t.instrs[1] == 1, "instructions become rows (per sequencer), publishes become markers, the rest is not kept");
        check(t.endAt == 7 && t.endOf(0) == 4, "the end is where the simulator is; an instruction lasts until the next of its sequencer");
        check(t.rows[1].what == "EXEC_CSR" && t.marks[0].kind == 'p', "...with the instruction text and the kind of the marker");
        r.feed(update({issue(9, 0, 0, "MOV")}, 11));
        check(r.trace().rows.size() == 4 && r.trace().endAt == 11, "a later update adds to it");
        const uint64_t epoch = r.trimEpoch();
        r.feed(update({}, 20));
        check(r.trace().endAt == 20 && r.trimEpoch() == epoch, "time passes without events: the end moves");
        r.clear();
        check(r.trace().rows.empty() && r.trace().endAt == 0 && r.trimEpoch() != epoch, "clear starts again");
    }
    {   // a full ring forgets the oldest part (in chunks), with what belongs to it
        TraceRing r(200);
        std::vector<Event> ev;
        for (int i = 0; i < 300; i++) { ev.push_back(issue((Cycle)i * 2, i % 2, (uint32_t)i, "MOV")); if (i % 10 == 0) ev.push_back(marker((Cycle)i * 2 + 1, EventType::Bus, 1)); }
        const uint64_t e0 = r.trimEpoch();
        r.feed(update(ev, 600));
        check(r.trace().rows.size() == 200 && r.dropped() == 100 && r.trimEpoch() != e0, "over the capacity by a quarter: the oldest rows go", std::to_string(r.trace().rows.size()) + " dropped " + std::to_string(r.dropped()));
        check(r.firstCycle() == 200 && r.trace().marks.front().at >= 200, "...the markers older than what is kept too", std::to_string(r.firstCycle()));
        check(r.trace().truncated, "...and it says the beginning is missing");
        // under the limit by a bit: nothing is cut
        TraceRing q(200);
        std::vector<Event> few;
        for (int i = 0; i < 240; i++) few.push_back(issue((Cycle)i, 0, (uint32_t)i, "MOV"));
        q.feed(update(few, 240));
        check(q.trace().rows.size() == 240 && q.dropped() == 0, "a few over: not cut yet (the cost of cutting is paid in chunks)");
    }
    {   // a run with markers but (almost) no instructions: the program has stopped, the frame timing goes on. The markers are bounded on their own
        TraceRing r(200);
        for (int k = 0; k < 50; k++) {
            std::vector<Event> ev;
            for (int i = 0; i < 100; i++) ev.push_back(marker((Cycle)(k * 100 + i) * 10, EventType::Consume, 0));
            r.feed(update(ev, (Cycle)(k + 1) * 1000));
        }
        check(r.trace().rows.empty() && r.trace().marks.size() <= 250 && r.trace().marks.size() >= 200, "5000 markers, no rows: only the newest (capacity) are kept", std::to_string(r.trace().marks.size()));
        check(r.trace().marks.back().at == 49990 && r.firstCycle() == r.trace().marks.front().at && r.firstCycle() > 0, "the newest are kept, and the history says where it starts now");
    }
    {   // what the session could not deliver
        TraceRing r(1000);
        r.feed(update({issue(0, 0, 0, "MOV")}, 1));
        r.feed(update({issue(5000, 0, 1, "MOV")}, 5001, 4000));
        check(r.gaps().size() == 1 && r.gaps()[0].from == 1 && r.gaps()[0].to == 5000, "events the session had to drop are a GAP in the history");
        r.feed(update({issue(5002, 0, 2, "MOV")}, 5003));
        check(r.gaps().size() == 1, "(a complete update adds no gap)");
    }
    {   // wound back
        TraceRing r(1000);
        std::vector<Event> ev;
        for (int i = 0; i < 20; i++) { ev.push_back(issue((Cycle)i * 10, i % 2, (uint32_t)i, "MOV")); ev.push_back(marker((Cycle)i * 10 + 1, EventType::Consume, 0)); }
        r.feed(update(ev, 200, 5));
        r.truncateAfter(95);
        const RunTrace& t = r.trace();
        check(t.rows.size() == 10 && t.rows.back().at == 90 && t.marks.back().at <= 95 && t.endAt == 95, "winding back to a cycle drops what is later");
        check(t.instrs[0] + t.instrs[1] == 10, "...and the counts follow", std::to_string(t.instrs[0] + t.instrs[1]));
        r.feed(update({issue(100, 0, 3, "ALU")}, 101));
        check(r.trace().rows.size() == 11 && r.trace().rows.back().what == "ALU", "the run goes on from there");
    }
    {   // the session: a rewind says so, and the debugger keeps the history
        DebugRig r(kEndless);
        std::string why;
        check(r.begin(why), "setup", why);
        RunSpec spec;
        spec.maxCycles = 3000;
        spec.stopOnIdle = false;
        r.dbg.run(spec);
        check(r.waitStop(1), "ran 3000 cycles");
        const RunTrace& t = r.dbg.trace().trace();
        check(t.rows.size() > 500 && t.endAt >= 3000 && !t.marks.empty() == false, "the debugger's history has the run", std::to_string(t.rows.size()) + " rows, end " + std::to_string(t.endAt));
        r.ups.clear();
        r.ses.rewindTo(1000);
        r.disp->pumpUntil([&] { for (const SimUpdate& u : r.ups) if (u.rewound) return true; return false; }, 3000);
        bool said = false;
        for (const SimUpdate& u : r.ups) said |= u.rewound && u.rewoundTo == 1000;
        check(said, "winding back says so in the update (rewound, rewoundTo)");
        check(r.dbg.trace().trace().endAt == 1000 && (r.dbg.trace().trace().rows.empty() || r.dbg.trace().trace().rows.back().at <= 1000), "...and the history ends there", std::to_string(r.dbg.trace().trace().endAt));
        check(r.dbg.session().view() && r.dbg.session().view()->cycle == 1000, "the simulator is at that cycle");
        r.dbg.stop();
        r.disp->pumpUntil([&] { return r.dbg.trace().trace().rows.empty(); }, 3000);
        check(r.dbg.trace().trace().rows.empty(), "stopping empties the history");
    }
}

static void t_trace_links() {
    std::printf("\nTrace links (what the time line connects)\n");
    using namespace asmcore::sim;
    std::string err;
    auto ev = [](Cycle t, EventType ty, int domain, const char* what, int64_t a = 0, int64_t b = 0) { Event e; e.t = t; e.type = ty; e.domain = domain; e.what = what; e.a = a; e.b = b; return e; };
    {   // events -> markers
        TraceMarker m;
        check(markerOf(ev(5, EventType::Signal, -1, "timer.gen", 1, 2), m) && m.kind == 's' && m.domain == 1 && m.what == "timer", "a new timer generation is a start (Peri's timer)");
        check(markerOf(ev(5, EventType::Signal, -1, "main_timer.gen", 1, 2), m) && m.kind == 's' && m.domain == 0 && m.what == "main_timer", "...Main's timer");
        check(markerOf(ev(9, EventType::Signal, -1, "timer.done", 0, 1), m) && m.kind == 'd' && m.domain == 1, "a timer's done going to 1 is a done");
        check(!markerOf(ev(9, EventType::Signal, -1, "timer.done", 1, 0), m) && !markerOf(ev(9, EventType::Signal, -1, "poll.ready", 0, 1), m), "...going to 0, and signals that are no markers, are not");
        check(markerOf(ev(3, EventType::Signal, -1, "vblank_open", 0, 1), m) && m.kind == 'v' && markerOf(ev(4, EventType::Signal, -1, "vblank_open", 1, 0), m) && m.kind == 'w', "the blanking window opens and closes");
        Event pub = ev(7, EventType::Publish, 1, "", 3, 6);
        pub.pc = 12;
        check(markerOf(pub, m) && m.kind == 'p' && m.hasPc && m.pc == 12 && m.a == 3 && m.b == 6, "a publish knows its instruction");
        check(markerOf(ev(8, EventType::Consume, 0, "", 3), m) && m.kind == 'c' && !m.hasPc, "a consume does not");
        check(!markerOf(ev(1, EventType::CsrAccess, 0, "write"), m), "CSR traffic is no marker");
    }
    auto build = [&](std::vector<Event> evs, Cycle end) {
        RunTrace t;
        for (const Event& e : evs) { TraceMarker m; if (markerOf(e, m)) t.marks.push_back(m); }
        t.endAt = end;
        return t;
    };
    {   // a result: published, taken; one that is not taken yet; an overrun
        RunTrace t = build({ev(10, EventType::Publish, 1, "", 1, 2), ev(25, EventType::Consume, 0, "", 1), ev(40, EventType::Publish, 1, "", 1, 2), ev(45, EventType::Overrun, 1, "", 1)}, 100);
        const auto links = traceLinks(t);
        int results = 0, open = 0, lost = 0;
        for (const TraceLink& l : links) if (l.kind == TraceLink::Result) { results++; open += l.open; lost += l.lost; }
        check(results == 3 && open == 1 && lost == 1, "a result is a link from the publish to the take; one not taken is open; an overrun is a lost one", std::to_string(results) + "/" + std::to_string(open) + "/" + std::to_string(lost));
        check(links[0].from == 10 && links[0].to == 25 && links[0].length() == 15 && links[0].fromMark == 0 && links[0].toMark == 1, "the first goes from cycle 10 to 25 (15 cycles)");
        const TraceStats st = traceStats(t);
        check(st.published == 2 && st.taken == 1 && st.overruns == 1 && st.resultLatency.n == 1 && st.resultLatency.max == 15, "the numbers: 2 published, 1 taken, 1 overrun, latency 15");
    }
    {   // events: raised, dispatched, returned
        RunTrace t = build({ev(100, EventType::HwEvent, 0, "raise", 2), ev(130, EventType::HwEvent, 0, "dispatch", 2), ev(180, EventType::HwEvent, 0, "eret", 2), ev(200, EventType::HwEvent, 1, "raise", 1)}, 300);
        const auto links = traceLinks(t);
        bool wait = false, handler = false, openWait = false;
        for (const TraceLink& l : links) {
            if (l.kind == TraceLink::EventWait && !l.open && l.length() == 30 && l.domain == 0) wait = true;
            if (l.kind == TraceLink::EventHandler && l.length() == 50) handler = true;
            if (l.kind == TraceLink::EventWait && l.open && l.domain == 1 && l.to == 300) openWait = true;
        }
        check(wait && handler && openWait, "an event: waiting for the checkpoint (30), the handler (50); one that is not dispatched is open up to the end");
        const TraceStats st = traceStats(t);
        check(st.eventsRaised == 2 && st.eventWait.n == 1 && st.eventWait.max == 30 && st.eventHandler.max == 50, "...and its numbers");
    }
    {   // timers: started, done; restarted before done; a clear and a start in the same cycle
        RunTrace t = build({ev(10, EventType::Signal, -1, "timer.gen", 0, 1), ev(70, EventType::Signal, -1, "timer.done", 0, 1),
                            ev(100, EventType::Signal, -1, "timer.gen", 1, 2), ev(120, EventType::Signal, -1, "timer.gen", 2, 3),
                            ev(200, EventType::Signal, -1, "main_timer.gen", 0, 1), ev(200, EventType::Signal, -1, "main_timer.gen", 1, 2), ev(260, EventType::Signal, -1, "main_timer.done", 0, 1)}, 400);
        int run = 0, cancelled = 0, openT = 0;
        TraceLink mainRun;
        for (const TraceLink& l : traceLinks(t)) {
            if (l.kind != TraceLink::Timer) continue;
            if (l.lost) cancelled++; else if (l.open) openT++; else run++;
            if (l.domain == 0 && !l.lost && !l.open) mainRun = l;
        }
        check(run == 2 && cancelled == 1 && openT == 1, "a timer: start -> done; started again before done: the first is cancelled; the last start is open", std::to_string(run) + "/" + std::to_string(cancelled) + "/" + std::to_string(openT));
        check(mainRun.from == 200 && mainRun.to == 260, "a clear and a start in the same cycle are one start (60 cycles to done)");
        const TraceStats st = traceStats(t);
        check(st.timerRun[1].n == 1 && st.timerRun[1].max == 60 && st.timerRun[0].max == 60 && st.timersCancelled == 1, "...and its numbers");
    }
    {   // blanking
        RunTrace t = build({ev(300, EventType::Signal, -1, "vblank_open", 0, 1), ev(400, EventType::Signal, -1, "vblank_open", 1, 0), ev(700, EventType::Signal, -1, "vblank_open", 0, 1)}, 800);
        int closed = 0, open = 0;
        for (const TraceLink& l : traceLinks(t)) if (l.kind == TraceLink::Blanking) { if (l.open) open++; else closed++; }
        check(closed == 1 && open == 1, "the blanking window: a closed one and the one that is open now");
    }
    {   // waits for a shared resource (S7)
        Event st;
        st.t = 40; st.type = EventType::Stall; st.domain = 1; st.pc = 7; st.what = "csr"; st.a = 6;
        TraceMarker m;
        check(markerOf(st, m) && m.kind == 'z' && m.domain == 1 && m.hasPc && m.pc == 7 && m.a == 6 && m.what == "csr", "a stall is a marker: who waited, for what, how long, which instruction");
        RunTrace t = build({st, ev(90, EventType::Signal, -1, "poll.ready", 0, 1)}, 100);
        Event st2 = st; st2.t = 60; st2.domain = 0; st2.a = 4;
        TraceMarker m2; markerOf(st2, m2); t.marks.push_back(m2);
        const TraceStats ts = traceStats(t);
        check(ts.stalls[1] == 1 && ts.stallCycles[1] == 6 && ts.stalls[0] == 1 && ts.stallCycles[0] == 4, "...and the statistics add them up per sequencer");
        // a program in which both decoders fight for the CSR bus
        const std::string prog = ".csr A = 0x50\n.csr B = 0x51\n.main\nm: EXEC_CSR WRITE8 A, 1\n JMP m\n.peri\np: EXEC_CSR WRITE8 B, 1\n JMP p\n";
        SnapshotPtr sp = buildSource(prog);
        SimConfig cfg; cfg.baseParams = pinnedBase();
        cfg.params.set("csr.arbiter_policy", "main_first", err);
        cfg.params.set("latency.csr_access", "6", err);
        RunTrace rt = recordRun(sp->result, cfg, 2000);
        const TraceStats rs = traceStats(rt);
        check(rs.stalls[0] + rs.stalls[1] > 100 && rs.stallCycles[0] + rs.stallCycles[1] > 300, "a run with the arbiter on: both decoders waited, over and over", std::to_string(rs.stalls[0]) + "/" + std::to_string(rs.stalls[1]));
        SimConfig off; off.baseParams = pinnedBase();
        check(traceStats(recordRun(sp->result, off, 2000)).stalls[0] == 0, "...and without it nobody waited");
    }
    {   // a real run: the shipped example 14 has all of it
        const std::string dir = ACIDE_SAMPLE_DIR;
        auto slurp = [](const std::string& path) { std::ifstream f(path, std::ios::binary); std::stringstream ss; ss << f.rdbuf(); return ss.str(); };
        const std::string d = dir + "/14_main_peri_sim/";
        const std::string src = slurp(d + "main_peri.asm");
        if (!src.empty()) {
            auto fs = std::make_shared<MemoryFileSystem>();
            fs->write("/p/p.acproj", "name = p\nsource = main_peri.asm\ninclude_dir = common\n");
            fs->write("/p/main_peri.asm", src);
            fs->write("/p/common/defs.inc", slurp(dir + "/common/defs.inc"));
            Workspace ws(fs);
            std::vector<std::string> errs;
            ws.openProject("/p/p.acproj", errs);
            auto lang = asmcore::lang::Language::defaults();
            SnapshotPtr prog = buildNow(ws.snapshot(), lang);
            SimConfig cfg;                                                       // (the hardware's EEPROM fetch: few instructions in a million cycles)
            cfg.env = slurp(d + "main_peri_env.cfg");
            RunTrace t = recordRun(prog->result, cfg, 1000000);                      // (past the second blanking window: frames of 450,000 cycles)
            const TraceStats st = traceStats(t);
            check(st.published >= 1 && st.taken >= 1 && st.resultLatency.n >= 1, "example 14: Peri publishes, Main takes (with a latency)", std::to_string(st.published) + "/" + std::to_string(st.taken));
            check(st.timersStarted >= 2 && st.timersDone >= 1 && st.timerRun[1].n >= 1, "...Peri's timer runs and finishes", std::to_string(st.timersStarted) + "/" + std::to_string(st.timersDone));
            check(st.busTransfers >= 1, "...the I2C read is a bus transfer");
            int blanking = 0;
            for (const TraceLink& l : traceLinks(t)) blanking += l.kind == TraceLink::Blanking;
            check(blanking >= 2, "...the blanking window opens and closes (the commit waits for it)", std::to_string(blanking));
            std::printf("        example 14 in 1000000 cycles: %llu published, %llu taken, latency avg %.0f max %llu; Peri timer avg %.0f; %llu bus transfers\n", (unsigned long long)st.published, (unsigned long long)st.taken, st.resultLatency.avg(), (unsigned long long)st.resultLatency.max, st.timerRun[1].avg(), (unsigned long long)st.busTransfers);
        }
    }
}

// Edge auto-detection P4 (docs/EDGE_SENSORS.md 10.19): from a scan of a newly plugged-in adapter to the changes of the hardware description.
static void t_edge_plan() {
    std::printf("\nedge plan\n");
    using namespace asmcore;
    using namespace adapters;
    Hardware hw;
    std::vector<std::string> errs;
    check(parseHardware("[hardware]\nname = t\n[sensor MPU6050]\ntype = gyroscope\naddr = 0x68\nid = 0x75:0x68\n"
                        "[device mpu6050]\naddr = 0x68\nindex = 0\nkind = virtual\nsensor = MPU6050\n"
                        "[device other]\naddr = 0x69\nindex = 3\n"
                        "[connection ch347_sn1]\ntype = ch347\n", hw, errs), "the project's description parses", errs.empty() ? "" : errs[0]);
    Hardware libHw;
    parseHardware("[hardware]\nname = lib\n[sensor MPU6050]\ntype = gyroscope\naddr = 0x68\nid = 0x75:0x68\n[sensor HDC1080]\ntype = humidity\naddr = 0x40\nid = 0xFE:0x54\n", libHw, errs);
    const std::vector<HwSensor> library = libHw.sensors;

    // the probes: the project's definitions, then the library's it does not define
    const std::vector<ScanProbe> probes = edgeProbes(hw, library);
    check(probes.size() == 2 && probes[0].sensor == "MPU6050" && probes[1].sensor == "HDC1080" && probes[1].reg == 0xFE && probes[1].value == 0x54,
          "edgeProbes: the project's MPU6050, the library's HDC1080 (not the library's MPU6050 again)", std::to_string(probes.size()));

    AdapterInfo ad;
    ad.id = AdapterId{"ch347", "SN1", 0};
    ad.label = "CH347 SN1";
    std::vector<ScanHit> hits(4);
    hits[0].addr = 0x40; hits[0].matches = {"HDC1080"};
    hits[1].addr = 0x48; hits[1].bytes = {0x12, 0x34};
    hits[2].addr = 0x50; hits[2].matches = {"GHOST"};
    hits[3].addr = 0x68; hits[3].matches = {"MPU6050"};
    const EdgePlan plan = planEdge(hw, ad, hits, library);

    // the connection
    check(plan.connection.name == "ch347_sn1_2" && plan.connection.type == "ch347" && plan.connection.speed == 100 &&
          plan.connection.description.find("CH347 SN1") != std::string::npos,
          "the connection: named after type + serial (_2: ch347_sn1 is taken), the type's 100 kHz", plan.connection.name + " " + std::to_string(plan.connection.speed));
    {
        AdapterInfo noSerial;
        noSerial.id = AdapterId{"ch347", "", 2};
        const EdgePlan p2 = planEdge(Hardware(), noSerial, {}, {});
        AdapterInfo unknownType;
        unknownType.id = AdapterId{"nosuch", "A-1", 0};
        const EdgePlan p3 = planEdge(Hardware(), unknownType, {}, {});
        check(p2.connection.name == "ch347_2" && p3.connection.name == "nosuch_a_1" && p3.connection.speed == 100 && p2.empty(),
              "no serial: named by index; the name is a valid identifier; an unknown type gets 100 kHz; no hits: an empty plan", p2.connection.name + " " + p3.connection.name);
    }
    // the devices
    check(plan.devices.size() == 2, "two devices: HDC1080 and MPU6050", std::to_string(plan.devices.size()));
    if (plan.devices.size() == 2) {
        const EdgePlan::Device& h = plan.devices[0];
        const EdgePlan::Device& m = plan.devices[1];
        check(h.device.name == "hdc1080" && h.device.sensor == "HDC1080" && h.device.kind == "virtual" && h.device.simulated && h.device.index == 1 &&
              h.device.addr == 0x40 && h.realAddr == 0x40 && h.fromLibrary && h.note.empty() && h.include,
              "HDC1080: lower-case name, kind virtual, DeviceMap 1 (0 is taken), at its real address, from the library", h.device.name + " idx " + std::to_string(h.device.index));
        check(h.source.device == "hdc1080" && h.source.source == "live" && h.source.connection == "ch347_sn1_2" && h.source.addr == -1,
              "its data source: live over the new connection, no addr= (simulated where it answers)");
        check(m.device.name == "mpu6050_2" && m.device.index == 2 && m.device.addr == 0x6A && m.realAddr == 0x68 && !m.fromLibrary &&
              m.source.addr == 0x68 && m.note.find("simulated at 0x6A") == 0 && m.note.find("mpu6050") != std::string::npos,
              "MPU6050: mpu6050 is taken -> mpu6050_2; next free DeviceMap entry 2; 0x68 and 0x69 are simulated already -> 0x6A, addr= keeps 0x68",
              m.device.name + " idx " + std::to_string(m.device.index) + " addr " + std::to_string(m.device.addr) + " note " + m.note);
    }
    check(plan.unknown.size() == 1 && plan.unknown[0].addr == 0x48 && plan.unknown[0].bytes == std::vector<uint8_t>{0x12, 0x34},
          "an address without a known identity is only listed, with its bytes");
    check(plan.skipped.size() == 1 && plan.skipped[0].addr == 0x50 && plan.skipped[0].sensor == "GHOST" && plan.skipped[0].why.find("no definition") == 0,
          "a matched sensor without a definition is skipped, with why");
    {   // the DeviceMap is full
        Hardware full = hw;
        for (int i = 0; i <= 7; i++) {
            if (i == 0 || i == 3) continue;
            HwDevice d;
            d.name = "d" + std::to_string(i);
            d.addr = 0x10 + i;
            d.index = i;
            full.devices.push_back(d);
        }
        const EdgePlan pf = planEdge(full, ad, hits, library);
        check(pf.devices.empty() && pf.skipped.size() == 3 && pf.skipped[0].sensor == "HDC1080" && pf.skipped[0].why.find("no free entry") != std::string::npos &&
              pf.unknown.size() == 1, "no free DeviceMap entry: the matched devices are skipped, with why", pf.skipped.empty() ? "" : pf.skipped[0].why);
    }
    {   // a not-simulated device does not hold its address on the simulated bus
        Hardware ns = hw;
        for (HwDevice& d : ns.devices) if (d.name == "mpu6050") d.simulated = false;
        for (HwDevice& d : ns.devices) if (d.name == "other") d.addr = 0x20;
        const EdgePlan pn = planEdge(ns, ad, {hits[3]}, library);
        check(pn.devices.size() == 1 && pn.devices[0].device.addr == 0x68 && pn.devices[0].source.addr == -1 && pn.devices[0].note.empty(),
              "only simulated devices hold an address: the new one is simulated at the real address");
    }

    // edgePick / edgeAdapterUsed
    const AdapterPick pk = edgePick(ad);
    AdapterInfo byIndex;
    byIndex.id = AdapterId{"ch347", "", 2};
    check(pk.serial == "SN1" && pk.index == 0 && edgePick(byIndex).serial.empty() && edgePick(byIndex).index == 2, "edgePick: the serial number, or the index without one");
    AdapterInfo other = ad;
    other.id.index = 1;
    other.id.serial = "SN9";
    check(edgeAdapterUsed(hw, ad, [](const std::string& c) { return c == "ch347_sn1" ? AdapterPick(0, "SN1") : AdapterPick(); }) &&
          !edgeAdapterUsed(hw, other, [](const std::string&) { return AdapterPick(0, "SN1"); }) &&
          !edgeAdapterUsed(hw, other, nullptr) && edgeAdapterUsed(hw, ad, nullptr),
          "edgeAdapterUsed: a connection whose local pick is that adapter (by serial; by index when no pick is set)");
    AdapterInfo ft = ad;
    ft.id.type = "ft260";
    check(!edgeAdapterUsed(hw, ft, [](const std::string&) { return AdapterPick(0, "SN1"); }), "...never an adapter of another type");

    // apply
    {
        Hardware h = hw;
        std::vector<std::string> msgs;
        std::string err;
        check(applyEdgePlan(h, plan, msgs, err) && err.empty(), "the plan applies", err);
        check(h.connections.size() == 2 && h.connections[1].name == "ch347_sn1_2" && h.devices.size() == 4 && h.dataSources.size() == 2 &&
              h.findSensor("HDC1080") && h.sensors.size() == 2, "a connection, two devices, two data sources and the library's HDC1080 are added");
        check(msgs.size() == 4 && msgs[0].find("connection ch347_sn1_2 (ch347, 100 kHz)") == 0 && msgs[1].find("sensor definition HDC1080") == 0 &&
              msgs[2].find("device hdc1080") == 0 && msgs[3].find("device mpu6050_2") == 0 && msgs[3].find("real address 0x68") != std::string::npos,
              "one message per change", msgs.empty() ? "" : msgs.back());
        const std::string text = serializeHardware(h);
        Hardware back;
        std::vector<std::string> e2;
        check(parseHardware(text, back, e2) && serializeHardware(back) == text && back.connections.size() == 2 && back.connections[1].type == "ch347" &&
              back.devices.size() == 4 && back.dataSources.size() == 2 && back.dataSources[1].device == "mpu6050_2" && back.dataSources[1].source == "live" &&
              back.dataSources[1].connection == "ch347_sn1_2" && back.dataSources[1].addr == 0x68 && back.dataSources[0].addr == -1 &&
              text.find("[connection ch347_sn1_2]") != std::string::npos && text.find("[datasource]") != std::string::npos && text.find("[device mpu6050_2]") != std::string::npos,
              "written out and read back: [connection], the devices and [datasource] (with addr=) survive", e2.empty() ? "" : e2[0]);
        int errors = 0;
        for (const HwProblem& p : validateHardware(back)) errors += p.error;
        check(errors == 0, "the result passes validateHardware");
        // planned again from the same scan: new names again, never a change of what is there
        const EdgePlan again = planEdge(h, ad, hits, library);
        check(again.connection.name == "ch347_sn1_3" && again.devices.size() == 2 && again.devices[0].device.name == "hdc1080_2" && again.devices[1].device.name == "mpu6050_3" &&
              !again.devices[0].fromLibrary, "a second plan: new names (_2, _3); the HDC1080 definition is now the project's", again.connection.name);
    }
    {   // left out by the person
        EdgePlan p = plan;
        p.devices[0].include = false;
        Hardware h = hw;
        std::vector<std::string> msgs;
        std::string err;
        check(applyEdgePlan(h, p, msgs, err) && h.devices.size() == 3 && h.devices[2].name == "mpu6050_2" && !h.findSensor("HDC1080") && msgs.size() == 2,
              "a device left out is not added, nor its library definition", err);
        p.devices[1].include = false;
        Hardware h2 = hw;
        msgs.clear();
        err.clear();
        check(!applyEdgePlan(h2, p, msgs, err) && err == "nothing to add" && serializeHardware(h2) == serializeHardware(hw) && msgs.empty(),
              "nothing included: \"nothing to add\", the description unchanged");
    }
    {   // the result does not pass validateHardware: nothing changes
        EdgePlan p = plan;
        p.connection.speed = 300;
        Hardware h = hw;
        std::vector<std::string> msgs{"before"};
        std::string err;
        check(!applyEdgePlan(h, p, msgs, err) && err.find("connection ch347_sn1_2") == 0 && serializeHardware(h) == serializeHardware(hw) &&
              msgs == std::vector<std::string>{"before"}, "an invalid result is refused with validateHardware's error; the description and messages are unchanged", err);
    }
}

// The scan in the background: EdgeScan runs scanConnection on a thread; progress and the result come on the owner's thread.
static void t_edge_scan() {
    std::printf("\nedge scan\n");
    using namespace asmcore;
    Hardware hw;
    std::vector<std::string> errs;
    parseHardware("[hardware]\nname = t\n[sensor MPU6050]\naddr = 0x68\nid = 0x75:0x68\n[connection bench]\ntype = ch347\n", hw, errs);
    const std::vector<ScanProbe> probes = edgeProbes(hw, {});
    std::shared_ptr<FakeLink> fake;
    std::atomic<bool> release{true};
    setLinkMakerForTests([&](const HwConnection&, int) {
        while (!release.load()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        fake = std::make_shared<FakeLink>("CH347 #0", true);
        fake->regs[0x48][0x00] = 0x12;
        fake->regs[0x68][0x75] = 0x68;
        return fake;
    });
    auto disp = std::make_shared<QueueDispatcher>();
    {
        EdgeScan scan(disp);
        std::vector<int> prog;
        int doneCount = 0;
        std::string doneErr = "unset";
        std::vector<ScanHit> got;
        check(scan.start(hw.connections[0], 0, probes, [&](int a) { prog.push_back(a); },
                         [&](const std::string& e, const std::vector<ScanHit>& h) { doneCount++; doneErr = e; got = h; }) && scan.running(),
              "a scan starts");
        check(!scan.start(hw.connections[0], 0, probes, nullptr, nullptr), "a second one does not start while it runs");
        check(disp->pumpUntil([&] { return doneCount > 0; }, 10000) && doneCount == 1 && doneErr.empty() && !scan.running(), "done comes on the owner's thread", doneErr);
        disp->runPending();
        check(got.size() == 2 && got[0].addr == 0x48 && got[0].matches.empty() && got[1].addr == 0x68 && got[1].matches == std::vector<std::string>{"MPU6050"},
              "it found the unknown device and the MPU6050 by its identity");
        check(prog.size() == 0x77 - 0x08 + 1 && prog.front() == 0x08 && prog.back() == 0x77, "progress for each address, in order", std::to_string(prog.size()));
        // cancelled before the first address: done still comes, with nothing found
        release = false;
        doneCount = 0;
        got.clear();
        prog.clear();
        check(scan.start(hw.connections[0], 0, probes, [&](int a) { prog.push_back(a); },
                         [&](const std::string& e, const std::vector<ScanHit>& h) { doneCount++; doneErr = e; got = h; }), "after it, a new scan starts");
        scan.cancel();
        release = true;
        const bool pumped = disp->pumpUntil([&] { return doneCount > 0; }, 10000);
        bool at48 = false;
        for (const ScanHit& h : got) at48 |= h.addr == 0x48;
        check(pumped && doneCount == 1 && doneErr.empty() && !at48 && prog.size() <= 1 && !scan.running(),
              "cancel(): the address loop stops at the next address (0x48 is never reached); done still comes, with what was found",
              doneErr + " | hits " + std::to_string(got.size()) + " | progress " + std::to_string(prog.size()));
        // (scanConnection still reads each probe's identity at the sensor's own address after the loop stops: the MPU6050 at 0x68 may be in it)
        check(got.size() <= 1 && (got.empty() || (got[0].addr == 0x68 && got[0].matches == std::vector<std::string>{"MPU6050"})),
              "...at most the identity read at the sensor's default address");
        // a link that does not open: done says why
        setLinkMakerForTests([&](const HwConnection&, int) { fake = std::make_shared<FakeLink>("CH347 #0", true); fake->failOpen = true; return fake; });
        doneCount = 0;
        scan.start(hw.connections[0], 0, probes, nullptr, [&](const std::string& e, const std::vector<ScanHit>& h) { doneCount++; doneErr = e; got = h; });
        check(disp->pumpUntil([&] { return doneCount > 0; }, 10000) && !doneErr.empty() && got.empty(), "an adapter that does not open: done says why", doneErr);
    }
    {   // destroyed while scanning: it stops, waits, and delivers nothing
        setLinkMakerForTests([&](const HwConnection&, int) {
            fake = std::make_shared<FakeLink>("CH347 #0", true);
            fake->regs[0x68][0x75] = 0x68;
            return fake;
        });
        int called = 0;
        {
            EdgeScan scan(disp);
            scan.start(hw.connections[0], 0, probes, [&](int) { called++; }, [&](const std::string&, const std::vector<ScanHit>&) { called++; });
        }
        disp->runPending();
        check(called == 0, "destroyed: the thread is stopped and joined; no progress or result is delivered afterwards");
    }
    setLinkMakerForTests(nullptr);
}

// P5 (AssemblyCoreIDE/docs/IDE_PLAN.md "P5 real-hardware checklist"): the software half of V-2, V-3 and V-11 with adapters on a bus of their
// own. PortProvider stands in for a vendor family: every plugged adapter has its index, its serial number (none: CH341) and a bus; a link
// finds its adapter when it opens, the way the library's provider does (by serial number when the id has one, otherwise by index), and
// fails once that adapter is pulled out -- also when it is plugged in again (a new USB handle is needed).
namespace {
class PortProvider : public adapters::IAdapterProvider {
public:
    struct Port {
        int index = 0;
        std::string serial;
        int gen = 0;                                       // which plug-in this is (a link opened on an earlier one is dead)
        std::shared_ptr<FakeLink> bus;
    };
    PortProvider(std::string type, std::string title, bool nack) : type_(std::move(type)), title_(std::move(title)), nack_(nack) {}
    std::string type() const override { return type_; }
    std::string unavailable() const override { return std::string(); }
    bool list(std::vector<adapters::AdapterInfo>& out, std::string&) override {
        std::lock_guard<std::mutex> g(m_);
        out.clear();
        for (const Port& p : ports) {
            adapters::AdapterInfo a;
            a.id = adapters::AdapterId{type_, p.serial, p.index};
            a.label = title_ + (p.serial.empty() ? " #" + std::to_string(p.index) : " " + p.serial);
            a.reportsNack = nack_;
            out.push_back(a);
        }
        return true;
    }
    std::unique_ptr<I2cLink> makeLink(const adapters::AdapterId& id, int) override;
    void plug(int index, const std::string& serial, std::shared_ptr<FakeLink> bus) {
        std::lock_guard<std::mutex> g(m_);
        Port p;
        p.index = index;
        p.serial = serial;
        p.gen = ++gens_;
        p.bus = bus;
        std::string e;
        bus->open(e);
        ports.push_back(p);
    }
    void pullIndex(int index) {
        std::lock_guard<std::mutex> g(m_);
        ports.erase(std::remove_if(ports.begin(), ports.end(), [&](const Port& p) { return p.index == index; }), ports.end());
    }
    void pullSerial(const std::string& serial) {
        std::lock_guard<std::mutex> g(m_);
        ports.erase(std::remove_if(ports.begin(), ports.end(), [&](const Port& p) { return p.serial == serial; }), ports.end());
    }
    // the plug-in an id finds now (0: none), and its bus
    int find(const adapters::AdapterId& id, std::shared_ptr<FakeLink>* bus = nullptr) {
        std::lock_guard<std::mutex> g(m_);
        for (const Port& p : ports)
            if (id.serial.empty() ? p.index == id.index : p.serial == id.serial) {
                if (bus) *bus = p.bus;
                return p.gen;
            }
        return 0;
    }
    std::shared_ptr<FakeLink> busOf(int gen) {
        std::lock_guard<std::mutex> g(m_);
        for (const Port& p : ports) if (p.gen == gen) return p.bus;
        return nullptr;
    }
    const std::string& title() const { return title_; }
    bool nack() const { return nack_; }
    std::vector<Port> ports;
    int made = 0;
private:
    std::mutex m_;
    std::string type_, title_;
    bool nack_;
    int gens_ = 0;
};
class PortLink : public I2cLink {
public:
    PortLink(PortProvider* p, adapters::AdapterId id) : p_(p), id_(std::move(id)) {}
    bool open(std::string& error) override {
        gen_ = p_->find(id_);
        if (!gen_) { error = "no " + p_->title() + " " + (id_.serial.empty() ? "#" + std::to_string(id_.index) : id_.serial) + " is plugged in"; return false; }
        return true;
    }
    void close() override { gen_ = 0; }
    bool isOpen() const override { return gen_ != 0; }
    bool setSpeed(int) override { return true; }
    bool xfer(int addr7, const std::vector<uint8_t>& wr, int rdLen, std::vector<uint8_t>& rd, bool& ack, std::string& error) override {
        std::shared_ptr<FakeLink> bus = gen_ ? p_->busOf(gen_) : nullptr;
        if (!bus) { error = label() + " is gone (unplugged?)"; return false; }
        const bool ok = bus->xfer(addr7, wr, rdLen, rd, ack, error);
        if (!p_->nack()) ack = true;                       // a CH341 cannot see a NACK: nothing there reads 0xFF
        return ok;
    }
    std::string label() const override { return p_->title() + (id_.serial.empty() ? " #" + std::to_string(id_.index) : " " + id_.serial); }
    bool reportsNack() const override { return p_->nack(); }
private:
    PortProvider* p_;
    adapters::AdapterId id_;
    int gen_ = 0;
};
std::unique_ptr<I2cLink> PortProvider::makeLink(const adapters::AdapterId& id, int) {
    if (id.type != type_) return nullptr;
    made++;
    return std::unique_ptr<I2cLink>(new PortLink(this, id));
}
std::shared_ptr<FakeLink> mpuBus() {                       // an MPU6050 at 0x68: WHO_AM_I 0x68, gyro X 40 counts
    auto b = std::make_shared<FakeLink>("bus", true);
    b->regs[0x68][0x75] = 0x68;
    b->regs[0x68][0x43] = 0x00;
    b->regs[0x68][0x44] = 0x28;
    return b;
}
std::shared_ptr<FakeLink> otherBus() {                     // something at 0x48 only
    auto b = std::make_shared<FakeLink>("bus", true);
    b->regs[0x48][0x00] = 0x12;
    return b;
}
}  // namespace

static void t_edge_p5() {
    std::printf("\nedge P5 (software half of the real-hardware checklist)\n");
    using namespace asmcore;
    using namespace adapters;
    setLinkMakerForTests(nullptr);                                     // the links come from the registry, as in the IDE
    LinkRegistry& ide = LinkRegistry::instance();
    auto p347 = std::make_shared<PortProvider>("ch347", "CH347", true);
    auto p341 = std::make_shared<PortProvider>("ch341", "CH341", false);
    std::shared_ptr<IAdapterProvider> old347 = ide.add(p347), old341 = ide.add(p341);
    LinkRegistry reg;
    reg.add(p347);
    reg.add(p341);
    auto disp = std::make_shared<QueueDispatcher>();
    auto hp = std::make_shared<ManualHotplug>();
    LeaseBook& book = LeaseBook::instance();
    Hardware hw;
    std::vector<std::string> errs;
    parseHardware("[hardware]\nname = t\n[sensor MPU6050]\ntype = gyroscope\naddr = 0x68\nid = 0x75:0x68\n[sensor HDC1080]\ntype = humidity\naddr = 0x40\nid = 0xFE:0x54\n"
                  "[device imu]\naddr = 0x68\nindex = 0\n[connection bench]\ntype = ch347\n[connection cheap]\ntype = ch341\n[datasource]\nimu = live bench\n", hw, errs);
    const std::vector<ScanProbe> probes = scanProbesOf(hw);
    auto seen = [](const std::vector<ScanHit>& hits) {
        std::string s;
        for (const ScanHit& h : hits) s += std::to_string(h.addr) + (h.matches.empty() ? "" : "=" + h.matches[0]) + " ";
        return s;
    };
    {
        AdapterWatch w(reg, disp, hp, book);
        std::vector<std::string> ev;
        w.arrived.connect([&](const AdapterInfo& x) { ev.push_back("+" + x.id.key() + "@" + std::to_string(x.id.index)); });
        w.removed.connect([&](const AdapterInfo& x) { ev.push_back("-" + x.id.key()); });
        auto fire = [&] { hp->fire(); disp->runPending(); };
        std::string why;
        w.start(why);

        // V-2, an adapter with a serial number: the connection bound to it finds it in any port
        p347->plug(0, "SN1", mpuBus());
        fire();
        const AdapterPick bound(0, "SN1");
        std::vector<ScanHit> hits;
        std::string err = scanConnection(hw.connections[0], bound, probes, hits);
        check(err.empty() && hits.size() == 1 && hits[0].addr == 0x68 && hits[0].matches == std::vector<std::string>{"MPU6050"}, "V-2: SN1 in port 0: its bus is scanned", err + " | " + seen(hits));
        p347->pullSerial("SN1");
        fire();
        check(ev == std::vector<std::string>({"+ch347:SN1@0", "-ch347:SN1"}) && !w.find(AdapterId{"ch347", "SN1", 0}), "V-2: pulled out: removed from the list");
        p347->plug(0, "SN2", otherBus());                              // another adapter takes port 0, SN1 goes into port 1
        p347->plug(1, "SN1", mpuBus());
        fire();
        const AdapterStatus* st = w.find(AdapterId{"ch347", "SN1", 0});
        check(ev.size() == 4 && ev[2] == "+ch347:SN2@0" && ev[3] == "+ch347:SN1@1" && st && st->info.id.index == 1 && st->state == AdapterState::Free,
              "V-2: plugged into another port (index 1, SN2 now has index 0): the list finds SN1 by its serial number at index 1");
        err = scanConnection(hw.connections[0], bound, probes, hits);
        check(err.empty() && hits.size() == 1 && hits[0].addr == 0x68 && hits[0].matches == std::vector<std::string>{"MPU6050"},
              "V-2: the connection bound to SN1 (stored index 0) still reaches SN1's bus, not SN2's at index 0", err + " | " + seen(hits));
        AdapterInfo sn1 = st ? st->info : AdapterInfo(), sn2;
        sn2.id = AdapterId{"ch347", "SN2", 0};
        auto pick = [&](const std::string& c) { return c == "bench" ? bound : AdapterPick(); };
        check(edgeAdapterUsed(hw, sn1, pick) && !edgeAdapterUsed(hw, sn2, pick),
              "V-2: re-plugged in another port it is still the project's (nothing is offered); SN2 in its old port is a new adapter");
        {   // the relay of a debug session binds by serial number: a pull-out reported with the new index marks it
            std::shared_ptr<LiveRelay> relay = LiveRelay::fromHardware(hw, pick);
            check(relay && relay->adapterRemoved(AdapterId{"ch347", "SN2", 0}).empty() && relay->adapterRemoved(AdapterId{"ch347", "SN1", 7}) == std::vector<std::string>({"bench"}),
                  "V-2: SN2 pulled out from SN1's old port marks nothing; SN1 pulled out from any port marks bench");
        }

        // V-2, an adapter without a serial number (CH341): it goes by index
        ev.clear();
        p341->plug(0, "", mpuBus());
        fire();
        LeaseBook::LeasePtr dbg = book.take(AdapterId{"ch341", "", 0}, "debug", "CH341 #0");
        disp->runPending();
        p341->pullIndex(0);
        fire();
        st = w.find(AdapterId{"ch341", "", 0});
        check(st && st->state == AdapterState::Unplugged, "V-2: a CH341 in use pulled out: unplugged");
        p341->plug(1, "", mpuBus());                                    // back, in another port
        fire();
        const AdapterStatus* at1 = w.find(AdapterId{"ch341", "", 1});
        st = w.find(AdapterId{"ch341", "", 0});
        check(st && st->state == AdapterState::Unplugged && at1 && at1->state == AdapterState::Free && ev.back() == "+ch341:#1@1",
              "V-2: a CH341 in another port is another adapter (index 1, free); #0 stays pulled out");
        err = scanConnection(hw.connections[1], AdapterPick(0), probes, hits);
        check(err == "no CH341 #0 is plugged in", "V-2: the connection set to index 0 does not find it in another port, and says so", err);
        err = scanConnection(hw.connections[1], AdapterPick(1), probes, hits);
        check(err.empty() && hits.size() == 1 && hits[0].addr == 0x68, "V-2: ...set to index 1 it does", err);
        {
            Hardware h2 = hw;
            h2.connections[0].type = "ch341";
            std::shared_ptr<LiveRelay> relay = LiveRelay::fromHardware(h2, [](const std::string&) { return AdapterPick(0); });
            check(relay && relay->adapterRemoved(AdapterId{"ch341", "", 1}).empty() && relay->adapterRemoved(AdapterId{"ch341", "", 0}).size() == 1,
                  "V-2: by index: pulling out #1 does not mark a connection on #0");
        }
        p341->pullIndex(1);
        p341->plug(0, "", mpuBus());                                    // back in its own port
        fire();
        st = w.find(AdapterId{"ch341", "", 0});
        check(st && st->state == AdapterState::InUse && !w.find(AdapterId{"ch341", "", 1}), "V-2: a CH341 back in its own port is the same adapter again (in use)");
        dbg.reset();
        disp->runPending();

        // V-11: a CH341 cannot see a NACK; the scan goes by what the registers read and the plan is made from that
        {
            auto bus = std::make_shared<FakeLink>("bus", true);
            bus->regs[0x50][0x00] = 0x12;                              // something without a known identity
            bus->regs[0x50][0x01] = 0x34;
            bus->regs[0x68][0x75] = 0x68;                              // an MPU6050 (0x00 / 0x01 read 0)
            bus->regs[0x77][0x00] = 0xFF;                              // reads 0xFF at 0x00 / 0x01 and has no known identity: cannot be told from nothing
            bus->regs[0x77][0x01] = 0xFF;
            p341->pullIndex(0);
            p341->plug(0, "", bus);
            fire();
            const size_t before = bus->log.size();
            err = scanConnection(hw.connections[1], AdapterPick(0), probes, hits);
            bool writes = false, twoBytes = true;
            for (size_t i = before; i < bus->log.size(); i++) {
                writes |= bus->log[i].compare(0, 2, "W ") == 0;
                if (bus->log[i].find(" 00 /") != std::string::npos) twoBytes &= bus->log[i].find("/2") != std::string::npos;
            }
            check(err.empty() && hits.size() == 2 && hits[0].addr == 0x50 && !hits[0].byAck && hits[0].bytes == std::vector<uint8_t>({0x12, 0x34}) &&
                  hits[1].addr == 0x68 && hits[1].matches == std::vector<std::string>{"MPU6050"} && !writes && twoBytes,
                  "V-11: no NACK: an address counts when registers 0x00..0x01 do not both read 0xFF (2 bytes read, nothing written); 0x77 (reads FF FF) and the absent HDC1080 (0x40) are not found",
                  err + " | " + seen(hits));
            const AdapterStatus* ch = w.find(AdapterId{"ch341", "", 0});
            check(ch && !ch->info.reportsNack, "V-11: the adapter list says this adapter cannot see a NACK");
            const EdgePlan plan = planEdge(Hardware(), ch ? ch->info : AdapterInfo(), hits, hw.sensors);
            check(plan.connection.type == "ch341" && plan.connection.name == "ch341_0" && plan.devices.size() == 1 && plan.devices[0].realAddr == 0x68 &&
                  plan.devices[0].device.sensor == "MPU6050" && plan.unknown.size() == 1 && plan.unknown[0].addr == 0x50 &&
                  plan.unknown[0].bytes == std::vector<uint8_t>({0x12, 0x34}), "V-11: the plan: MPU6050 added, 0x50 listed with what it reads (12 34)");
            std::vector<std::string> msgs;
            Hardware h;
            check(applyEdgePlan(h, plan, msgs, err) && h.connections.size() == 1 && h.connections[0].type == "ch341" && h.connections[0].speed == 100,
                  "V-11: it applies: a CH341 connection at 100 kHz", err);
            p341->pullIndex(0);
            fire();
        }
        w.stop();
    }

    // V-2 / V-3 in a debug session: SN1 pulled out while the simulation uses it, plugged back in, and the next session
    {
        const char* text = "[hardware]\nname = t\n[device imu]\naddr = 0x68\nindex = 0\nkind = virtual\nfield gx = 0x43 s16be scale=0.5 unit=dps\ngen gx = fixed value=7\n"
                           "[connection bench]\ntype = ch347\n[datasource]\nimu = live bench\n";
        Hardware dh;
        parseHardware(text, dh, errs);
        DebugRig r(".devmap 0, I2C, 0x68, DEV_IMU\n.main\nh: JMP h\n.peri\n EXEC_XFER WRITE dev=DEV_IMU, addr=0x6B, addrlen=1, data=0x00\n"
                   "l: EXEC_XFER READ dev=DEV_IMU, len=2, ptr=0, ext=[0x43]\n JMP l\n",
                   "hardware = b.achw\nenvironment = b.env.cfg\n");
        r.fs->write("/p/b.achw", text);
        r.fs->write("/p/b.env.cfg", generateEnv(dh));
        AdapterWatch w(reg, r.disp, hp, book);
        std::string why;
        w.start(why);
        r.dbg.setAdapterWatch(&w);
        std::vector<std::string> unplugged;
        r.dbg.liveUnplugged.connect([&](const std::string& c, const std::string& l) { unplugged.push_back(c + "|" + l); });
        r.dbg.setLivePick("bench", AdapterPick(0, "SN1"));             // bound to SN1 when it had index 0; SN1 is now in port 1
        std::shared_ptr<FakeLink> bus;
        p347->find(AdapterId{"ch347", "SN1", 0}, &bus);
        if (bus) bus->log.clear();
        RunSpec spec;
        spec.maxCycles = 30000;
        spec.stopOnIdle = false;
        auto lastDevice = [&]() -> const asmcore::sim::DeviceStatus* {
            for (size_t i = r.ups.size(); i-- > 0;) if (r.ups[i].view && r.ups[i].view->devices.size() == 1) return &r.ups[i].view->devices[0];
            return nullptr;
        };
        check(bus && r.begin(why) && r.dbg.liveRelay() && r.dbg.liveRelay()->connections()[0]->link->label() == "CH347 SN1",
              "V-2: debugging: the connection bound to SN1 opens it in its new port", why);
        size_t n = r.stops.size();
        r.dbg.run(spec);
        r.waitStop(n + 1, 10000);
        const asmcore::sim::DeviceStatus* d = lastDevice();
        check(bus && bus->log.size() >= 2 && bus->log[0] == "W 68 6B 00" && d && d->kind == "live" && d->source == "CH347 SN1" && d->fields.size() == 1 && d->fields[0].value == 20,
              "V-2: Peri's transactions reach SN1's bus; the card's source is the adapter (a real device)", d ? d->source : "");
        // V-3: pulled out while the simulation uses it
        p347->pullSerial("SN1");
        hp->fire();
        r.disp->runPending();
        check(unplugged == std::vector<std::string>({"bench|CH347 SN1"}) && r.dbg.liveRelay()->connections()[0]->unplugged,
              "V-3: pulled out while debugging: liveUnplugged names the connection and the adapter (the IDE logs it)");
        const size_t sent = bus->log.size();
        n = r.stops.size();
        r.ups.clear();
        r.dbg.run(spec);
        r.waitStop(n + 1, 10000);
        d = lastDevice();
        check(!r.reasons.empty() && r.reasons.back() == asmcore::sim::StopReason::DeviceLink && bus->log.size() == sent,
              "V-3: its next transaction fails like any USB failure: the run stops (DeviceLink, the IDE then asks as in 10.6.1)");
        check(d && d->source == "CH347 SN1 (unplugged)", "V-3: the card's source says it was pulled out (the ISA Top paints it red)", d ? d->source : "");
        // plugged back in (port 2): not taken back in this session
        p347->plug(2, "SN1", bus);
        hp->fire();
        r.disp->runPending();
        n = r.stops.size();
        r.ups.clear();
        r.dbg.run(spec);
        r.waitStop(n + 1, 10000);
        d = lastDevice();
        check(unplugged.size() == 1 && r.dbg.liveRelay()->connections()[0]->unplugged && bus->log.size() == sent && d && d->source == "CH347 SN1 (unplugged)" &&
              !r.reasons.empty() && r.reasons.back() == asmcore::sim::StopReason::DeviceLink,
              "V-3: plugged back in: this session does not take it back (still unplugged, the sensor is not reached)", d ? d->source : "");
        // the next debug session uses it again, in its new port (a link of its own: the pulled-out one is never reused)
        r.dbg.stop();                                                   // and start again at once, as Apply / the Frontend switch do: the old
        r.disp->runPending();                                           // simulator may still hold the dead link
        r.loadedCount = 0;
        r.ups.clear();
        check(r.begin(why) && r.dbg.liveRelay() && !r.dbg.liveRelay()->connections()[0]->unplugged, "V-2: the next debug session opens SN1 again (port 2)", why);
        n = r.stops.size();
        r.dbg.run(spec);
        r.waitStop(n + 1, 10000);
        d = lastDevice();
        check(bus->log.size() > sent && d && d->source == "CH347 SN1" && !r.reasons.empty() && r.reasons.back() != asmcore::sim::StopReason::DeviceLink,
              "V-2: ...and its transactions reach the sensor again", (d ? d->source : std::string("no device")) + " | sent " + std::to_string(bus->log.size() - sent) +
              " | stop " + (r.reasons.empty() ? std::string("none") : std::to_string((int)r.reasons.back())) + " | stops " + std::to_string(r.stops.size() - n));
        r.dbg.stop();
        r.disp->runPending();
        r.dbg.setAdapterWatch(nullptr);
        w.stop();
    }
    ide.add(old347);
    ide.add(old341);
}

int main() {
    t_realfs();
    t_paths();
    t_project();
    t_workspace();
    t_project_edit();
    t_drafts();
    t_v24_upgrade();
    t_new_project();
    t_build();
    t_build_follows_params();
    t_fetch_default();
    t_block_link();
    t_sim_params();
    t_sim_params_file_words();
    t_sim_compare();
    t_hardware_link();
    t_sensor_library();
    t_samples();
    t_service();
    t_destroy();
    t_settings();
    t_settings_catalog();
    t_editing();
    t_session();
    t_session_devices();
    t_live_relay();
    t_adapter_layer();
    t_adm_layer();
    t_adapter_watch();
    t_edge_plan();
    t_edge_scan();
    t_edge_p5();
    t_live_run();
    t_auto_debug();
    t_auto_fix();
    t_isa_layout();
    t_isa_route();
    t_param_places();
    t_exec_values();
    t_trace_ring();
    t_trace_links();
    t_debugger();
    std::printf("\n%s  %d passed, %d failed\n", g_fail ? "FAILED" : "OK    ", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
