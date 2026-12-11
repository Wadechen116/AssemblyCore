// Scheduler, timed events, injection, run control, and the Simulator facade methods that are not about debugging.
#include <set>
#include <cctype>
#include "../codec.h"
#include <chrono>
#include <algorithm>
#include <sstream>

#include <cstring>
#include "impl.h"
#include "virtual_device.h"

namespace asmcore {
namespace sim {

// ---- timed events --------------------------------------------------------------------------------------------------------------
void Simulator::Impl::schedule(Cycle t, TimedEvent::Kind k, int a, int64_t b, const std::string& s) {
    TimedEvent e;
    e.t = std::max(t, st.now);
    e.seq = st.seq++;
    e.kind = k;
    e.a = a;
    e.b = b;
    e.s = s;
    auto pos = std::upper_bound(st.q.begin(), st.q.end(), e, [](const TimedEvent& x, const TimedEvent& y) { return x.t != y.t ? x.t < y.t : x.seq < y.seq; });
    st.q.insert(pos, e);
}

void Simulator::Impl::handleTimed(const TimedEvent& e) {
    switch (e.kind) {
        case TimedEvent::SetSignal: {
            if (!e.s.empty()) {                              // guarded: "<signal>=<value>" must still hold
                size_t eq = e.s.find('=');
                if (eq != std::string::npos && signal(e.s.substr(0, eq)) != std::stoll(e.s.substr(eq + 1))) break;
            }
            sigSet(e.a, e.b);
            break;
        }
        case TimedEvent::SlotBusyEnd: st.slot.busy = false; break;
        case TimedEvent::SlotConsumeDone: {
            int svc = st.slot.svc;
            st.slot.valid = false;
            st.slot.busy = false;
            st.slot.clearedAt = st.now;
            emit([&](Event& ev) { ev.type = EventType::Consume; ev.domain = 0; ev.a = svc; });
            break;
        }
        case TimedEvent::XferDone: xferComplete(); break;
        case TimedEvent::FrameEnd:
            sigSet(sigId("frame_end_evt"), 1);
            schedule(st.now + (Cycle)timing.frameCycles, TimedEvent::FrameEnd);
            break;
        case TimedEvent::WindowEdge: {   // informational: the windows themselves are computed from time
            bool v = e.a == 0;
            bool opening = e.b == 1;
            int64_t len = v ? timing.vLen : timing.hLen;
            int64_t period = v ? timing.frameCycles : timing.lineCycles;
            const char* name = v ? "vblank_open" : "hblank_open";
            emit([&](Event& ev) { ev.type = EventType::Signal; ev.what = name; ev.a = opening ? 0 : 1; ev.b = opening ? 1 : 0; });
            if (opening) {
                schedule(st.now + (Cycle)len, TimedEvent::WindowEdge, e.a, 0);
                schedule(st.now + (Cycle)period, TimedEvent::WindowEdge, e.a, 1);
            }
            break;
        }
        case TimedEvent::Command: applyCommand(e.s); break;
    }
}

void Simulator::Impl::applyCommand(const std::string& cmd) {
    emit([&](Event& e) { e.type = EventType::Inject; e.text = cmd; });
    std::istringstream in(cmd);
    std::string verb;
    in >> verb;
    verb = lower(verb);
    std::map<std::string, std::string> kv;
    std::vector<std::string> words;
    std::string w;
    while (in >> w) {
        size_t eq = w.find('=');
        if (eq != std::string::npos) kv[lower(w.substr(0, eq))] = w.substr(eq + 1);
        else words.push_back(w);
    }
    auto num = [&](const std::string& s, int64_t dflt) { int64_t v = dflt; std::string e; if (!s.empty()) evalExpr(s, nullptr, v, e); return v; };
    if (verb == "nack") {
        int64_t addr = -1;
        if (kv.count("addr")) addr = num(kv["addr"], -1);
        else if (kv.count("dev")) { uint32_t dm = 0; if (img[1].entry(PT_DEVMAP, (uint32_t)num(kv["dev"], 0), pf.deviceMapEntryBytes, dm)) addr = codec::unpackDev(pf, dm).addr7; }
        if (addr < 0) { emitNote("inject nack: dev= or addr= is required"); return; }
        st.nack[(int)addr] += (int)num(kv.count("count") ? kv["count"] : "1", 1);
    } else if (verb == "signal") {
        for (auto& p : kv) setSignal(p.first, num(p.second, 0));
        for (auto& wd : words) { size_t eq = wd.find('='); (void)eq; }
    } else if (verb == "slot_busy") {
        st.slot.busy = true;
        schedule(st.now + (Cycle)num(kv["cycles"], 1), TimedEvent::SlotBusyEnd);
    } else if (verb == "fault_clear") {
        bool main = words.empty() || lower(words[0]) == "main";
        int i = main ? 0 : 1;
        st.hasFault[i] = false;
        (main ? st.m.faulted : st.p.faulted) = false;
        (main ? st.m.readyAt : st.p.readyAt) = st.now;
    } else if (verb == "csr") {
        for (auto& p : kv) { int64_t a = num(p.first, 0); csrWrite((uint32_t)a, (uint8_t)num(p.second, 0), 0, Domain::Main); }
    } else if (verb == "event") {
        // event main|peri id=N     (also: event main N)
        const std::string w0 = words.empty() ? "" : lower(words[0]);
        if (w0 != "main" && w0 != "peri") { emitNote("inject event: say which domain, e.g. 'event main id=0'"); return; }
        int64_t id = kv.count("id") ? num(kv["id"], -1) : (words.size() > 1 ? num(words[1], -1) : -1);
        if (id < 0 || id >= 64) { emitNote("inject event: id must be 0..63"); return; }
        raiseEvent(w0 == "main" ? 0 : 1, (int)id);
    } else if (verb == "note") {
        emitNote(cmd.substr(cmd.find(' ') == std::string::npos ? cmd.size() : cmd.find(' ') + 1));
    } else {
        emitNote("unknown inject command '" + verb + "'");
    }
}

// ---- scheduling ----------------------------------------------------------------------------------------------------------------
// ---- shared resources (parameters csr.arbiter_*, datapath.*) -------------------------------------------------------------------------------
bool Simulator::Impl::nextIsCsr(int domain) const {
    const uint32_t pc = domain == 0 ? st.m.pc : st.p.pc;
    if (!img[domain].present || pc >= img[domain].codeLimit) return false;
    return ((uint8_t)img[domain].u8(pc) >> 6) == 0;                          // opcode 0 is EXEC_CSR in both decoders
}

// What a decoder does next needs the I2C bus: reading its instruction from the EEPROM, or (Peri) an EXEC_XFER that has been read already.
bool Simulator::Impl::wantsBus(int domain) const {
    if (!fetchTimed()) return false;
    const uint32_t pc = domain == 0 ? st.m.pc : st.p.pc;
    if (!img[domain].present || pc >= img[domain].codeLimit) return false;
    if (!st.fetched[domain]) return true;
    return domain == 1 && ((uint8_t)img[1].u8(pc) >> 6) == 3;
}

bool Simulator::Impl::nextReadsFlag(int domain) const {
    const uint32_t pc = domain == 0 ? st.m.pc : st.p.pc;
    if (!img[domain].present || pc >= img[domain].codeLimit) return false;
    const uint8_t b = (uint8_t)img[domain].u8(pc);
    if ((b >> 6) != 1) return false;                                         // opcode 1 is BR in both decoders
    uint32_t d = 0;
    if (domain == 0) {
        if (!img[0].entry(MT_BRANCH, (uint32_t)(b & 63), 2, d)) return false;
        const codec::MainBranch mb = codec::unpackMainBranch(d);
        return mb.type == 0 && mb.arg >= 0 && mb.arg < 16 && cond[0][mb.arg].defined && cond[0][mb.arg].flags;      // BR.COND (CASCADE / ERET do not read a flag)
    }
    if (!img[1].entry(PT_BRANCH, (uint32_t)(b & 63), 2, d)) return false;
    const codec::PeriBranch pb = codec::unpackPeriBranch(d);
    return pb.type >= 0 && pb.type < 8 && cond[1][pb.type].defined && cond[1][pb.type].flags;
}

bool Simulator::Impl::mainMoveFromSlot(int arg) const {
    uint32_t d = 0;
    if (!img[0].entry(MT_MOVE, (uint32_t)arg, 4, d)) return false;
    return codec::unpackMove(d).srcRegion == 2;
}

// A resource both decoders share. The decoder that finds it taken is GRANTED it next (when the holder lets go plus the hand-over penalty) and waits for that; the other one,
// if it comes back before that, queues behind it. Returns 0 when the resource is the decoder's now (its turn has come, or it was free), else the cycle to wait for.
Cycle Simulator::Impl::claim(State::SharedRes& r, int d, int penalty) {
    if (r.next == d) {                                                       // its turn was announced
        if (st.now >= r.grantAt) { r.next = -1; return 0; }
        return r.grantAt;
    }
    if (r.next != -1) return r.grantAt + 1;                                  // the other one is next: behind it
    if (r.freeAt > st.now) { r.next = d; r.grantAt = r.freeAt + (Cycle)penalty; return r.grantAt; }
    return 0;
}

// An instruction that needs a resource both decoders share and does not get it now does not start: it tries again when its turn has come.
bool Simulator::Impl::gate(int d, uint32_t pc, bool csr, bool xfer, bool flag, bool bus) {
    Cycle until = 0;
    const char* what = nullptr;
    if (csr && arbPolicy != 0) { const Cycle u = claim(st.arb, d, arbPenalty); if (u) { until = u; what = "csr"; } }
    if (xfer && xferContention) { const Cycle u = claim(st.xfer, d, xferPenalty); if (u && u > until) { until = u; what = "xfer"; } }
    if (flag && flagPolicy != 0) { const Cycle u = claim(st.flag, d, flagPenalty); if (u && u > until) { until = u; what = "flag"; } }
    if (bus) { const Cycle u = claim(st.bus, d, 0); if (u && u > until) { until = u; what = "i2c"; } }
    if (!what) return false;
    (d == 0 ? st.m.readyAt : st.p.readyAt) = until;
    st.stalls[d]++;
    st.stallCycles[d] += until - st.now;
    emit([&](Event& e) { e.type = EventType::Stall; e.domain = d; e.pc = pc; e.what = what; e.a = (int64_t)(until - st.now); });
    return true;
}

void Simulator::Impl::occupy(int d, bool csr, bool xfer, bool flag, int latency) {
    if (csr && arbPolicy != 0) { st.arb.freeAt = st.now + (Cycle)std::max(1, latency - 1); st.arb.last = d; }        // the access part of the instruction
    if (xfer && xferContention) { st.xfer.freeAt = st.now + (Cycle)std::max(1, latency); st.xfer.last = d; }
    if (flag && flagPolicy != 0) { st.flag.freeAt = st.now + (Cycle)std::max(1, flagAccess); st.flag.last = d; }
}

bool Simulator::Impl::injectIsNext() const {
    if (st.injNext >= injSorted.size()) return false;
    if (st.q.empty()) return true;
    const Cycle ti = injSorted[st.injNext].first;
    const TimedEvent& f = st.q.front();
    return ti != f.t ? ti < f.t : injSeqBase < f.seq;
}

TimedEvent Simulator::Impl::popTimed() {
    if (injectIsNext()) {
        TimedEvent e;
        e.t = injSorted[st.injNext].first;
        e.seq = injSeqBase;
        e.kind = TimedEvent::Command;
        e.s = injSorted[st.injNext].second;
        st.injNext++;
        return e;
    }
    TimedEvent e = std::move(st.q.front());
    st.q.erase(st.q.begin());
    return e;
}

Cycle Simulator::Impl::nextTime(int& who) const {
    Cycle tq = injectIsNext() ? injSorted[st.injNext].first : st.q.empty() ? kNever : st.q.front().t;
    Cycle tm = (st.m.halted || st.m.faulted) ? kNever : st.m.readyAt;
    Cycle tp = (st.p.halted || st.p.faulted) ? kNever : st.p.readyAt;
    Cycle best = tq;
    who = tq == kNever ? -1 : 2;
    auto consider = [&](Cycle t, int w) { if (t < best || (t == best && who == -1 && t != kNever)) { best = t; who = w; } };
    bool mainFirst = tieMainFirst;
    if (tm == tp && tm != kNever && wantsBus(0) && wantsBus(1))                                      // both want the I2C bus in the same cycle: Main first, always
        mainFirst = true;                                                                             // (the hardware's rule, not sim.tie_order)
    else if (arbPolicy != 0 && tm == tp && tm != kNever && nextIsCsr(0) && nextIsCsr(1))                  // both want the CSR bus in the same cycle: the arbiter chooses
        mainFirst = arbPolicy == 1 ? true : arbPolicy == 2 ? false : st.arb.last != 0;                // round robin: the one that did not have it last
    else if (flagPolicy != 0 && tm == tp && tm != kNever && nextReadsFlag(0) && nextReadsFlag(1))   // both BRs want the Status Flag unit in the same cycle
        mainFirst = flagPolicy == 1 ? true : flagPolicy == 2 ? false : st.flag.last != 0;
    if (mainFirst) { consider(tm, 0); consider(tp, 1); }
    else { consider(tp, 1); consider(tm, 0); }
    if (best == kNever) who = -1;
    return best;
}

static bool bothStopped(const State& s) { return (s.m.halted || s.m.faulted) && (s.p.halted || s.p.faulted); }

bool Simulator::Impl::evalBreakpoint(Domain d, uint32_t pc, int& id) {
    for (Breakpoint& b : bps) {
        if (!b.enabled || b.domain != d || b.pc != pc) continue;
        if (!b.condition.empty()) {
            Expr ex;
            std::string e;
            if (!compile(b.condition, ex, e) || !ex.eval(*this)) continue;
        }
        b.hits++;
        id = b.id;
        return true;
    }
    return false;
}

RunResult Simulator::Impl::runLoop(const RunLimits& lim, int stepDomain, bool, uint32_t, size_t) {
    RunResult rr;
    const Cycle start = st.now;
    uint64_t executed = 0;
    Expr until;
    if (!lim.untilExpr.empty()) {
        std::string e;
        if (!compile(lim.untilExpr, until, e)) { rr.reason = StopReason::Condition; rr.detail = "bad condition: " + e; rr.now = st.now; return rr; }
    }
    primeWatches();
    stopRequested = false;
    const auto wallStart = std::chrono::steady_clock::now();
    uint32_t polls = 0;
    for (;;) {
        if ((++polls & 0xFF) == 0) {                       // cheap enough to do often, rare enough not to show in a profile
            if ((lim.cancel && lim.cancel()) || (cancelHook && cancelHook())) { rr.reason = StopReason::Cancelled; rr.detail = "cancelled"; break; }
            if (lim.maxMillis && std::chrono::steady_clock::now() - wallStart > std::chrono::milliseconds(lim.maxMillis)) {
                rr.reason = StopReason::TimeLimit;
                rr.detail = "wall-clock limit of " + std::to_string(lim.maxMillis) + " ms";
                break;
            }
        }
        if (polls == 1 && ((lim.cancel && lim.cancel()) || (cancelHook && cancelHook()))) { rr.reason = StopReason::Cancelled; rr.detail = "cancelled"; break; }
        if (bothStopped(st)) {
            if (lim.stopOnIdle || !timedPending()) { rr.reason = StopReason::Idle; rr.detail = "both domains halted or faulted"; break; }
        }
        int who;
        bool ran = false;                                                    // a sequencer executed an instruction in this round
        Cycle t = nextTime(who);
        if (who < 0) { rr.reason = StopReason::Idle; rr.detail = "nothing left to run"; break; }
        if (lim.maxCycles && t - start > lim.maxCycles) { st.now = start + lim.maxCycles; rr.reason = StopReason::CycleLimit; break; }
        st.now = t;
        if (who == 2) {
            const TimedEvent e = popTimed();
            handleTimed(e);
        } else {
            Domain d = who == 0 ? Domain::Main : Domain::Peri;
            uint32_t pcBefore = who == 0 ? st.m.pc : st.p.pc;
            // first the decoder reads the instruction from the EEPROM (over the shared I2C bus); it executes when that is done
            if ((fetchTimed() || fetchFrontend) && !st.fetched[who] && beginFetch(who)) { takeSnapshotIfDue(); continue; }
            if (!suppressStops) {
                int id = -1;
                bool skip = skipValid && skipDomain == who && skipPc == pcBefore;
                if (skipValid && skipDomain == who) skipValid = false;
                if (!skip && evalBreakpoint(d, pcBefore, id)) {
                    rr.reason = StopReason::Breakpoint;
                    rr.id = id;
                    rr.detail = std::string(domainName(d)) + " breakpoint at pc " + std::to_string(pcBefore);
                    skipValid = true; skipDomain = who; skipPc = pcBefore;
                    break;
                }
            }
            lastWrites.clear();
            const uint64_t instrsBefore = who == 0 ? st.m.instrs : st.p.instrs;
            const bool stoppedBefore = who == 0 ? (st.m.halted || st.m.faulted) : (st.p.halted || st.p.faulted);
            if (who == 0) stepMain(); else stepPeri();
            // did the instruction run? An attempt that found a shared resource taken (it waits and tries again) did not: it is no step, no hit
            ran = (who == 0 ? st.m.instrs : st.p.instrs) != instrsBefore || (who == 0 ? st.m.pc : st.p.pc) != pcBefore ||
                  (who == 0 ? (st.m.halted || st.m.faulted) : (st.p.halted || st.p.faulted)) != stoppedBefore;
            if (ran) {
                st.fetched[who] = false;                                             // executed: the next one is fetched
                if (fetchFrontend && st.fe[who].valid) st.fe[who].done = who == 0 ? st.m.readyAt : st.p.readyAt;      // CMD_EXEC until the engine completes it
                afterInstruction(d, pcBefore);
                executed++;
                std::vector<uint32_t>& h = st.hits[who];
                if (h.size() <= pcBefore) h.resize((size_t)pcBefore + 64, 0);
                h[pcBefore]++;
            }
        }
        takeSnapshotIfDue();
        if (stopRequested) { stopRequested = false; rr.reason = stopWhy; rr.detail = stopDetail; break; }
        if (suppressStops) continue;
        int wid = -1;
        std::string wd;
        if (evalWatches(wid, wd)) { rr.reason = StopReason::Watchpoint; rr.id = wid; rr.detail = wd; break; }
        if (until.valid() && until.eval(*this)) { rr.reason = StopReason::Condition; rr.detail = "until " + lim.untilExpr; break; }
        if (stepDomain >= 0 && who == stepDomain && ran) { rr.reason = StopReason::InstrLimit; rr.detail = "stepped"; break; }
        if (lim.maxInstrs && executed >= lim.maxInstrs) { rr.reason = StopReason::InstrLimit; rr.detail = "instruction limit"; break; }
    }
    rr.now = st.now;
    return rr;
}

void Simulator::Impl::afterInstruction(Domain d, uint32_t pcBefore) { trackCalls(d, pcBefore); }

// ---- facade ---------------------------------------------------------------------------------------------------------------------
Simulator::Simulator(const Result& assembled, const SimConfig& cfg, const Extensions* ext) : p_(new Impl(assembled, cfg, ext)) {}
Simulator::~Simulator() {}
bool Simulator::ok() const { return p_->errors.empty(); }
const std::vector<std::string>& Simulator::configErrors() const { return p_->errors; }
const SimParams& Simulator::params() const { return p_->params; }
void Simulator::setParams(const SimParams& p) { p_->setParamsLive(p); }
Simulator::FrameTiming Simulator::frameTiming() const {
    const auto& t = p_->timing;
    FrameTiming f;
    f.frameCycles = t.frameCycles; f.vblankStart = t.vStart; f.vblankLen = t.vLen;
    f.lineCycles = t.lineCycles; f.hblankStart = t.hStart; f.hblankLen = t.hLen;
    return f;
}
void Simulator::reset() { p_->resetState(); p_->skipValid = false; }
Cycle Simulator::now() const { return p_->st.now; }

RunResult Simulator::run(const RunLimits& l) { return p_->runLoop(l, -1, false, 0, 0); }

char faultClass(const std::string& code) {
    static const std::set<std::string> a = {"fault_desc_reserved", "fault_desc_index", "fault_opcode", "fault_pc_out_of_code", "fault_cond_undefined",
                                            "fault_peri_csr_multibyte", "fault_peri_csr_read", "fault_xfer_multibyte_write", "fault_publish_service",
                                            "xfer_fault_reserved_bus_type"};
    static const std::set<std::string> b = {"fault_branch_target", "fault_mov_range", "fault_mov_region", "fault_mov_overlap", "fault_range", "fault_dev_undefined"};
    return a.count(code) ? 'A' : b.count(code) ? 'B' : 'C';
}

bool Simulator::setPc(Domain d, uint32_t pc) {
    Impl& I = *p_;
    const int k = di(d);
    if (!I.img[k].present || pc >= I.img[k].codeLimit) return false;
    if (d == Domain::Main) { I.st.m.pc = pc; I.st.m.halted = false; I.st.m.faulted = false; I.st.m.readyAt = I.st.now; }
    else { I.st.p.pc = pc; I.st.p.halted = false; I.st.p.faulted = false; I.st.p.readyAt = I.st.now; I.st.p.xfer.active = false; }
    I.st.hasFault[k] = false;
    I.st.fetched[k] = false;
    return true;
}

RunResult Simulator::step(Domain d) {
    Impl& I = *p_;
    bool stopped = d == Domain::Main ? (I.st.m.halted || I.st.m.faulted) : (I.st.p.halted || I.st.p.faulted);
    if (stopped) { RunResult r; r.reason = StopReason::Idle; r.now = I.st.now; r.detail = std::string(domainName(d)) + " is halted or faulted"; return r; }
    RunLimits l;
    l.maxCycles = 0;
    l.stopOnIdle = false;
    I.skipValid = true;
    I.skipDomain = di(d);
    I.skipPc = d == Domain::Main ? I.st.m.pc : I.st.p.pc;
    return I.runLoop(l, di(d), false, 0, 0);
}

namespace {
const InstrInfo* infoAtPc(Simulator::Impl& I, Domain d) {
    uint32_t pc = d == Domain::Main ? I.st.m.pc : I.st.p.pc;
    auto it = I.instrAt[di(d)].find(pc);
    return it == I.instrAt[di(d)].end() ? nullptr : it->second;
}
bool sameExpansion(const InstrInfo* a, const InstrInfo* b) {
    if (!a || !b || a->frames.empty() || b->frames.empty()) return false;
    const Frame &x = a->frames.back(), &y = b->frames.back();
    return x.proc == y.proc && x.callSite.line == y.callSite.line && x.callSite.file == y.callSite.file;
}
// Nesting depth of the instruction about to run in domain d: runtime frames (softret) plus the frames of an inline expansion.
// `prev` is the instruction executed just before (nullptr at the start). The first instruction of an inline expansion IS the CALL
// (it belongs to the caller's level, depth - 1) unless we got there by looping inside the same expansion. `asCall` = false keeps
// the raw depth: a stop on that instruction means "inside the procedure".
int nestDepth(Simulator::Impl& I, Domain d, const InstrInfo* prev, bool asCall) {
    int n = (int)I.st.shadow[di(d)].size();
    const InstrInfo* ii = infoAtPc(I, d);
    if (!ii) return n;
    n += (int)ii->frames.size();
    if (asCall || prev)
        for (const CallSiteInfo& cs : I.callSites)
            if (!I.softret && cs.domain == d && cs.transferPc == ii->pc) { if (!sameExpansion(prev, ii)) n -= 1; break; }
    return n;
}
}  // namespace

RunResult Simulator::stepOver(Domain d) {
    // One step is one SOURCE line: the instructions the assembler generated for a CALL (softret: store the return id, branch)
    // belong to that line, and so does everything executed inside the callee until it returns.
    Impl& I = *p_;
    const InstrInfo* first = infoAtPc(I, d);
    const int d0 = nestDepth(I, d, nullptr, true);
    const int line0 = first ? first->loc.line : 0;
    const bool firstSynthetic = first && first->synthetic;
    const InstrInfo* prev = first;
    RunResult r = step(d);
    for (int guard = 0; guard < 10000000 && r.reason == StopReason::InstrLimit; guard++) {
        if (I.cancelHook && I.cancelHook()) { r.reason = StopReason::Cancelled; r.detail = "cancelled"; break; }
        const InstrInfo* now = infoAtPc(I, d);
        bool sameCallSeq = firstSynthetic && now && now->synthetic && now->loc.line == line0 && now->frames.size() == (first ? first->frames.size() : 0);
        if (nestDepth(I, d, prev, true) > d0 || sameCallSeq) { prev = now; r = step(d); }
        else break;
    }
    return r;
}

RunResult Simulator::stepOut(Domain d) {
    Impl& I = *p_;
    const InstrInfo* prev = infoAtPc(I, d);
    const int d0 = nestDepth(I, d, nullptr, false);
    RunResult r = step(d);
    if (d0 <= 0) return r;                                   // not inside a procedure: nothing to get out of
    for (int guard = 0; guard < 10000000 && r.reason == StopReason::InstrLimit; guard++) {
        if (I.cancelHook && I.cancelHook()) { r.reason = StopReason::Cancelled; r.detail = "cancelled"; break; }
        if (nestDepth(I, d, prev, true) < d0) break;
        prev = infoAtPc(I, d);
        r = step(d);
    }
    return r;
}

void Simulator::setCancelHook(std::function<bool()> hook) { p_->cancelHook = std::move(hook); }

RunResult Simulator::runToPc(Domain d, uint32_t pc) {
    int id = addBreakpoint(d, pc, "");
    for (auto& b : p_->bps) if (b.id == id) b.oneShot = true;
    RunLimits l;
    RunResult r = run(l);
    removeBreakpoint(id);
    return r;
}

uint32_t Simulator::pc(Domain d) const { return d == Domain::Main ? p_->st.m.pc : p_->st.p.pc; }
bool Simulator::halted(Domain d) const { return d == Domain::Main ? p_->st.m.halted : p_->st.p.halted; }
bool Simulator::faulted(Domain d) const { return d == Domain::Main ? p_->st.m.faulted : p_->st.p.faulted; }
const Fault* Simulator::fault(Domain d) const { return p_->st.hasFault[di(d)] ? &p_->st.fault[di(d)] : nullptr; }
bool Simulator::inHandler(Domain d) const { return p_->st.ev[di(d)].active; }
uint64_t Simulator::pendingEvents(Domain d) const { return p_->st.ev[di(d)].pending; }
size_t Simulator::eepromSize() const { return p_->st.eeprom ? p_->st.eeprom->size() : 0; }
uint8_t Simulator::eepromByte(uint32_t a) const { return p_->st.eeprom && a < p_->st.eeprom->size() ? (*p_->st.eeprom)[a] : 0xFF; }
const EepromMap& Simulator::eepromMap() const { return p_->emap; }

std::vector<EventRecord> Simulator::eventLog() const {
    std::vector<EventRecord> v;
    for (const auto& c : p_->st.evFrozen) v.insert(v.end(), c->begin(), c->end());
    v.insert(v.end(), p_->st.evTail.begin(), p_->st.evTail.end());
    return v;
}

// ---- hardware events (spec v31 16) --------------------------------------------------------------------------------------------------
void Simulator::Impl::raiseEvent(int domain, int id) {
    EventState& e = st.ev[domain];
    if (!(e.pending >> id & 1)) e.raisedAt[id] = st.now;        // a second event with the same id while one is pending is merged
    e.pending |= (uint64_t)1 << id;
    emit([&](Event& ev) { ev.type = EventType::HwEvent; ev.domain = domain; ev.what = "raise"; ev.a = id; });
}

// Called when an ordinary BR with event_safe=1 has retired; `pc` of the domain is already the resolved next PC.
void Simulator::Impl::eventCheckpoint(int domain) {
    EventState& e = st.ev[domain];
    if (!e.pending || e.active) return;                         // nothing pending, or a handler is running (no nesting)
    if (domain == 0 && st.m.cascActive) return;                 // a cascade is never interrupted
    int id = -1;
    for (int i = 0; i < 64; i++) if ((e.pending >> i & 1) && vecPc[domain][i] >= 0) { id = i; break; }     // lowest id first (priority is the profile's business)
    if (id < 0) return;                                         // no valid vector: the event stays pending
    uint32_t& pc = domain == 0 ? st.m.pc : st.p.pc;
    Cycle& ready = domain == 0 ? st.m.readyAt : st.p.readyAt;
    const uint32_t limit = img[domain].codeLimit;
    if ((uint32_t)vecPc[domain][id] >= limit) { raise(domain == 0 ? Domain::Main : Domain::Peri, pc, "fault_event_vector", "event vector " + std::to_string(id) + " is outside the code"); return; }
    EventRecord r;
    r.domain = domain == 0 ? Domain::Main : Domain::Peri;
    r.id = id;
    r.raisedAt = e.raisedAt[id];
    r.dispatchedAt = st.now;
    r.resumePc = pc;
    r.vectorPc = (uint32_t)vecPc[domain][id];
    r.dispatched = true;
    st.evOpen[domain] = (int64_t)(st.evFrozen.size() * State::kEvChunk + st.evTail.size());
    st.evTail.push_back(r);
    if (st.evTail.size() >= State::kEvChunk) { st.evFrozen.push_back(std::make_shared<const std::vector<EventRecord>>(std::move(st.evTail))); st.evTail.clear(); }
    e.pending &= ~((uint64_t)1 << id);
    e.active = true;
    e.resumeValid = true;
    e.resumePc = pc;
    e.cause = id;
    pc = r.vectorPc;
    ready += (Cycle)(lat.eventDispatch + eventDispatchExtra);
    emit([&](Event& ev) { ev.type = EventType::HwEvent; ev.domain = domain; ev.what = "dispatch"; ev.pc = r.vectorPc; ev.a = id; ev.b = r.resumePc; });
}

bool Simulator::Impl::doEret(int domain, OpCtx& oc) {
    EventState& e = st.ev[domain];
    const Domain dm = domain == 0 ? Domain::Main : Domain::Peri;
    if (!e.active || !e.resumeValid) { raise(dm, oc.pc, "fault_bad_eret_context", "BR.ERET outside an event handler (handler_active = 0 or no resume PC is saved)"); return false; }
    if (e.resumePc >= img[domain].codeLimit) { raise(dm, oc.pc, "fault_branch_target", "the saved resume PC " + std::to_string(e.resumePc) + " is outside the code"); return false; }
    oc.next = e.resumePc;                                       // full-width resume PC; no stack, and ERET itself never dispatches another event
    oc.latency = lat.eret + eretExtra;
    if (st.evOpen[domain] >= 0) {                              // the record of this handler: in the tail, or in a frozen chunk (copied before it changes)
        const size_t at = (size_t)st.evOpen[domain], chunk = at / State::kEvChunk, k = at % State::kEvChunk;
        EventRecord* rec = nullptr;
        if (chunk < st.evFrozen.size()) {
            auto copy = std::make_shared<std::vector<EventRecord>>(*st.evFrozen[chunk]);
            rec = &(*copy)[k];
            rec->returned = true;
            rec->returnedAt = st.now;
            st.evFrozen[chunk] = copy;
        } else if (k < st.evTail.size()) {
            rec = &st.evTail[k];
            rec->returned = true;
            rec->returnedAt = st.now;
        }
        st.evOpen[domain] = -1;
    }
    emit([&](Event& ev) { ev.type = EventType::HwEvent; ev.domain = domain; ev.what = "eret"; ev.pc = oc.pc; ev.a = e.cause; ev.b = e.resumePc; });
    e.active = false;
    e.resumeValid = false;
    e.cause = -1;
    return true;
}

const std::vector<uint32_t>& Simulator::pcHits(Domain d) const { return p_->st.hits[d == Domain::Main ? 0 : 1]; }

std::vector<std::pair<std::string, bool>> Simulator::conditions(Domain d) const {
    std::vector<std::pair<std::string, bool>> v;
    const int di = d == Domain::Main ? 0 : 1;
    for (int i = 0; i < 16; i++) {
        const Cond& c = p_->cond[di][i];
        if (c.defined && !c.name.empty()) v.push_back({c.name, p_->evalBool(c.e)});
    }
    return v;
}

uint64_t Simulator::instructions(Domain d) const { return d == Domain::Main ? p_->st.m.instrs : p_->st.p.instrs; }

int Simulator::regionSize(const std::string& region) const {
    if (region == "scratch" || region == "csrbuf" || region == "rx" || region == "slot" || region == "meta") return 32;
    if (region == "opa" || region == "opb") return 2;
    if (region == "out" || region == "status") return 4;
    if (region == "const") return p_->img[0].present ? (int)p_->constSize : 0;
    return -1;
}

std::vector<uint8_t> Simulator::readRegion(const std::string& region, int off, int len) const {
    std::vector<uint8_t> v;
    p_->regionBytes(region, off, len, v);
    return v;
}
bool Simulator::writeRegion(const std::string& region, int off, const std::vector<uint8_t>& bytes) {
    Impl& I = *p_;
    uint8_t* base = nullptr;
    int size = 0;
    if (region == "scratch") { base = I.st.m.scr; size = 32; }
    else if (region == "csrbuf") { base = I.st.m.buf; size = 32; }
    else if (region == "rx") { base = I.st.p.rx; size = 32; }
    else if (region == "slot") { base = I.st.slot.payload; size = 32; }
    if (!base || off < 0 || (size_t)off + bytes.size() > (size_t)size) return false;
    std::copy(bytes.begin(), bytes.end(), base + off);
    return true;
}
int64_t Simulator::signal(const std::string& name) const { return p_->signal(name); }
bool Simulator::setSignal(const std::string& name, int64_t v) {
    if (p_->sigId(name) < 0) return false;
    p_->setSignal(name, v);
    return true;
}
std::vector<std::string> Simulator::signalNames() const {
    std::vector<std::string> v;
    for (auto& s : p_->sigs) v.push_back(s.name);
    return v;
}
// I2cDevice's card hooks: the built-in virtual device answers them, any other device has no fields.
std::vector<DeviceFieldValue> I2cDevice::fieldsNow(const std::vector<int64_t>& state, Cycle now) const {
    std::vector<DeviceFieldValue> out;
    for (const VirtualFieldNow& v : virtualDeviceNow(*this, state, now)) {
        DeviceFieldValue f;
        f.name = v.name;
        f.unit = v.unit;
        f.generator = v.generator;
        f.valid = v.valid;
        f.value = v.value;
        out.push_back(f);
    }
    return out;
}
std::vector<std::string> I2cDevice::touchedBy(const std::vector<int64_t>& stateBefore, bool read, uint32_t reg, int addrLen, int len, uint32_t* start) const {
    return virtualDeviceTouched(*this, stateBefore, read, reg, addrLen, len, start);
}

std::vector<DeviceStatus> Simulator::deviceStatus() const {
    std::vector<DeviceStatus> out;
    const Impl& m = *p_;
    for (size_t i = 0; i < m.devs.size(); i++) {
        DeviceStatus d;
        d.name = m.devs[i].spec.name;
        d.addr = m.devs[i].spec.addr;
        auto k = m.devs[i].spec.keys.find("kind");
        d.kind = k == m.devs[i].spec.keys.end() || k->second.empty() ? std::string("scripted") : lower(trim(k->second.back()));
        if (i < m.st.devStat.size()) { d.xfers = m.st.devStat[i].xfers; d.nacks = m.st.devStat[i].nacks; d.last = m.st.devStat[i].last; }
        d.source = i < m.st.dev.size() ? m.devs[i].dev->sourceNow(m.st.dev[i]) : m.devs[i].dev->source();
        d.reportsNack = m.devs[i].dev->reportsNack();
        if (i < m.st.dev.size()) d.fields = m.devs[i].dev->fieldsNow(m.st.dev[i], m.st.now);
        out.push_back(d);
    }
    return out;
}

const std::vector<RecordedXfer>& Simulator::recorded() const { return p_->recorded; }
const std::string& Simulator::replayMismatch() const { return p_->replayMismatch; }

uint8_t Simulator::csr(uint32_t addr) const {
    auto it = p_->st.csr.find(addr);
    return it == p_->st.csr.end() ? 0 : it->second;
}
bool Simulator::lookupLabel(Domain d, const std::string& name, uint32_t& pc) const {
    auto it = p_->labels.find((d == Domain::Main ? "main:" : "peri:") + name);
    if (it == p_->labels.end()) return false;
    pc = it->second;
    return true;
}
bool Simulator::eval(const std::string& expr, int64_t& value, std::string& error) const {
    Expr e;
    if (!p_->compile(expr, e, error)) return false;
    value = e.eval(*p_);
    return true;
}

}  // namespace sim
}  // namespace asmcore
