#pragma once
// Internals of the simulator. Nothing outside core/src/sim includes this file; sim.h is the only public surface.
//
// Layout of the implementation:
//   impl.cpp      construction, environment file, signals, conditions, CSR bus, bus/devices, timing, scheduler, run control
//   main_core.cpp Main instruction semantics (MOV, ALU, EXEC_CSR, BR)
//   peri_core.cpp Peri instruction semantics (EXEC_CSR, BR, EXEC_PUB, EXEC_XFER)
//   debug.cpp     breakpoints, watches, call stack, snapshots/history, state dump, trace and VCD sinks
//   scenario.cpp  scenario scripts
#include <array>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "../util.h"
#include "asmcore/sim.h"
#include "../image_view.h"
#include "ini.h"
#include "sexpr.h"

namespace asmcore {
namespace sim {

inline int di(Domain d) { return d == Domain::Main ? 0 : 1; }
const Cycle kNever = ~(Cycle)0;
bool readsStatusFlags(const std::string& conditionText);      // impl.cpp
// The cycle a timer started at `now` with `period` sets its done latch (builtin.cpp; the parameters as in sim_params.cpp "Timers").
Cycle timerDoneAt(Cycle now, int64_t period, int64_t cpuHz, int64_t timerHz, int64_t div, bool freeRunning, bool plusOne, int64_t phase, int64_t startLat, int64_t doneLat);

// ---- execution state: ONE copyable value (Snapshot = a copy of this) -------------------------------------------------------
struct MainState {
    uint32_t pc = 0;
    uint8_t scr[32] = {}, buf[32] = {};
    uint32_t bufOk = 0;                // csr_buf_valid: bit i = MAIN_CSR_DATA_BUF[i] holds the result of a completed READ (only used when the profile has it)
    uint16_t opa = 0, opb = 0;
    uint32_t out = 0;
    bool cmp = false, zero = false, neg = false, carry = false, borrow = false, ovs = false, ov16 = false;
    bool cascActive = false;
    uint8_t cascSel = 0, cascStep = 0;
    Cycle readyAt = 0;
    bool halted = false, faulted = false;
    uint64_t instrs = 0;
};
struct XferInFlight {
    bool active = false, read = true;
    int dev = 0, addrLen = 0, len = 1, ptr = 0;
    uint32_t addr = 0;
    uint8_t data = 0;
    Cycle doneAt = 0;                  // when the bus transaction ends (it holds the I2C bus until then)
};
struct PeriState {
    uint32_t pc = 0;
    uint8_t rx[32] = {};
    Cycle readyAt = 0;
    bool halted = false, faulted = false;
    uint64_t instrs = 0;
    XferInFlight xfer;
};
struct EventState {                                     // per-domain event controller (spec v31 16.2)
    uint64_t pending = 0;
    bool active = false;                                // handler_active
    bool resumeValid = false;
    uint32_t resumePc = 0;                              // full width
    int cause = -1;
    Cycle raisedAt[64] = {};
};
struct SlotState {
    bool valid = false, busy = false, overrun = false;
    uint8_t svc = 0;
    uint8_t payload[32] = {};
    Cycle clearedAt = kNever;      // when Main last cleared valid (spec 12.6: no same-cycle reuse)
    Cycle validAt = 0;             // from when Main can see `valid` (the publish plus slot.copy_extra and slot.valid_delay)
};
struct TimedEvent {
    enum Kind { SetSignal, SlotConsumeDone, XferDone, FrameEnd, WindowEdge, Command, SlotBusyEnd };
    Cycle t = 0;
    uint64_t seq = 0;
    Kind kind = SetSignal;
    int a = 0;
    int64_t b = 0;
    std::string s;                 // token (SetSignal) or command text (Command)
};
struct State {
    Cycle now = 0;
    uint64_t seq = 0;
    MainState m;
    PeriState p;
    SlotState slot;
    EventState ev[2];
    // The event log. A snapshot is a copy of State, so the log must not be copied whole each time (the IDE keeps 500 snapshots of a run that may see
    // millions of events): full chunks are frozen and shared between all the copies; only the open tail is copied. evOpen: the record of each domain's
    // handler that has not returned yet (index over the whole log), -1 none.
    static constexpr size_t kEvChunk = 256;
    std::vector<std::shared_ptr<const std::vector<EventRecord>>> evFrozen;
    std::vector<EventRecord> evTail;
    int64_t evOpen[2] = {-1, -1};
    size_t injNext = 0;                                // the next [inject] line of the environment (Impl::injSorted) still to come
    // the I2C EEPROM the decoders fetch from: shared between snapshots, copied only when something writes to it (an EXEC_XFER write)
    std::shared_ptr<const std::vector<uint8_t>> eeprom;
    std::vector<int64_t> sig;                          // stored signals
    std::map<uint32_t, uint8_t> csr;                   // stored CSR bytes
    std::vector<std::vector<int64_t>> dev;             // per-device state
    struct DevStat { uint64_t xfers = 0, nacks = 0; DeviceTransaction last; };
    std::vector<DevStat> devStat;                      // per device: transactions, NACKs, the last one (Simulator::deviceStatus)
    std::map<int, int> nack;                           // I2C address -> NACKs still to inject
    std::vector<TimedEvent> q;
    std::vector<CallFrame> shadow[2];
    bool hasFault[2] = {false, false};
    Fault fault[2];
    std::vector<uint32_t> hits[2];                     // [domain][pc]: how many times the instruction at that pc was executed
    // shared resources (parameters csr.arbiter_*, datapath.*). freeAt: when the one that has it lets go. next: the decoder that was granted it next (it waited), and
    // grantAt: when its turn comes (freeAt plus the hand-over penalty); the other decoder queues behind it. last: who used it last (round robin).
    struct SharedRes { Cycle freeAt = 0, grantAt = 0; int next = -1, last = -1; };
    SharedRes arb, xfer, flag, bus;                                         // CSR arbiter, Data Xfer, Status Flag unit, the I2C bus (EEPROM fetches, EXEC_XFER)
    bool fetched[2] = {false, false};                                       // the instruction at the pc has been read from the EEPROM (it executes next)
    // fetch.source = frontend (frontend.cpp): what boot loaded into the program SRAM (the logical image of each domain, shared between snapshots), when boot
    // is done, the instruction each Frontend is forming, and the one SRAM port they share.
    std::shared_ptr<const std::vector<uint8_t>> sram[2];
    Cycle bootStart = 0, bootMainEnd = 0, bootPeriEnd = 0;
    struct FeRun {
        bool valid = false;
        uint32_t pc = 0;
        Cycle hold = 0, opGet = 0, descGet = 0, dec = 0, fire = 0, exec = 0, done = 0;
        std::vector<FrontendWord> words;
    };
    FeRun fe[2];
    uint32_t feOpWord[2] = {0, 0};                                          // the word each opcode buffer holds
    bool feOpValid[2] = {false, false};
    // The SRAM cycles (2 per ISA cycle) in which a read is already issued on the shared port, sorted; the past is dropped. (A Frontend lays out all the reads
    // of its instruction when it starts it: the other one takes the cycles in between that are still free, as it would in the hardware.)
    std::vector<uint64_t> sramTaken;
    uint64_t sramSlotFree[2] = {0, 0};                                      // frontend.sram_policy = slots: the next SRAM cycle of each domain's own slot
    uint64_t sramReads[2] = {0, 0}, sramWaits[2] = {0, 0};
    uint64_t fetches[2] = {0, 0}, fetchCycles[2] = {0, 0}, busWaits[2] = {0, 0}, busWaitCycles[2] = {0, 0};
    uint64_t stalls[2] = {0, 0}, stallCycles[2] = {0, 0};                  // how often and how long each decoder was held back
    // the value of each stored signal before its last change, and when it changed (flag.sample_delay_*)
    std::vector<int64_t> sigPrev;
    std::vector<Cycle> sigAt;
};

// ---- environment model ---------------------------------------------------------------------------------------------------------
struct SigDef {
    std::string name;
    int stored = -1;                                   // index into State::sig, or -1 for a computed signal
    int64_t init = 0;
};

struct CsrDef {
    std::string name;
    uint32_t addr = 0;
    std::string kind = "ram";                          // ram | value | action | status | const
    int reset = 0;
    std::string bind;                                  // value: signal name
    int bytes = 1;                                     // value: how many CSR bytes of the signal this register spans
    int64_t constVal = 0;
    std::string bitAction[8];                          // action: "name[:arg]"
    std::string bitExpr[8];                            // status: expression (source text)
};

struct Cond {
    bool defined = false;
    bool flags = false;           // the expression reads a stored flag (not only constants and alu.*): a BR on it goes through the Status Flag unit
    std::string name;
    Expr e;
};

struct TimingCfg {
    int64_t frameCycles = 0, vStart = 0, vLen = 0, lineCycles = 0, hStart = 0, hLen = 0;
};

std::unique_ptr<I2cDevice> makeReplayDevice(const DeviceSpec& spec, const ReplaySource& src, std::unique_ptr<I2cDevice> model);   // recording.cpp

struct DevInst {
    DeviceSpec spec;
    std::unique_ptr<I2cDevice> dev;
};

struct WatchDef {
    int id = 0;
    std::string target, condition;
    // what is watched: a byte range of a region, a CSR, or a general expression
    enum Kind { Region, Csr, Expression } kind = Expression;
    std::string region;
    int off = 0, len = 1;
    uint32_t addr = 0;
    Expr expr, cond;
    bool haveCond = false;
    std::vector<uint8_t> last;
    int64_t lastVal = 0;
};

struct WriteRec {                                      // one data write done by the instruction that just ran
    std::string region;
    int off, len;
};

// What an opcode handler is given and what it may change about how the instruction retires.
struct OpCtx {
    uint32_t pc = 0;
    int arg = 0;                   // instruction byte [5:0]
    uint32_t next = 0;             // pc after the instruction (default pc + 1)
    int latency = 1;               // cycles until the domain can issue again (< 0: the handler arranged the wake-up itself)
    bool skipAdvance = false;      // the handler finished the instruction on its own (halt)
    bool checkpoint = false;       // an ordinary BR with event_safe=1 retires: a pending event may be dispatched now (v31 16.3)
};

struct Simulator::Impl : public ExprBinder, public ExprEnv, public ActionContext {
    // ---- immutable after construction
    SimConfig cfg;
    Extensions ext;
    Profile pf;
    Latency lat;
    ImageView img[2];
    std::vector<InstrInfo> instrs;
    std::vector<CallSiteInfo> callSites;
    std::map<std::string, uint32_t> labels;            // "main:name" -> pc
    std::map<std::string, uint32_t> csrSymbols;
    std::map<uint32_t, const InstrInfo*> instrAt[2];
    std::map<uint32_t, const CallSiteInfo*> callByTransfer[2];
    std::vector<std::string> errors;
    bool softret = false;                              // call model of the assembled program
    int64_t vecPc[2][64];                              // event vector per domain and id (-1: none)

    std::vector<SigDef> sigs;
    std::map<std::string, int> sigIndex;
    int nStored = 0;
    std::map<uint32_t, CsrDef> csrDefs;
    std::map<uint32_t, uint32_t> csrOwner;             // address -> base address of the def that spans it
    bool unmappedFault = false;
    Cond cond[2][16];
    TimingCfg timing;
    std::vector<DevInst> devs;
    std::map<int, int> devIndexByAddr;
    int devMapCount = 8;
    std::vector<std::pair<Cycle, std::string>> envInjects;
    // the [inject] lines in time order (fixed after the environment is read): the State keeps only how far it has got, so a snapshot does not copy them all.
    // They take part in the timed queue as if they had all been scheduled at reset with sequence numbers from injSeqBase (that is where they were before).
    std::vector<std::pair<Cycle, std::string>> injSorted;
    // the EEPROM (eeprom.h): its map, its bytes at reset, the signals holding the six region addresses; fetchEeprom = parameter fetch.source
    EepromMap emap;
    std::vector<uint8_t> eepromReset;
    int regionSig[ER_COUNT] = {-1, -1, -1, -1, -1, -1};
    bool fetchEeprom = false;
    // fetch.source = frontend: boot loads the ROM into the program SRAM, each Frontend goes through its seven states for every instruction (frontend.cpp)
    bool fetchFrontend = false;
    int bootLoad = 1, sramLatency = 1, sramPolicy = 0, feHold = 0, feDec = 1, feFire = 1;
    void bootLoadSram();                               // at reset: the images as the ROM holds them, into st.sram; both sequencers held until it is done
    bool beginFrontend(int who);                       // an instruction starts through the Frontend: its states are scheduled, it executes after CMD_FIRE
    // The states of the instruction at `pc` from cycle `start`. commit: the SRAM port is taken (else: what it would be with nobody else reading).
    State::FeRun planFrontend(int who, uint32_t pc, Cycle start, bool commit);
    int fetchMode = 0;                                 // fetch.read_mode: 0 sequential (one transaction per region read), 1 per_byte, 2 instant (no bus time)
    int fetchOverhead = 2;                             // fetch.transaction_overhead
    bool fetchTimed() const { return fetchEeprom && fetchMode != 2 && st.eeprom; }
    uint64_t fetchCost(const std::vector<uint32_t>& bytes) const;
    bool beginFetch(int domain);                       // true: the decoder is reading (or waits for the bus); the instruction executes later
    std::string eepromError;                           // why there is no EEPROM (it did not fit ...): fetch.source = eeprom is then a configuration error
    void syncFetch();                                  // point the two images at the EEPROM through the registers (or back at the plain bytes)
    // the decoder's view (decode.cpp): one instruction from the bytes as fetched, compared with the assembler's image; cached per fetch state
    DecodedLine decode(int domain, uint32_t pc) const;
    void annotateIssue(Event& e) const;
    std::map<uint32_t, std::string> labelAt[2];        // pc -> label name (from the assembler's symbols)
    mutable std::map<uint32_t, DecodedLine> decodeCache[2];
    mutable std::vector<uint64_t> decodeKey;           // what the cache is valid for: the EEPROM buffer, the region registers, the fetch source
    bool eepromDevice(const XferInFlight& x, I2cReply& r);      // EXEC_XFER to the EEPROM's address: true if it answered
    uint64_t injSeqBase = 0;
    bool injectIsNext() const;                         // the next timed thing is an [inject] line (not st.q.front())
    bool timedPending() const { return !st.q.empty() || st.injNext < injSorted.size(); }
    TimedEvent popTimed();
    bool tieMainFirst = true;
    bool faultStopsAll = false;
    // ---- hardware parameters (sim_params.h): read once from `params` by applyParams()
    SimParams params;
    // What the parameters are laid over (kept so that new values can be applied to a running simulator: setParamsLive)
    SimParams envParams;
    Latency baseLat;
    TimingCfg baseTiming;
    bool baseTie = true, baseUnmapped = false, baseFaultStops = false;
    void setParamsLive(const SimParams& p);
    int fetchExtra[2] = {0, 0};                        // extra cycles per instruction of each decoder
    int csrAccessOf[2] = {-1, -1};                     // one CSR access as each decoder sees it (-1: lat.csrAccess)
    int bootCycles = 0;
    int eventDispatchExtra = 0, eretExtra = 0;
    int i2chOverhead = 0, i2cAck = 0, i2cStretch = 0, i2cTurnaround = 0;
    // shared resources and what a BR sees (S7): 0 = not modelled
    int arbPolicy = 0, arbPenalty = 0;                 // csr.arbiter_policy (0 none, 1 main_first, 2 peri_first, 3 round_robin), csr.arbiter_penalty
    bool xferContention = false;
    int xferPenalty = 0, slotCopyExtra = 0, slotValidDelay = 0;
    int sampleDelay[2] = {0, 0};                       // flag.sample_delay_main / _peri
    int flagPolicy = 0, flagAccess = 1, flagPenalty = 0;   // flag.arbiter_policy (0 none, 1 main_first, 2 peri_first, 3 round_robin), flag.access_cycles, flag.arbiter_penalty
    mutable Cycle viewDelay_ = 0;                      // while a BR evaluates its condition: how far back in time it sees the flags
    Cycle viewNow() const { return viewDelay_ > st.now ? 0 : st.now - viewDelay_; }
    bool slotVisible() const { return st.slot.valid && st.now >= st.slot.validAt + viewDelay_; }
    bool evalCondition(int domain, const Expr& e) { viewDelay_ = (Cycle)sampleDelay[domain]; const bool r = evalBool(e); viewDelay_ = 0; return r; }
    bool nextIsCsr(int domain) const;                  // the instruction a decoder is about to issue is an EXEC_CSR
    bool nextReadsFlag(int domain) const;              // ... is a BR whose condition reads the Status Flag unit
    bool wantsBus(int domain) const;                   // ... needs the I2C bus (an EEPROM fetch, or Peri's EXEC_XFER)
    Cycle claim(State::SharedRes& r, int domain, int penalty);      // 0: the resource is the decoder's now; else the cycle it has to wait for
    bool gate(int domain, uint32_t pc, bool csr, bool xfer, bool flag, bool bus = false);       // true: a shared resource is taken, the instruction waits (and tries again)
    void occupy(int domain, bool csr, bool xfer, bool flag, int latency);
    bool mainMoveFromSlot(int arg) const;
    void applyParams();
    Latency latFor(int domain) const { Latency l = lat; if (csrAccessOf[domain] >= 0) l.csrAccess = csrAccessOf[domain]; return l; }
    int64_t xferExtra(bool read, int addrLen, int dataLen) const {         // the I2C path's extras on top of Latency::xfer
        const int phases = Latency::xferPhases(read, addrLen, dataLen);
        return (int64_t)i2chOverhead + (int64_t)phases * (i2cAck + i2cStretch) + ((read && addrLen > 0) ? i2cTurnaround : 0);
    }
    int64_t param(const std::string& key) const override {          // a Latency field as the simulator runs with it (the environment's [bus] cpu_hz included), else the parameter
        const ParamDef* d = findParam(key);
        return d && d->latency ? (int64_t)(lat.*(d->latency)) : params.get(key);
    }
    uint32_t constSize = 0;

    // ---- mutable
    State st;
    std::vector<std::shared_ptr<EventSink>> sinks;
    std::vector<Breakpoint> bps;
    std::vector<WatchDef> watches;
    int nextId = 1;
    std::vector<WriteRec> lastWrites;
    std::deque<std::pair<Cycle, std::shared_ptr<const State>>> history;
    Cycle histInterval = 0, nextSnap = 0;
    size_t histKeep = 0;
    bool suppressStops = false;                        // rewinding: breakpoints off
    bool stopRequested = false;
    std::function<bool()> cancelHook;                  // Simulator::setCancelHook
    bool skipValid = false;                            // resume from a breakpoint without stopping on it again
    int skipDomain = 0;
    uint32_t skipPc = 0;
    StopReason stopWhy = StopReason::None;
    int stopId = -1;
    std::string stopDetail;
    std::vector<RecordedXfer> recorded;                              // SimConfig::record
    std::string replayMismatch;                                      // the first one

    Impl(const Result& r, const SimConfig& c, const Extensions* e);

    // ---- construction helpers (impl.cpp)
    void defStored(const std::string& name, int64_t init);
    void defComputed(const std::string& name, std::function<int64_t(const Impl&)> get, std::function<void(Impl&, int64_t)> set = nullptr);
    void buildSignals();
    void buildDefaultConditions();
    void loadEnv(const std::string& text);
    bool buildCsr(const IniSection& s);
    bool buildDevice(const IniSection& s);
    void resetState();
    std::vector<std::function<int64_t(const Impl&)>> getters;      // computed signal getters (parallel to sigs)
    std::vector<std::function<void(Impl&, int64_t)>> setters;

    // ---- signals
    int sigId(const std::string& name) const { auto it = sigIndex.find(name); return it == sigIndex.end() ? -1 : it->second; }
    int64_t sigGet(int id) const;
    void sigSet(int id, int64_t v);
    // ActionContext
    Cycle now() const override { return st.now; }
    int64_t signal(const std::string& name) const override;
    void setSignal(const std::string& name, int64_t value) override;
    void setSignalAfter(Cycle delay, const std::string& name, int64_t value) override;
    void setSignalAfterGuarded(Cycle delay, const std::string& name, int64_t value, const std::string& guardSignal, int64_t guardValue) override;
    void note(const std::string& text) override;

    // ---- expressions (ExprBinder / ExprEnv)
    int bind(const std::string& name, bool indexed) override;
    int64_t get(int handle, int64_t idx, int len) const override;
    bool compile(const std::string& text, Expr& out, std::string& err);

    // ---- events
    template <class F> void emit(F&& build) {
        if (sinks.empty()) return;
        Event e;
        e.t = st.now;
        build(e);
        if (e.type == EventType::Issue) annotateIssue(e);
        for (auto& s : sinks) s->onEvent(e);
    }
    void emitNote(const std::string& text);

    // ---- data regions and CSRs
    uint8_t* regionPtr(Domain d, const std::string& region, int& size);
    bool regionBytes(const std::string& region, int off, int len, std::vector<uint8_t>& out) const;
    void noteWrite(const std::string& region, int off, int len);
    uint8_t csrRead8(uint32_t addr, Domain by);
    void csrWrite(uint32_t addr, uint8_t v, int mode /*0 write, 1 set, 2 clr*/, Domain by);
    void runAction(const std::string& spec);
    uint8_t aluStatusByte() const;

    // ---- faults
    void raise(Domain d, uint32_t pc, const std::string& code, const std::string& msg);

    // ---- queue
    void schedule(Cycle t, TimedEvent::Kind k, int a = 0, int64_t b = 0, const std::string& s = "");
    void handleTimed(const TimedEvent& e);
    void applyCommand(const std::string& cmd);

    // ---- execution (main_core.cpp / peri_core.cpp)
    // One entry per opcode ([7:6] of the instruction byte). The spec's tables are the defaults (registerOps); replace an entry
    // to change what an opcode does, or fill an unused one.
    std::function<void(OpCtx&)> mainOps[4], periOps[4];
    void registerOps();
    void opMainCsr(OpCtx&); void opMainBr(OpCtx&); void opMainMov(OpCtx&); void opMainAlu(OpCtx&);
    void opPeriCsr(OpCtx&); void opPeriBr(OpCtx&); void opPeriPub(OpCtx&); void opPeriXfer(OpCtx&);
    void stepMain();
    void stepPeri();
    void xferComplete();
    void raiseEvent(int domain, int id);
    void eventCheckpoint(int domain);                  // after an event_safe ordinary BR retired: dispatch a pending event if every guard holds
    bool doEret(int domain, OpCtx& oc);                // BR.ERET; false on a fault
    bool fetchOk(Domain d, uint32_t pc);

    // ---- scheduling / running (impl.cpp)
    Cycle nextTime(int& who) const;                    // who: 0 main, 1 peri, 2 timed event, -1 nothing
    bool advance();                                    // executes the next action; false if nothing can run
    void afterInstruction(Domain d, uint32_t pcBefore);
    bool checkStops(Domain d, uint32_t pcBefore, const RunLimits* lim, const Expr* until);
    RunResult runLoop(const RunLimits& lim, int onlyDomain, bool overCall, uint32_t overReturnPc, size_t overDepth);

    // ---- debug (debug.cpp)
    void trackCalls(Domain d, uint32_t pcBefore);
    std::vector<CallFrame> stack(Domain d) const;
    std::string dump() const;
    void takeSnapshotIfDue();
    void primeWatches();
    bool evalWatches(int& id, std::string& detail);
    bool evalBreakpoint(Domain d, uint32_t pc, int& id);
    bool evalBool(const Expr& e) const { return e.eval(*this) != 0; }
};

}  // namespace sim
}  // namespace asmcore
