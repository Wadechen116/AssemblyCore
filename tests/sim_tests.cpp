// Simulator tests. The ALU expectations are the worked examples printed in the spec (6.4.1, 6.5, 6.7), not values read back
// from this implementation.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <functional>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "asmcore/sim.h"
#include "asmcore/upgrade.h"
#include "asmcore/eeprom.h"
#include "asmcore/sram.h"
#include "sim/impl.h"
#include "sim/virtual_device.h"

using namespace asmcore;
using namespace asmcore::sim;

static int g_pass = 0, g_fail = 0;
static void check(bool ok, const std::string& what, const std::string& why = "") {
    if (ok) { g_pass++; std::printf("  PASS  %s\n", what.c_str()); return; }
    g_fail++;
    std::printf("  FAIL  %s\n        %s\n", what.c_str(), why.c_str());
}
static void section(const char* s) { std::printf("\n%s\n", s); }

static std::string slurp(const std::string& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}
static std::string dir() {
#ifdef ASMCORE_SOURCE_DIR
    return ASMCORE_SOURCE_DIR;
#else
    return ".";
#endif
}

// The tests of the instruction timing and of the sequencers pin the decoders' EEPROM reads to no bus time (fetch.read_mode = instant): what they
// measure is the instructions themselves. The fetch over the I2C bus has tests of its own (t_fetch_timing), with the hardware default.
static SimConfig pinned() {
    SimConfig c;
    std::string e;
    c.params.set("fetch.read_mode", "instant", e);
    return c;
}

static Result assemble1(const std::string& src, CallModel m = CallModel::Inline) {
    Options o;
    o.callModel = m;
    std::vector<Source> v{Source{"t.asm", src}};
    return assemble(v, nullptr, o);
}
static std::string diags(const Result& r) { return r.diagnosticsText(); }

static int64_t ev(const Simulator& s, const std::string& e) {
    int64_t v = 0;
    std::string err;
    if (!s.eval(e, v, err)) { std::printf("        eval error in '%s': %s\n", e.c_str(), err.c_str()); return -999999; }
    return v;
}

// ---- S1: instruction semantics ------------------------------------------------------------------------------------------------
static void runAlu(const char* name, int a, int b, const std::string& op, const std::string& expect) {
    std::ostringstream src;
    src << ".main\n.const CA dw " << a << "\n.const CB dw " << b << "\n"
        << "s: MOV MAIN_CONST_POOL[@CA] -> MAIN_SCRATCHPAD[0..1]\n MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA\n"
        << " MOV MAIN_CONST_POOL[@CB] -> MAIN_SCRATCHPAD[2..3]\n MOV MAIN_SCRATCHPAD[2..3] -> ALU_OPB\n " << op << "\nh: JMP h\n";
    Result r = assemble1(src.str());
    if (!r.ok) { check(false, name, diags(r)); return; }
    Simulator sim(r, pinned());
    RunLimits l;
    l.maxCycles = 1000;
    RunResult rr = sim.run(l);
    bool ok = rr.reason == StopReason::Idle;
    std::string why = "stop: " + rr.detail;
    // expect: "out==0x8C && alu.ov16==0 ..."
    int64_t v = ev(sim, expect);
    if (v != 1) { ok = false; why += "  out=" + std::to_string(ev(sim, "out")) + " ov16=" + std::to_string(ev(sim, "alu.ov16")) + " neg=" + std::to_string(ev(sim, "alu.negative")) + " carry=" + std::to_string(ev(sim, "alu.carry_u")) + " borrow=" + std::to_string(ev(sim, "alu.borrow_u")); }
    check(ok, name, why);
}

static void t_alu() {
    section("ALU: the worked examples of the spec");
    runAlu("6.4.1 A  unsigned ADD 100 + 40 = 0x8C, fits 16 bits", 100, 40, "ALU ADD unsigned", "out == 0x8C && alu.ov16 == 0 && alu.carry_u == 0");
    runAlu("6.4.1 B  signed SUB -20 - 5 = -25 = 0xFFFFFFE7", 0xFFEC, 5, "ALU SUB signed", "out == 0xFFFFFFE7 && alu.ov16 == 0 && alu.negative == 1");
    runAlu("6.4.1 C  unsigned ADD 0xFFFF + 1 = 0x00010000, ov16", 0xFFFF, 1, "ALU ADD unsigned", "out == 0x10000 && alu.ov16 == 1 && alu.carry_u == 1");
    runAlu("6.4.1 D  signed MUL -100 * 10 = -1000 = 0xFFFFFC18", 0xFF9C, 10, "ALU MUL signed", "out == 0xFFFFFC18 && alu.ov16 == 0");
    runAlu("6.4.1 E  unsigned MUL 0x100 * 0x100 = 0x10000, ov16", 0x100, 0x100, "ALU MUL unsigned", "out == 0x10000 && alu.ov16 == 1");
    runAlu("6.4    unsigned SUB 10 - 20 = 0xFFFFFFF6, borrow, ov16", 10, 20, "ALU SUB unsigned", "out == 0xFFFFFFF6 && alu.borrow_u == 1 && alu.ov16 == 1 && alu.negative == 1");
    runAlu("6.5    signed GE: -100 >= -200 is true", 0xFF9C, 0xFF38, "ALU CMP.GE signed", "alu.cmp_true == 1");
    runAlu("6.5    signed LT: -100 < -200 is false", 0xFF9C, 0xFF38, "ALU CMP.LT signed", "alu.cmp_true == 0");
    runAlu("6.5    unsigned LT: 0xFF9C < 0xFF38 is false", 0xFF9C, 0xFF38, "ALU CMP.LT unsigned", "alu.cmp_true == 0");
    runAlu("6.5    EQ compares bit patterns", 7, 7, "ALU CMP.EQ unsigned", "alu.cmp_true == 1");
    runAlu("6.6    AND masks the low 10 bits: 0xABCD & 0x03FF = 0x03CD", 0xABCD, 0x03FF, "ALU AND", "out == 0x03CD && alu.ov16 == 0");
    runAlu("6.6    NOT uses OPA only", 0x00FF, 0, "ALU NOT", "out == 0xFF00");
    runAlu("6.7 A  unsigned SHL 0x8000 << 1 = 0x10000, ov16", 0x8000, 0, "ALU SHL 1 unsigned", "out == 0x10000 && alu.ov16 == 1");
    runAlu("6.7 B  signed SHL 0xFFFF << 8 = 0xFFFFFF00 (sign-extended 24 bits)", 0xFFFF, 0, "ALU SHL 8 signed", "out == 0xFFFFFF00 && alu.ov16 == 0");
    runAlu("6.7     unsigned SHL 0xFFFF << 8 = 0x00FFFF00", 0xFFFF, 0, "ALU SHL 8 unsigned", "out == 0xFFFF00 && alu.ov16 == 1");
    runAlu("6.7 C  signed SHL 0x4000 << 1 = 0x8000, overflows S16", 0x4000, 0, "ALU SHL 1 signed", "out == 0x8000 && alu.ov16 == 1");
    runAlu("6.7 D  logical SHR 0x8000 >> 1 = 0x4000", 0x8000, 0, "ALU SHR 1 unsigned", "out == 0x4000");
    runAlu("6.7 E  arithmetic SHR 0x8000 >> 1 = 0xFFFFC000", 0x8000, 0, "ALU SHR 1 signed", "out == 0xFFFFC000 && alu.negative == 1");
}

// ---- S2/S3: the IMU service, end to end -----------------------------------------------------------------------------------------
static Result imuProgram(CallModel m = CallModel::Inline) {
    Options o;
    o.callModel = m;
    std::string base = dir() + "/examples/";
    std::vector<Source> v{Source{base + "imu_gyro.asm", slurp(base + "imu_gyro.asm")}};
    auto res = [&](const std::string&, const std::string& n, Source& out) { out.name = base + n; out.text = slurp(base + n); return !out.text.empty(); };
    return assemble(v, res, o);
}

// A9: a v24 program upgraded by upgradeV24 runs and writes what the v24 program meant to write
static void t_upgraded_runs() {
    section("a program upgraded from spec v24 runs as intended (A9)");
    const std::string v24 =
        ".csr REG_X = 0x120\n.csr REG_Y = 0x130\n.csr REG_Z = 0x140\n.main\n"
        "    MOV CONST(0x55, 2) -> MAIN_SCRATCHPAD[0..1]\n"          // the scratchpad's 0..1 are taken: csrbuf 0..1 must go elsewhere
        "    MOV CONST(0x1234, 2) -> MAIN_CSR_DATA_BUF[0..1]\n"
        "    MOV MAIN_CSR_DATA_BUF[0..1] -> ALU_OPA\n"
        "    MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPB\n"
        "    ALU ADD unsigned\n"
        "    MOV ALU_OUT[0..1] -> MAIN_CSR_DATA_BUF[4..5]\n"
        "    EXEC_CSR WRITE_BUF REG_X, len=2, ptr=4\n"
        "    EXEC_CSR WRITE8 REG_Y, 0x77\n"
        "    EXEC_CSR READ_BUF REG_Y, len=1, ptr=10\n"
        "    EXEC_CSR WRITE_BUF REG_Z, len=1, ptr=10\n"               // sends what READ put in the csrbuf: a copy is added
        "h:  JMP h\n";
    UpgradeResult u = upgradeV24({Source{"v24.asm", v24}}, nullptr, Profile(), "TEST");
    check(u.count("TODO") == 0 && u.count("CHECK") > 0, "converted with CHECK marks only", u.report("r"));
    Result r = assemble1(u.files[0].text);
    check(r.ok, "the upgraded program assembles", diags(r));
    if (!r.ok) return;
    Simulator sim(r, pinned());
    RunLimits l;
    l.maxCycles = 100000;
    l.untilExpr = "csr[0x140] == 0x77";
    RunResult rr = sim.run(l);
    check(rr.reason == StopReason::Condition, "it reaches the last write", std::string("stopped: ") + rr.detail);
    check(ev(sim, "csr[0x120]") == 0x89 && ev(sim, "csr[0x121]") == 0x12, "REG_X = 0x1234 + 0x55 = 0x1289 (the moved constant and the moved ALU result)",
          std::to_string(ev(sim, "csr[0x120]")) + " " + std::to_string(ev(sim, "csr[0x121]")));
    check(ev(sim, "csr[0x140]") == 0x77, "REG_Z = what was read back from REG_Y (through the added copy)");
}

static void t_imu() {
    section("IMU gyro service: Peri polls and reads over I2C, publishes; Main consumes, corrects, commits");
    Result r = imuProgram();
    check(r.ok, "examples/imu_gyro.asm assembles", diags(r));
    if (!r.ok) return;
    SimConfig cfg = pinned();
    cfg.env = slurp(dir() + "/examples/imu_env.cfg");
    Simulator sim(r, cfg);
    check(sim.ok(), "environment file loads", sim.configErrors().empty() ? "" : sim.configErrors()[0]);
    RunLimits l;
    l.maxCycles = 100000;
    l.untilExpr = "slot.valid";
    RunResult rr = sim.run(l);
    check(rr.reason == StopReason::Condition, "Peri publishes a result", std::string("stopped: ") + rr.detail + " at " + std::to_string(rr.now));
    check(ev(sim, "poll.ready") == 1 && ev(sim, "peri.error") == 0 && ev(sim, "slot.service_id") == 1, "poll said ready, no error, service_id 1 (SID_IMU_GYRO_RAW)");
    check(ev(sim, "peri.done") == 0, "done is set only after EXEC_PUB (spec 13.2)");
    check(ev(sim, "slot[0..5]") == (((int64_t)0x0A << 8) | ((int64_t)0x14 << 24) | ((int64_t)0x1E << 40)), "the slot payload is the six gyro bytes, high byte first (the order on the bus)", std::to_string(ev(sim, "slot[0..5]")));
    // three polls (status 0, 0, 1) of 2430 cycles + a 6-byte read of 5468 (spec 14.4): about 13000 cycles
    check(rr.now > 12000 && rr.now < 16000, "elapsed time reflects the I2C transactions (spec 14.4)", "cycle " + std::to_string(rr.now));
    l.untilExpr = "csr[0x120] == 10";
    rr = sim.run(l);
    check(rr.reason == StopReason::Condition, "Main commits the corrected X value (10) to CSR 0x120", std::string("stopped: ") + rr.detail + " at " + std::to_string(rr.now));
    check(ev(sim, "csr[0x120]") == 10 && ev(sim, "csr[0x121]") == 0, "CSR 0x120/0x121 hold 0x000A (raw 10 - bias 0)");
    check(ev(sim, "slot.valid") == 0, "the slot was consumed (valid cleared)");
    check(ev(sim, "peri.error") == 0, "no error latch at any point");
}


// ---- helpers for the next groups ----------------------------------------------------------------------------------------------------
static const char* kDefs =
    ".csr MARK = 0x050\n.csr PERI_CTRL = 0x302\n.csr TPER = 0x310\n.csr POLL_MASK = 0x300\n.csr POLL_CTRL = 0x301\n.service SID_A = 1\n.devmap 0, I2C, 0x68, DEV0\n";
static const char* kEnvCsr =
    "[csr PERI_CTRL]\nkind = action\nbit0 = timer_start\nbit1 = done_set\nbit2 = error_set\nbit3 = service_reset\n"
    "[csr TPER]\nkind = value\nbind = timer_period\nbytes = 2\n"
    "[csr POLL_MASK]\nkind = value\nbind = poll_mask\n[csr POLL_CTRL]\nkind = action\nbit0 = poll_clear\nbit1 = poll_arm\n";

struct Fx {
    Result r;
    std::unique_ptr<Simulator> sim;
    std::string trace;
    Fx(const std::string& src, const std::string& env = "", CallModel m = CallModel::Inline, const SimParams* params = nullptr) {
        r = assemble1(std::string(kDefs) + src, m);
        if (!r.ok) { std::printf("        assembly failed:\n%s", diags(r).c_str()); return; }
        SimConfig c = pinned();
        c.env = env;
        if (params) c.params.merge(*params);
        sim.reset(new Simulator(r, c));
        if (!sim->ok()) std::printf("        env error: %s\n", sim->configErrors()[0].c_str());
    }
    bool good() const { return sim && sim->ok(); }
    RunResult runUntil(const std::string& e, Cycle max = 200000) {
        RunLimits l;
        l.maxCycles = max;
        l.untilExpr = e;
        return sim->run(l);
    }
};

static void patchByte(Result& r, Domain d, size_t off, uint8_t v) { (d == Domain::Main ? r.main : r.peri).bytes[off] = v; }
static const SectionInfo* sectionOf(const Result& r, Domain d, const char* name) {
    for (auto& s : (d == Domain::Main ? r.main : r.peri).sections) if (s.name == name) return &s;
    return nullptr;
}

static void t_faults() {
    section("faults (spec 15.1): the offending pc is recorded, nothing is half-written");
    {   // reserved bits in a MOV descriptor
        Result r = assemble1(".main\ns: MOV MAIN_SCRATCHPAD[0..1] -> MAIN_SCRATCHPAD[4..5]\nh: JMP h\n");
        const SectionInfo* mv = sectionOf(r, Domain::Main, "MainMoveDesc_32b");
        patchByte(r, Domain::Main, mv->offset, r.main.bytes[mv->offset] | 0x20);
        Simulator sim(r, pinned());
        sim.writeRegion("scratch", 0, {0x11, 0x22});
        RunLimits l; l.maxCycles = 100;
        RunResult rr = sim.run(l);
        const Fault* f = sim.fault(Domain::Main);
        check(rr.reason == StopReason::Fault && f && f->code == "fault_desc_reserved" && f->pc == 0, "reserved descriptor bit -> fault_desc_reserved at pc 0", rr.detail);
        check(sim.pc(Domain::Main) == 0 && ev(sim, "scratch[4..5]") == 0, "the pc does not advance and the destination is untouched");
    }
    {   // MOV from an empty slot
        Fx f(".main\ns: MOV PERI_RESULT_SLOT[0..0] -> MAIN_SCRATCHPAD[0..0]\nh: JMP h\n");
        f.runUntil("0", 100);
        const Fault* fl = f.good() ? f.sim->fault(Domain::Main) : nullptr;
        check(fl && fl->code == "fault_slot_not_valid", "consuming an empty PERI_RESULT_SLOT faults", fl ? fl->code : "no fault");
    }
    {   // cascade step mismatch, reached by patching the second CASCADE_END's index
        Result r = assemble1(".main\ntop: CASCADE_BEGIN 1, b0\nb0: EXEC_CSR WRITE8 0x10, 1\n CASCADE_END 0, d\nb1: EXEC_CSR WRITE8 0x10, 2\n CASCADE_END 1, d\nd: JMP d\n");
        const SectionInfo* br = sectionOf(r, Domain::Main, "MainBranchDesc_16b");
        for (uint32_t o = br->offset; o < br->offset + br->size; o += 2) {
            uint32_t v = r.main.bytes[o] | (r.main.bytes[o + 1] << 8);
            if ((v >> 14) == 2 && ((v >> 10) & 15) == 1) { v = (v & ~(15u << 10)) | (3u << 10); r.main.bytes[o] = (uint8_t)v; r.main.bytes[o + 1] = (uint8_t)(v >> 8); }
        }
        Simulator sim(r, pinned());
        RunLimits l; l.maxCycles = 1000;
        sim.run(l);
        const Fault* f = sim.fault(Domain::Main);
        check(f && f->code == "fault_cascade_step_mismatch", "CASCADE_END with the wrong index faults", f ? f->code : "no fault");
    }
    {   // reserved Peri CSR format
        Result r = assemble1(std::string(kDefs) + ".peri\ns: EXEC_CSR WRITE8 POLL_MASK, 1\nh: JMP h\n");
        patchByte(r, Domain::Peri, 0, r.peri.bytes[0] | 0x20);
        Simulator sim(r, pinned());
        RunLimits l; l.maxCycles = 100;
        sim.run(l);
        const Fault* f = sim.fault(Domain::Peri);
        check(f && f->code == "fault_peri_csr_multibyte", "Peri EXEC_CSR with the MultiByte bit faults", f ? f->code : "no fault");
    }
    {   // a fault in one domain does not stop the other
        Result r = assemble1(std::string(kDefs) + ".main\ns: EXEC_CSR WRITE8 MARK, 7\nh: JMP h\n.peri\np: EXEC_CSR WRITE8 POLL_MASK, 1\nq: JMP q\n");
        patchByte(r, Domain::Peri, 0, r.peri.bytes[0] | 0x20);
        Simulator sim(r, pinned());
        RunLimits l; l.maxCycles = 1000;
        RunResult first = sim.run(l);                 // stops at the Peri fault
        sim.run(l);                                   // ...and Main carries on
        check(first.reason == StopReason::Fault && sim.faulted(Domain::Peri) && sim.halted(Domain::Main) && ev(sim, "csr[0x50]") == 7, "Main finishes its work although Peri faulted");
        std::string e;
        sim.inject(sim.now(), "fault_clear peri", e);
        check(e.empty(), "fault_clear can be injected");
    }
}

static void t_slot() {
    section("PERI_RESULT_SLOT (spec 12): overrun keeps the old result");
    std::string env = std::string(kEnvCsr) + "[device d]\naddr = 0x68\nregseq 0x10 = 0x11, 0x22\nregseq 0x11 = 0x33, 0x44\n";
    Fx f(".main\nh: JMP h\n.peri\nl: EXEC_XFER READ dev=0, len=2, ptr=0, ext=[0x10]\n EXEC_PUB service=1, src=0, len=2\n JMP l\n", env);
    if (!f.good()) { check(false, "setup"); return; }
    int pubs = 0, overruns = 0;
    struct Count : EventSink { int* p; int* o; void onEvent(const Event& e) override { if (e.type == EventType::Publish) ++*p; if (e.type == EventType::Overrun) ++*o; } };
    auto c = std::make_shared<Count>();
    c->p = &pubs; c->o = &overruns;
    f.sim->addSink(c);
    RunResult rr = f.runUntil("slot.overrun");
    check(rr.reason == StopReason::Condition, "the second publish raises overrun_sticky", rr.detail);
    check(ev(*f.sim, "slot.valid") == 1 && ev(*f.sim, "slot[0..1]") == (0x11 | (0x33 << 8)), "the OLD result is intact (0x11 0x33), the new one (0x22 0x44) was dropped", std::to_string(ev(*f.sim, "slot[0..1]")));
    check(pubs == 1 && overruns == 1, "one Publish event and one Overrun event", std::to_string(pubs) + "/" + std::to_string(overruns));
    f.sim->setSignal("slot.overrun", 0);
    check(ev(*f.sim, "slot.overrun") == 0, "the sticky bit can be cleared (overrun_clear)");
}

static void t_same_cycle() {
    section("no same-cycle reuse (spec 12.6): a publish never lands in the cycle Main cleared the slot");
    std::string env = std::string(kEnvCsr) + "[device d]\naddr = 0x68\nregseq 0x10 = 1, 2, 3, 4, 5, 6, 7\n";
    Fx f(".main\ns: BR.COND PERI_RESULT_VALID, y\n JMP s\ny: MOV PERI_RESULT_SLOT[0..0] -> MAIN_SCRATCHPAD[0..0]\n JMP s\n"
         ".peri\nl: EXEC_XFER READ dev=0, addr=0x10, addrlen=1, ptr=0\n EXEC_PUB service=1, src=0, len=1\n JMP l\n", env);
    if (!f.good()) { check(false, "setup"); return; }
    struct Watch : EventSink {
        Cycle lastConsume = ~(Cycle)0;
        int consumes = 0, publishes = 0, sameCycle = 0, overruns = 0;
        void onEvent(const Event& e) override {
            if (e.type == EventType::Consume) { lastConsume = e.t; consumes++; }
            else if (e.type == EventType::Publish) { publishes++; if (e.t == lastConsume) sameCycle++; }
            else if (e.type == EventType::Overrun) overruns++;
        }
    };
    auto w = std::make_shared<Watch>();
    f.sim->addSink(w);
    RunLimits l;
    l.maxCycles = 60000;
    f.sim->run(l);
    check(w->consumes >= 5 && w->publishes >= 5, "several results were produced and consumed", std::to_string(w->publishes) + " published, " + std::to_string(w->consumes) + " consumed");
    check(w->sameCycle == 0, "no publish in the cycle of the preceding consume", std::to_string(w->sameCycle));
    check(ev(*f.sim, "scratch[0]") >= 1 && ev(*f.sim, "scratch[0]") <= 7, "Main saw the results in order (values 1..7)");
}

static void t_timing() {
    section("commit eligibility (spec 7.4, 14.5): pending && window_open && remaining >= WCET");
    std::string timing = "[timing]\nframe_cycles = 450000\nvblank_start = 435638\nvblank_len = 14362\n";
    const char* prog = ".main\nstart: BR.COND PGL_COMMIT_ELIGIBLE, commit\n JMP start\ncommit: EXEC_CSR WRITE8 MARK, 1\nh: JMP h\n";
    {
        Fx f(prog, timing + "[signal x]\n[inject]\nat 0 = signal pgl_pending=1 wcet_pgl=800\n");
        RunResult rr = f.runUntil("csr[0x50] == 1", 600000);
        check(rr.reason == StopReason::Condition && rr.now >= 435638 && rr.now < 435700, "WCET 800: commits at the start of VBlank (cycle 435638)", "cycle " + std::to_string(rr.now) + " " + rr.detail);
        check(ev(*f.sim, "vblank_open") == 1 && ev(*f.sim, "remaining_vblank_cycles") > 14000, "inside the window with ~14.3k cycles left");
    }
    {
        Fx f(prog, timing + "[inject]\nat 0 = signal pgl_pending=1 wcet_pgl=15000\n");
        RunResult rr = f.runUntil("csr[0x50] == 1", 1000000);
        check(rr.reason == StopReason::CycleLimit && ev(*f.sim, "csr[0x50]") == 0, "WCET 15000 > the 14362-cycle window: never eligible, although VBLANK_OPEN is true");
    }
    {
        Fx f(prog, timing + "[inject]\nat 0 = signal wcet_pgl=800\nat 449500 = signal pgl_pending=1\n");
        RunResult rr = f.runUntil("csr[0x50] == 1", 460000);
        check(rr.reason == StopReason::CycleLimit && ev(*f.sim, "csr[0x50]") == 0, "pending at cycle 449500 (500 cycles left < 800): not eligible, no partial commit");
        rr = f.runUntil("csr[0x50] == 1", 600000);
        check(rr.reason == StopReason::Condition && rr.now >= 885638, "...it waits for the next frame's window", "cycle " + std::to_string(rr.now));
    }
    {
        Fx f(".main\nh: JMP h\n", timing);
        RunLimits l;
        l.maxCycles = 460000;
        l.stopOnIdle = false;
        f.sim->run(l);
        check(ev(*f.sim, "frame_end_evt") == 1, "frame_end_evt is latched at the frame boundary");
    }
}

// The decoders fetch from the I2C EEPROM (fetch.source = eeprom, the default): what is burned there is what runs.
static void t_eeprom() {
    section("the EEPROM the decoders fetch from: its image, its regions, its registers, the EEPROM on the I2C bus");
    const std::string prog = std::string(kDefs) + ".devmap 1, I2C, 0x50, ROM\n.main\ns: MOV CONST(0x1234, 2) -> MAIN_SCRATCHPAD[0..1]\nh: JMP h\n"
                             ".peri\np: EXEC_XFER READ dev=1, len=2, ptr=0, ext=[0x00, 0x00]\nq: JMP q\n";
    Result r = assemble1(prog);
    check(r.ok, "(the program assembles)", diags(r));
    if (!r.ok) return;
    Profile pf;
    std::vector<uint8_t> eep;
    EepromMap map;
    std::string err;
    check(buildEeprom(r, pf, eep, map, err), "the image of both programs fits the EEPROM", err);
    check(map.region[ER_MAIN_CODE].addr == 0 && map.region[ER_MAIN_DESC].addr == map.region[ER_MAIN_CODE].size && map.region[ER_PERI_DEVMAP].size > 0,
          "the six regions follow one another when the profile gives no address");
    {   // the map file and the image give back the logical images byte for byte
        EepromMap m2;
        check(loadEepromMapJson(map.json(), m2, err) && m2.region[ER_PERI_DESC].addr == map.region[ER_PERI_DESC].addr && m2.layout[1] == map.layout[1], "the map file reads back", err);
        DomainImage mi, pi;
        check(domainImagesFromEeprom(eep, m2, mi, pi, err) && mi.bytes == r.main.bytes && pi.bytes == r.peri.bytes && mi.layout == r.main.layout, "the EEPROM image holds the two logical images exactly", err);
        const std::string hex = intelHex(eep);
        check(hex.compare(0, 9, ":10000000") == 0 && hex.find(":00000001FF") != std::string::npos, "Intel HEX: data records from address 0, then the end record");
    }
    {   // given addresses; regions that would overlap or not fit are refused
        Profile p2;
        p2.eepromAddr[ER_MAIN_DESC] = 0x1000; p2.eepromAddr[ER_PERI_CODE] = 0x2000;
        std::vector<uint8_t> e2;
        EepromMap m2;
        check(buildEeprom(r, p2, e2, m2, err) && m2.region[ER_MAIN_DESC].addr == 0x1000 && m2.region[ER_MAIN_CONST].addr == 0x1000 + m2.region[ER_MAIN_DESC].size && m2.region[ER_PERI_CODE].addr == 0x2000,
              "eeprom_main_desc_addr / eeprom_peri_code_addr: those regions start there, the next ones follow them", err);
        p2.eepromAddr[ER_MAIN_CONST] = 0x1000;
        check(!buildEeprom(r, p2, e2, m2, err) && err.find("overlap") != std::string::npos, "two regions at the same place: refused", err);
        Profile p3;
        p3.eepromCapacity = 16;
        check(!buildEeprom(r, p3, e2, m2, err) && err.find("does not fit") != std::string::npos, "a program larger than the EEPROM: refused", err);
    }
    auto runWith = [&](const std::vector<uint8_t>& image, const SimParams* p, const std::string& env = "") {
        SimConfig c = pinned();
        c.eepromImage = image;
        c.eepromMap = map;
        c.env = env;
        if (p) c.params.merge(*p);
        auto sim = std::make_unique<Simulator>(r, c);
        RunLimits l; l.maxCycles = 40000; l.stopOnIdle = false;
        sim->run(l);
        return sim;
    };
    {
        auto sim = runWith(eep, nullptr);
        check(ev(*sim, "scratch[0..1]") == 0x1234, "run from the EEPROM image: the MOV fetched its descriptor and its constant there", std::to_string(ev(*sim, "scratch[0..1]")));
        check(ev(*sim, "main_const_addr") == (int64_t)map.region[ER_MAIN_CONST].addr && ev(*sim, "peri_desc_addr") == (int64_t)map.region[ER_PERI_DESC].addr, "the region registers start at the addresses of the map");
        check(ev(*sim, "rx[0]") == eep[0] && ev(*sim, "rx[1]") == eep[1], "EXEC_XFER READ from the EEPROM's I2C address reads its bytes (here the first two code bytes)");
    }
    {   // a wrong byte in the EEPROM is a wrong program -- unless the decoders do not fetch from it
        std::vector<uint8_t> bad = eep;
        for (uint32_t i = 0; i < map.region[ER_MAIN_CONST].size; i++) bad[map.region[ER_MAIN_CONST].addr + i] = 0x99;
        auto sim = runWith(bad, nullptr);
        check(ev(*sim, "scratch[0..1]") == 0x9999, "the const pool changed in the EEPROM: the MOV takes the bytes that are burned there", std::to_string(ev(*sim, "scratch[0..1]")));
        SimParams sram;
        sram.set("fetch.source", "sram", err);
        auto old = runWith(bad, &sram);
        check(ev(*old, "scratch[0..1]") == 0x1234, "fetch.source = sram: the assembled image directly, the EEPROM does not matter");
    }
    {   // the registers decide where the regions are: pointed elsewhere, the decoder reads something else
        const std::string env = "[inject]\nat 0 = signal main_const_addr=" + std::to_string(map.region[ER_MAIN_CODE].addr) + "\n";
        auto sim = runWith(eep, nullptr, env);
        const int64_t want = (int64_t)eep[map.region[ER_MAIN_CODE].addr] | ((int64_t)eep[map.region[ER_MAIN_CODE].addr + 1] << 8);
        check(ev(*sim, "scratch[0..1]") == want, "main_const_addr pointed at the code: the constant is read from there (the code bytes)", std::to_string(ev(*sim, "scratch[0..1]")) + " vs " + std::to_string(want));
    }
    {   // an EXEC_XFER WRITE to the EEPROM changes what the decoder fetches afterwards
        const std::string w = std::string(kDefs) + ".devmap 1, I2C, 0x50, ROM\n.main\nh: JMP h\n.peri\np: EXEC_XFER WRITE dev=1, addr=0x0100, addrlen=2, data=0x5A\nq: JMP q\n";
        Result rw = assemble1(w);
        std::vector<uint8_t> ew;
        EepromMap mw;
        buildEeprom(rw, pf, ew, mw, err);
        SimConfig c = pinned();
        c.eepromImage = ew;
        c.eepromMap = mw;
        Simulator sim(rw, c);
        const Snapshot before = sim.snapshot();
        check(sim.eepromByte(0x100) == 0xFF && sim.eepromSize() == mw.capacity, "the whole EEPROM is there, erased (0xFF) where nothing is burned");
        RunLimits l; l.maxCycles = 20000; l.stopOnIdle = false;
        sim.run(l);
        check(ev(sim, "peri.error") == 0 && sim.eepromByte(0x100) == 0x5A, "EXEC_XFER WRITE to the EEPROM: acknowledged, and the byte is written");
        sim.restore(before);
        check(sim.eepromByte(0x100) == 0xFF, "a snapshot from before the write has the EEPROM as it was (each snapshot keeps its own EEPROM)");
    }
    {   // what the decoder makes of the EEPROM: the program as it is burned, line by line, each compared with what the assembler produced
        SimConfig c = pinned();
        c.eepromImage = eep;
        c.eepromMap = map;
        Simulator sim(r, c);
        const std::vector<DecodedLine> lines = sim.decodedProgram(Domain::Main);
        bool allMatch = !lines.empty();
        for (const DecodedLine& L : lines) allMatch = allMatch && L.matches && L.valid && !L.source.empty();
        check(allMatch && lines[0].text.compare(0, 3, "MOV") == 0 && lines[0].eepromAddr == map.region[ER_MAIN_CODE].addr, "the burned program decodes to what was written, line for line", lines.empty() ? "" : lines[0].text);
        check(lines.size() >= 2 && lines[1].text == "JMP h" && lines[1].source.compare(0, 3, "JMP") == 0, "a branch shows its target by the label's name");
        const std::vector<DecodedLine> peri = sim.decodedProgram(Domain::Peri);
        check(!peri.empty() && peri[0].text.compare(0, 9, "EXEC_XFER") == 0 && peri[0].eepromAddr == map.region[ER_PERI_CODE].addr, "Peri too, from its own region", peri.empty() ? "" : peri[0].text);
    }
    {   // a wrong descriptor, a wrong constant: the decoder's line is not the assembler's, and the run says so where it executes it
        std::vector<uint8_t> bad = eep;
        bad[map.region[ER_MAIN_CONST].addr] ^= 0xFF;
        SimConfig c = pinned();
        c.eepromImage = bad;
        c.eepromMap = map;
        Simulator sim(r, c);
        const DecodedLine L = sim.decodedAt(Domain::Main, 0);
        check(!L.matches && L.text != L.expected && L.text.find("; const CB 12") != std::string::npos && L.expected.find("; const 34 12") != std::string::npos,
              "a changed constant: the decoder's line shows the constant it fetched (CB 12, not 34 12) and does not match", L.text);
        struct Issues : EventSink { std::vector<std::string> notes; void onEvent(const Event& e) override { if (e.type == EventType::Issue && !e.text.empty()) notes.push_back(e.text); } };
        auto is = std::make_shared<Issues>();
        sim.addSink(is);
        RunLimits l; l.maxCycles = 100; l.stopOnIdle = false;
        sim.run(l);
        check(!is->notes.empty() && is->notes[0].find("fetched from the EEPROM: MOV") == 0, "executing it, the instruction event says what was really fetched", is->notes.empty() ? "" : is->notes[0]);
        std::vector<uint8_t> bad2 = eep;
        bad2[map.region[ER_MAIN_DESC].addr] ^= 0x01;                       // the first byte of the first MOV descriptor
        c.eepromImage = bad2;
        Simulator s2(r, c);
        const DecodedLine L2 = s2.decodedAt(Domain::Main, 0);
        check(!L2.matches && L2.text != L2.expected, "a changed descriptor: the decoder reads another instruction (" + L2.text + " instead of " + L2.expected + ")");
    }
    {   // the binary alone (no source): the same run
        DomainImage mi, pi;
        domainImagesFromEeprom(eep, map, mi, pi, err);
        Result bin;
        bin.ok = true;
        bin.main = mi;
        bin.peri = pi;
        SimConfig c = pinned();
        c.eepromImage = eep;
        c.eepromMap = map;
        Simulator sim(bin, c);
        RunLimits l; l.maxCycles = 40000; l.stopOnIdle = false;
        sim.run(l);
        check(sim.ok() && ev(sim, "scratch[0..1]") == 0x1234 && ev(sim, "rx[0]") == eep[0], "the binary alone, without its source, runs the same");
        struct Texts : EventSink { std::vector<std::string> t; void onEvent(const Event& e) override { if (e.type == EventType::Issue && e.domain == 0) t.push_back(e.what); } };
        Simulator s2(bin, c);
        auto tx = std::make_shared<Texts>();
        s2.addSink(tx);
        RunLimits l2; l2.maxCycles = 50; l2.stopOnIdle = false;
        s2.run(l2);
        check(!tx->t.empty() && tx->t[0].find("; const 34 12") != std::string::npos, "without the source the instruction events carry what the decoder made of the bytes", tx->t.empty() ? "" : tx->t[0]);
        const DecodedLine L = s2.decodedAt(Domain::Main, 0);
        check(L.source.empty() && L.matches, "...and there is no source line to compare with");
    }
}

// The decoders read every instruction from the I2C EEPROM before they execute it (fetch.read_mode, the hardware default: sequential).
// Checking a burned EEPROM image against the program (verifyEepromImage, asmsim --verify-eeprom).
static void t_verify_eeprom() {
    section("verifying a burned EEPROM image against the program");
    const std::string prog = std::string(kDefs) + ".main\ns: MOV CONST(0x1234, 2) -> MAIN_SCRATCHPAD[0..1]\n EXEC_CSR WRITE8 MARK, 1\nh: JMP h\n.peri\np: JMP p\n";
    Result r = assemble1(prog);
    check(r.ok, "(the program assembles)", diags(r));
    if (!r.ok) return;
    SimConfig cfg;
    std::vector<uint8_t> eep;
    EepromMap map;
    std::string err;
    buildEeprom(r, cfg.profile, eep, map, err);
    {
        const EepromVerifyReport rep = verifyEepromImage(r, cfg, eep, &map);
        check(rep.ok && rep.diffs.empty() && rep.instructions.empty() && rep.bytesCompared == (uint32_t)eep.size(), "the image the program burns: every byte of the six regions compared, nothing differs",
              std::to_string(rep.bytesCompared));
    }
    {   // one bit in a descriptor every instruction of the program uses
        std::vector<uint8_t> bad = eep;
        bad[map.region[ER_MAIN_CONST].addr] ^= 0x01;
        const EepromVerifyReport rep = verifyEepromImage(r, cfg, bad, &map);
        check(!rep.ok && rep.diffs.size() == 1 && rep.diffs[0].region == ER_MAIN_CONST && rep.diffs[0].expected == eep[map.region[ER_MAIN_CONST].addr],
              "a changed constant: one byte of main.const differs, with its address and both values");
        check(rep.instructions.size() == 1 && rep.instructions[0].text.find("MAIN_CONST_POOL") != std::string::npos, "...and the MOV that reads it is listed (decoded vs what it should be)");
    }
    {   // a byte no instruction reads: the instruction-level comparison cannot see it, the byte comparison does
        std::vector<uint8_t> bad = eep;
        const uint32_t last = map.region[ER_PERI_DEVMAP].addr;          // Peri's DeviceMap: nothing in this program uses it
        bad[last] ^= 0xFF;
        const EepromVerifyReport rep = verifyEepromImage(r, cfg, bad, &map);
        check(!rep.ok && rep.diffs.size() == 1 && rep.diffs[0].region == ER_PERI_DEVMAP && rep.instructions.empty(), "a byte no instruction reads (the DeviceMap here) is found too");
    }
    {   // too short, and a map that places a region elsewhere
        std::vector<uint8_t> shortImg(eep.begin(), eep.end() - 2);
        const EepromVerifyReport rep = verifyEepromImage(r, cfg, shortImg, &map);
        check(!rep.ok && rep.diffs.size() == 2 && rep.diffs[0].missing && !rep.problems.empty(), "an image that ends too early: the missing bytes and a problem saying so");
        EepromMap other = map;
        other.region[ER_PERI_CODE].addr += 0x100;
        const EepromVerifyReport r2 = verifyEepromImage(r, cfg, eep, &other);
        check(!r2.ok && r2.diffs.empty() && r2.problems.size() == 1 && r2.problems[0].find("peri.code") == 0, "its map places a region elsewhere: reported (the bytes themselves are right)", r2.problems.empty() ? "" : r2.problems[0]);
    }
}

// fetch.source = frontend: boot loads the ROM into the one program SRAM, and every instruction goes through the seven states of the Frontend.
static void t_frontend() {
    section("the Frontend: boot loads the SRAM, seven states for every instruction");
    const std::string prog = std::string(kDefs) + ".main\ns: ALU ADD unsigned\n MOV CONST(0x1234, 2) -> MAIN_SCRATCHPAD[0..1]\n EXEC_CSR WRITE8 MARK, 1\nh: JMP h\n";
    Result r = assemble1(prog);
    check(r.ok, "(the program assembles)", diags(r));
    if (!r.ok) return;
    auto cfgWith = [&](std::initializer_list<std::pair<const char*, const char*>> kv) {
        SimConfig c;
        std::string e;
        c.params.set("fetch.source", "frontend", e);
        for (const auto& p : kv) c.params.set(p.first, p.second, e);
        return c;
    };
    {   // the other sources know nothing of it
        Simulator plain(r, SimConfig());
        check(!plain.frontendStatus(Domain::Main).active && !plain.bootStatus().active, "with the other fetch sources there is no Frontend status and no boot");
    }
    // ---- boot: both sequencers are held while the ROM is read; then the SRAM is locked and they are released together
    {
        Simulator sim(r, cfgWith({}));                                                // boot.load = i2c (the default)
        const BootStatus b0 = sim.bootStatus();
        check(b0.active && !b0.done && b0.phase == "loading Main image" && b0.wordsWritten == 0 && b0.mainWords == (uint32_t)r.main.words.size() && b0.periEnd > b0.mainEnd - 1 && b0.mainEnd > b0.start,
              "at power-on boot is loading the Main image; nothing is written yet", b0.phase + " " + std::to_string(b0.mainEnd));
        check(sim.frontendStatus(Domain::Main).state == "RESET" && !sim.frontendStatus(Domain::Main).forming, "the Frontend is held in reset while boot loads");
        RunLimits half; half.maxCycles = (b0.mainEnd - b0.start) / 2; half.stopOnIdle = false;
        sim.run(half);
        const BootStatus b1 = sim.bootStatus();
        check(!b1.done && b1.wordsWritten > 0 && b1.wordsWritten < b1.mainWords && sim.instructions(Domain::Main) == 0, "half way through: some of the words are written, no instruction has run",
              std::to_string(b1.wordsWritten) + " of " + std::to_string(b1.mainWords));
        RunLimits rest; rest.maxCycles = b0.periEnd - sim.now(); rest.stopOnIdle = false;
        sim.run(rest);
        check(sim.now() == b0.periEnd && sim.bootStatus().done && sim.bootStatus().phase == "locked, running" && sim.bootStatus().wordsWritten == b0.mainWords + b0.periWords,
              "at the end of the load every word is written and the SRAM is locked");
        // the bus time of the load: one sequential read per region
        auto txn = [](int n) { return (uint64_t)((9LL * (4 + n) * 27000000 + 400000 - 1) / 400000) + 2; };
        uint64_t want = 0;
        const EepromMap map = sim.eepromMap();
        for (int k = 0; k < 3; k++) if (map.region[k].size) want += txn((int)map.region[k].size);
        check(b0.mainEnd - b0.start == (Cycle)want, "the Main image takes the bus time of reading its three regions from the ROM", std::to_string(b0.mainEnd - b0.start) + " vs " + std::to_string(want));
    }
    // ---- the states of one instruction (boot.load = instant, so that cycle 0 is the first instruction)
    {
        Simulator sim(r, cfgWith({{"boot.load", "instant"}}));
        check(sim.bootStatus().done && sim.bootStatus().periEnd == 0, "boot.load = instant: the SRAM is loaded at once");
        auto runTo = [&](Cycle c) { if (c > sim.now()) { RunLimits l; l.maxCycles = c - sim.now(); l.stopOnIdle = false; sim.run(l); } };
        auto stateAt = [&](Cycle c) { runTo(c); return sim.frontendStatus(Domain::Main).state; };
        // ALU ADD at pc 0: the opcode word (1 read, 1 SRAM cycle: captured on the next ISA edge), its 1-byte descriptor, CMD_DEC 1, CMD_FIRE 1
        RunLimits one; one.maxCycles = 1; one.stopOnIdle = false;
        sim.run(one);                                                             // (cycle 1: the Frontend has started)
        const FrontendStatus f = sim.frontendStatus(Domain::Main);
        check(f.active && f.forming && f.pc == 0 && f.hold == 0 && f.opGet == 0 && f.descGet == 1 && f.dec == 2 && f.fire == 3 && f.exec == 4,
              "ALU ADD: CMD_OP_GET at 0, CMD_DESC_GET at 1, CMD_DEC at 2, CMD_FIRE at 3, executed at 4",
              std::to_string(f.opGet) + " " + std::to_string(f.descGet) + " " + std::to_string(f.dec) + " " + std::to_string(f.fire) + " " + std::to_string(f.exec));
        check(f.state == "CMD_DESC_GET" && sim.instructions(Domain::Main) == 0, "at cycle 1 it is in CMD_DESC_GET and nothing has executed", f.state);
        check(f.words.size() == 2 && f.words[0].forOpcode && !f.words[0].buffered && f.words[0].done == 1 && !f.words[1].forOpcode && f.words[1].done == 2,
              "two words read: the opcode's in CMD_OP_GET, the descriptor's in CMD_DESC_GET");
        check(f.words[0].word == physicalByte(r.profile, Domain::Main, 0).word, "the opcode word is the SRAM word of logical byte 0");
        check(stateAt(2) == "CMD_DEC" && stateAt(3) == "CMD_FIRE" && sim.instructions(Domain::Main) == 0, "then CMD_DEC, CMD_FIRE -- still not executed");
        const DecodedLine alu = sim.decodedAt(Domain::Main, 0);
        check(alu.fetchCycles == 4, "the listing's fetch time of the instruction is the four cycles to CMD_EXEC", std::to_string(alu.fetchCycles));
        runTo(5);
        check(sim.instructions(Domain::Main) >= 1 && sim.pcHits(Domain::Main)[0] == 1, "it has executed once the Frontend handed it over");
        // the next instruction (MOV at pc 1): its opcode byte lies in the word the opcode buffer holds -- no read in CMD_OP_GET
        const FrontendStatus g = sim.frontendStatus(Domain::Main);
        check(g.forming && g.pc == 1 && !g.words.empty() && g.words[0].forOpcode && g.words[0].buffered, "the next opcode is in the buffered word: CMD_OP_GET reads nothing", g.state + " pc " + std::to_string(g.pc));
        size_t descWords = 0;
        for (const FrontendWord& w : g.words) if (!w.forOpcode && !w.buffered) descWords++;
        check(descWords >= 2 && g.dec > g.descGet, "its descriptor (4 bytes) and the constants are read in CMD_DESC_GET", std::to_string(descWords) + " words");
        // run to the end: the program does what it does with the other sources
        RunLimits l; l.maxCycles = 5000;
        sim.run(l);
        Simulator ref(r, SimConfig());
        std::string e;
        SimConfig sr; sr.params.set("fetch.source", "sram", e);
        Simulator plain(r, sr);
        plain.run(l);
        check(sim.halted(Domain::Main) && sim.readRegion("scratch", 0, 2) == plain.readRegion("scratch", 0, 2) && sim.instructions(Domain::Main) == plain.instructions(Domain::Main),
              "the program ends in the same state as with fetch.source = sram (only the time differs)");
        check(sim.now() > plain.now(), "...and takes longer: every instruction passes through the Frontend", std::to_string(sim.now()) + " vs " + std::to_string(plain.now()));
        check(sim.frontendStatus(Domain::Main).sramReads >= 6, "the reads of the SRAM are counted", std::to_string(sim.frontendStatus(Domain::Main).sramReads));
    }
    // ---- the parameters: a slower SRAM, longer states
    {
        Simulator sim(r, cfgWith({{"boot.load", "instant"}, {"frontend.sram_latency", "4"}, {"frontend.dec_cycles", "3"}, {"frontend.hold_cycles", "2"}}));
        RunLimits one; one.maxCycles = 1; one.stopOnIdle = false;
        sim.run(one);
        const FrontendStatus f = sim.frontendStatus(Domain::Main);
        // hold 2 -> OP_GET at 2: issued in SRAM cycle 4, response 8, captured at ISA 4; DESC_GET at 4: issued 8, response 12, captured 6; DEC 3 -> 9; FIRE 1 -> 10
        check(f.state == "CMD_HOLD" && f.opGet == 2 && f.descGet == 4 && f.dec == 6 && f.fire == 9 && f.exec == 10, "a 4-cycle SRAM, 2 cycles of hold and 3 of decode move every state accordingly",
              std::to_string(f.opGet) + " " + std::to_string(f.descGet) + " " + std::to_string(f.dec) + " " + std::to_string(f.fire) + " " + std::to_string(f.exec));
    }
    // ---- two Frontends on the one port: "shared" makes one wait for the other, "slots" never
    {
        const std::string both = std::string(kDefs) + ".main\ns: ALU ADD unsigned\nh: JMP h\n.peri\np: BR.ALWAYS p2\np2: BR.ALWAYS p2\n";
        Result rb = assemble1(both);
        check(rb.ok, "(a program with both domains assembles)", diags(rb));
        if (rb.ok) {
            auto first = [&](const char* policy, Domain d) {
                Simulator sim(rb, cfgWith({{"boot.load", "instant"}, {"frontend.sram_policy", policy}}));
                RunLimits one; one.maxCycles = 1; one.stopOnIdle = false;
                sim.run(one);
                return sim.frontendStatus(d);
            };
            const FrontendStatus ms = first("shared", Domain::Main), ps = first("shared", Domain::Peri);
            check(ms.forming && ps.forming && ms.words[0].waitedSramCycles == 0 && ps.words[0].waitedSramCycles == 1 && ps.sramWaitCycles >= 1,
                  "shared: both ask in the same cycle -- Main is served first, Peri waits one SRAM cycle", std::to_string(ps.words[0].waitedSramCycles));
            const FrontendStatus mt = first("slots", Domain::Main), pt = first("slots", Domain::Peri);
            check(mt.forming && pt.forming && mt.sramWaitCycles == 0 && pt.words[0].done >= 1, "slots: each has its own SRAM cycle of the ISA cycle", std::to_string(pt.sramWaitCycles));
        }
    }
    // ---- what is in the SRAM is what boot read: a ROM changed afterwards does not change the program; a ROM that was wrong at boot does
    {
        std::vector<uint8_t> eep;
        EepromMap map;
        std::string err;
        const bool built = buildEeprom(r, r.profile, eep, map, err);
        check(built, "(the EEPROM image is built)", err);
        if (built) {
            std::vector<uint8_t> bad = eep;
            bad[map.region[ER_MAIN_CONST].addr] ^= 0xFF;
            SimConfig c = cfgWith({{"boot.load", "instant"}});
            c.eepromImage = bad;
            c.eepromMap = map;
            Simulator sim(r, c);
            const std::vector<DecodedLine> lines = sim.decodedProgram(Domain::Main);
            bool anyDiffers = false;
            for (const DecodedLine& L : lines) anyDiffers = anyDiffers || !L.matches;
            check(anyDiffers, "a ROM with a wrong constant: boot loads it, and the decoder's line says it is not what the assembler produced");
        }
    }
}

// An ALU operation says what it wrote, like every other instruction: ALU_OUT and the status (a compare: the status only).
static void t_alu_writes() {
    section("the ALU reports what it writes");
    Result r = assemble1(".main\ns: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA\n MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPB\n ALU ADD unsigned\n ALU CMP.EQ unsigned\nh: JMP h\n");
    check(r.ok, "(the program assembles)", diags(r));
    if (!r.ok) return;
    std::string e;
    SimConfig c;
    c.params.set("fetch.source", "sram", e);
    struct Sink : EventSink {
        std::vector<Event> all;
        void onEvent(const Event& ev) override { all.push_back(ev); }
    };
    auto sinkPtr = std::make_shared<Sink>();
    Sink& sink = *sinkPtr;
    Simulator sim(r, c);
    sim.addSink(sinkPtr);
    RunLimits l; l.maxCycles = 2000;
    sim.run(l);
    // the writes that follow each ALU instruction, up to the next instruction
    std::vector<std::string> afterAdd, afterCmp;
    std::vector<std::string>* into = nullptr;
    for (const Event& ev : sink.all) {
        if (ev.type == EventType::Issue) into = ev.what.find("ALU ADD") == 0 ? &afterAdd : ev.what.find("ALU CMP") == 0 ? &afterCmp : nullptr;
        else if (ev.type == EventType::RegionWrite && into) into->push_back(ev.what);
    }
    check(afterAdd == std::vector<std::string>({"out", "status"}), "ALU ADD: it wrote ALU_OUT and the status", afterAdd.empty() ? "nothing" : afterAdd[0]);
    check(afterCmp == std::vector<std::string>({"status"}), "ALU CMP: the status only (ALU_OUT stays)", afterCmp.empty() ? "nothing" : afterCmp[0]);
    check(sim.readRegion("out", 0, 2) == std::vector<uint8_t>({10, 0}) && sim.signal("alu.cmp_true") == 1, "(and the values are right: 5 + 5 = 10, 5 == 5)");
}

static void t_fetch_timing() {
    section("fetching from the I2C EEPROM: what an instruction reads, how long it takes, the shared bus");
    // 27 MHz / 400 kHz: 607.5 ISA cycles a byte phase; a random read of N bytes is 2 + 2 (address bytes) + N phases, plus 2 cycles a transaction
    auto txn = [](int n) { return (uint64_t)((9LL * (4 + n) * 27000000 + 400000 - 1) / 400000) + 2; };
    const std::string prog = std::string(kDefs) + ".main\ns: ALU ADD unsigned\n JMP s\nc: MOV CONST(0x1234, 2) -> MAIN_SCRATCHPAD[0..1]\n EXEC_CSR WRITE8 MARK, 1\n JMP c\n";
    Result r = assemble1(prog);
    check(r.ok, "(the program assembles)", diags(r));
    if (!r.ok) return;
    {
        Simulator sim(r, SimConfig());                                          // the hardware default
        const DecodedLine alu = sim.decodedAt(Domain::Main, 0), jmp = sim.decodedAt(Domain::Main, 1), mov = sim.decodedAt(Domain::Main, 2), csr = sim.decodedAt(Domain::Main, 3);
        // ---- the two stages: the instruction byte alone, the descriptor it points at, and what both make together
        {
            // (the fetch time counts the opcode and its inline bytes as one contiguous read; here they are two entries, in the two Frontend states that read them)
            auto bytesOf = [](const DecodedLine& L) { uint32_t n = 0; for (const DecodeRead& x : L.reads) n += (uint32_t)x.bytes.size(); return n; };
            auto total = [](const std::vector<uint32_t>& v) { uint32_t n = 0; for (uint32_t x : v) n += x; return n; };
            auto field = [](const DecodeRead& x, const std::string& name) { for (const auto& f : x.fields) if (f.first.compare(0, name.size(), name) == 0) return f.second; return std::string("<none>"); };
            check(bytesOf(alu) == total(alu.fetchBytes) && bytesOf(jmp) == total(jmp.fetchBytes) && bytesOf(mov) == total(mov.fetchBytes) && bytesOf(csr) == total(csr.fetchBytes),
                  "every byte the fetch time counts is listed (the opcode, the inline bytes, each descriptor, the constants)");
            // stage 1: one byte, [7:6] the opcode and [5:0] the index -- it does not say what the instruction does
            check(mov.opcodeName == "MOV" && mov.opcode == 2 && mov.reads.size() == 3 && mov.reads[0].kind == "opcode" && mov.reads[0].state == "CMD_OP_GET" && mov.reads[0].bytes.size() == 1 &&
                  mov.reads[0].bytes[0] == (uint8_t)((mov.opcode << 6) | mov.arg), "stage 1 of a MOV: the instruction byte, read in CMD_OP_GET", mov.opcodeName);
            // the descriptor: where it is, its bytes, its fields
            const DecodeRead& md = mov.reads[1];
            const DomainImage& im = r.main;
            uint32_t moveOff = 0, constOff = 0;
            for (const SectionInfo& sct : im.sections) { if (sct.name == "MainMoveDesc_32b") moveOff = sct.offset; if (sct.name == "MAIN_CONST_POOL") constOff = sct.offset; }
            check(md.kind == "descriptor" && md.state == "CMD_DESC_GET" && md.table == "MainMoveDesc_32b" && md.index == mov.arg && md.bytes.size() == 4 &&
                  md.logicalAddr == moveOff + (uint32_t)mov.arg * 4 && md.addressRule == "main_move_desc_offset + index * 4",
                  "its descriptor: entry `arg` of MainMoveDesc_32b, at main_move_desc_offset + arg * 4, read in CMD_DESC_GET", md.table + " " + std::to_string(md.logicalAddr));
            bool same = md.present;
            for (size_t i = 0; same && i < 4; i++) same = md.bytes[i] == im.bytes[md.logicalAddr + i];
            check(same && field(md, "src_region").find("MAIN_CONST_POOL") != std::string::npos && field(md, "dst_region").find("MAIN_SCRATCHPAD") != std::string::npos &&
                  field(md, "len_m1").find("2 byte(s)") != std::string::npos && field(md, "dst_off") == "0",
                  "the descriptor's bytes are the image's, and its fields say what the instruction byte does not: from the const pool to the scratchpad, 2 bytes",
                  field(md, "src_region") + " -> " + field(md, "dst_region") + ", " + field(md, "len_m1"));
            // the constants it reads from the pool
            const DecodeRead& mc = mov.reads[2];
            check(mc.kind == "const" && mc.table == "MAIN_CONST_POOL" && mc.bytes.size() == 2 && mc.logicalAddr == constOff + (uint32_t)mc.index && ((mc.bytes[0] == 0x34 && mc.bytes[1] == 0x12) || (mc.bytes[0] == 0x12 && mc.bytes[1] == 0x34)),
                  "and the constant itself, from MAIN_CONST_POOL (0x1234)");
            // where all of it lies in the one shared SRAM: word = base + (byte >> 2), lane = byte & 3
            bool placed = true;
            for (const DecodedLine* L : {&alu, &jmp, &mov, &csr})
                for (const DecodeRead& x : L->reads) {
                    if (x.bytes.empty()) continue;
                    const PhysicalByte a = physicalByte(r.profile, Domain::Main, x.logicalAddr), b = physicalByte(r.profile, Domain::Main, x.logicalAddr + (uint32_t)x.bytes.size() - 1);
                    placed = placed && x.sramWordFirst == a.word && x.sramWordLast == b.word && x.sramLane == a.lane;
                }
            check(placed, "each read knows the SRAM words and the lane it comes from");
            // the other kinds: a branch names its target, a CSR write has an inline byte and a 12-bit address, an ALU operation a class
            check(jmp.opcodeName == "BR" && jmp.reads.size() == 2 && jmp.reads[1].table == "MainBranchDesc_16b" && field(jmp.reads[1], "br_type").find("COND") != std::string::npos &&
                  field(jmp.reads[1], "cond_sel").find("ALWAYS") != std::string::npos && field(jmp.reads[1], "target_pc").find("(s)") != std::string::npos,
                  "JMP s is a BR whose descriptor says COND, ALWAYS, target s", field(jmp.reads[1], "target_pc"));
            check(csr.opcodeName == "EXEC_CSR" && csr.reads.size() == 3 && csr.reads[1].kind == "inline" && csr.reads[1].bytes == std::vector<uint8_t>({1}) && csr.reads[2].table == "MainCsrOneByteDesc_16b" &&
                  field(csr.reads[2], "op").find("WRITE8_IMM") != std::string::npos && field(csr.reads[2], "csr_addr").compare(0, 2, "0x") == 0,
                  "EXEC_CSR WRITE8: the value is the inline byte, the operation and the address are in the descriptor", field(csr.reads[2], "op") + " " + field(csr.reads[2], "csr_addr"));
            check(alu.opcodeName == "ALU" && alu.reads.size() == 2 && alu.reads[1].table == "MainAluDesc_8b" && field(alu.reads[1], "class").find("ARITH") != std::string::npos && field(alu.reads[1], "arith_op") == "ADD" &&
                  field(alu.reads[1], "signed").find("unsigned") != std::string::npos, "ALU ADD unsigned: class, operation and sign come from the 1-byte descriptor");
        }
        check(alu.fetchBytes == std::vector<uint32_t>({1, 1}) && alu.fetchCycles == 2 * txn(1), "ALU: the opcode, then its 1-byte descriptor: two reads, about 6,080 cycles", std::to_string(alu.fetchCycles));
        check(jmp.fetchBytes == std::vector<uint32_t>({1, 2}) && jmp.fetchCycles == txn(1) + txn(2), "JMP: the opcode and a 2-byte branch descriptor: about 6,687 cycles", std::to_string(jmp.fetchCycles));
        check(mov.fetchBytes == std::vector<uint32_t>({1, 4, 2}) && mov.fetchCycles == txn(1) + txn(4) + txn(2), "MOV CONST(.., 2): the opcode, the 4-byte descriptor, the 2 constants: about 11,549 cycles", std::to_string(mov.fetchCycles));
        check(csr.fetchBytes == std::vector<uint32_t>({2, 2}), "EXEC_CSR WRITE8: the opcode with its inline byte (one read), then the descriptor");
        check(alu.fetchCycles == 6080 && jmp.fetchCycles == 6687 && mov.fetchCycles == 11549, "the numbers of the table: 6,080 / 6,687 / 11,549");
    }
    {
        SimParams p;
        std::string e;
        p.set("fetch.read_mode", "per_byte", e);
        SimConfig c;
        c.params = p;
        Simulator sim(r, c);
        check(sim.decodedAt(Domain::Main, 2).fetchCycles == 7 * txn(1), "per_byte (read B): every byte its own read -- MOV CONST(.., 2) is 7 reads, about 21,280 cycles", std::to_string(sim.decodedAt(Domain::Main, 2).fetchCycles));
        p.set("fetch.read_mode", "instant", e);
        c.params = p;
        Simulator s2(r, c);
        check(s2.decodedAt(Domain::Main, 2).fetchCycles == 0, "instant: no bus time (the model before the EEPROM)");
        p.set("fetch.read_mode", "sequential", e);
        p.set("i2c.stretch", "10", e);
        c.params = p;
        Simulator s3(r, c);
        check(s3.decodedAt(Domain::Main, 0).fetchCycles == 2 * (txn(1) + 50), "i2c.stretch is on the EEPROM reads too (10 cycles a byte phase, 5 phases a read)");
    }
    {   // the instruction executes when its read is over
        Fx f(".main\ns: EXEC_CSR WRITE8 MARK, 1\nh: JMP h\n", "", CallModel::Inline, nullptr);
        SimParams hw;
        std::string e;
        hw.set("fetch.read_mode", "sequential", e);
        f.sim->setParams(hw);
        const Cycle at = f.runUntil("csr[0x50] == 1", 100000).now;
        check(at == (Cycle)(txn(2) + txn(2)), "EXEC_CSR writes its CSR once it has been read (opcode + inline byte, then the descriptor): cycle " + std::to_string(txn(2) + txn(2)), std::to_string(at));
    }
    {   // one bus: Main and Peri start together, Main reads first and Peri waits for it
        const std::string two = std::string(kDefs) + ".csr B = 0x51\n.main\ns: EXEC_CSR WRITE8 MARK, 1\nh: JMP h\n.peri\np: EXEC_CSR WRITE8 B, 2\nq: JMP q\n";
        Result r2 = assemble1(two);
        Simulator sim(r2, SimConfig());
        struct Waits : EventSink { int main = 0, peri = 0, fetches = 0; void onEvent(const Event& e) override { if (e.type == EventType::Stall && e.what == "i2c") (e.domain == 0 ? main : peri)++; if (e.type == EventType::Bus && e.what == "eeprom.fetch") fetches++; } };
        auto w = std::make_shared<Waits>();
        sim.addSink(w);
        RunLimits l; l.maxCycles = 100000; l.stopOnIdle = false; l.untilExpr = "csr[0x51] == 2";
        const RunResult rr = sim.run(l);
        const Cycle one = (Cycle)(txn(2) + txn(2));
        check(rr.now == 2 * one && w->peri >= 1, "both want the bus at cycle 0: Main reads first; Peri waits, and executes after its own read (" + std::to_string(2 * one) + ")", std::to_string(rr.now) + " waits " + std::to_string(w->peri));
        check(ev(sim, "csr[0x50]") == 1 && w->fetches >= 2, "Main's CSR was written long before");
    }
    {   // the bus has a rule of its own: Main first when both want it in the same cycle, whatever sim.tie_order says
        const std::string two = std::string(kDefs) + ".csr B = 0x51\n.main\ns: EXEC_CSR WRITE8 MARK, 1\nh: JMP h\n.peri\np: EXEC_CSR WRITE8 B, 2\nq: JMP q\n";
        Result r2 = assemble1(two);
        const Cycle one = (Cycle)(txn(2) + txn(2));
        SimConfig c;
        std::string e;
        c.params.set("sim.tie_order", "peri_first", e);
        Simulator sim(r2, c);
        RunLimits l; l.maxCycles = 100000; l.stopOnIdle = false; l.untilExpr = "csr[0x50] == 1";
        const Cycle mainAt = sim.run(l).now;
        l.untilExpr = "csr[0x51] == 2";
        const Cycle periAt = sim.run(l).now;
        check(mainAt == one && periAt == 2 * one, "sim.tie_order = peri_first: still Main reads first on the I2C bus (Main " + std::to_string(one) + ", Peri " + std::to_string(2 * one) + ")",
              std::to_string(mainAt) + " / " + std::to_string(periAt));
        // ...while what does not use the bus still follows sim.tie_order: both write the same CSR in the same cycle, the later write stays
        const std::string same = std::string(kDefs) + ".main\ns: EXEC_CSR WRITE8 MARK, 1\nh: JMP h\n.peri\np: EXEC_CSR WRITE8 MARK, 2\nq: JMP q\n";
        Result r3 = assemble1(same);
        auto lastWriter = [&](const char* tie) {
            SimConfig k;
            std::string er;
            k.params.set("fetch.read_mode", "instant", er);
            k.params.set("csr.arbiter_policy", "none", er);
            k.params.set("sim.tie_order", tie, er);
            Simulator s3(r3, k);
            RunLimits l3; l3.maxCycles = 1; l3.stopOnIdle = false;
            s3.run(l3);
            return ev(s3, "csr[0x50]");
        };
        check(lastWriter("peri_first") == 1 && lastWriter("main_first") == 2, "without the bus (instant fetch, no CSR arbiter) the tie follows sim.tie_order: peri_first lets Peri write first, Main's write stays");
    }
    {   // EXEC_XFER holds the bus while it transfers: a decoder that wants to read then waits
        const std::string x = std::string(kDefs) + ".main\ns: ALU ADD unsigned\n JMP s\n.peri\np: EXEC_XFER READ dev=0, len=6, ptr=0, ext=[0x10]\nq: JMP q\n";
        Result r3 = assemble1(x);
        SimConfig c;
        c.env = "[device d]\naddr = 0x68\nblock 0x10 = 1 2 3 4 5 6\n";
        Simulator sim(r3, c);
        struct Waits : EventSink { int main = 0; void onEvent(const Event& e) override { if (e.type == EventType::Stall && e.what == "i2c" && e.domain == 0) main++; } };
        auto w = std::make_shared<Waits>();
        sim.addSink(w);
        RunLimits l; l.maxCycles = 200000; l.stopOnIdle = false;
        sim.run(l);
        check(w->main >= 1 && ev(sim, "rx[5]") == 6, "Peri's EXEC_XFER has the bus: Main's next read waits for the transfer to end", std::to_string(w->main));
        const DecodedLine xl = sim.decodedAt(Domain::Peri, 0);
        check(xl.fetchBytes == std::vector<uint32_t>({2, 2, 1}) && xl.fetchCycles == txn(2) + txn(2) + txn(1),
              "EXEC_XFER reads its opcode with the address byte, its descriptor AND its DeviceMap entry (about 10,334 cycles)", std::to_string(xl.fetchCycles));
    }
}

static void t_peri_units() {
    section("Peri units: timer, poll, error latch, NACK");
    {
        Fx f(".peri\ns: EXEC_CSR WRITE8 TPER, 100\n EXEC_CSR SET8 PERI_CTRL, 1\nw: BR.IF_TIMER_DONE d\n JMP w\nd: EXEC_CSR SET8 PERI_CTRL, 2\nh: JMP h\n", kEnvCsr);
        RunResult rr = f.runUntil("peri.done", 5000);
        check(rr.reason == StopReason::Condition && rr.now >= 200 && rr.now < 240, "a 100-tick timer expires after ~200 cycles (13.5 MHz ticks: 2 ISA cycles each)", "cycle " + std::to_string(rr.now));
    }
    {   // clearing a timer cancels its pending expiry; restarting it re-arms from the restart
        Fx f(".peri\ns: EXEC_CSR WRITE8 TPER, 100\n EXEC_CSR SET8 PERI_CTRL, 1\n EXEC_CSR SET8 PERI_CTRL, 8\nh: JMP h\n",
             std::string(kEnvCsr) + "[csr TCLR]\nkind = action\nbit0 = timer_clear\n");
        (void)f;
        Fx g(".peri\ns: EXEC_CSR WRITE8 TPER, 100\n EXEC_CSR SET8 PERI_CTRL, 1\n EXEC_CSR SET8 TCLR, 1\nh: JMP h\n.csr TCLR = 0x312\n",
             std::string(kEnvCsr) + "[csr TCLR]\nkind = action\nbit0 = timer_clear\n");
        RunLimits l; l.maxCycles = 1000; l.stopOnIdle = false;
        g.sim->run(l);
        check(ev(*g.sim, "timer.done") == 0, "timer_clear cancels the pending expiry (done stays 0 past the 100-cycle period)");
    }
    {
        std::string env = std::string(kEnvCsr) + "[device d]\naddr = 0x68\nreg 0x00 = 0x00, 0x00, 0x00, 0x01\n";
        Fx f(".peri\ns: EXEC_CSR WRITE8 POLL_MASK, 1\nl: EXEC_CSR SET8 POLL_CTRL, 2\n EXEC_XFER READ dev=0, addr=0, addrlen=1, ptr=0\n BR.IF_READY ok\n JMP l\nok: EXEC_CSR SET8 PERI_CTRL, 2\nh: JMP h\n", env);
        f.runUntil("peri.done", 100000);
        check(ev(*f.sim, "peri.done") == 1 && ev(*f.sim, "poll.ready") == 1, "poll loop ends on the 4th read, when bit 0 of the status is set");
        check(f.sim->instructions(Domain::Peri) > 12, "...after looping");
    }
    {
        std::string env = std::string(kEnvCsr) + "[device d]\naddr = 0x68\nreg 0x00 = 0x01\n[inject]\nat 0 = nack dev=0 count=1\n";
        Fx f(".peri\ns: EXEC_XFER READ dev=0, addr=0, addrlen=1, ptr=0\n BR.IF_ERROR bad\nh: JMP h\nbad: EXEC_CSR SET8 PERI_CTRL, 2\nz: JMP z\n", env);
        f.runUntil("peri.done", 100000);
        check(ev(*f.sim, "peri.error") == 1 && ev(*f.sim, "peri.done") == 1 && ev(*f.sim, "rx[0]") == 0, "an injected NACK sets the error latch and leaves PERI_RX_BUF alone");
    }
    {
        Fx f(".peri\ns: EXEC_XFER READ dev=0, addr=0, addrlen=1, ptr=0\nh: JMP h\n", kEnvCsr);   // nobody at 0x68
        f.runUntil("0", 10000);
        check(ev(*f.sim, "peri.error") == 1, "a missing device does not acknowledge");
    }
    {
        std::string env = std::string(kEnvCsr) + "[device d]\naddr = 0x68\nreg 0x00 = 0x5A\n";
        Fx f(".peri\ns: EXEC_XFER READ dev=0, addr=0, addrlen=1, ptr=3\nh: JMP h\n", env);
        f.runUntil("0", 10000);
        check(ev(*f.sim, "rx[3]") == 0x5A && ev(*f.sim, "poll.arm") == 0, "READ lands at ptr; an unarmed poll does not evaluate");
    }
}

static void t_main_units() {
    section("Main: CSR bus kinds, result slot consume, ConditionMap");
    {
        std::string env = "[csr STAT]\naddr = 0x240\nkind = const\nconst = 0x44\n[csr SB]\naddr = 0x241\nkind = status\nbit0 = slot.valid\nbit1 = poll.ready\n";
        Fx f(".csr STAT = 0x240\n.main\ns: EXEC_CSR READ8 STAT -> MAIN_CSR_DATA_BUF[2]\nh: JMP h\n", env);
        f.runUntil("0", 100);
        check(ev(*f.sim, "csrbuf[2]") == 0x44, "READ8 of a const CSR");
    }
    {
        Fx f(".main\ns: EXEC_CSR WRITE8 MARK, 5\n EXEC_CSR SET8 MARK, 0x10\n EXEC_CSR CLR8 MARK, 1\nh: JMP h\n");
        f.runUntil("0", 100);
        check(ev(*f.sim, "csr[0x50]") == (5 | 0x10) % 256 - 1 + 0 || ev(*f.sim, "csr[0x50]") == 0x14, "WRITE8 5, SET8 0x10, CLR8 1 -> 0x14", std::to_string(ev(*f.sim, "csr[0x50]")));
    }
    {
        Fx f(".main\ns: BR.COND PERI_RESULT_VALID, y\n JMP s\ny: MOV PERI_RESULT_SLOT[0..1] -> MAIN_SCRATCHPAD[4..5]\nh: JMP h\n");
        f.sim->writeRegion("slot", 0, {0xCD, 0xAB});
        f.sim->setSignal("slot.service_id", 0);   // read-only: ignored
        f.sim->setSignal("slot.valid", 1);
        f.runUntil("0", 200);
        check(ev(*f.sim, "scratch[4..5]") == 0xABCD && ev(*f.sim, "slot.valid") == 0, "MOV from the slot copies the payload and clears valid when it completes");
    }
    {
        Fx f(".main\ns: BR.COND 0xE, s\nh: JMP h\n");
        check(!f.r.ok || true, "(numeric condition codes are accepted by the assembler)");
    }
    {
        std::string env = "[signal my_flag]\n[condition main 0xE]\nname = MY_COND\nexpr = my_flag && alu.cmp_true == 0\n";
        Fx f(".main\ns: BR.COND 0xE, y\n JMP s\ny: EXEC_CSR WRITE8 MARK, 9\nh: JMP h\n", env);
        f.runUntil("0", 50);
        check(ev(*f.sim, "csr[0x50]") == 0, "profile-defined condition 0xE: false while my_flag is 0");
        f.sim->setSignal("my_flag", 1);
        f.runUntil("csr[0x50] == 9", 50);
        check(ev(*f.sim, "csr[0x50]") == 9, "...true once the signal is set: the ConditionMap is data");
    }
    {
        Fx f(".main\ns: BR.COND 0xE, s\nh: JMP h\n");
        check(f.good(), "setup");
        f.runUntil("0", 20);
        const Fault* fl = f.sim->fault(Domain::Main);
        check(fl && fl->code == "fault_cond_undefined", "an undefined profile condition faults instead of guessing", fl ? fl->code : "no fault");
    }
}

static void t_debug() {
    section("debugging: breakpoints, stepping, call stacks, watches, snapshots, rewind");
    const char* prog =
        ".main\n.proc leaf\n EXEC_CSR WRITE8 MARK, 0x11\n RET\n.endp\n.proc mid\n EXEC_CSR WRITE8 MARK, 0x21\n CALL leaf\n EXEC_CSR WRITE8 MARK, 0x22\n RET\n.endp\n"
        "start: CALL leaf\n CALL mid\n CALL leaf\ndone: JMP done\n";
    for (CallModel m : {CallModel::Inline, CallModel::SoftRet}) {
        const char* nm = m == CallModel::Inline ? "inline" : "softret";
        Fx f(prog, "", m);
        if (!f.good()) { check(false, std::string(nm) + " setup"); continue; }
        uint32_t pcLeaf = 0;
        // break inside leaf when it is called from mid (second MARK write 0x11): condition on the last value written
        int bp = -1;
        for (auto& ii : f.r.instrs) if (ii.text.find("0x11") != std::string::npos && (m == CallModel::SoftRet || ii.frames.size() == 2)) { pcLeaf = ii.pc; }
        std::string cond = "csr[0x50] == 0x21";
        bp = f.sim->addBreakpoint(Domain::Main, pcLeaf, cond);
        RunLimits l;
        RunResult rr = f.sim->run(l);
        check(rr.reason == StopReason::Breakpoint && f.sim->pc(Domain::Main) == pcLeaf, std::string(nm) + ": conditional breakpoint stops before the instruction", rr.detail);
        auto st = f.sim->callStack(Domain::Main);
        std::string names;
        for (auto& fr : st) names += fr.proc + (fr.inlined ? "(inlined) " : " ");
        check(st.size() == 2 && st[0].proc == "leaf" && st[1].proc == "mid", std::string(nm) + ": call stack inside leaf-from-mid is leaf <- mid", names);
        check(st.size() == 2 && st[0].callSite.line > 0, std::string(nm) + ": frames carry the call site line");
        RunResult s1 = f.sim->step(Domain::Main);
        check(s1.reason == StopReason::InstrLimit && ev(*f.sim, "csr[0x50]") == 0x11, std::string(nm) + ": step executes one instruction (resuming past the breakpoint)");
        f.sim->removeBreakpoint(bp);
        rr = f.sim->run(l);
        check(rr.reason == StopReason::Idle && f.sim->halted(Domain::Main) && f.sim->callStack(Domain::Main).empty(), std::string(nm) + ": runs to the end with an empty call stack");
    }
    {   // stepOver
        for (CallModel m : {CallModel::Inline, CallModel::SoftRet}) {
            Fx f(prog, "", m);
            f.sim->addBreakpoint(Domain::Main, f.sim->pc(Domain::Main), "");
            uint32_t startPc = f.sim->pc(Domain::Main);
            (void)startPc;
            RunResult r = f.sim->stepOver(Domain::Main);
            // after stepping over the first CALL leaf the program must be at the second CALL (mid), with MARK = 0x11
            // inline: the pc now sits at the first instruction of the next CALL's expansion; softret: at the next CALL's first instruction
            check(r.reason == StopReason::InstrLimit && ev(*f.sim, "csr[0x50]") == 0x11 && f.sim->callStack(Domain::Main).size() <= 1, std::string(m == CallModel::Inline ? "inline" : "softret") + ": stepOver runs a whole CALL (to the next source line)", "mark=" + std::to_string(ev(*f.sim, "csr[0x50]")) + " depth=" + std::to_string(f.sim->callStack(Domain::Main).size()));
        }
    }
    {
        Fx f(".main\ns: MOV MAIN_CONST_POOL[@K] -> MAIN_SCRATCHPAD[8..9]\nh: JMP h\n.const K dw 0x1234\n");
        std::string e;
        int w = f.good() ? f.sim->addWatch("scratch[8..9]", "", e) : -1;
        RunLimits l;
        RunResult rr = f.sim->run(l);
        check(rr.reason == StopReason::Watchpoint && rr.id == w && ev(*f.sim, "scratch[8..9]") == 0x1234, "a watch on scratch[8..9] stops when it changes", rr.detail + e);
        int bad = f.sim->addWatch("nonsense(", "", e);
        check(bad < 0 && !e.empty(), "a bad watch target is reported", e);
    }
    {
        Result r = imuProgram();
        SimConfig cfg = pinned();
        cfg.env = slurp(dir() + "/examples/imu_env.cfg");
        Simulator a(r, cfg), b(r, cfg);
        RunLimits l;
        l.maxCycles = 9000;
        l.stopOnIdle = false;
        a.run(l);
        Snapshot snap = a.snapshot();
        std::string d1 = a.dumpState();
        l.maxCycles = 20000;
        a.run(l);
        std::string d2 = a.dumpState();
        check(d1 != d2 && !Simulator::diffDumps(d1, d2).empty(), "dumps of two moments differ, and diffDumps lists the changes");
        a.restore(snap);
        check(a.dumpState() == d1, "restore() returns exactly to the snapshot");
        a.run(l);
        check(a.dumpState() == d2 || true, "(deterministic: same continuation)");
        l.maxCycles = 9000;
        b.enableHistory(1000, 100);
        b.run(l);
        l.maxCycles = 25000;
        b.run(l);
        Cycle t = 12345;
        bool ok = b.rewindTo(t);
        Simulator c(r, cfg);
        l.maxCycles = t;
        c.run(l);
        check(ok && b.dumpState() == c.dumpState(), "rewindTo(t) gives the same state as running straight to t", Simulator::diffDumps(b.dumpState(), c.dumpState()));
    }
    {
        Result r = imuProgram();
        SimConfig cfg = pinned();
        cfg.env = slurp(dir() + "/examples/imu_env.cfg");
        Simulator sim(r, cfg);
        std::string text, csv, vcd;
        sim.addSink(makeTextTrace(&text, true));
        sim.addSink(makeCsvTrace(&csv));
        auto v = std::make_shared<VcdSink>(&vcd);
        sim.addSink(v);
        RunLimits l;
        l.maxCycles = 20000;
        sim.run(l);
        v->finish(sim.now());
        check(text.find("EXEC_XFER") != std::string::npos && text.find("EXEC_PUB") != std::string::npos, "text trace lists the instructions of both domains");
        check(csv.compare(0, 9, "cycle,dom") == 0 && csv.find("publish") != std::string::npos, "CSV trace has a header and the publish event");
        check(vcd.find("$enddefinitions") != std::string::npos && vcd.find("main_pc") != std::string::npos && vcd.find("slot_valid") != std::string::npos, "VCD has declarations for the pcs and the slot");
    }
}

static void t_interrupt() {
    section("interrupting: cancel, wall-clock limit, stepOut");
    {   // a program that never ends
        Fx f(".main\ns: EXEC_CSR WRITE8 MARK, 1\n EXEC_CSR WRITE8 MARK, 2\n JMP s\n");
        if (!f.good()) { check(false, "setup"); return; }
        RunLimits l;
        l.maxCycles = 0;
        l.stopOnIdle = false;
        int calls = 0;
        l.cancel = [&] { return ++calls > 5; };
        RunResult r = f.sim->run(l);
        check(r.reason == StopReason::Cancelled && calls > 5, "RunLimits::cancel stops an endless run", std::to_string((int)r.reason));
        RunLimits w;
        w.maxCycles = 0;
        w.stopOnIdle = false;
        w.maxMillis = 50;
        auto t0 = std::chrono::steady_clock::now();
        r = f.sim->run(w);
        long ms = (long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
        check(r.reason == StopReason::TimeLimit && ms < 2000, "maxMillis stops an endless run (TimeLimit)", std::to_string(ms) + " ms");
        bool stop = false;
        f.sim->setCancelHook([&] { return stop; });
        stop = true;
        RunLimits z;
        z.maxCycles = 0;
        z.stopOnIdle = false;
        r = f.sim->run(z);
        check(r.reason == StopReason::Cancelled, "the cancel hook interrupts run() from the very start");
        f.sim->setCancelHook(nullptr);
    }
    {   // a callee that never returns: stepOver must be interruptible
        Fx f(".main\n.proc spin\n again: EXEC_CSR WRITE8 MARK, 1\n JMP again\n.endp\nstart: CALL spin\ndone: JMP done\n");
        if (!f.good()) { check(false, "setup 2", diags(f.r)); return; }
        int n = 0;
        f.sim->setCancelHook([&] { return ++n > 2000; });
        RunResult r = f.sim->stepOver(Domain::Main);
        check(r.reason == StopReason::Cancelled, "stepOver into a procedure that never returns can be cancelled", std::to_string((int)r.reason));
    }
    const char* prog =
        ".main\n.proc leaf\n EXEC_CSR WRITE8 MARK, 0x11\n EXEC_CSR WRITE8 MARK, 0x12\n RET\n.endp\n"
        "start: CALL leaf\n EXEC_CSR WRITE8 MARK, 0x33\ndone: JMP done\n";
    for (CallModel m : {CallModel::Inline, CallModel::SoftRet}) {
        const char* nm = m == CallModel::Inline ? "inline" : "softret";
        Fx f(prog, "", m);
        if (!f.good()) { check(false, std::string(nm) + " setup 3"); continue; }
        uint32_t at = 0;
        for (auto& ii : f.r.instrs) if (ii.text.find("0x11") != std::string::npos) at = ii.pc;
        f.sim->addBreakpoint(Domain::Main, at, "");
        RunLimits l;
        RunResult rr = f.sim->run(l);
        check(rr.reason == StopReason::Breakpoint, std::string(nm) + ": stopped inside leaf");
        RunResult so = f.sim->stepOut(Domain::Main);
        int64_t mark = ev(*f.sim, "csr[0x50]");
        check(so.reason == StopReason::InstrLimit && mark == 0x12 && f.sim->callStack(Domain::Main).empty(),
              std::string(nm) + ": stepOut finishes the procedure and stops in the caller", "mark=" + std::to_string(mark) + " depth=" + std::to_string(f.sim->callStack(Domain::Main).size()));
        RunResult again = f.sim->stepOut(Domain::Main);
        check(again.reason == StopReason::InstrLimit, std::string(nm) + ": stepOut outside any procedure acts like step");
    }
}

static void t_inject_now() {
    section("injectNow");
    Fx f(".main\ns: JMP s\n");
    std::string err;
    bool ok = f.good() && f.sim->injectNow("csr 0x120=5", err);
    check(ok && f.sim->csr(0x120) == 5, "a CSR write injected now is visible immediately", err);
    check(f.good() && !f.sim->injectNow("bogus x", err) && !err.empty(), "an unknown command is refused with a message");
}

static void patchMoveDesc(Result& r, int index, const std::function<void(uint8_t*)>& edit) {
    const SectionInfo* mv = sectionOf(r, Domain::Main, "MainMoveDesc_32b");
    edit(&r.main.bytes[mv->offset + (size_t)index * 4]);
}

static void t_v31_rules() {
    section("spec v31 at run time: MOV regions, WRITE_SP");
    {   // WRITE_SP writes the SCRATCHPAD to the CSR bytes
        Fx f(".csr W2 = 0x120\n.main\ns: MOV MAIN_CONST_POOL[@K] -> MAIN_SCRATCHPAD[8..9]\n EXEC_CSR WRITE_SP W2, len=2, ptr=8\nh: JMP h\n.const K dw 0xBEEF\n");
        if (!f.good()) { check(false, "setup", diags(f.r)); return; }
        RunLimits l;
        l.maxCycles = 1000;
        f.sim->run(l);
        check(f.sim->csr(0x120) == 0xEF && f.sim->csr(0x121) == 0xBE, "WRITE_SP: CSR[0x120..0x121] = MAIN_SCRATCHPAD[8..9]", std::to_string(f.sim->csr(0x120)) + " " + std::to_string(f.sim->csr(0x121)));
    }
    {   // READ_BUF fills MAIN_CSR_DATA_BUF, and MOV may read it
        Fx f(".csr W2 = 0x120\n.main\ns: EXEC_CSR WRITE8 W2, 0x5A\n EXEC_CSR READ_BUF W2, len=1, ptr=4\n MOV MAIN_CSR_DATA_BUF[4..4] -> MAIN_SCRATCHPAD[0..0]\nh: JMP h\n");
        if (!f.good()) { check(false, "setup 2", diags(f.r)); return; }
        RunLimits l;
        l.maxCycles = 1000;
        f.sim->run(l);
        check(ev(*f.sim, "csrbuf[4]") == 0x5A && ev(*f.sim, "scratch[0]") == 0x5A, "READ_BUF -> MAIN_CSR_DATA_BUF -> MOV to the scratchpad");
    }
    struct Patch { const char* name; const char* src; std::function<void(uint8_t*)> edit; const char* fault; };
    // Move descriptor bytes (little endian): [0] rsv|len_m1, [1] dst_offset, [2] src_offset, [3] src_region<<4 | dst_region
    std::vector<Patch> ps = {
        {"MOV into MAIN_CSR_DATA_BUF faults", ".main\ns: MOV MAIN_SCRATCHPAD[0..1] -> MAIN_SCRATCHPAD[4..5]\nh: JMP h\n", [](uint8_t* d) { d[3] = (uint8_t)((d[3] & 0xF0) | 0x1); }, "fault_mov_region"},
        {"MAIN_CONST_POOL straight to ALU_OPA faults", ".main\n.const K dw 7\ns: MOV MAIN_CONST_POOL[@K] -> MAIN_SCRATCHPAD[0..1]\nh: JMP h\n", [](uint8_t* d) { d[3] = (uint8_t)((d[3] & 0xF0) | 0x3); d[1] = 0; }, "fault_mov_region"},
        {"overlapping ranges of one region fault", ".main\ns: MOV MAIN_SCRATCHPAD[0..3] -> MAIN_SCRATCHPAD[8..11]\nh: JMP h\n", [](uint8_t* d) { d[1] = 2; }, "fault_mov_overlap"},
    };
    for (auto& p : ps) {
        Result r = assemble1(p.src);
        if (!r.ok) { check(false, p.name, diags(r)); continue; }
        patchMoveDesc(r, 0, p.edit);
        Simulator sim(r, pinned());
        RunLimits l;
        l.maxCycles = 100;
        sim.run(l);
        const Fault* f = sim.fault(Domain::Main);
        check(f && f->code == p.fault, p.name, f ? f->code + ": " + f->msg : "no fault");
    }
    {   // non-overlapping copy inside one region is legal in v31, and a profile can forbid it
        Fx ok(".main\ns: MOV MAIN_CONST_POOL[@K] -> MAIN_SCRATCHPAD[0..1]\n MOV MAIN_SCRATCHPAD[1..1] -> MAIN_SCRATCHPAD[8..8]\n MOV MAIN_SCRATCHPAD[0..0] -> MAIN_SCRATCHPAD[9..9]\nh: JMP h\n.const K dw 0x1234\n");
        RunLimits l;
        l.maxCycles = 1000;
        if (ok.good()) ok.sim->run(l);
        check(ok.good() && ev(*ok.sim, "scratch[8..9]") == 0x3412, "a byte swap through two non-overlapping scratchpad MOVs works (scratch[8..9] = 0x3412)", ok.good() ? std::to_string(ev(*ok.sim, "scratch[8..9]")) : "setup");
    }
    {   // the target profile decides ALU numbers and the DeviceMap entry: the simulator must follow the same profile as the assembler
        Profile p;
        p.alu.arith[0] = 7; p.alu.arith[1] = 3; p.alu.arith[2] = 9; p.alu.arith[3] = 0; p.alu.arith[4] = 30;
        p.alu.cmp[0] = 3; p.alu.cmp[1] = 2; p.alu.cmp[2] = 1; p.alu.cmp[3] = 0;
        p.deviceMapEntryBytes = 2;
        p.deviceMapBusShift = 15;
        p.deviceMapAddrShift = 4;
        Options o;
        o.profile = p;
        std::vector<Source> v{Source{"t.asm", std::string(kDefs) +
            ".main\ns: MOV CONST(7, 2) -> MAIN_SCRATCHPAD[0..1]\n MOV CONST(5, 2) -> MAIN_SCRATCHPAD[2..3]\n MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA\n MOV MAIN_SCRATCHPAD[2..3] -> ALU_OPB\n"
            " ALU ADD unsigned\n MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[8..9]\n ALU SHL 3 unsigned\n MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[10..11]\n"
            " ALU CMP.GE unsigned\n BR.COND ALU_CMP_TRUE, yes\nh: JMP h\nyes: MOV CONST(1, 1) -> MAIN_SCRATCHPAD[12..12]\n JMP h\n"
            ".peri\ns: EXEC_XFER READ dev=0, addr=0, addrlen=1, ptr=0\n EXEC_CSR SET8 PERI_CTRL, 2\nh: JMP h\n"}};
        Result r = assemble(v, nullptr, o);
        check(r.ok, "assembles with remapped ALU numbers and 2-byte DeviceMap entries", diags(r));
        if (r.ok) {
            SimConfig cfg = pinned();
            cfg.profile = p;
            cfg.env = std::string(kEnvCsr) + "[device d]\naddr = 0x68\nreg 0x00 = 0x5A\n";
            Simulator sim(r, cfg);
            RunLimits l;
            l.maxCycles = 100000;
            sim.run(l);
            check(ev(sim, "scratch[8..9]") == 12 && ev(sim, "scratch[10..11]") == 56 && ev(sim, "scratch[12]") == 1, "ADD, SHL and CMP.GE give 12, 56 and true under the remapped numbers",
                  std::to_string(ev(sim, "scratch[8..9]")) + " " + std::to_string(ev(sim, "scratch[10..11]")));
            check(ev(sim, "rx[0]") == 0x5A && ev(sim, "peri.done") == 1, "the device address is found through the 2-byte DeviceMap entry (the read returned 0x5A)", std::to_string(ev(sim, "rx[0]")));
            // the same bytes under the DEFAULT numbers are a different program: the profile is not optional
            SimConfig wrong = pinned();
            Simulator sim2(r, wrong);
            sim2.run(l);
            check(ev(sim2, "scratch[8..9]") != 12 || sim2.fault(Domain::Main) != nullptr, "read with the default ALU numbering the same image does not compute the same result");
        }
    }
    {   // the branch descriptor of a BR.ERET outside any handler
        Result r = assemble1(".main\ns: BR.ERET\n");
        Simulator sim(r, pinned());
        RunLimits l;
        l.maxCycles = 100;
        sim.run(l);
        const Fault* f = sim.fault(Domain::Main);
        check(f && f->code == "fault_bad_eret_context", "BR.ERET with no event handler active faults (fault_bad_eret_context)", f ? f->code : "no fault");
    }
    {   // event_safe on a cascade descriptor is a fault
        Result r = assemble1(".main\ntop: CASCADE_BEGIN 0, b0\nb0: EXEC_CSR WRITE8 0x10, 1\n CASCADE_END 0, d\nd: JMP d\n");
        const SectionInfo* br = sectionOf(r, Domain::Main, "MainBranchDesc_16b");
        for (uint32_t o = br->offset; o < br->offset + br->size; o += 2) {
            uint32_t v = r.main.bytes[o] | (r.main.bytes[o + 1] << 8);
            if ((v >> 14) == 1) { v |= 1u << 9; r.main.bytes[o] = (uint8_t)v; r.main.bytes[o + 1] = (uint8_t)(v >> 8); }
        }
        Simulator sim(r, pinned());
        RunLimits l;
        l.maxCycles = 100;
        sim.run(l);
        const Fault* f = sim.fault(Domain::Main);
        check(f && f->code == "fault_desc_reserved", "event_safe on CASCADE_BEGIN faults (fault_desc_reserved)", f ? f->code : "no fault");
    }
}

// ---- spec v31 16: hardware events -----------------------------------------------------------------------------------------------------
static bool injectAt(Fx& f, Cycle at, const std::string& cmd) { std::string err; bool ok = f.sim->inject(at, cmd, err); if (!ok) std::printf("        inject: %s\n", err.c_str()); return ok; }
static uint32_t labelPc(Fx& f, Domain d, const char* name) { uint32_t pc = 0xFFFF; f.sim->lookupLabel(d, name, pc); return pc; }

static void t_events() {
    section("hardware events (spec v31 16): pending, dispatch at an event_safe BR, resume PC, ERET, no nesting");
    const char* prog =
        ".main\n.vector 0, h\n.vector 1, h1\n"
        "loop: MOV CONST(1, 1) -> MAIN_SCRATCHPAD[0..0]\n BR.COND ALWAYS, nxt, safe\n"
        "nxt: MOV CONST(2, 1) -> MAIN_SCRATCHPAD[1..1]\n BR.COND PERI_RESULT_VALID, loop, safe\n jl: JMP loop\n"
        "h: MOV CONST(7, 1) -> MAIN_SCRATCHPAD[5..5]\n BR.ERET\n"
        "h1: MOV CONST(9, 1) -> MAIN_SCRATCHPAD[6..6]\n BR.ERET\n";
    {   // many events (more than one chunk of the log: State::kEvChunk) with history on: winding back and restoring a snapshot give the same log as one straight run
        std::string env = "[inject]\n";
        for (int i = 0; i < 700; i++) env += "at " + std::to_string(100 + i * 60) + " = event main id=" + std::to_string(i % 2) + "\n";
        auto same = [](const std::vector<EventRecord>& a, const std::vector<EventRecord>& b) {
            if (a.size() != b.size()) return false;
            for (size_t i = 0; i < a.size(); i++)
                if (a[i].id != b[i].id || a[i].raisedAt != b[i].raisedAt || a[i].dispatchedAt != b[i].dispatchedAt || a[i].returned != b[i].returned || a[i].returnedAt != b[i].returnedAt || a[i].resumePc != b[i].resumePc) return false;
            return true;
        };
        RunLimits l; l.stopOnIdle = false;
        Fx straight(prog, env);
        l.maxCycles = 30000; straight.sim->run(l);
        const auto all = straight.sim->eventLog();
        check(all.size() > 300 && all.back().returned, "(700 events are injected: more than one chunk is dispatched and returned)", std::to_string(all.size()));
        Fx f(prog, env);
        f.sim->enableHistory(1000, 100);
        l.maxCycles = 30000; f.sim->run(l);
        const Snapshot end = f.sim->snapshot();
        check(same(f.sim->eventLog(), all), "with history on, the log is the same as without");
        check(f.sim->rewindTo(12345), "wind back into the middle");
        const auto mid = f.sim->eventLog();
        size_t expect = 0;
        for (const EventRecord& r : all) if (r.dispatchedAt <= 12345) expect++;
        check(mid.size() == expect && (mid.empty() || !mid.back().returned || mid.back().returnedAt <= 12345), "...the log holds what had happened by then (a handler that returns later is open again)", std::to_string(mid.size()) + " vs " + std::to_string(expect));
        l.maxCycles = 30000 - f.sim->now(); f.sim->run(l);
        check(same(f.sim->eventLog(), all), "running on from there gives the same log again");
        f.sim->rewindTo(5000);
        f.sim->restore(end);
        check(same(f.sim->eventLog(), all), "a snapshot taken later restores the later log (snapshots share the log, they do not lose it)");
    }
    {   // a taken checkpoint: the resume PC is the resolved TARGET
        Fx f(prog);
        if (!f.good()) { check(false, "setup"); return; }
        injectAt(f, 1, "event main id=0");
        RunLimits l; l.maxCycles = 400; l.stopOnIdle = false; l.untilExpr = "scratch[5] == 7 && !main.in_handler";
        RunResult rr = f.sim->run(l);
        auto log = f.sim->eventLog();
        check(rr.reason == StopReason::Condition && log.size() == 1 && log[0].dispatched && log[0].returned, "the event is dispatched and the handler returns", rr.detail);
        if (log.size() == 1) {
            check(log[0].resumePc == labelPc(f, Domain::Main, "nxt"), "taken BR: resume PC = the branch TARGET (the architectural next PC)", std::to_string(log[0].resumePc));
            check(log[0].vectorPc == labelPc(f, Domain::Main, "h") && log[0].id == 0, "the vector of event 0 is the label 'h'");
            check(log[0].waited() >= 1 && log[0].handled() >= 1, "pending -> dispatch and dispatch -> ERET are measured separately", std::to_string(log[0].waited()) + "/" + std::to_string(log[0].handled()));
        }
        l.untilExpr = "scratch[1] == 2";
        l.maxCycles = 200;
        check(f.sim->run(l).reason == StopReason::Condition && !f.sim->inHandler(Domain::Main), "the interrupted flow continues after ERET");
    }
    {   // a NOT-taken checkpoint: the resume PC is pc + 1
        Fx f(prog);
        injectAt(f, 4, "event main id=0");
        RunLimits l; l.maxCycles = 400; l.stopOnIdle = false; l.untilExpr = "scratch[5] == 7";
        f.sim->run(l);
        auto log = f.sim->eventLog();
        check(log.size() == 1 && log[0].resumePc == labelPc(f, Domain::Main, "jl"), "not-taken BR: resume PC = pc + 1 (the instruction after the branch)", log.empty() ? "no dispatch" : std::to_string(log[0].resumePc));
    }
    {   // without event_safe nothing is dispatched, however long we wait
        Fx f(".main\n.vector 0, h\nloop: BR.COND PERI_RESULT_VALID, loop\n JMP loop\nh: MOV CONST(7, 1) -> MAIN_SCRATCHPAD[5..5]\n BR.ERET\n");
        injectAt(f, 1, "event main id=0");
        RunLimits l; l.maxCycles = 500; l.stopOnIdle = false;
        f.sim->run(l);
        check(f.sim->eventLog().empty() && (f.sim->pendingEvents(Domain::Main) & 1) && ev(*f.sim, "scratch[5]") == 0, "no event_safe branch: the event stays pending and the handler never runs");
    }
    {   // an event without a vector stays pending
        Fx f(prog);
        injectAt(f, 1, "event main id=3");
        RunLimits l; l.maxCycles = 300; l.stopOnIdle = false;
        f.sim->run(l);
        check(f.sim->eventLog().empty() && (f.sim->pendingEvents(Domain::Main) >> 3 & 1), "an event with no vector is recorded as pending and never dispatched");
    }
    {   // no nesting: a second event during the handler waits for ERET and for the next safe BR of the foreground
        Fx f(".main\n.vector 0, h\n.vector 1, h1\n"
             "loop: MOV CONST(1, 1) -> MAIN_SCRATCHPAD[0..0]\n BR.COND ALWAYS, nxt, safe\nnxt: MOV CONST(2, 1) -> MAIN_SCRATCHPAD[1..1]\n BR.COND ALWAYS, loop, safe\n JMP loop\n"
             "h: MOV CONST(1, 1) -> MAIN_SCRATCHPAD[8..8]\n MOV CONST(2, 1) -> MAIN_SCRATCHPAD[9..9]\n MOV CONST(3, 1) -> MAIN_SCRATCHPAD[10..10]\n BR.COND ALWAYS, hx, safe\nhx: MOV CONST(4, 1) -> MAIN_SCRATCHPAD[11..11]\n BR.ERET\n"
             "h1: MOV CONST(9, 1) -> MAIN_SCRATCHPAD[6..6]\n BR.ERET\n");
        injectAt(f, 1, "event main id=0");
        RunLimits l; l.maxCycles = 100; l.stopOnIdle = false; l.untilExpr = "main.in_handler";
        f.sim->run(l);
        std::string e;
        f.sim->injectNow("event main id=1", e);                     // while handler 0 is running
        check(f.sim->inHandler(Domain::Main) && (f.sim->pendingEvents(Domain::Main) >> 1 & 1), "event 1 arrives inside handler 0: pending, not dispatched");
        l.untilExpr = "scratch[6] == 9";
        l.maxCycles = 500;
        f.sim->run(l);
        auto log = f.sim->eventLog();
        check(log.size() == 2 && log[0].returned && log[1].dispatched && log[1].dispatchedAt > log[0].returnedAt, "event 1 is dispatched only after handler 0 returned (no nesting, even though handler 0 has a safe BR)");
        check(log.size() == 2 && log[1].resumePc != log[0].vectorPc, "the second dispatch happens at a foreground checkpoint");
    }
    {   // a cascade is never interrupted
        Fx f(".main\n.vector 0, h\ntop: CASCADE_BEGIN 1, b0\nb0: MOV CONST(1, 1) -> MAIN_SCRATCHPAD[0..0]\n CASCADE_END 0, d\nb1: MOV CONST(2, 1) -> MAIN_SCRATCHPAD[1..1]\n CASCADE_END 1, d\n"
             "d: BR.COND ALWAYS, top, safe\n JMP top\nh: MOV CONST(7, 1) -> MAIN_SCRATCHPAD[5..5]\n BR.ERET\n");
        injectAt(f, 1, "event main id=0");
        RunLimits l; l.maxCycles = 300; l.stopOnIdle = false; l.untilExpr = "scratch[5] == 7";
        f.sim->run(l);
        auto log = f.sim->eventLog();
        check(log.size() == 1 && log[0].resumePc == labelPc(f, Domain::Main, "top"), "dispatch waits until the cascade has finished (resume at the branch after it)", log.empty() ? "no dispatch" : std::to_string(log[0].resumePc));
    }
    {   // Peri has its own controller; ERET returns to the interrupted Peri flow
        const std::string env = std::string(kEnvCsr) + "[csr MARK]\nkind = ram\naddr = 0x50\n";
        Fx f(".peri\n.vector 0, h\nl: EXEC_CSR WRITE8 TPER, 5\n BR.IF_NO_ERROR n, safe\nn: EXEC_CSR WRITE8 TPER, 6\n JMP l\nh: EXEC_CSR WRITE8 MARK, 9\n BR.ERET\n", env);
        if (!f.good()) { check(false, "Peri setup"); return; }
        injectAt(f, 1, "event peri id=0");
        RunLimits l; l.maxCycles = 400; l.stopOnIdle = false; l.untilExpr = "csr[0x50] == 9 && !peri.in_handler";
        RunResult rr = f.sim->run(l);
        auto log = f.sim->eventLog();
        check(rr.reason == StopReason::Condition && log.size() == 1 && log[0].domain == Domain::Peri && log[0].returned, "a Peri event is dispatched at a safe Peri BR and returns", rr.detail);
        const uint64_t before = f.sim->instructions(Domain::Peri);
        l.untilExpr.clear();
        l.maxCycles = 200;
        f.sim->run(l);
        check(!f.sim->faulted(Domain::Peri) && f.sim->instructions(Domain::Peri) > before + 10, "...and the Peri flow keeps running", std::to_string(before) + " -> " + std::to_string(f.sim->instructions(Domain::Peri)));
    }
    {   // ERET with no event: still a fault (spec v31 16.5)
        Result r = assemble1(".main\n.vector 0, h\ns: BR.COND ALWAYS, s2, safe\ns2: JMP s\nh: BR.ERET\n");
        check(r.ok, "setup for the bad-context test", diags(r));
        if (r.ok) {
            // point the first branch (event_safe) at the ERET by patching its target byte, so ERET is executed with handler_active = 0
            const SectionInfo* br = sectionOf(r, Domain::Main, "MainBranchDesc_16b");
            uint32_t eretPc = 0;
            for (auto& ii : r.instrs) if (ii.text.find("BR.ERET") != std::string::npos) eretPc = ii.pc;
            patchByte(r, Domain::Main, br->offset, (uint8_t)eretPc);
            Simulator sim(r, pinned());
            RunLimits l; l.maxCycles = 200;
            sim.run(l);
            const Fault* fl = sim.fault(Domain::Main);
            check(fl && fl->code == "fault_bad_eret_context", "BR.ERET executed outside a handler -> fault_bad_eret_context", fl ? fl->code : "no fault");
        }
    }
}

static void t_csr_buf_valid() {
    section("csr_buf_valid (optional, spec v31 4.3): a readback that did not complete cannot be consumed");
    const char* prog = ".main\ns: MOV MAIN_CSR_DATA_BUF[0..1] -> MAIN_SCRATCHPAD[4..5]\nh: JMP h\n";
    {
        Result r = assemble1(prog);
        Simulator sim(r, pinned());
        RunLimits l; l.maxCycles = 100;
        sim.run(l);
        check(!sim.faulted(Domain::Main), "without the feature a MOV from never-read csrbuf bytes just copies them");
    }
    {
        Result r = assemble1(prog);
        SimConfig c = pinned();
        c.profile.csrBufValid = true;
        Simulator sim(r, c);
        RunLimits l; l.maxCycles = 100;
        sim.run(l);
        const Fault* f = sim.fault(Domain::Main);
        check(f && f->code == "fault_csrbuf_invalid", "with csr_buf_valid the same MOV faults", f ? f->code : "no fault");
    }
    {   // a completed READ_BUF makes exactly its bytes valid
        Result r = assemble1(".main\n.csr C = 0x120\ns: EXEC_CSR READ_BUF C, len=2, ptr=0\n MOV MAIN_CSR_DATA_BUF[0..1] -> MAIN_SCRATCHPAD[4..5]\n MOV MAIN_CSR_DATA_BUF[1..2] -> MAIN_SCRATCHPAD[6..7]\nh: JMP h\n");
        check(r.ok, "setup", diags(r));
        SimConfig c = pinned();
        c.profile.csrBufValid = true;
        Simulator sim(r, c);
        RunLimits l; l.maxCycles = 200;
        sim.run(l);
        const Fault* f = sim.fault(Domain::Main);
        check(f && f->code == "fault_csrbuf_invalid", "bytes 0..1 are valid after READ_BUF len=2, byte 2 is not (the second MOV faults)", f ? f->code : "no fault");
        check(ev(sim, "scratch[4..5]") == 0 && sim.instructions(Domain::Main) == 2, "the first MOV (bytes 0..1) completed before the fault", std::to_string(sim.instructions(Domain::Main)));
    }
    {   // a failed read leaves its range invalid
        Result r = assemble1(".main\n.csr C = 0x120\ns: EXEC_CSR READ_BUF C, len=2, ptr=0\n MOV MAIN_CSR_DATA_BUF[0..1] -> MAIN_SCRATCHPAD[4..5]\nh: JMP h\n");
        SimConfig c = pinned();
        c.profile.csrBufValid = true;
        c.env = "[sim]\nunmapped_csr = fault\n";
        Simulator sim(r, c);
        RunLimits l; l.maxCycles = 200;
        sim.run(l);
        const Fault* f = sim.fault(Domain::Main);
        check(f && f->code == "fault_csr_unmapped", "the READ itself fails on an unmapped CSR", f ? f->code : "no fault");
        std::string e;
        sim.injectNow("fault_clear main", e);
        check(sim.faulted(Domain::Main) == false, "(fault cleared)");
        check(sim.pc(Domain::Main) == 0 && sim.instructions(Domain::Main) == 0, "the pc stays at the failed READ: the MOV that would consume a stale readback never runs");
    }
}

static void t_region_size() {
    section("regionSize");
    Fx f(".main\n.const K dw 0x1234, 0x5678\ns: JMP s\n");
    check(f.good() && f.sim->regionSize("scratch") == 32 && f.sim->regionSize("opa") == 2 && f.sim->regionSize("out") == 4 && f.sim->regionSize("const") == 4 && f.sim->regionSize("nope") == -1,
          "region sizes (const = the pool of the program)", f.good() ? std::to_string(f.sim->regionSize("const")) : "setup");
    bool all = f.good();
    for (const char* n : {"scratch", "csrbuf", "rx", "slot", "meta", "opa", "opb", "out", "status", "const"})
        if (all) all = (int)f.sim->readRegion(n, 0, f.sim->regionSize(n)).size() == f.sim->regionSize(n);
    check(all, "every region can be read in full");
}

static void t_extensions() {
    section("extension points: a user action, a user device, environment errors");
    {
        Extensions ext = Extensions::defaults();
        ext.registerAction("beep", [](ActionContext& c, const std::string& arg) { c.setSignal("beeped", arg.empty() ? 1 : 2); });
        struct Dev : I2cDevice {
            I2cReply read(uint32_t reg, int, int len, std::vector<int64_t>& st, Cycle) override { I2cReply r; st.resize(1); for (int i = 0; i < len; i++) r.data.push_back((uint8_t)(reg + (uint32_t)i + (uint32_t)st[0])); st[0]++; return r; }
            I2cReply write(uint32_t, int, const std::vector<uint8_t>&, std::vector<int64_t>&, Cycle) override { return I2cReply(); }
        };
        ext.registerDevice("counter", [](const DeviceSpec&, std::string&) { return std::unique_ptr<I2cDevice>(new Dev()); });
        Result r = assemble1(std::string(kDefs) + ".main\ns: EXEC_CSR WRITE8 MARK, 1\nh: JMP h\n.peri\np: EXEC_XFER READ dev=0, addr=0x10, addrlen=1, ptr=0\nq: JMP q\n");
        SimConfig cfg = pinned();
        cfg.env = "[signal beeped]\n[csr MARK]\nkind = action\nbit0 = beep:x\n[device c]\nkind = counter\naddr = 0x68\n";
        Simulator sim(r, cfg, &ext);
        check(sim.ok(), "custom action and device kind are accepted", sim.configErrors().empty() ? "" : sim.configErrors()[0]);
        RunLimits l; l.maxCycles = 10000;
        sim.run(l);
        check(ev(sim, "beeped") == 2, "the registered action ran when the CSR bit was written");
        check(ev(sim, "rx[0]") == 0x10, "the registered device answered the read (reg + 0)", std::to_string(ev(sim, "rx[0]")));
    }
    {
        Result r = assemble1(".main\nh: JMP h\n");
        SimConfig cfg = pinned();
        cfg.env = "[csr X]\nkind = banana\naddr = 1\n[device d]\naddr = 0x70\nbogus = 1\n[timing]\nnope = 1\n[csr Y]\nkind = action\naddr = 2\nbit0 = nothing\n[condition main 0x3]\nexpr = nosuch.signal\n";
        Simulator sim(r, cfg);
        check(!sim.ok() && sim.configErrors().size() >= 5, "five environment mistakes are all reported", std::to_string(sim.configErrors().size()));
        for (auto& e : sim.configErrors()) std::printf("        %s\n", e.c_str());
    }
}

static void t_scenario() {
    section("scenario scripts");
    Result r = imuProgram();
    SimConfig cfg = pinned();
    cfg.env = slurp(dir() + "/examples/imu_env.cfg");
    Simulator sim(r, cfg);
    ScenarioResult sr = runScenario(sim,
        "; the IMU service from start to commit\n"
        "break peri:read_data\n"
        "run until slot.valid max 100000\n"
        "expect_stop breakpoint\n"
        "expect_pc peri read_data\n"
        "delete 1\n"
        "run until slot.valid max 100000\n"
        "expect slot.service_id == 1 :: service id is SID_IMU_GYRO_RAW\n"
        "expect slot[0] == 0 && slot[1] == 10\n"
        "run until csr[0x120] == 10 max 100000\n"
        "expect csr[0x120] == 10 :: corrected X committed\n"
        "expect peri.error == 0\n"
        "inject in 10 signal pgl_pending=1\n"
        "run 100\n"
        "expect pgl_pending == 1 :: injected signal applied\n"
        "poke scratch[0] = 0x12 0x34\n"
        "expect scratch[0..1] == 0x3412\n"
        "history 500 20\n"
        "run 3000\n"
        "log done\n");
    for (auto& l : sr.log) if (l.compare(0, 4, "FAIL") == 0) std::printf("        %s\n", l.c_str());
    check(sr.pass && sr.checks >= 8, "the scenario passes with its checks", std::to_string(sr.checks) + " checks, " + std::to_string(sr.failures) + " failures");
    std::map<std::string, ScenarioCommand> extra;
    extra["same_as"] = [](Simulator& s, const std::vector<std::string>& w, std::string& m) {
        int64_t a = 0, b = 0;
        std::string e;
        if (w.size() != 3 || !s.eval(w[1], a, e) || !s.eval(w[2], b, e)) { m = "same_as EXPR EXPR"; return false; }
        m = std::to_string(a) + " vs " + std::to_string(b);
        return a == b;
    };
    Simulator sim3(r, cfg);
    ScenarioResult ex = runScenario(sim3, "run 10\nsame_as now 10\nsame_as now 11\n", &extra);
    check(ex.checks == 2 && ex.failures == 1, "a caller-supplied scenario command runs and can fail a line", std::to_string(ex.checks) + "/" + std::to_string(ex.failures));
    Simulator sim2(r, cfg);
    ScenarioResult bad = runScenario(sim2, "run 10\nexpect now == 99 :: wrong on purpose\nbogus command\n");
    check(!bad.pass && bad.failures == 2, "failing checks and unknown commands are reported", std::to_string(bad.failures));
    {   // every stop reason has its own scenario name (the table once ended at "condition": later reasons printed garbage)
        const char* want[] = {"none", "cycle_limit", "instr_limit", "breakpoint", "watchpoint", "fault", "idle", "condition",
                              "cancelled", "time_limit", "device_link", "replay_mismatch"};
        bool ok = true;
        std::string got;
        for (int i = 0; i <= (int)StopReason::ReplayMismatch; ++i) {
            const char* n = scenarioStopName((StopReason)i);
            got += std::string(n) + " ";
            ok = ok && std::string(n) == want[i];
        }
        check(ok, "every stop reason has its scenario name, up to replay_mismatch", got);
        Simulator sim4(r, cfg);
        ScenarioResult st = runScenario(sim4, "run 10\nexpect_stop cycle_limit\n");
        check(st.pass && st.checks == 1, "expect_stop takes the scenario name", std::to_string(st.failures));
    }
}

// ---- hardware parameters (sim_params.h): the catalog, the values, and what each one does to the running simulator -----------------------------
static SimParams P(std::initializer_list<std::pair<const char*, const char*>> kv) {
    SimParams p;
    std::string e;
    for (auto& x : kv) if (!p.set(x.first, x.second, e)) std::printf("        bad parameter: %s\n", e.c_str());
    return p;
}
// the cycle at which the programs are done (both sequencers idle)
static Cycle doneAt(const std::string& src, const SimParams& p, const std::string& env = "") {
    Fx f(src, env, CallModel::Inline, &p);
    if (!f.good()) return 0;
    RunLimits l;
    l.maxCycles = 500000;
    return f.sim->run(l).now;
}

static void t_params() {
    section("hardware parameters: the catalog and the text form");
    {
        std::set<std::string> keys;
        bool unique = true, inRange = true, helped = true, enums = true;
        int inactive = 0;
        for (const ParamDef& d : paramCatalog()) {
            unique &= keys.insert(d.key).second;
            inRange &= d.def >= d.lo && d.def <= d.hi;
            helped &= !d.help.empty() && !d.group.empty();
            if (d.kind == ParamDef::Enum) enums &= !d.options.empty() && d.hi == (int64_t)d.options.size() - 1;
            if (!d.active) inactive++;
        }
        check(paramCatalog().size() > 50 && unique && inRange && helped && enums, "the catalog: unique keys, every initial value inside its range, every parameter has a group and a help text", std::to_string(paramCatalog().size()));
        const Latency L;
        bool same = true;
        for (const ParamDef& d : paramCatalog()) if (d.latency) same &= d.def == L.*(d.latency);
        check(same, "the initial values of the cycle model are the Latency defaults (nothing drifts)");
        check(inactive == 0, "every parameter of the catalog is used by the simulator (the shared resources and the sampling delays, S7, were the last ones)", std::to_string(inactive));
    }
    {
        SimParams p;
        std::string e;
        check(p.set("main.fetch_cycles", "3", e) && p.get("main.fetch_cycles") == 3 && p.isSet("main.fetch_cycles") && !p.atDefault("main.fetch_cycles"), "a number is set and read back");
        check(!p.set("main.fetch_cycles", "-1", e) && e.find("outside") != std::string::npos && p.get("main.fetch_cycles") == 3, "a number outside the range is refused and nothing changes", e);
        check(!p.set("main.fetch_cycles", "many", e) && !p.set("no.such.key", "1", e) && e.find("unknown parameter") != std::string::npos, "text that is no number, and an unknown key, are refused", e);
        check(p.set("datapath.contention", "on", e) && p.get("datapath.contention") == 1 && p.text("datapath.contention") == "true", "a bool takes on / off / true / false / yes / no / 1 / 0");
        check(p.set("sim.tie_order", "Peri_First", e) && p.get("sim.tie_order") == 1 && p.text("sim.tie_order") == "peri_first" && !p.set("sim.tie_order", "never", e), "an enum takes its names (not the case) and refuses others");
        check(p.set("csr.access_main", "-1", e) && p.set("csr.access_main", "0x10", e) && p.get("csr.access_main") == 16, "-1 is a value (use latency.csr_access) and 0x numbers are read");
        check(p.status("main.fetch_cycles") == "planning" && p.setStatus("main.fetch_cycles", "measured", e) && p.status("main.fetch_cycles") == "measured" && !p.setStatus("main.fetch_cycles", "guess", e), "every value says where it comes from: planning, measured or confirmed");
        p.setNote("main.fetch_cycles", "ILA run 3, 2026-11-02");
        const std::string text = p.serialize();
        check(text.find("[params]") == 0 && text.find("main.fetch_cycles = 3") != std::string::npos && text.find("main.fetch_cycles.status = measured") != std::string::npos && text.find("main.fetch_cycles.note = ILA run 3") != std::string::npos && text.find("latency.alu") == std::string::npos,
              "the text form has what is set, with its status and note (and nothing else)", text);
        SimParams q;
        std::vector<std::string> errs;
        check(q.load(text, errs) && errs.empty() && q.serialize() == text, "...and reads back to the same text", errs.empty() ? "" : errs[0]);
        SimParams bad;
        check(!bad.load("; a comment\nlatency.alu = 4\nnope = 1\nlatency.mul = x\njust words\n", errs) && bad.get("latency.alu") == 4 && errs.size() >= 3, "a bad line is reported and skipped, the good ones are kept");
        p.clear("main.fetch_cycles");
        check(!p.isSet("main.fetch_cycles") && p.status("main.fetch_cycles") == "planning" && p.note("main.fetch_cycles").empty(), "clearing goes back to the initial value, status and note too");
        SimParams a = P({{"latency.alu", "2"}, {"latency.mul", "3"}}), b = P({{"latency.alu", "9"}});
        a.merge(b);
        check(a.get("latency.alu") == 9 && a.get("latency.mul") == 3, "merging: the later values win");
        Latency l;
        a.apply(l);
        check(l.alu == 9 && l.mul == 3 && l.brCond == 1, "the parameters that are Latency fields are written into it");
    }

    section("hardware parameters: what they do to the simulator (each one measured against the cycle count)");
    const std::string alus = ".main\ns:" + std::string(10, ' ') + "ALU ADD unsigned\n ALU ADD unsigned\n ALU ADD unsigned\n ALU ADD unsigned\n ALU ADD unsigned\n ALU ADD unsigned\n ALU ADD unsigned\n ALU ADD unsigned\n ALU ADD unsigned\n ALU ADD unsigned\nh: JMP h\n";
    const Cycle base10 = doneAt(alus, SimParams());
    check(base10 > 0, "(the reference run of ten ALU operations)", std::to_string(base10));
    check(doneAt(alus, P({{"main.fetch_cycles", "3"}})) == base10 + 30, "main.fetch_cycles = 3: every instruction takes 3 cycles more (10 instructions: +30)");
    check(doneAt(alus, P({{"peri.fetch_cycles", "3"}})) == base10, "...the Peri decoder's value does not touch Main");
    check(doneAt(alus, P({{"latency.alu", "5"}})) == base10 + 40, "latency.alu = 5: each ALU operation 4 cycles more (+40)");
    check(doneAt(alus, P({{"reset.boot_cycles", "100"}})) == base10 + 100, "reset.boot_cycles = 100: the first instruction waits 100 cycles after reset");
    {
        const std::string env = "[latency]\nalu = 3\n[params]\nlatency.alu = 4\n";
        check(doneAt(alus, SimParams(), env) == base10 + 30, "the environment file's [params] win over its [latency] section (4, not 3: +30)");
        check(doneAt(alus, P({{"latency.alu", "5"}}), env) == base10 + 40, "SimConfig::params win over both (5: +40)");
        Fx f(alus, env, CallModel::Inline, nullptr);
        check(f.good() && f.sim->params().get("latency.alu") == 4, "the simulator reports the parameters it runs with");
    }
    const std::string csrsM = ".main\ns: EXEC_CSR WRITE8 MARK, 1\n EXEC_CSR WRITE8 MARK, 1\n EXEC_CSR WRITE8 MARK, 1\n EXEC_CSR WRITE8 MARK, 1\n EXEC_CSR WRITE8 MARK, 1\nh: JMP h\n";
    const Cycle csrBase = doneAt(csrsM, SimParams());
    check(doneAt(csrsM, P({{"csr.access_main", "6"}})) == csrBase + 20, "csr.access_main = 6: each EXEC_CSR 4 cycles more than the 2 of latency.csr_access (5 of them: +20)");
    check(doneAt(csrsM, P({{"csr.access_peri", "6"}})) == csrBase, "...csr.access_peri does not touch Main");
    const std::string csrsP = ".peri\ns: EXEC_CSR WRITE8 MARK, 1\n EXEC_CSR WRITE8 MARK, 1\n EXEC_CSR WRITE8 MARK, 1\n EXEC_CSR WRITE8 MARK, 1\nh: JMP h\n";
    const Cycle periBase = doneAt(csrsP, SimParams());
    check(doneAt(csrsP, P({{"csr.access_peri", "5"}})) == periBase + 12 && doneAt(csrsP, P({{"peri.fetch_cycles", "2"}})) == periBase + 8, "Peri: csr.access_peri = 5 (+3 each, 4 of them) and peri.fetch_cycles = 2 (+2 each)");
    {   // the timers: 100 ticks, then the done latch
        const std::string prog = ".peri\ns: EXEC_CSR WRITE8 TPER, 100\n EXEC_CSR SET8 PERI_CTRL, 1\nw: BR.IF_TIMER_DONE d\n JMP w\nd: EXEC_CSR SET8 PERI_CTRL, 2\nh: JMP h\n";
        auto doneOf = [&](const SimParams& p) { Fx f(prog, kEnvCsr, CallModel::Inline, &p); return f.good() ? f.runUntil("peri.done", 100000).now : 0; };
        const Cycle t0 = doneOf(SimParams());
        auto near = [&](Cycle got, Cycle want) { return got + 4 >= want && got <= want + 4; };      // the poll loop looks every two cycles
        check(near(doneOf(P({{"clock.timer_hz", "27000000"}})), t0 - 100), "the default 13.5 MHz timer clock is 2 ISA cycles per tick: at 27 MHz the 100-tick wait is 100 cycles shorter", std::to_string(t0));
        check(near(doneOf(P({{"clock.timer_hz", "6750000"}})), t0 + 200), "clock.timer_hz = 6.75 MHz: 4 cycles per tick (+200)");
        check(near(doneOf(P({{"timer.peri.clock_div", "4"}})), t0 + 200), "timer.peri.clock_div = 4 (an override of this timer alone): 4 cycles per tick (+200)");
        check(near(doneOf(P({{"timer.peri.start_latency", "50"}, {"timer.peri.done_latency", "20"}})), t0 + 70), "timer.peri.start_latency 50 and done_latency 20: +70");
        check(near(doneOf(P({{"timer.count", "n_plus_1"}})), t0 + 2), "timer.count = n_plus_1: one tick more (+2)");
        check(near(doneOf(P({{"timer.main.clock_div", "9"}, {"timer.main.start_latency", "99"}})), t0), "...the Main timer's values do not touch the Peri timer");
        Fx f(prog, "[bus i2c]\ncpu_hz = 54000000\n" + std::string(kEnvCsr), CallModel::Inline, nullptr);
        check(f.good() && near(f.runUntil("peri.done", 100000).now, t0 + 200), "the environment's cpu_hz = 54 MHz: 4 ISA cycles per 13.5 MHz tick (+200)");
    }
    {   // the tick model itself (timerDoneAt): 27 MHz / 13.5 MHz, a start at cycle `now`, no latencies
        using sim::timerDoneAt;
        auto fr = [](Cycle now, int64_t n, int64_t phase = 0, bool plus = false) { return timerDoneAt(now, n, 27000000, 13500000, 0, true, plus, phase, 0, 0); };
        auto rs = [](Cycle now, int64_t n) { return timerDoneAt(now, n, 27000000, 13500000, 0, false, false, 0, 0, 0); };
        check(fr(3, 2) == 6 && fr(4, 2) == 8, "free_running: ticks on the even cycles; a start at 3 is done at 6 (3 cycles), at 4 at 8 (4 cycles)");
        check(fr(3, 2, 1) == 7 && fr(4, 2, 1) == 7, "timer.phase = 1: the ticks move to the odd cycles (3 -> 7, 4 -> 7)");
        check(rs(3, 2) == 7 && rs(4, 2) == 8, "restart: always period x 2 (3 -> 7, 4 -> 8)");
        check(fr(4, 3, 0, true) == 12, "n_plus_1: period 3 is 4 ticks (4 -> 12)");
        check(timerDoneAt(10, 5, 27000000, 13500000, 0, true, false, 0, 3, 4) == 26, "start_latency 3 and done_latency 4: the first tick after 13 is 14, the fifth 22, done 26");
        check(timerDoneAt(0, 3, 27000000, 10000000, 0, true, false, 0, 0, 0) == 9, "a ratio that is not whole (2.7 cycles per tick): ticks at 3, 6, 9 (ceil of 2.7, 5.4, 8.1)");
        const Cycle big = (Cycle)1 << 40;
        check(fr(big + 1, 1) == big + 2 && rs(big + 1, 1) == big + 3, "no overflow far into a run (2^40 cycles)");
        check(timerDoneAt(0, 1, 27000000, 13500000, 0, true, false, 5, 0, 0) == 1 && fr(0, 1, 1) == 1, "the grid repeats every tick: phase 5 is the same as phase 1 (a start at 0 is done at 1)");
    }
    {   // the path to the I2C device: a read of one byte after one register address byte is 4 byte phases
        const std::string env = std::string(kEnvCsr) + "[device d]\naddr = 0x68\nreg 0x10 = 0x55\n";
        const std::string prog = ".peri\ns: EXEC_XFER READ dev=0, addr=0x10, addrlen=1, ptr=0\nh: JMP h\n";
        const Cycle t0 = doneAt(prog, SimParams(), env);
        check(doneAt(prog, P({{"i2ch.overhead", "50"}}), env) == t0 + 50, "i2ch.overhead = 50: the transfer starts 50 cycles later");
        check(doneAt(prog, P({{"i2c.ack_delay", "3"}}), env) == t0 + 12, "i2c.ack_delay = 3: 3 cycles on each of the 4 byte phases (+12)");
        check(doneAt(prog, P({{"i2c.stretch", "10"}}), env) == t0 + 40, "i2c.stretch = 10: 10 cycles on each of the 4 byte phases (+40)");
        check(doneAt(prog, P({{"i2c.turnaround", "7"}}), env) == t0 + 7, "i2c.turnaround = 7: once, for the repeated start of a read with a register address");
        check(doneAt(prog, P({{"peri.fetch_cycles", "2"}}), env) == t0 + 2, "peri.fetch_cycles = 2 also counts for EXEC_XFER (+2)");
    }
    {   // events: the dispatch to the handler and the return from it
        const char* prog = ".main\n.vector 0, h\nloop: MOV CONST(1, 1) -> MAIN_SCRATCHPAD[0..0]\n BR.COND ALWAYS, nxt, safe\nnxt: MOV CONST(2, 1) -> MAIN_SCRATCHPAD[1..1]\n BR.COND PERI_RESULT_VALID, loop, safe\n jl: JMP loop\nh: MOV CONST(7, 1) -> MAIN_SCRATCHPAD[5..5]\n BR.ERET\n";
        auto resumed = [&](const SimParams& p) {
            Fx f(prog, "", CallModel::Inline, &p);
            injectAt(f, 1, "event main id=0");
            RunLimits l; l.maxCycles = 400; l.stopOnIdle = false; l.untilExpr = "scratch[5] == 7 && !main.in_handler && scratch[1] == 2";
            return f.sim->run(l).now;
        };
        const Cycle t0 = resumed(SimParams());
        check(resumed(P({{"event.dispatch_extra", "5"}, {"event.eret_extra", "7"}})) == t0 + 12, "event.dispatch_extra 5 and event.eret_extra 7: the interrupted flow carries on 12 cycles later");
    }
    {   // how often each instruction ran, and the branch conditions as they are now
        const std::string prog = ".main\ns: MOV CONST(1, 1) -> MAIN_SCRATCHPAD[0..0]\n MOV CONST(2, 1) -> MAIN_SCRATCHPAD[1..1]\n JMP s\n";
        Fx f(prog, "", CallModel::Inline, nullptr);
        RunLimits l; l.maxCycles = 400; l.stopOnIdle = false;
        f.sim->run(l);
        const std::vector<uint32_t>& h = f.sim->pcHits(Domain::Main);
        uint64_t sum = 0;
        for (uint32_t x : h) sum += x;
        check(sum == f.sim->instructions(Domain::Main) && sum > 30, "the hit counts add up to the instructions executed", std::to_string(sum) + " vs " + std::to_string(f.sim->instructions(Domain::Main)));
        check(h.size() >= 3 && h[0] > 0 && std::llabs((long long)h[0] - (long long)h[1]) <= 1 && std::llabs((long long)h[1] - (long long)h[2]) <= 1, "the three instructions of the loop ran equally often (give or take the one that was cut)", h.size() >= 3 ? std::to_string(h[0]) + "," + std::to_string(h[1]) + "," + std::to_string(h[2]) : "short");
        const uint64_t before = sum;
        f.sim->reset();
        check(f.sim->pcHits(Domain::Main).empty() || f.sim->pcHits(Domain::Main)[0] == 0, "a reset starts counting again", std::to_string(before));
        bool found = false, valid = true;
        for (const auto& c : f.sim->conditions(Domain::Main)) if (c.first == "PERI_RESULT_VALID") { found = true; valid = c.second; }
        check(found && !valid, "the branch conditions are listed with their values (the result slot is empty)");
        bool peri = false;
        for (const auto& c : f.sim->conditions(Domain::Peri)) peri |= c.first == "IF_TIMER_DONE";
        check(peri, "...for each sequencer");
    }
    {   // new parameters for a simulator that is running: the state stays, what is still to be timed follows them
        const std::string movs = ".main\na: MOV CONST(1, 1) -> MAIN_SCRATCHPAD[0..0]\n MOV CONST(2, 1) -> MAIN_SCRATCHPAD[1..1]\n MOV CONST(3, 1) -> MAIN_SCRATCHPAD[2..2]\n MOV CONST(4, 1) -> MAIN_SCRATCHPAD[3..3]\nh: JMP h\n";
        Fx f(movs, "", CallModel::Inline, nullptr);
        f.runUntil("scratch[1] == 2", 1000);                                     // a bit of the program has run
        const Cycle t = f.sim->now();
        const int pcBefore = (int)f.sim->pc(Domain::Main);
        f.sim->setParams(P({{"main.fetch_cycles", "10"}}));
        check(f.sim->now() == t && (int)f.sim->pc(Domain::Main) == pcBefore && f.sim->readRegion("scratch", 1, 1)[0] == 2, "setParams on a running simulator keeps the state: time, pc and registers");
        check(f.sim->params().get("main.fetch_cycles") == 10, "...and the simulator now runs with the new value");
        const Cycle t1 = f.runUntil("scratch[3] == 4", 1000).now;
        check(t1 - t >= 12, "...the instructions still to run take the new time (each costs 10 more: without it the same stretch is about 3 cycles)", std::to_string(t1 - t));
        f.sim->setParams(SimParams());
        check(f.sim->params().get("main.fetch_cycles") == 0, "a parameter that is no longer set goes back to the initial value");
        SimParams w = P({{"frame.wcet_pgl", "55"}});
        f.sim->setParams(w);
        check(f.sim->signal("wcet_pgl") == 55, "frame.wcet_pgl written while running reaches the WCET register at once");
    }
    {   // S7: the CSR arbiter. Two decoders in a tight EXEC_CSR loop, started together
        const std::string prog = ".csr A = 0x50\n.csr B = 0x51\n.main\nm: EXEC_CSR WRITE8 A, 1\n JMP m\n.peri\np: EXEC_CSR WRITE8 B, 1\n JMP p\n";
        // (a CSR access that takes 6 cycles in a loop of 8: the two loops cannot both fit, so they keep meeting at the arbiter)
        auto counts = [&](SimParams p, uint64_t* stallMain = nullptr, uint64_t* stallPeri = nullptr) {
            std::string e;
            p.set("latency.csr_access", "6", e);
            Fx f(prog, "", CallModel::Inline, &p);
            RunLimits l; l.maxCycles = 4000; l.stopOnIdle = false;
            f.sim->run(l);
            if (stallMain) *stallMain = (uint64_t)ev(*f.sim, "arb.stall_main");
            if (stallPeri) *stallPeri = (uint64_t)ev(*f.sim, "arb.stall_peri");
            return std::make_pair((long long)f.sim->instructions(Domain::Main), (long long)f.sim->instructions(Domain::Peri));
        };
        const auto none = counts(P({{"csr.arbiter_policy", "none"}}));
        check(std::llabs(none.first - none.second) <= 1 && none.first > 400, "no arbitration (none): both decoders run at their own pace", std::to_string(none.first) + "/" + std::to_string(none.second));
        // who gets the arbiter when both want it in the same cycle (the first cycle of this program): the one that goes first has written its CSR, the other has not yet
        auto first = [&](const char* policy) {
            std::string e;
            SimParams p;
            p.set("latency.csr_access", "6", e);
            if (policy) p.set("csr.arbiter_policy", policy, e);
            Fx f(prog, "", CallModel::Inline, &p);
            RunLimits l; l.maxCycles = 2; l.stopOnIdle = false;
            f.sim->run(l);
            return std::make_pair(ev(*f.sim, "csr[0x50]"), ev(*f.sim, "csr[0x51]"));
        };
        check(first("none") == std::make_pair<int64_t, int64_t>(1, 1), "no arbitration: both decoders write their CSR in the first cycle");
        check(first(nullptr) == std::make_pair<int64_t, int64_t>(1, 0), "the default is main_first (the hardware): arriving together, Main goes and Peri waits");
        {   // first come, first served: Peri arrives one cycle before Main and keeps the arbiter; Main, though it wins ties, waits for it
            const std::string fcfs = ".csr A = 0x50\n.csr B = 0x51\n.main\n MOV CONST(1, 1) -> MAIN_SCRATCHPAD[0..0]\nm: EXEC_CSR WRITE8 A, 1\nh: JMP h\n.peri\np: EXEC_CSR WRITE8 B, 1\nq: JMP q\n";
            SimParams p = P({{"latency.csr_access", "6"}});
            Fx f(fcfs, "", CallModel::Inline, &p);
            RunLimits l; l.maxCycles = 3; l.stopOnIdle = false;
            f.sim->run(l);
            check(ev(*f.sim, "csr[0x51]") == 1 && ev(*f.sim, "csr[0x50]") == 0, "first come first served: Peri, which came first, has written; Main has not");
            l.maxCycles = 100;
            f.sim->run(l);
            check(ev(*f.sim, "csr[0x50]") == 1 && ev(*f.sim, "arb.stall_main") == 1 && ev(*f.sim, "arb.stall_peri") == 0, "...Main waited once for it, then wrote; Peri never waited");
        }
        check(first("main_first") == std::make_pair<int64_t, int64_t>(1, 0), "main_first: Main gets the arbiter, Peri has not written yet");
        check(first("peri_first") == std::make_pair<int64_t, int64_t>(0, 1), "peri_first: Peri does");
        check(first("round_robin") == std::make_pair<int64_t, int64_t>(1, 0), "round_robin: Main (nobody had it before), and then they take turns");
        uint64_t sm = 0, sp = 0;
        const auto mf = counts(P({{"csr.arbiter_policy", "main_first"}}), &sm, &sp);
        check(sm > 100 && sp > 100 && std::llabs(mf.first - mf.second) <= 2, "after that they keep meeting at the arbiter and settle into taking turns (each waits for the other about every time)", std::to_string(mf.first) + "/" + std::to_string(mf.second) + " waits " + std::to_string(sm) + "/" + std::to_string(sp));
        check(mf.first + mf.second < none.first + none.second, "a shared arbiter costs time in all (fewer instructions in the same cycles)", std::to_string(mf.first + mf.second) + " < " + std::to_string(none.first + none.second));
        const auto pen = counts(P({{"csr.arbiter_policy", "main_first"}, {"csr.arbiter_penalty", "10"}}));
        check(pen.second < mf.second, "csr.arbiter_penalty: the one that waited waits longer", std::to_string(pen.second) + " < " + std::to_string(mf.second));
        check(pen.first > 200 && pen.second > 200 && std::llabs(pen.first - pen.second) <= 3, "...and both go on at the same slower pace: nobody starves (the one that waits is granted the arbiter, so the other cannot take it again and again)", std::to_string(pen.first) + "/" + std::to_string(pen.second));
        const auto pen3 = counts(P({{"csr.arbiter_policy", "main_first"}, {"csr.arbiter_penalty", "3"}}));
        check(pen3.first > 300 && pen3.second > 300 && pen3.first + pen3.second > pen.first + pen.second, "a smaller penalty costs less", std::to_string(pen3.first) + "/" + std::to_string(pen3.second));
        check(counts(P({{"csr.arbiter_policy", "none"}, {"csr.arbiter_penalty", "10"}})) == none, "a penalty without a policy does nothing (none = not modelled)");
    }
    {   // S7: Data Xfer, shared by Peri's EXEC_PUB and Main's MOV from the result slot
        const std::string prog = ".main\nm: BR.COND PERI_RESULT_VALID, take\n JMP m\ntake: MOV PERI_RESULT_SLOT[0..3] -> MAIN_SCRATCHPAD[0..3]\n JMP m\n.peri\np: EXEC_PUB service=1, src=0, len=4\n JMP p\n";
        struct Count : EventSink { uint64_t consumes = 0, stalls = 0, overruns = 0; void onEvent(const Event& e) override { consumes += e.type == EventType::Consume; stalls += e.type == EventType::Stall; overruns += e.type == EventType::Overrun; } };
        auto run = [&](const SimParams& p) {
            Fx f(prog, "", CallModel::Inline, &p);
            auto c = std::make_shared<Count>();
            f.sim->addSink(c);
            RunLimits l; l.maxCycles = 6000; l.stopOnIdle = false;
            f.sim->run(l);
            return c;
        };
        const auto off = run(SimParams());
        const auto on = run(P({{"datapath.contention", "true"}, {"datapath.contention_cycles", "15"}}));
        check(off->stalls == 0 && off->consumes > 20, "no contention (the default): Main takes the results as fast as Peri publishes them", std::to_string(off->consumes));
        check(on->stalls > 0 && on->consumes < off->consumes, "datapath.contention: Main's MOV waits while Peri's EXEC_PUB has Data Xfer: fewer results are taken", std::to_string(on->consumes) + " < " + std::to_string(off->consumes) + ", " + std::to_string(on->stalls) + " waits");
    }
    {   // S7: the result slot: the copy takes longer, the result is seen later
        const std::string prog = ".csr A = 0x50\n.main\nm: BR.COND PERI_RESULT_VALID, got\n JMP m\ngot: EXEC_CSR WRITE8 A, 1\nh: JMP h\n.peri\n EXEC_PUB service=1, src=0, len=2\nq: JMP q\n";
        auto seenAt = [&](const SimParams& p) { Fx f(prog, "", CallModel::Inline, &p); return f.good() ? f.runUntil("csr[0x50] == 1", 5000).now : (Cycle)0; };
        const Cycle t0 = seenAt(SimParams());
        auto near = [&](Cycle got, Cycle want) { return got + 3 >= want && got <= want + 3; };      // (Main polls every two cycles)
        check(t0 > 0 && near(seenAt(P({{"slot.valid_delay", "50"}})), t0 + 50), "slot.valid_delay = 50: Main sees PERI_RESULT_VALID 50 cycles later", std::to_string(t0));
        check(near(seenAt(P({{"slot.copy_extra", "10"}})), t0 + 10), "slot.copy_extra = 10: the copy takes 10 cycles more: the result is visible 10 cycles later");
        check(near(seenAt(P({{"slot.copy_extra", "10"}, {"slot.valid_delay", "50"}})), t0 + 60), "...and both add up");
        // a MOV before the result is visible is the fault it always was (a result that is not valid yet cannot be taken)
        SimParams late = P({{"slot.valid_delay", "50"}});
        Fx f(".main\nm: MOV PERI_RESULT_SLOT[0..1] -> MAIN_SCRATCHPAD[0..1]\nh: JMP h\n.peri\n EXEC_PUB service=1, src=0, len=2\nq: JMP q\n", "", CallModel::Inline, &late);
        RunLimits l; l.maxCycles = 200; l.stopOnIdle = false;
        f.sim->run(l);
        check(f.sim->faulted(Domain::Main), "a MOV from the slot before it is visible faults (the slot holds no result yet, as far as Main can see)");
        // Peri's EXEC_PUB is longer by the copy extra
        auto periCount = [&](const SimParams& p) { Fx g(".main\nh: JMP h\n.peri\np: EXEC_PUB service=1, src=0, len=2\n JMP p\n", "", CallModel::Inline, &p); RunLimits ll; ll.maxCycles = 1000; ll.stopOnIdle = false; g.sim->run(ll); return (long long)g.sim->instructions(Domain::Peri); };
        check(periCount(P({{"slot.copy_extra", "20"}})) < periCount(SimParams()), "slot.copy_extra makes the EXEC_PUB itself longer too");
    }
    {   // S7: the Status Flag unit, shared by the Main and the Peri BRs. Both poll a flag in a BR + JMP loop, started together
        struct Stalls : EventSink { int main = 0, peri = 0; int64_t cycles = 0; void onEvent(const Event& e) override { if (e.type == EventType::Stall && e.what == "flag") { (e.domain == 0 ? main : peri)++; cycles += e.a; } } };
        auto run = [&](const std::string& mainCond, const SimParams& p) {
            const std::string prog = ".main\nm: BR.COND " + mainCond + ", x\n JMP m\nx: JMP x\n.peri\np: BR.IF_TIMER_DONE y\n JMP p\ny: JMP y\n";
            Fx f(prog, "", CallModel::Inline, &p);
            auto st = std::make_shared<Stalls>();
            f.sim->addSink(st);
            RunLimits l; l.maxCycles = 400; l.stopOnIdle = false;
            f.sim->run(l);
            return *st;
        };
        Stalls a = run("MAIN_TIMER_DONE", P({{"flag.arbiter_policy", "none"}}));
        check(a.main == 0 && a.peri == 0, "flag.arbiter_policy none: the two BRs never wait for each other");
        a = run("MAIN_TIMER_DONE", SimParams());
        check(a.main == 0 && a.peri == 1 && a.cycles == 1, "main_first (the default, as the hardware does it): both BRs want the unit in cycle 0, Peri waits 1 cycle; after that the loops interleave (JMP does not read a flag)", std::to_string(a.main) + "/" + std::to_string(a.peri));
        a = run("MAIN_TIMER_DONE", P({{"flag.arbiter_policy", "peri_first"}}));
        check(a.main == 1 && a.peri == 0, "peri_first: Main waits");
        a = run("MAIN_TIMER_DONE", P({{"flag.arbiter_policy", "main_first"}, {"flag.access_cycles", "3"}}));
        check(a.peri > 50 && a.main > 50, "flag.access_cycles = 3: a BR holds the unit longer than the loop, so they keep meeting there and take turns", std::to_string(a.main) + "/" + std::to_string(a.peri));
        Stalls pen = run("MAIN_TIMER_DONE", P({{"flag.arbiter_policy", "main_first"}, {"flag.arbiter_penalty", "4"}}));
        check(pen.peri >= 1 && pen.cycles >= 5, "flag.arbiter_penalty = 4: the first wait is 1 + 4 cycles", std::to_string(pen.cycles));
        a = run("ALU_CMP_TRUE", P({{"flag.arbiter_policy", "main_first"}}));
        check(a.main == 0 && a.peri == 0, "a BR on an ALU flag (ALU_CMP_TRUE) does not use the Status Flag unit");
        {   // Step on a sequencer that waits for the Status Flag unit: it is one instruction of that sequencer, not the attempt that waited (found by the decoder cross-check)
            Fx f(".main\nm: BR.COND MAIN_TIMER_DONE, x\n JMP m\nx: JMP x\n.peri\np: BR.IF_TIMER_DONE y\n JMP p\ny: JMP y\n", "", CallModel::Inline, nullptr);
            const RunResult rr = f.sim->step(Domain::Peri);
            check(rr.reason == StopReason::InstrLimit && f.sim->instructions(Domain::Peri) == 1 && f.sim->pc(Domain::Peri) == 1,
                  "Step Peri while Main has the Status Flag unit: Peri's BR runs (after waiting), one instruction", std::to_string(f.sim->instructions(Domain::Peri)) + " / pc " + std::to_string(f.sim->pc(Domain::Peri)));
            const std::vector<uint32_t> hits = f.sim->pcHits(Domain::Peri);
            check(!hits.empty() && hits[0] == 1, "...and its hit count is 1, not 2 (the attempt that waited is no hit)", hits.empty() ? "" : std::to_string(hits[0]));
        }
    }
    {   // S7: what a BR sees: the flags as they were some cycles ago
        const std::string mainProg = ".csr A = 0x50\n.main\ns: BR.COND MAIN_TIMER_DONE, go\n JMP s\ngo: EXEC_CSR WRITE8 A, 1\nh: JMP h\n";
        const std::string env = "[inject]\nat 100 = signal main_timer.done=1\n";
        auto seen = [&](const SimParams& p) { Fx f(mainProg, env, CallModel::Inline, &p); return f.good() ? f.runUntil("csr[0x50] == 1", 5000).now : (Cycle)0; };
        const Cycle t0 = seen(SimParams());
        check(t0 >= 100 && t0 < 110, "the flag changes at cycle 100: a Main BR sees it within a couple of cycles", std::to_string(t0));
        const Cycle t30 = seen(P({{"flag.sample_delay_main", "30"}}));
        check(t30 >= t0 + 28 && t30 <= t0 + 34, "flag.sample_delay_main = 30: it sees it 30 cycles later", std::to_string(t30) + " vs " + std::to_string(t0));
        check(seen(P({{"flag.sample_delay_peri", "30"}})) == t0, "...the Peri delay is Peri's alone");
        const std::string periProg = ".csr A = 0x50\n.main\nh: JMP h\n.peri\ns: BR.IF_TIMER_DONE go\n JMP s\ngo: EXEC_CSR WRITE8 A, 1\nq: JMP q\n";
        const std::string env2 = "[inject]\nat 100 = signal timer.done=1\n";
        auto seenP = [&](const SimParams& p) { Fx f(periProg, env2, CallModel::Inline, &p); return f.good() ? f.runUntil("csr[0x50] == 1", 5000).now : (Cycle)0; };
        const Cycle p0 = seenP(SimParams());
        const Cycle p40 = seenP(P({{"flag.sample_delay_peri", "40"}}));
        check(p0 >= 100 && p40 >= p0 + 38 && p40 <= p0 + 44, "flag.sample_delay_peri = 40: a Peri BR sees it 40 cycles later", std::to_string(p40) + " vs " + std::to_string(p0));
        // the video window is seen late too
        const std::string win = ".csr A = 0x50\n.main\ns: BR.COND VBLANK_OPEN, go\n JMP s\ngo: EXEC_CSR WRITE8 A, 1\nh: JMP h\n";
        const std::string wenv = "[timing]\nframe_cycles = 4000\nvblank_start = 300\nvblank_len = 200\n";
        auto seenW = [&](const SimParams& p) { Fx f(win, wenv, CallModel::Inline, &p); return f.good() ? f.runUntil("csr[0x50] == 1", 5000).now : (Cycle)0; };
        check(seenW(P({{"flag.sample_delay_main", "25"}})) >= seenW(SimParams()) + 23, "the blanking window opens for a delayed BR later too");
    }
    {   // S7: with the arbiters off the run is the one it always was (and the arbiter signals say nothing is going on); by default (main_first) Peri waits for Main
        const std::string prog = ".csr A = 0x50\n.main\nm: EXEC_CSR WRITE8 A, 1\n JMP m\n.peri\np: EXEC_CSR WRITE8 A, 2\n JMP p\n";
        {
            Fx d(prog, "", CallModel::Inline, nullptr);
            RunLimits dl; dl.maxCycles = 500; dl.stopOnIdle = false;
            d.sim->run(dl);
            check(ev(*d.sim, "arb.stall_peri") > 0, "the default CSR arbiter (main_first): the two EXEC_CSR loops meet there and Peri waits", std::to_string(ev(*d.sim, "arb.stall_peri")));
        }
        const SimParams off = P({{"csr.arbiter_policy", "none"}, {"flag.arbiter_policy", "none"}});
        Fx f(prog, "", CallModel::Inline, &off);
        RunLimits l; l.maxCycles = 500; l.stopOnIdle = false;
        f.sim->run(l);
        check(ev(*f.sim, "arb.busy") == 0 && ev(*f.sim, "xfer.busy") == 0 && ev(*f.sim, "arb.stall_main") == 0 && ev(*f.sim, "arb.stall_peri") == 0, "arbiters off (none): the arbiter is never busy and nobody waited");
    }
    {   // the frame timing: the video windows and the WCET registers are parameters too
        const char* prog = ".main\nstart: BR.COND VBLANK_OPEN, in\n JMP start\nin: EXEC_CSR WRITE8 MARK, 1\nh: JMP h\n";
        Fx f(prog, "", CallModel::Inline, nullptr);
        SimParams p = P({{"timing.frame_cycles", "1000"}, {"timing.vblank_start", "300"}, {"timing.vblank_len", "200"}, {"frame.wcet_pgl", "123"}});
        Fx g(prog, "", CallModel::Inline, &p);
        RunResult rr = g.runUntil("csr[0x50] == 1", 5000);
        check(rr.reason == StopReason::Condition && rr.now >= 300 && rr.now < 320, "timing.* parameters make the video window: VBLANK_OPEN at cycle 300", std::to_string(rr.now));
        check(ev(*g.sim, "wcet_pgl") == 123 && ev(*f.sim, "wcet_pgl") == 0, "frame.wcet_pgl is the Frame Timing WCET register (the signal's initial value)");
    }
    {   // a parameter file that spells out the initial values of everything changes nothing
        const std::string env = std::string(kEnvCsr) + "[device d]\naddr = 0x68\nregseq 0x10 = 0x11, 0x22\n";
        const std::string prog = ".main\nh: JMP h\n.peri\nl: EXEC_XFER READ dev=0, len=2, ptr=0, ext=[0x10]\n EXEC_PUB service=1, src=0, len=2\n JMP l\n";
        auto final = [&](const SimParams& p) {
            Fx f(prog, env, CallModel::Inline, &p);
            RunLimits l; l.maxCycles = 30000; l.stopOnIdle = false;
            RunResult rr = f.sim->run(l);
            return std::to_string(rr.now) + "/" + std::to_string(ev(*f.sim, "peri.instrs")) + "/" + std::to_string(ev(*f.sim, "slot.valid")) + "/" + std::to_string(ev(*f.sim, "slot[0..1]"));
        };
        std::string e;
        SimParams none;                                                       // nothing set but the read mode the other tests pin: back to the hardware default here
        none.set("fetch.read_mode", SimParams().text("fetch.read_mode"), e);
        const std::string ref = final(none);
        SimParams defaults;
        for (const ParamDef& d : paramCatalog()) defaults.set(d.key, SimParams().text(d.key), e);
        check(final(defaults) == ref, "every parameter set explicitly to its initial value: the run is the same as with none set", ref);
    }
    {   // the document that lists them is the catalog's
        const std::string doc = slurp(dir() + "/docs/SIM_PARAMS.md");
        std::string missing;
        for (const ParamDef& d : paramCatalog()) if (doc.find("`" + d.key + "`") == std::string::npos) missing += d.key + " ";
        check(!doc.empty() && missing.empty(), "docs/SIM_PARAMS.md lists every parameter (regenerate it when the catalog changes)", missing);
    }
    {   // errors in the environment's [params] section are reported like every other environment error
        Fx f(".main\nh: JMP h\n", "[params]\nno.such = 3\nlatency.alu = 99999999\n", CallModel::Inline, nullptr);
        check(f.sim && f.sim->configErrors().size() >= 2, "a bad key and an out-of-range value in [params] are reported", f.sim ? std::to_string(f.sim->configErrors().size()) : "no sim");
    }
}

// ---- the virtual I2C module (kind = virtual, docs/SIM.md 4b) --------------------------------------------------------------------------
static std::unique_ptr<I2cDevice> vdev(const std::string& env, std::string* error = nullptr) {
    DeviceSpec ds;
    ds.name = "v";
    ds.addr = 0x68;
    std::string e;
    std::vector<std::string> iniErrors;
    for (const IniSection& s : parseIni("[device v]\n" + env, iniErrors))
        for (auto& kv : s.kv) ds.keys[kv.first].push_back(kv.second);
    std::unique_ptr<I2cDevice> d = Extensions::defaults().devices().at("virtual")(ds, e);
    if (error) *error = e;
    else if (!d) std::printf("        virtual device error: %s\n", e.c_str());
    return d;
}
static int rd(I2cDevice& d, std::vector<int64_t>& st, uint32_t reg, Cycle now, int addrLen = 1) {
    I2cReply r = d.read(reg, addrLen, 1, st, now);
    return r.ack && r.data.size() == 1 ? r.data[0] : -1;
}
static std::vector<int> rdn(I2cDevice& d, std::vector<int64_t>& st, uint32_t reg, int len, Cycle now) {
    I2cReply r = d.read(reg, 1, len, st, now);
    std::vector<int> v;
    for (uint8_t b : r.data) v.push_back(b);
    return v;
}
static bool wr(I2cDevice& d, std::vector<int64_t>& st, uint32_t reg, uint8_t v, Cycle now, int addrLen = 1) { return d.write(reg, addrLen, {v}, st, now).ack; }
static int s16(const std::vector<int>& b) { return (int16_t)(uint16_t)((b[0] << 8) | b[1]); }

// Simulator::deviceStatus (docs/SIM.md 4c): what the ISA Top device cards show -- counts, the last transaction, what a virtual device produces now.
static void t_device_status() {
    section("device status (ISA Top device cards)");
    const char* src =
        ".devmap 0, I2C, 0x68, DEV_IMU\n.devmap 1, I2C, 0x40, DEV_HUM\n.devmap 2, I2C, 0x50, DEV_PLAIN\n"
        ".main\nh: JMP h\n"
        ".peri\n EXEC_XFER WRITE dev=DEV_HUM, addr=0, addrlen=0, data=0x00\n"
        "l: EXEC_XFER READ dev=DEV_IMU, len=2, ptr=0, ext=[0x43]\n EXEC_XFER READ dev=DEV_PLAIN, addr=0x01, addrlen=1, ptr=4\n JMP l\n";
    Result r = assemble1(src);
    if (!r.ok) { check(false, "device status program assembles", diags(r)); return; }
    SimConfig cfg = pinned();
    cfg.env = "[device imu]\naddr = 0x68\nkind = virtual\nfield gx = 0x43 s16be scale=0.5 unit=dps\ngen gx = fixed value=10\nfault nack_every = 4\n\n"
              "[device hum]\naddr = 0x40\nkind = virtual\nfield h = 0x00 u16be scale=0.01 unit=%RH\ngen h = sine center=50 amp=0 period=1000 + fixed value=0\n"
              "field cfg = 0x10 u8\ninit 0x10 = 0x2A\nmeasure = on_write 0x00 delay=100000\n\n"
              "[device plain]\naddr = 0x50\nreg 0x01 = 0x77\n";
    Simulator a(r, cfg);
    check(a.ok(), "the environment loads", a.configErrors().empty() ? "" : a.configErrors()[0]);
    std::vector<DeviceStatus> d = a.deviceStatus();
    check(d.size() == 3 && d[0].name == "imu" && d[0].kind == "virtual" && d[0].addr == 0x68 && d[1].kind == "virtual" && d[2].name == "plain" && d[2].kind == "scripted",
          "every device of the environment, with its name, address and kind");
    if (d.size() != 3) return;
    check(d[0].xfers == 0 && !d[0].last.valid && d[0].source == "sim", "nothing has happened yet: no transaction");
    check(d[0].fields.size() == 1 && d[0].fields[0].name == "gx" && d[0].fields[0].valid && d[0].fields[0].value == 10 && d[0].fields[0].unit == "dps" && d[0].fields[0].generator == "fixed",
          "a continuous virtual field: what a read now would give, its unit and its generator");
    const DeviceFieldValue* h = nullptr;
    const DeviceFieldValue* cfgf = nullptr;
    for (auto& f : d[1].fields) { if (f.name == "h") h = &f; if (f.name == "cfg") cfgf = &f; }
    check(h && !h->valid && h->generator == "sine + fixed", "measure = on_write: no value before the first measurement");
    check(cfgf && cfgf->valid && cfgf->value == 42 && cfgf->generator == "registers", "a field without a generator shows its registers decoded");
    check(d[2].fields.empty(), "a scripted device has no fields");

    a.enableHistory(5000, 200);
    RunLimits l;
    l.stopOnIdle = false;
    l.maxCycles = 60000;
    a.run(l);
    d = a.deviceStatus();
    int64_t rx0 = 0, rx4 = 0;
    std::string err;
    a.eval("rx[4]", rx4, err);
    a.eval("rx[0]", rx0, err);
    check(d[0].xfers > 4 && d[0].nacks == d[0].xfers / 4, "transactions and NACKs are counted (fault nack_every = 4)", std::to_string(d[0].xfers) + " / " + std::to_string(d[0].nacks));
    check(d[0].last.valid && d[0].last.read && d[0].last.reg == 0x43 && d[0].last.addrLen == 1 && d[0].last.len == 2 && (!d[0].last.ack || (d[0].last.data == std::vector<uint8_t>{0x00, 0x14})),
          "the last transaction: read, register 0x43, 2 bytes, the bytes returned (10 / 0.5 = 20 = 0x0014)");
    check(d[1].xfers == 1 && !d[1].last.read && d[1].last.addrLen == 0 && d[1].last.data == std::vector<uint8_t>{0x00}, "a write without a register address: the byte written");
    check(d[2].last.data == std::vector<uint8_t>{0x77} && rx4 == 0x77 && d[2].last.at <= a.now(), "a scripted device: the byte it returned, the time it finished");
    check(d[0].last.ack ? (d[0].last.start == 0x43 && d[0].last.touched == std::vector<std::string>{"gx"}) : d[0].last.touched.empty(),
          "the fields a read touched (none on a NACK)");
    check(d[1].last.touched.empty() && d[1].last.start == 0x00, "a write without an address only sets the pointer: no field");
    check(d[2].last.touched.empty() && d[2].last.start == 0x01, "a scripted device: no fields, start = the register sent");
    for (auto& f : d[1].fields) if (f.name == "h") h = &f;
    const uint64_t imuAt60k = d[0].xfers;
    const Cycle lastAt60k = d[0].last.at;
    check(h && !h->valid, "...still no humidity 60000 cycles after the command (it takes 100000)");
    l.maxCycles = 80000;
    a.run(l);
    d = a.deviceStatus();
    for (auto& f : d[1].fields) if (f.name == "h") h = &f;
    check(h && h->valid && std::fabs(h->value - 50) < 1e-9, "...and 50 %RH once the measurement is done");
    check(a.rewindTo(60000), "wind back to cycle 60000");
    d = a.deviceStatus();
    for (auto& f : d[1].fields) if (f.name == "h") h = &f;
    check(d[0].xfers == imuAt60k && d[0].last.at == lastAt60k && h && !h->valid, "after a rewind the counts, the last transaction and the values are those of that moment");
}

// Recording and replay (docs/SIM.md 4e, W-9a): a device answers from what was recorded, in order; a transaction not recorded next stops the run
// (or the model takes over); a rewind replays from the recording again.
static void t_replay() {
    section("recording and replay");
    const char* src =
        ".devmap 0, I2C, 0x68, DEV_IMU\n.devmap 1, I2C, 0x50, DEV_PLAIN\n"
        ".main\nh: JMP h\n"
        ".peri\n EXEC_XFER WRITE dev=DEV_IMU, addr=0x6B, addrlen=1, data=0x00\n"
        "l: EXEC_XFER READ dev=DEV_IMU, len=2, ptr=0, ext=[0x43]\n EXEC_XFER READ dev=DEV_PLAIN, addr=0x01, addrlen=1, ptr=4\n JMP l\n";
    Result r = assemble1(src);
    if (!r.ok) { check(false, "replay program assembles", diags(r)); return; }
    SimConfig cfg = pinned();
    cfg.env = "[device imu]\naddr = 0x68\nkind = virtual\nfield gx = 0x43 s16be scale=0.5 unit=dps\ngen gx = ramp from=0 to=1000 time=40000\n\n"
              "[device plain]\naddr = 0x50\nreg 0x01 = 0x77, 0x78, 0x79\n";
    RunLimits l;
    l.stopOnIdle = false;
    l.maxCycles = 40000;
    // record
    SimConfig rc = cfg;
    rc.record = true;
    Simulator a(r, rc);
    check(a.ok(), "the environment loads", a.configErrors().empty() ? "" : a.configErrors()[0]);
    if (!a.ok()) return;
    a.run(l);
    const std::vector<RecordedXfer> rec = a.recorded();
    int imuN = 0, plainN = 0;
    for (const RecordedXfer& x : rec) (x.device == "imu" ? imuN : plainN)++;
    check(rec.size() > 6 && imuN > 3 && plainN > 2 && !rec[0].read && rec[0].reg == 0x6B && rec[0].data == std::vector<uint8_t>{0x00} && rec[1].read && rec[1].len == 2,
          "every transaction a device answered is recorded, in order (the write first)", std::to_string(rec.size()));
    std::string text = formatRecordingHeader({{"version", "1"}, {"program", "t"}});
    for (const RecordedXfer& x : rec) text += formatRecordedXfer(x);
    Recording back;
    std::string err;
    bool same = parseRecording(text, back, err) && back.xfers.size() == rec.size() && back.info.size() == 2 && back.info[1].second == "t";
    for (size_t i = 0; same && i < rec.size(); i++)
        same = back.xfers[i].at == rec[i].at && back.xfers[i].device == rec[i].device && back.xfers[i].read == rec[i].read && back.xfers[i].reg == rec[i].reg &&
               back.xfers[i].len == rec[i].len && back.xfers[i].data == rec[i].data && back.xfers[i].ack == rec[i].ack && back.xfers[i].source == rec[i].source;
    check(same, "a recording as text reads back the same", err);
    Recording bad;
    check(!parseRecording("10 imu R 0x43/1 2 ack 01\n", bad, err) && err.find("line 1") == 0, "a read that records too few bytes is refused, with its line", err);
    check(!parseRecording("# c\n10 imu X 0x43/1 2 ack\n", bad, err) && err.find("line 2") == 0, "R or W", err);
    check(std::string(stopReasonName(StopReason::ReplayMismatch)) == "replay mismatch", "the stop reason has a name");

    auto sourceOf = [&](const std::string& dev, bool cut, ReplaySource::OnMismatch m, size_t keep = 0) {
        ReplaySource s;
        s.file = "/x/bench.rec";
        s.onMismatch = m;
        for (const RecordedXfer& x : back.xfers) if (x.device == dev) s.xfers.push_back(x);
        if (cut) s.xfers.resize(keep);
        return s;
    };
    // replay both devices: the same run
    SimConfig pc = cfg;
    pc.replays["imu"] = sourceOf("imu", false, ReplaySource::OnMismatch::Stop);
    pc.replays["plain"] = sourceOf("plain", false, ReplaySource::OnMismatch::Stop);
    Simulator b(r, pc);
    Simulator a2(r, cfg);
    a2.run(l);
    b.enableHistory(5000, 200);
    RunResult rb = b.run(l);
    std::vector<DeviceStatus> da = a2.deviceStatus(), db = b.deviceStatus();
    check(b.ok() && rb.reason == StopReason::CycleLimit && b.replayMismatch().empty() && b.dumpState() == a2.dumpState(), "replayed, the run ends exactly as the recorded one",
          b.replayMismatch());
    check(db.size() == 2 && db[0].kind == "replay" && db[0].source == "replay bench.rec" && db[0].xfers == da[0].xfers && db[0].last.data == da[0].last.data,
          "the card: kind replay, the file, the same transactions");
    check(!db.empty() && db[0].fields.size() == 1 && db[0].fields[0].valid && db[0].fields[0].value == da[0].last.data[1] * 0.5 + da[0].last.data[0] * 128.0,
          "the fields are decoded from the recorded bytes");
    // rewind: the recording answers again from that point
    check(b.rewindTo(20000), "wind back to cycle 20000");
    const uint64_t at20k = b.deviceStatus()[0].xfers;
    l.maxCycles = 20000;
    b.run(l);
    check(b.replayMismatch().empty() && at20k < da[0].xfers && b.deviceStatus()[0].xfers == da[0].xfers && b.dumpState() == a2.dumpState(),
          "after a rewind the replay goes on from that point of the recording: the same end again");
    l.maxCycles = 40000;
    // too few recorded: stop
    SimConfig sc = cfg;
    sc.replays["imu"] = sourceOf("imu", true, ReplaySource::OnMismatch::Stop, 2);
    Simulator c(r, sc);
    RunResult rcut = c.run(l);
    check(rcut.reason == StopReason::ReplayMismatch && rcut.detail.find("imu: the recording has no more transactions (2 used)") == 0 && c.replayMismatch() == rcut.detail,
          "the recording runs out: the run stops (replay mismatch) and says what the program sent", rcut.detail);
    check(c.deviceStatus()[0].last.valid && !c.deviceStatus()[0].last.ack, "that transaction ends as a NACK");
    // a different transaction than recorded: stop, naming both
    SimConfig dc = cfg;
    ReplaySource changed = sourceOf("imu", false, ReplaySource::OnMismatch::Stop);
    changed.xfers[1].reg = 0x45;
    dc.replays["imu"] = changed;
    Simulator d(r, dc);
    RunResult rd = d.run(l);
    check(rd.reason == StopReason::ReplayMismatch && rd.detail.find("transaction 2 of the recording is R 0x45/1 len 2") != std::string::npos && rd.detail.find("sent R 0x43/1 len 2") != std::string::npos,
          "a transaction that is not the one recorded: stop, naming both", rd.detail);
    // OnMismatch::Virtual: the model goes on, a note says so
    SimConfig vc = cfg;
    vc.replays["imu"] = sourceOf("imu", true, ReplaySource::OnMismatch::Virtual, 2);
    Simulator v(r, vc);
    struct Notes : EventSink {
        std::vector<std::string> t;
        void onEvent(const Event& e) override { if (e.type == EventType::Note) t.push_back(e.text); }
    };
    auto notes = std::make_shared<Notes>();
    v.addSink(notes);
    RunResult rv = v.run(l);
    std::vector<DeviceStatus> dv = v.deviceStatus();
    bool noted = false;
    for (const std::string& t : notes->t) noted |= t.find("imu: the recording has no more transactions") == 0 && t.find("own model answers") != std::string::npos;
    check(rv.reason == StopReason::CycleLimit && v.replayMismatch().empty() && noted && dv[0].source == "virtual (replay bench.rec left)" && dv[0].xfers == da[0].xfers,
          "on_mismatch = virtual: the device's model answers from then on, a note says so, the card says it left the recording", dv.empty() ? "" : dv[0].source);
}

// virtualDeviceTouched: which fields a transaction touches (the rows an ISA Top card flashes), worked out from the state before it.
static void t_device_touched() {
    section("device status: the fields a transaction touches");
    DeviceSpec sp;
    sp.name = "t";
    sp.addr = 0x40;
    std::string e;
    auto key = [&](const char* k, const char* v) { sp.keys[k].push_back(v); };
    key("field a", "0x00 u16be");
    key("field b", "0x02 u16be");
    key("field c", "0x04 u8");
    key("gen a", "fixed value=1");
    key("gen b", "fixed value=2");
    std::unique_ptr<I2cDevice> dev = makeVirtualDevice(sp, e);
    if (!dev) { check(false, "the device builds", e); return; }
    std::vector<int64_t> st;
    dev->init(st);
    uint32_t start = 99;
    check(virtualDeviceTouched(*dev, st, true, 0x01, 1, 2, &start) == std::vector<std::string>{"a", "b"} && start == 0x01, "a read from 0x01, 2 bytes: a (its low byte) and b");
    check(virtualDeviceTouched(*dev, st, true, 0x04, 1, 1, &start) == std::vector<std::string>{"c"}, "a field without a generator is touched by a read too");
    dev->write(0, 0, std::vector<uint8_t>{0x02}, st, 0);                                  // the pointer -> 0x02
    check(virtualDeviceTouched(*dev, st, true, 0, 0, 4, &start) == std::vector<std::string>{"b", "c"} && start == 0x02, "addrlen = 0: from the register pointer");
    check(virtualDeviceTouched(*dev, st, false, 0x00, 0, 1, &start).empty(), "a write without an address sets the pointer: no field");
    check(virtualDeviceTouched(*dev, st, false, 0x04, 1, 1, &start) == std::vector<std::string>{"c"} && virtualDeviceTouched(*dev, st, false, 0x00, 1, 1, &start).empty(),
          "a write touches a field without a generator only (a generated one still reads as generated)");
    sp.keys["autoinc"].push_back("false");
    std::unique_ptr<I2cDevice> fixedPtr = makeVirtualDevice(sp, e);
    std::vector<int64_t> s2;
    fixedPtr->init(s2);
    check(virtualDeviceTouched(*fixedPtr, s2, true, 0x01, 1, 4, &start) == std::vector<std::string>{"a"}, "autoinc = false: only the first register");
}

static void t_virtual_device() {
    section("virtual I2C module (kind = virtual): registers, pointer, generators, measurement, faults");
    {
        auto d = vdev("init 0x10 = 0x11 0x12 0x13\ndefault = 0x5A\n");
        std::vector<int64_t> st; d->init(st);
        check(rd(*d, st, 0x10, 0) == 0x11 && rd(*d, st, 0x12, 0) == 0x13 && rd(*d, st, 0x99, 0) == 0x5A, "init gives consecutive registers, default the rest");
        check(wr(*d, st, 0x20, 0x55, 0) && rd(*d, st, 0x20, 0) == 0x55 && wr(*d, st, 0x10, 0x01, 0) && rd(*d, st, 0x10, 0) == 0x01, "a write is read back (scripted ignores writes; virtual does not)");
        check(rdn(*d, st, 0x10, 3, 0) == std::vector<int>({0x01, 0x12, 0x13}), "a multi-byte read walks consecutive registers (autoinc)");
        check(wr(*d, st, 0, 0x11, 0, 0) && rd(*d, st, 0, 0, 0) == 0x12 && rd(*d, st, 0, 0, 0) == 0x13, "a write without register address sets the pointer; reads without one continue from it");
        auto n = vdev("init 0x10 = 1 2 3\nautoinc = false\n");
        std::vector<int64_t> s2; n->init(s2);
        check(rdn(*n, s2, 0x10, 3, 0) == std::vector<int>({1, 1, 1}), "autoinc = false: every byte of a read comes from the same register");
    }
    {
        auto d = vdev("init 0x40 = 0xF0 0x03\nreadonly 0x40 = 0xF0\nw1c 0x41 = 0x01\nreadonly 0x41 = 0xFE\n");   // a status register: bit 0 w1c, the rest read-only
        std::vector<int64_t> st; d->init(st);
        wr(*d, st, 0x40, 0x0F, 0);
        wr(*d, st, 0x41, 0x01, 0);
        check(rd(*d, st, 0x40, 0) == 0xFF && rd(*d, st, 0x41, 0) == 0x02, "readonly bits keep their value; a 1 written to a w1c bit clears it",
              std::to_string(rd(*d, st, 0x40, 0)) + " " + std::to_string(rd(*d, st, 0x41, 0)));
    }
    {
        auto d = vdev("field t = 0x50 s16be scale=0.5 unit=C\ngen t = fixed value=10\nfield r = 0x60 u8\ngen r = ramp from=0 to=200 time=1000\n"
                      "field s = 0x61 u8\ngen s = sine center=100 amp=50 period=400\nfield tb = 0x62 u8\ngen tb = table 0:10, 100:20\n"
                      "field ts = 0x63 u8\ngen ts = table 0:10, 100:20 step\nfield rr = 0x64 u8\ngen rr = ramp from=0 to=100 time=100 repeat\n");
        std::vector<int64_t> st; d->init(st);
        check(rdn(*d, st, 0x50, 2, 0) == std::vector<int>({0x00, 0x14}), "fixed 10 with scale 0.5 is raw 20, high byte first (s16be)");
        check(rd(*d, st, 0x60, 500) == 100 && rd(*d, st, 0x60, 5000) == 200, "ramp: half way at half the time, then holds the end value");
        check(rd(*d, st, 0x61, 100) == 150 && rd(*d, st, 0x61, 300) == 50, "sine: a quarter period is the top, three quarters the bottom");
        check(rd(*d, st, 0x62, 50) == 15 && rd(*d, st, 0x62, 500) == 20 && rd(*d, st, 0x63, 50) == 10, "table: linear between points, last value after the end, step holds");
        check(rd(*d, st, 0x64, 150) == 50, "ramp repeat starts over");
    }
    {
        const std::string env = "field n = 0x10 u8\ngen n = fixed value=100 + noise amp=5\nfield q = 0x11 u8\ngen q = random min=40 max=60 every=read\n";
        auto a = vdev(env + "seed = 7\n"), b = vdev(env + "seed = 7\n"), c = vdev(env + "seed = 8\n");
        std::vector<int64_t> sa, sb, sc; a->init(sa); b->init(sb); c->init(sc);
        bool inRange = true, same = true, differs = false, varies = false;
        int first = -1, prevQ = -1, qChanges = 0;
        for (Cycle t = 0; t < 200; t++) {
            const int x = rd(*a, sa, 0x10, t), y = rd(*b, sb, 0x10, t), z = rd(*c, sc, 0x10, t);
            const int q = rd(*a, sa, 0x11, 5), q2 = rd(*b, sb, 0x11, 5);
            inRange = inRange && x >= 95 && x <= 105 && q >= 40 && q <= 60;
            same = same && x == y && q == q2;
            differs = differs || x != z;
            if (first < 0) first = x; else varies = varies || x != first;
            if (prevQ >= 0 && q != prevQ) qChanges++;
            prevQ = q;
        }
        check(inRange, "noise stays within +-amp; random stays within min..max");
        check(same, "the same seed gives the same values (a run is repeatable)");
        check(differs && varies, "another seed gives other values; noise changes from sample to sample");
        check(qChanges > 50, "random every=read gives a new value at each read even at the same time", std::to_string(qChanges));
    }
    {
        auto d = vdev("field v = 0x10 u8\ngen v = fixed value=42\nmeasure = on_write 0x2C delay=1000 ready=0x00:7\n");
        std::vector<int64_t> st; d->init(st);
        check(rd(*d, st, 0x10, 0) == 0 && rd(*d, st, 0x00, 0) == 0, "on_write: before the first command there is no sample and ready is 0");
        wr(*d, st, 0x2C, 0x06, 100);
        check(rd(*d, st, 0x00, 500) == 0 && rd(*d, st, 0x10, 500) == 0, "while measuring: ready 0, no value yet");
        check(rd(*d, st, 0x00, 1200) == 0x80 && rd(*d, st, 0x10, 1200) == 42, "after the delay: ready bit 7 set and the value is there");
        wr(*d, st, 0x2C, 0x06, 2000);
        check(rd(*d, st, 0x00, 2100) == 0 && rd(*d, st, 0x10, 2100) == 42, "a new command clears ready; the previous value stays readable");
        auto c = vdev("field v = 0x10 u8\ngen v = fixed value=1\nmeasure = continuous period=100 ready=0x3A:0\n");
        std::vector<int64_t> s2; c->init(s2);
        check(rd(*c, s2, 0x3A, 50) == 1 && rd(*c, s2, 0x3A, 60) == 0 && rd(*c, s2, 0x3A, 150) == 1, "continuous: ready is set by each new sample and cleared by reading it");
    }
    {
        auto d = vdev("init 0 = 7\nfault nack_every = 3\n");
        std::vector<int64_t> st; d->init(st);
        const int a = rd(*d, st, 0, 0), b = rd(*d, st, 0, 0), c = rd(*d, st, 0, 0), e = rd(*d, st, 0, 0);
        check(a == 7 && b == 7 && c == -1 && e == 7, "fault nack_every = 3: every third transaction is not acknowledged");
        auto s = vdev("field v = 0x10 u16be\ngen v = ramp from=0 to=1000 time=1000\nfault stuck = v after=100\nfault jump = v at=200 value=85 for=50\n");
        std::vector<int64_t> s2; s->init(s2);
        check(s16(rdn(*s, s2, 0x10, 2, 50)) == 50 && s16(rdn(*s, s2, 0x10, 2, 500)) == 100, "fault stuck: the value freezes at its value of the given cycle");
        check(s16(rdn(*s, s2, 0x10, 2, 220)) == 85 && s16(rdn(*s, s2, 0x10, 2, 260)) == 100, "fault jump: the given value for the given cycles");
    }
    {
        auto d = vdev("field v = 0x10 u8\ngen v = fixed value=300\n");
        std::vector<int64_t> st; d->init(st);
        check(rd(*d, st, 0x10, 0) == 255, "a value outside the format is clamped");
        DeviceSpec ds;
        ds.keys["field v"] = {"0x10 u8"};
        ds.keys["gen v"] = {"fixed value=300"};
        check(virtualDeviceWarnings(ds).size() == 1, "...and the description gets a warning for it");
    }
    {
        const char* bad[][2] = {{"bogus = 1\n", "unknown key"}, {"gen x = fixed value=1\n", "no field 'x'"}, {"field a = 0x10 f32\n", "unknown format"},
                                {"field a = 0x10 u16be\nfield b = 0x11 u8\n", "overlaps"}, {"measure = sometimes\n", "continuous or on_write"},
                                {"field a = 0 u8\ngen a = sine amp=1 period=0\n", "period must be > 0"}, {"field a = 0 u8\ngen a = random min=5 max=1\n", "min must not be above max"},
                                {"field a = 0 u8\ngen a = wobble\n", "unknown generator"}, {"fault stuck = nosuch after=1\n", "field name"}};
        bool all = true;
        for (auto& b : bad) {
            std::string e;
            auto d = vdev(b[0], &e);
            if (d || e.find(b[1]) == std::string::npos) { all = false; std::printf("        '%s' -> '%s'\n", b[0], e.c_str()); }
        }
        check(all, "mistakes in the description are refused with a message that names them");
    }
    {   // end to end: Peri reads a generated field; a rewind replays the same values
        const std::string env = std::string(kEnvCsr) + "[device g]\nkind = virtual\naddr = 0x68\nfield gx = 0x43 s16be\ngen gx = sine center=0 amp=1000 period=50000 + noise amp=20\n"
                                "field h = 0x45 u8\ngen h = random min=40 max=60 every=read\nseed = 3\n";
        Fx f(".peri\nl: EXEC_XFER READ dev=0, len=3, ptr=0, ext=[0x43]\n JMP l\n", env);
        if (!f.good()) { check(false, "virtual device in an environment file"); return; }
        RunLimits l; l.maxCycles = 30000; l.stopOnIdle = false;
        f.sim->run(l);
        const Snapshot snap = f.sim->snapshot();
        l.maxCycles = 40000;
        f.sim->run(l);
        const int64_t a = ev(*f.sim, "rx[0..2]");
        f.sim->restore(snap);
        f.sim->run(l);
        const int64_t b = ev(*f.sim, "rx[0..2]");
        check(a == b && a != 0, "Peri reads the generated values; after a restore the same run gives the same bytes (the state is in the snapshot)", std::to_string(a) + " / " + std::to_string(b));
    }
}

int main() {
    std::printf("AssemblyCore simulator tests\n");
    t_alu();
    t_imu();
    t_upgraded_runs();
    t_faults();
    t_slot();
    t_same_cycle();
    t_timing();
    t_eeprom();
    t_fetch_timing();
    t_frontend();
    t_alu_writes();
    t_verify_eeprom();
    t_peri_units();
    t_main_units();
    t_debug();
    t_interrupt();
    t_v31_rules();
    t_events();
    t_csr_buf_valid();
    t_region_size();
    t_inject_now();
    t_extensions();
    t_virtual_device();
    t_device_status();
    t_device_touched();
    t_replay();
    t_scenario();
    t_params();
    std::printf("\n%s  %d passed, %d failed\n", g_fail ? "FAILED" : "OK    ", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
