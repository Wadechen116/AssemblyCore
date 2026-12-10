#pragma once
// The simulator, run for a UI. A Simulator is not thread-safe and a run can take a long time, so it lives on one worker thread; the
// owner thread (the UI) sends commands and receives immutable views of the state.
//
//   owner thread                         worker thread
//   run() / step() / pause() ...  --->   command queue  --->  Simulator
//   updated(SimUpdate)            <---   dispatcher     <---  views + events, at most ~30 per second while running
//
// While a run is in progress it is cut into short slices, so the UI keeps getting fresh states and pause() takes effect at once.
// A run has a cycle budget and a wall-clock budget (RunSpec), so a program that never ends cannot hang the IDE - except a LIVE run (RunSpec::live), which
// is what the IDE's Run is: it goes on at the pace of the parameter sim.speed (cycles per second of real time; 0 = full speed) until a breakpoint, a
// fault, pause() or the end of everything that could still happen. While it goes on, breakpoints, watches, signals, injections and new parameters
// (setParams) take effect at once, without stopping it.
#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

#include "asmcore/sim.h"
#include "build.h"
#include "dispatcher.h"
#include "signal.h"

namespace acide {

struct WatchValue {
    std::string expr;
    bool ok = false;
    int64_t value = 0;
    std::string error;
};

struct BreakpointSpec {
    asmcore::Domain domain = asmcore::Domain::Main;
    uint32_t pc = 0;
    std::string condition;
    bool operator==(const BreakpointSpec& o) const { return domain == o.domain && pc == o.pc && condition == o.condition; }
};

// What the UI sees of the simulator at one moment. Immutable; replaced as a whole.
struct SimView {
    uint64_t seq = 0;
    asmcore::sim::Cycle cycle = 0;
    uint32_t pc[2] = {0, 0};                                   // [0] Main, [1] Peri
    bool halted[2] = {false, false}, faulted[2] = {false, false};
    uint64_t instrs[2] = {0, 0};
    bool hasFault[2] = {false, false};
    asmcore::sim::Fault fault[2];
    std::map<std::string, std::vector<uint8_t>> regions;       // scratch csrbuf rx slot meta opa opb out status const
    std::vector<std::pair<std::string, int64_t>> signalValues;
    std::vector<uint32_t> hits[2];                             // [0] Main, [1] Peri: how many times the instruction at each pc was executed
    std::vector<std::pair<std::string, bool>> conditions[2];   // the branch conditions of each sequencer and whether they are true now
    std::vector<std::pair<std::string, uint8_t>> csrs;          // the CSRs the program names (.csr)
    std::vector<asmcore::sim::DeviceStatus> devices;            // the I2C devices of the environment (the ISA Top device cards)
    std::vector<asmcore::sim::CallFrame> stack[2];              // innermost first
    std::vector<asmcore::sim::Breakpoint> breakpoints;
    std::vector<WatchValue> watches;                           // the expression list set with setWatchExprs
    // what the decoders make of the program they fetch (from the EEPROM through the region registers): every instruction of each domain
    std::vector<asmcore::sim::DecodedLine> decoded[2];
    uint32_t regionAddr[asmcore::ER_COUNT] = {0, 0, 0, 0, 0, 0};       // the region registers now (main_code_addr ... peri_devmap_addr)
    bool fromEeprom = true;                                    // fetch.source = eeprom
    // fetch.source = frontend: where the seven-state Frontend of each sequencer is at this cycle, and how far boot has come (inactive otherwise)
    asmcore::sim::FrontendStatus frontend[2];
    asmcore::sim::BootStatus boot;
    asmcore::Domain domainOf(int i) const { return i == 0 ? asmcore::Domain::Main : asmcore::Domain::Peri; }
};
using ViewPtr = std::shared_ptr<const SimView>;

enum class SimState { Empty, Paused, Running, Failed };

struct StopInfo {
    bool valid = false;                                        // a command finished with this outcome
    asmcore::sim::StopReason reason = asmcore::sim::StopReason::None;
    int id = -1;                                               // breakpoint / watchpoint id
    std::string detail;
    asmcore::sim::Cycle now = 0;
};

struct SimUpdate {
    ViewPtr view;
    SimState state = SimState::Empty;
    StopInfo stop;
    std::vector<asmcore::sim::Event> events;                   // new since the previous update (the newest ones if there were very many)
    size_t droppedEvents = 0;
    bool eventsReset = false;                                  // the history was rewound or reset: forget the earlier events
    bool rewound = false;                                      // the simulator was wound back to an earlier cycle (rewoundTo): what is later than that is no longer true
    asmcore::sim::Cycle rewoundTo = 0;
    std::vector<std::string> messages;                         // problems with a request (a bad watch...)
};

struct RunSpec {
    asmcore::sim::Cycle maxCycles = 50000000;                  // 0 = unlimited
    uint32_t maxMillis = 15000;                                // wall clock; 0 = unlimited
    std::string until;                                         // stop when this expression becomes true
    bool stopOnIdle = true;
    bool live = false;                                         // no budgets, no stop when idle, paced by sim.speed, commands act while it runs
};

// Device plug-ins of one session (the live relay, live_relay.h): extra device kinds and the devices built as them (SimConfig::deviceKinds).
struct DeviceHooks {
    asmcore::sim::Extensions ext = asmcore::sim::Extensions::defaults();
    std::map<std::string, std::string> kinds;
    std::map<std::string, asmcore::sim::ReplaySource> replays;     // devices that answer from a recording ([datasource] DEVICE = replay FILE)
};

class SimSession {
public:
    explicit SimSession(std::shared_ptr<IDispatcher> dispatcher);
    ~SimSession();
    SimSession(const SimSession&) = delete;
    SimSession& operator=(const SimSession&) = delete;

    // ---- owner-thread API (all asynchronous)
    // Starts a simulator for a built program. The program snapshot stays referenced: it is what the pcs of every view refer to.
    // `eeprom` (with its map): the burned EEPROM the decoders fetch from; null = the one the build would burn
    void load(SnapshotPtr program, const std::string& environmentText, const asmcore::Profile& profile, const asmcore::SimParams& params = asmcore::SimParams(),
              std::shared_ptr<const std::pair<std::vector<uint8_t>, asmcore::EepromMap>> eeprom = nullptr,
              std::shared_ptr<const DeviceHooks> hooks = nullptr);
    void unload();
    void run(const RunSpec& spec = RunSpec());
    void pause();
    void step(asmcore::Domain d);
    void stepOver(asmcore::Domain d);
    void stepOut(asmcore::Domain d);
    void runToPc(asmcore::Domain d, uint32_t pc, const RunSpec& spec = RunSpec());
    void reset();
    void rewindTo(asmcore::sim::Cycle t);
    // New hardware parameters, at once and without stopping a run (the state stays; see Simulator::setParams); sim.speed is the pace of a live run.
    void setParams(const asmcore::SimParams& p);
    void setBreakpoints(const std::vector<BreakpointSpec>& v);           // the complete desired set; kept across load()
    void setDataWatches(const std::vector<std::string>& targets);        // "scratch[8..9]" | "csr 0x120" | "signal x" | expression
    void setWatchExprs(const std::vector<std::string>& exprs);
    void writeRegion(const std::string& region, int off, const std::vector<uint8_t>& bytes);
    void setSignal(const std::string& name, int64_t value);
    void command(const std::string& injectCommand);                      // "csr 0x120=5", "nack dev=0 count=1", "fault_clear main" ...
    // text | csv | vcd of the events kept so far; `done` runs on the owner thread
    void exportTrace(const std::string& format, std::function<void(const std::string&)> done);

    SimState state() const { return state_; }                            // as of the last update
    SnapshotPtr program() const { return program_; }
    ViewPtr view() const { return view_; }

    Signal<bool, const std::vector<std::string>&> loaded;                // ok, configuration errors
    Signal<const SimUpdate&> updated;

private:
    struct Worker;
    void post(std::function<void(Worker&)> fn, bool live = false);       // live: may also run between the slices of a running run
    void loop();
    std::shared_ptr<IDispatcher> disp_;
    std::unique_ptr<Worker> w_;
    std::thread th_;
    std::mutex m_;
    std::condition_variable cv_;
    struct Cmd { std::function<void(Worker&)> fn; bool live = false; };
    std::deque<Cmd> q_;
    bool stop_ = false;
    std::atomic<bool> pause_{false};
    std::atomic<bool> running_{false};
    std::atomic<bool> uiBusy_{false};                  // an update was posted to the owner thread and it has not been handled yet
    std::atomic<int> pendingRuns_{0};                          // runs asked for that the worker has not started yet (Pause applies to them too)
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);

    // owner-thread mirror
    SimState state_ = SimState::Empty;
    SnapshotPtr program_;
    ViewPtr view_;
};

}  // namespace acide
