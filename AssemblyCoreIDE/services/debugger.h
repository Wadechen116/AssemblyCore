#pragma once
// Debugging as the user thinks of it: source lines, a focused sequencer, "run / step / continue", "where am I". Translates between that and
// the simulator session, which only knows addresses.
//
//   * Line breakpoints are kept by (file, line) and turned into addresses with the SourceMap of the program being debugged. A line that an
//     inline CALL expanded at three places becomes three address breakpoints.
//   * The location of each sequencer is its pc mapped back to a source line.
//   * Breakpoints survive a rebuild: after a restart they are resolved again against the new program.
#include "auto_debug.h"
#include "sim_params_store.h"
#include "trace_ring.h"
#include <functional>
#include <set>

#include <memory>

#include "adapters/adapter_watch.h"
#include "live_relay.h"
#include "settings.h"
#include "signal.h"
#include "sim_session.h"
#include "workspace.h"

namespace acide {

struct DebugLocation {
    bool valid = false;
    asmcore::Domain domain = asmcore::Domain::Main;
    uint32_t pc = 0;
    std::string file;
    int line = 0;
    std::vector<asmcore::Frame> frames;                   // the CALL chain an expanded instruction came from, innermost last
};

// A problem found while debugging, on top of the build's messages: in the bytes the decoders fetch (A not a legal encoding, B a legal encoding
// against a rule of the spec -- known as soon as debugging starts, before anything runs), or a fault when it ran (its class A / B / C:
// C = the state at that moment). Each points at the source line of its instruction when there is one.
struct RuntimeProblem {
    char cls = 'A';                                       // 'A' 'B' 'C'
    bool fault = false;                                   // false: seen by the decoder; true: the simulator faulted there
    asmcore::Domain domain = asmcore::Domain::Main;
    uint32_t pc = 0;
    std::string code;                                     // D201 (A) / D205 (B) for the decoder; the fault code (fault_...) for a fault
    std::string msg;
    std::string instruction;                              // what the decoder made of the bytes
    std::string file;                                     // "" when no source line is known (a burned image without its program)
    int line = 0;
};

struct LineBreakpoint {
    std::string file;
    int line = 0;
    std::string condition;
    bool enabled = true;
    // filled in by the debugger
    bool resolved = false;                                // the line produces code in the program being debugged
    uint64_t hits = 0;
};

class Debugger {
public:
    // `latestBuild` gives the newest build (used to check that a line has code before any session exists).
    Debugger(SimSession& session, Workspace& workspace, Settings* settings, std::function<SnapshotPtr()> latestBuild);

    // ---- session
    // Starts debugging the newest build. Reads the environment file and the profile of the project. False (with `why`) if there is nothing
    // good to debug. The simulator starts asynchronously: wait for SimSession::loaded.
    bool start(std::string& why);
    // The EEPROM the decoders fetch from: by default the one the build would burn; or a burned image (PREFIX.eeprom.bin with its .eeprom.json next to
    // it -- e.g. read back from the board). The source still names things and is compared with what is fetched. Takes effect at the next start.
    bool useEepromImage(const std::string& path, std::string& why);
    void useBuildEeprom() { eeprom_.reset(); eepromPath_.clear(); }
    const std::string& eepromImagePath() const { return eepromPath_; }
    // What a simulator for the newest build is made of: the program, the environment file text and the profile of the project (the parameters are
    // simParams().params()). False with `why` if there is nothing good to simulate. Used by start() and by the comparison runs.
    bool inputs(SnapshotPtr& program, std::string& env, asmcore::Profile& profile, std::string& why);
    bool environmentAndProfile(std::string& env, asmcore::Profile& profile, std::string& why);      // the project's environment file and profile, as inputs() reads them
    SimParamsStore& simParams() { return params_; }
    // Parameters under the user's (they win): a bench's starting point that is not a change of the user's -- the UI tests pin the EEPROM fetch
    // to no bus time here. Every simulator the debugger makes (debugging, the analysis run, auto debug) gets them.
    void setBaseParams(const asmcore::SimParams& p) { base_ = p; ws_.setBuildParams(effectiveParams()); }
    const asmcore::SimParams& baseParams() const { return base_; }
    asmcore::SimParams effectiveParams() const;
    // Where the decoders fetch from when the project's parameters do not say (fetch.source is not set in its .simparams): "eeprom" -- every
    // instruction is read from the I2C EEPROM, as the hardware was described -- or "frontend" -- boot loads the ROM into the program SRAM and the
    // Frontends read that, as spec v31 has it. A setting of the user (sim.fetch_default, "eeprom" when it was never chosen), not of a project: it is
    // no change of the project's parameters. False for any other name. A project that sets fetch.source itself is not touched.
    bool setFetchDefault(const std::string& source);
    const std::string& fetchDefault() const { return fetchDefault_; }
    bool projectSetsFetchSource() const { return params_.params().isSet("fetch.source"); }
    std::string effectiveFetchSource() const { return effectiveParams().text("fetch.source"); }      // what the simulator and the builds really use
    Signal<> fetchDefaultChanged;
    // The recent past of the session (both sequencers, events, bus transfers ...): what the time line shows, running or stopped. Holds the last `trace.rows`
    // instructions (a setting, 60000 by default).
    const TraceRing& trace() const { return trace_; }
    void stop();
    bool active() const { return session_.state() != SimState::Empty && session_.program() != nullptr; }
    bool running() const { return session_.state() == SimState::Running; }
    // True when the sources changed since the program being debugged was built.
    bool stale() const;

    // ---- run control; stepping applies to the focused sequencer, running always runs both
    void setFocus(asmcore::Domain d) { focus_ = d; focusChanged.fire(d); }
    asmcore::Domain focus() const { return focus_; }
    void run(const RunSpec& spec = RunSpec());
    // What Run / Continue do: the simulator goes on, at the pace of the parameter sim.speed, until a breakpoint, a fault, Pause or the end of everything
    // that could still happen. Breakpoints, watches and parameter changes act while it goes on.
    void runLive(const std::string& until = std::string());
    void pause() { session_.pause(); }
    void stepInto() { session_.step(focus_); }
    void stepOver() { session_.stepOver(focus_); }
    void stepOut() { session_.stepOut(focus_); }
    // One ISA cycle (or `cycles`) and stop, whatever the sequencers are doing: what shows the Frontend going through its states and boot loading the SRAM.
    void stepCycles(asmcore::sim::Cycle cycles = 1);
    // Runs to the first address of the line (in the focused sequencer if the line has code in both). False if the line has no code.
    bool runToLine(const std::string& file, int line, std::string& why);
    // Auto debug: the newest build is run in a simulator of its own at full speed (with the parameters of the Simulator page) and searched for what is wrong
    // (services/auto_debug.h). The debugger session, if any, is not touched. False with `why` if there is nothing good to run.
    // `program`: a build other than the newest (the one an auto fix just made); null = the newest.
    bool autoDebug(const AutoDebugOptions& opt, AutoDebugReport& out, std::string& why, SnapshotPtr program = nullptr);
    // From cycle 0 at full speed to `cycle`, then stopped there (the place an auto debug finding is about).
    void runToCycle(asmcore::sim::Cycle cycle);
    void restart();                                        // rebuild is the caller's business: this resets the program being debugged

    // ---- line breakpoints
    // Toggles a breakpoint on the line, or on the next line that has code. Returns the line used, 0 if no line from there on has code.
    int toggleLineBreakpoint(const std::string& file, int line);
    bool hasLineBreakpoint(const std::string& file, int line) const;
    std::vector<LineBreakpoint> lineBreakpoints() const;   // with hit counts
    void setCondition(const std::string& file, int line, const std::string& condition);
    void setEnabled(const std::string& file, int line, bool enabled);
    void removeLineBreakpoint(const std::string& file, int line);
    void clearLineBreakpoints();
    // An edit inserted (delta > 0) or removed (delta < 0) lines before `fromLine` of `file`: breakpoints below move with the text.
    void linesShifted(const std::string& file, int fromLine, int delta);
    void saveBreakpoints();                                // to the settings, keyed by the project file
    void loadBreakpoints();

    // ---- data watches and expressions (kept across sessions)
    void setDataWatches(const std::vector<std::string>& targets) { dataWatches_ = targets; session_.setDataWatches(targets); }
    const std::vector<std::string>& dataWatches() const { return dataWatches_; }
    void setWatchExprs(const std::vector<std::string>& exprs) { watchExprs_ = exprs; session_.setWatchExprs(exprs); }
    const std::vector<std::string>& watchExprs() const { return watchExprs_; }

    // ---- where things are
    DebugLocation location(asmcore::Domain d) const;       // from the latest view
    std::string instructionText(asmcore::Domain d) const;  // the instruction that sequencer is about to execute ("" if unknown)
    DebugLocation locationOf(asmcore::Domain d, uint32_t pc) const;
    DebugLocation locationForPc(asmcore::Domain d, uint32_t pc) const;   // the same, also without a session (the newest build is used then)
    // The problems found while debugging (see RuntimeProblem): the decoder's for the program being debugged, then the faults. Empty without a session.
    const std::vector<RuntimeProblem>& runtimeProblems() const { return runtime_; }
    // ...as messages of one file, for the editor (wavy underline, gutter mark, tooltip)
    std::vector<asmcore::Diagnostic> runtimeDiagnosticsFor(const std::string& file) const;
    // Where the user should be taken after `stop`: the sequencer that caused it.
    DebugLocation stopLocation(const SimUpdate& u) const;
    SimSession& session() { return session_; }

    Signal<> breakpointsChanged;
    Signal<asmcore::Domain> focusChanged;
    Signal<> traceChanged;                                 // the history grew, was cut or wound back (before `updated` of the same update)
    Signal<const SimUpdate&> updated;                      // the session's updates, after the debugger has processed them
    Signal<const SimUpdate&, const DebugLocation&> stopped;   // a command finished: why, and where the user should look
    Signal<> runtimeProblemsChanged;                       // runtimeProblems() changed (before `updated` of the same update)

    // ---- live relay (docs/EDGE_SENSORS.md 10.6, W-9g): devices the hardware description relays to real sensors
    // start() opens their connections. For the ones that failed it asks this (the UI shows the 10.6.1 dialog): call relay.useVirtual(name) for each
    // connection that goes on with the virtual module, or return false (with `why`) not to start. Unset: a failed connection fails the start.
    std::function<bool(LiveRelay& relay, const std::vector<std::pair<std::string, std::string>>& failed, std::string& why)> onLiveFailed;
    // The relay of the session (null when nothing is relayed). Its connections can be switched to the virtual module while it runs.
    std::shared_ptr<LiveRelay> liveRelay() const { return relay_; }
    // Recording (docs/SIM.md 4e, EDGE_SENSORS 10.16, W-9a): what the real sensors answer in a debug session is written to
    // <output dir>/<project>_<yyyymmdd_hhmmss>.rec every time the simulation stops, and when it ends. Local setting live.record (default on).
    bool recordLive() const;
    void setRecordLive(bool on);
    std::string recordingPath() const { return recordPath_; }       // this session's file ("" = nothing is recorded)
    bool saveRecording(std::string& why);                            // now (nothing to do: true)
    // Which adapter a connection uses on this PC (local settings live.serial.* / live.index.*; index 0 and no serial when never set). A
    // connection bound to a serial number finds its adapter by it wherever it is plugged in (docs/EDGE_SENSORS.md 10.18).
    int liveIndex(const std::string& connection) const;
    void setLiveIndex(const std::string& connection, int index);      // by index alone (forgets a serial number)
    adapters::AdapterPick livePick(const std::string& connection) const;
    void setLivePick(const std::string& connection, const adapters::AdapterPick& pick);
    // The IDE's adapter list (adapters/adapter_watch.h; null = none). When an adapter a debug session relays over is pulled out, the relay's
    // connections on it are marked (LiveRelay::adapterRemoved) and liveUnplugged fires for each: the connection and the adapter's label.
    void setAdapterWatch(adapters::AdapterWatch* w);
    adapters::AdapterWatch* adapterWatch() const { return watch_; }
    Signal<const std::string&, const std::string&> liveUnplugged;

private:
    SnapshotPtr programForMapping() const;
    std::vector<BreakpointSpec> specs(std::vector<size_t>* owner = nullptr) const;
    void pushBreakpoints();
    void onUpdate(const SimUpdate& u);
    void collectRuntimeProblems(const SimUpdate& u);
    std::vector<RuntimeProblem> runtime_;
    std::string runtimeKey_;

    SimParamsStore params_;
    asmcore::SimParams base_;
    std::string fetchDefault_ = "eeprom";
    std::shared_ptr<const std::pair<std::vector<uint8_t>, asmcore::EepromMap>> eeprom_;
    std::string eepromPath_;
    SimSession& session_;
    Workspace& ws_;
    Settings* settings_;
    std::function<SnapshotPtr()> latest_;
    asmcore::Domain focus_ = asmcore::Domain::Main;
    std::vector<LineBreakpoint> bps_;
    std::vector<std::string> dataWatches_, watchExprs_;
    struct RunTo { bool active = false; std::string file; int line = 0; asmcore::Domain domain = asmcore::Domain::Main; uint32_t pc = 0; } runTo_;
    std::vector<BreakpointSpec> specList_;                 // what was last sent to the session
    std::vector<size_t> specOwner_;                        // spec index -> index into bps_ (to attribute hits)
    TraceRing trace_;
    std::shared_ptr<LiveRelay> relay_;
    std::string recordPath_;
    uint64_t recordSaved_ = 0;                             // the relay's recording revision last written
    // The [datasource] replays of the project's description: device -> recording (read from the files). false + why: a file is missing or wrong.
    bool replaysOf(const asmcore::Hardware& hw, const std::string& achwPath, std::map<std::string, asmcore::sim::ReplaySource>& out, std::string& why) const;
    ConnectionBag conns_;
    adapters::AdapterWatch* watch_ = nullptr;
    std::unique_ptr<ConnectionBag> watchConns_;
};

}  // namespace acide
