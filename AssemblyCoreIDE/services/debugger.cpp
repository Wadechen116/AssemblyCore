#include "debugger.h"
#include "adapters/link_registry.h"

#include <algorithm>
#include <ctime>
#include <sstream>

#include "hardware_link.h"
#include "settings_catalog.h"

using namespace asmcore;

namespace acide {

Debugger::Debugger(SimSession& s, Workspace& w, Settings* settings, std::function<SnapshotPtr()> latest)
    : params_(w), session_(s), ws_(w), settings_(settings), latest_(std::move(latest)) {
    if (settings_) trace_.setCapacity((size_t)std::max(1000, std::min(2000000, settings_->getInt("trace.rows", 60000))));
    conns_.add(session_.updated, [this](const SimUpdate& u) { onUpdate(u); });
    conns_.add(params_.changed, [this] {
        if (active()) session_.setParams(effectiveParams());                           // a changed value reaches the simulator that is running
        ws_.setBuildParams(effectiveParams());                                         // ... and the builds: the WCET counts with the same cycle model
    });
    conns_.add(ws_.projectChanged, [this] { params_.syncWithProject(); });             // the project's .simparams file is the values of the parameters
    if (settings_) {                                                                    // which code reaches a CH341 (adapters/link_registry.h)
        adapters::selectCh341Driver(adapters::LinkRegistry::instance(), settingValue(*settings_, "live.ch341_driver"));
        conns_.add(settings_->changed, [this](const std::string& key) {
            if (key == "live.ch341_driver") adapters::selectCh341Driver(adapters::LinkRegistry::instance(), settingValue(*settings_, key));
        });
    }
    if (settings_) {                                                                    // the user's default fetch model
        const std::string f = settingValue(*settings_, "sim.fetch_default");
        if (f == "frontend") { fetchDefault_ = f; ws_.setBuildParams(effectiveParams()); }
    }
}

// The user's default fetch model, then the bench's starting point, then the project's parameters: the later ones win.
asmcore::SimParams Debugger::effectiveParams() const {
    asmcore::SimParams p;
    std::string e;
    if (fetchDefault_ != "eeprom") p.set("fetch.source", fetchDefault_, e);          // ("eeprom" is the catalog's own initial value: nothing to set)
    p.merge(base_);
    p.merge(params_.params());
    return p;
}

bool Debugger::setFetchDefault(const std::string& source) {
    if (source != "eeprom" && source != "frontend") return false;
    if (source == fetchDefault_) return true;
    fetchDefault_ = source;
    if (settings_) settings_->set("sim.fetch_default", source);
    if (active()) session_.setParams(effectiveParams());
    ws_.setBuildParams(effectiveParams());
    fetchDefaultChanged.fire();
    return true;
}

SnapshotPtr Debugger::programForMapping() const {
    SnapshotPtr p = session_.program();
    if (p) return p;
    return latest_ ? latest_() : nullptr;
}

// ---- session -------------------------------------------------------------------------------------------------------------------------
bool Debugger::start(std::string& why) {
    SnapshotPtr prog;
    std::string env;
    Profile pf;
    if (!inputs(prog, env, pf, why)) return false;
    // devices relayed to real sensors (the description's [datasource]); a description that does not parse relays nothing (the designer shows why)
    relay_.reset();
    recordPath_.clear();
    recordSaved_ = 0;
    std::shared_ptr<DeviceHooks> hooks;
    const Project& pr = ws_.project();
    asmcore::Hardware hw;
    std::vector<std::string> herrs;
    if (!pr.hardware.empty() && loadHardware(ws_, pr.absolute(pr.hardware), hw, herrs)) {
        std::map<std::string, asmcore::sim::ReplaySource> replays;
        if (!replaysOf(hw, pr.absolute(pr.hardware), replays, why)) return false;
        if (!replays.empty()) {
            hooks = std::make_shared<DeviceHooks>();
            hooks->replays = replays;
        }
        std::shared_ptr<LiveRelay> r = LiveRelay::fromHardware(hw, [this](const std::string& c) { return livePick(c); });
        if (r) {
            const auto failed = r->openAll();
            if (!failed.empty()) {
                if (!onLiveFailed) {
                    why = "connection " + failed[0].first + ": " + failed[0].second;
                    return false;
                }
                if (!onLiveFailed(*r, failed, why)) return false;
            }
            if (!hooks) hooks = std::make_shared<DeviceHooks>();
            r->install(hooks->ext, hooks->kinds);
            relay_ = r;
            if (recordLive()) {
                char stamp[32];
                const std::time_t t = std::time(nullptr);
                std::tm tm{};
#ifdef _WIN32
                localtime_s(&tm, &t);
#else
                localtime_r(&t, &tm);
#endif
                std::strftime(stamp, sizeof stamp, "%Y%m%d_%H%M%S", &tm);
                const std::string name = pr.name.empty() ? std::string("session") : pr.name;
                recordPath_ = joinPath(pr.absolute(pr.outputDir.empty() ? std::string("out") : pr.outputDir), name + "_" + stamp + ".rec");
            }
        }
    }
    session_.load(prog, env, pf, effectiveParams(), eeprom_, hooks);
    // re-resolve every breakpoint against this program
    session_.setWatchExprs(watchExprs_);
    session_.setDataWatches(dataWatches_);
    pushBreakpoints();
    return true;
}

bool Debugger::useEepromImage(const std::string& path, std::string& why) {
    std::string bin, map;
    std::string mapPath = path;
    const size_t dot = mapPath.rfind(".bin");
    mapPath = (dot != std::string::npos && dot + 4 == mapPath.size() ? mapPath.substr(0, dot) : mapPath) + ".json";
    if (!ws_.fileSystem()->read(path, bin)) { why = "cannot read " + path; return false; }
    if (!ws_.fileSystem()->read(mapPath, map)) { why = "cannot read its map " + mapPath + " (asmc --eeprom writes it next to the image)"; return false; }
    auto e = std::make_shared<std::pair<std::vector<uint8_t>, asmcore::EepromMap>>();
    e->first.assign(bin.begin(), bin.end());
    if (!asmcore::loadEepromMapJson(map, e->second, why)) return false;
    eeprom_ = e;
    eepromPath_ = path;
    return true;
}

bool Debugger::inputs(SnapshotPtr& prog, std::string& env, Profile& pf, std::string& why) {
    prog = latest_ ? latest_() : nullptr;
    if (!prog) { why = "nothing has been built yet"; return false; }
    if (!prog->result.ok) { why = "the program has errors: fix them first"; return false; }
    return environmentAndProfile(env, pf, why);
}

bool Debugger::environmentAndProfile(std::string& env, Profile& pf, std::string& why) {
    const Project& p = ws_.project();
    if (!p.environment.empty()) {
        Document* d = ws_.find(p.absolute(p.environment));          // an unsaved edit of it counts (also a generated file not written yet)
        if (d) env = d->text;
        else if (!ws_.fileSystem()->read(p.absolute(p.environment), env)) { why = "cannot read the environment file " + p.environment; return false; }
    }
    if (!p.profile.empty()) {
        std::string text;
        std::vector<std::string> errs;
        Document* d = ws_.find(p.absolute(p.profile));                // an unsaved edit of it counts
        if (d) text = d->text;
        else if (!ws_.fileSystem()->read(p.absolute(p.profile), text)) { why = "cannot read the profile " + p.profile; return false; }
        if (!pf.load(text, errs)) { why = "profile: " + (errs.empty() ? std::string("error") : errs[0]); return false; }
    }
    return true;
}

int Debugger::liveIndex(const std::string& connection) const {
    return settings_ ? settings_->getInt(liveIndexKey(ws_.project().file, connection), 0) : 0;
}
void Debugger::setLiveIndex(const std::string& connection, int index) { setLivePick(connection, adapters::AdapterPick(index)); }

adapters::AdapterPick Debugger::livePick(const std::string& connection) const {
    if (!settings_) return adapters::AdapterPick();
    return adapters::AdapterPick(liveIndex(connection), settings_->get(liveSerialKey(ws_.project().file, connection)));
}
void Debugger::setLivePick(const std::string& connection, const adapters::AdapterPick& pick) {
    if (!settings_) return;
    settings_->setInt(liveIndexKey(ws_.project().file, connection), pick.index);
    const std::string k = liveSerialKey(ws_.project().file, connection);
    if (pick.serial.empty()) settings_->remove(k);
    else settings_->set(k, pick.serial);
}

void Debugger::setAdapterWatch(adapters::AdapterWatch* w) {
    if (watch_ == w) return;
    watchConns_.reset(new ConnectionBag());
    watch_ = w;
    if (!w) return;
    watchConns_->add(w->removed, [this](const adapters::AdapterInfo& a) {
        if (!relay_) return;
        const std::vector<std::string> marked = relay_->adapterRemoved(a.id);
        for (const std::string& c : marked) liveUnplugged.fire(c, a.label);
        if (!marked.empty() && active()) session_.setWatchExprs(watchExprs_);   // a fresh view now: the cards say so also while paused
    });
}

bool Debugger::recordLive() const { return !settings_ || settings_->getBool("live.record", true); }
void Debugger::setRecordLive(bool on) { if (settings_) settings_->setBool("live.record", on); }

bool Debugger::saveRecording(std::string& why) {
    if (!relay_ || recordPath_.empty() || relay_->recordingRevision() == recordSaved_) return true;
    const Project& pr = ws_.project();
    std::vector<std::pair<std::string, std::string>> info = {{"version", "1"}, {"by", "AssemblyCoreIDE"}};
    if (!pr.name.empty()) info.push_back({"program", pr.name});
    const uint64_t rev = relay_->recordingRevision();
    const std::string text = relay_->recordingText(info);
    if (!ws_.fileSystem()->write(recordPath_, text)) { why = "cannot write " + recordPath_; return false; }
    recordSaved_ = rev;
    return true;
}

bool Debugger::replaysOf(const asmcore::Hardware& hw, const std::string& achwPath, std::map<std::string, asmcore::sim::ReplaySource>& out, std::string& why) const {
    for (const asmcore::HwDataSource& d : hw.dataSources) {
        if (d.source != "replay") continue;
        const std::string path = joinPath(dirName(achwPath), d.file);
        std::string text, err;
        asmcore::sim::Recording rec;
        if (!ws_.fileSystem()->read(path, text)) { why = "device " + d.device + ": cannot read the recording " + d.file; return false; }
        if (!asmcore::sim::parseRecording(text, rec, err)) { why = "device " + d.device + ": the recording " + d.file + ": " + err; return false; }
        asmcore::sim::ReplaySource src;
        src.file = d.file;
        src.onMismatch = d.onMismatch == "virtual" ? asmcore::sim::ReplaySource::OnMismatch::Virtual : asmcore::sim::ReplaySource::OnMismatch::Stop;
        for (const asmcore::sim::RecordedXfer& x : rec.xfers) if (x.device == d.device) src.xfers.push_back(x);
        if (src.xfers.empty()) { why = "device " + d.device + ": the recording " + d.file + " has no transaction of " + d.device; return false; }
        out[d.device] = src;
    }
    return true;
}

void Debugger::stop() {
    std::string why;
    saveRecording(why);                                    // (what the sensors answered last is not lost)
    session_.unload();
    relay_.reset();                                        // (the simulator holds its devices' connections until it is gone)
    for (auto& b : bps_) b.hits = 0;
    breakpointsChanged.fire();
}

// The program being debugged is out of date when one of the SOURCES it was built from has other text now. (Not any change of the workspace: the parameter file,
// the environment file, a note ... change the workspace too, and the program is the same.)
bool Debugger::stale() const {
    SnapshotPtr p = session_.program();
    if (!p) return false;
    if (p->revision == ws_.revision()) return false;
    for (const asmcore::Source& s : p->sources) {
        const Document* d = ws_.find(s.name);
        if (d && d->text != s.text) return true;
    }
    return false;
}

void Debugger::run(const RunSpec& spec) { session_.run(spec); }

namespace {
RunSpec liveSpec(const std::string& until = std::string()) {
    RunSpec s;
    s.live = true;
    s.maxCycles = 0;
    s.maxMillis = 0;
    s.stopOnIdle = false;
    s.until = until;
    return s;
}
}  // namespace

void Debugger::runLive(const std::string& until) { session_.run(liveSpec(until)); }

void Debugger::restart() { session_.reset(); }

void Debugger::stepCycles(asmcore::sim::Cycle cycles) {
    RunSpec s;
    s.maxCycles = cycles < 1 ? 1 : cycles;
    s.maxMillis = 0;
    s.stopOnIdle = false;                                  // (a cycle passes also when nothing is left to run)
    session_.run(s);
}

bool Debugger::autoDebug(const AutoDebugOptions& opt, AutoDebugReport& out, std::string& why, SnapshotPtr program) {
    SnapshotPtr prog = program;
    std::string env;
    Profile pf;
    if (prog) {
        if (!prog->result.ok) { why = "the program has errors: fix them first"; return false; }
        if (!environmentAndProfile(env, pf, why)) return false;
    } else if (!inputs(prog, env, pf, why)) {
        return false;
    }
    sim::SimConfig cfg;
    cfg.profile = pf;
    cfg.env = env;
    cfg.params = params_.params();
    cfg.baseParams = base_;
    {   // replayed devices answer from their recordings here too
        const Project& pr = ws_.project();
        asmcore::Hardware hw;
        std::vector<std::string> herrs;
        if (!pr.hardware.empty() && loadHardware(ws_, pr.absolute(pr.hardware), hw, herrs) && !replaysOf(hw, pr.absolute(pr.hardware), cfg.replays, why)) return false;
    }
    out = acide::autoDebug(prog->result, cfg, opt);
    return true;
}

void Debugger::runToCycle(sim::Cycle cycle) {
    if (session_.state() == SimState::Running) session_.pause();       // (what is running stops first; the commands below wait for that)
    session_.reset();                                      // (a place in the past is reached from the start)
    RunSpec s;
    s.maxCycles = cycle;
    s.maxMillis = 60000;
    s.stopOnIdle = false;
    session_.run(s);
}

bool Debugger::runToLine(const std::string& file, int line, std::string& why) {
    SnapshotPtr p = programForMapping();
    if (!p) { why = "no program"; return false; }
    auto v = p->map->instrsForLine(file, line);
    if (v.empty()) { why = "that line produces no code"; return false; }
    const asmcore::InstrInfo* pick = v.front();
    for (const auto* i : v) if (i->domain == focus_) { pick = i; break; }
    runTo_ = RunTo{true, file, line, pick->domain, pick->pc};
    session_.runToPc(pick->domain, pick->pc, liveSpec());
    return true;
}

// ---- breakpoints ---------------------------------------------------------------------------------------------------------------------
std::vector<BreakpointSpec> Debugger::specs(std::vector<size_t>* owner) const {
    std::vector<BreakpointSpec> out;
    if (owner) owner->clear();
    SnapshotPtr p = programForMapping();
    if (!p) return out;
    for (size_t i = 0; i < bps_.size(); i++) {
        if (!bps_[i].enabled) continue;
        bool seenSynthetic[2] = {false, false};          // a softret CALL line is several generated instructions: stop at the first only
        for (const InstrInfo* in : p->map->instrsForLine(bps_[i].file, bps_[i].line)) {
            if (in->synthetic) {
                bool& seen = seenSynthetic[in->domain == Domain::Main ? 0 : 1];
                if (seen) continue;
                seen = true;
            }
            out.push_back(BreakpointSpec{in->domain, in->pc, bps_[i].condition});
            if (owner) owner->push_back(i);
        }
    }
    return out;
}

void Debugger::pushBreakpoints() {
    std::vector<size_t> owner;
    specList_ = specs(&owner);
    session_.setBreakpoints(specList_);
    specOwner_ = owner;
    SnapshotPtr p = programForMapping();
    for (LineBreakpoint& b : bps_) b.resolved = p && !p->map->instrsForLine(b.file, b.line).empty();
}

int Debugger::toggleLineBreakpoint(const std::string& file, int line) {
    SnapshotPtr p = programForMapping();
    for (size_t i = 0; i < bps_.size(); i++)
        if (bps_[i].file == file && bps_[i].line == line) {            // removing works for any line, code or not
            bps_.erase(bps_.begin() + (long)i);
            pushBreakpoints();
            breakpointsChanged.fire();
            return line;
        }
    int use = p ? p->map->nearestCodeLine(file, line) : 0;
    if (!use) return 0;
    for (const LineBreakpoint& b : bps_) if (b.file == file && b.line == use) {         // the next code line already has one: that is the toggle
        removeLineBreakpoint(file, use);
        return use;
    }
    LineBreakpoint b;
    b.file = file;
    b.line = use;
    bps_.push_back(b);
    pushBreakpoints();
    breakpointsChanged.fire();
    return use;
}

bool Debugger::hasLineBreakpoint(const std::string& file, int line) const {
    for (const LineBreakpoint& b : bps_) if (b.file == file && b.line == line) return true;
    return false;
}

std::vector<LineBreakpoint> Debugger::lineBreakpoints() const {
    std::vector<LineBreakpoint> out = bps_;
    ViewPtr v = session_.view();
    if (!v) return out;
    // The simulator counts hits per address breakpoint; attribute each to the line whose spec has the same (domain, pc, condition).
    for (const sim::Breakpoint& b : v->breakpoints)
        for (size_t i = 0; i < specList_.size() && i < specOwner_.size(); i++)
            if (specList_[i].domain == b.domain && specList_[i].pc == b.pc && specList_[i].condition == b.condition) { out[specOwner_[i]].hits += b.hits; break; }
    return out;
}

void Debugger::setCondition(const std::string& file, int line, const std::string& cond) {
    for (LineBreakpoint& b : bps_) if (b.file == file && b.line == line) b.condition = cond;
    pushBreakpoints();
    breakpointsChanged.fire();
}
void Debugger::setEnabled(const std::string& file, int line, bool en) {
    for (LineBreakpoint& b : bps_) if (b.file == file && b.line == line) b.enabled = en;
    pushBreakpoints();
    breakpointsChanged.fire();
}
void Debugger::removeLineBreakpoint(const std::string& file, int line) {
    bps_.erase(std::remove_if(bps_.begin(), bps_.end(), [&](const LineBreakpoint& b) { return b.file == file && b.line == line; }), bps_.end());
    pushBreakpoints();
    breakpointsChanged.fire();
}
void Debugger::clearLineBreakpoints() {
    bps_.clear();
    pushBreakpoints();
    breakpointsChanged.fire();
}

void Debugger::linesShifted(const std::string& file, int fromLine, int delta) {
    if (!delta) return;
    bool moved = false;
    for (auto it = bps_.begin(); it != bps_.end();) {
        if (it->file == file && it->line > fromLine) {
            it->line += delta;
            moved = true;
            if (it->line < 1) { it = bps_.erase(it); continue; }
        }
        ++it;
    }
    if (moved) { pushBreakpoints(); breakpointsChanged.fire(); }
}

void Debugger::saveBreakpoints() {
    if (!settings_ || !ws_.hasProject()) return;
    std::vector<std::string> v;
    for (const LineBreakpoint& b : bps_) v.push_back(b.file + "|" + std::to_string(b.line) + "|" + (b.enabled ? "1" : "0") + "|" + b.condition);
    settings_->setList("breakpoints." + ws_.project().file, v);
    settings_->setList("watchexprs." + ws_.project().file, watchExprs_);
    settings_->setList("datawatches." + ws_.project().file, dataWatches_);
}

void Debugger::loadBreakpoints() {
    bps_.clear();
    if (!settings_ || !ws_.hasProject()) return;
    for (const std::string& s : settings_->getList("breakpoints." + ws_.project().file)) {
        std::vector<std::string> parts;
        std::stringstream ss(s);
        std::string part;
        while (parts.size() < 3 && std::getline(ss, part, '|')) parts.push_back(part);
        std::string cond;
        std::getline(ss, cond);
        if (parts.size() < 3) continue;
        LineBreakpoint b;
        b.file = parts[0];
        try { b.line = std::stoi(parts[1]); } catch (...) { continue; }
        b.enabled = parts[2] == "1";
        b.condition = cond;
        bps_.push_back(b);
    }
    watchExprs_ = settings_->getList("watchexprs." + ws_.project().file);
    dataWatches_ = settings_->getList("datawatches." + ws_.project().file);
    pushBreakpoints();
    breakpointsChanged.fire();
}

// ---- locations -------------------------------------------------------------------------------------------------------------------------
DebugLocation Debugger::locationOf(Domain d, uint32_t pc) const {
    DebugLocation l;
    SnapshotPtr p = session_.program();
    if (!p) return l;
    const InstrInfo* in = p->map->instrAt(d, pc);
    if (!in) return l;
    l.valid = true;
    l.domain = d;
    l.pc = pc;
    l.file = in->loc.file;
    l.line = in->loc.line;
    l.frames = in->frames;
    return l;
}

std::string Debugger::instructionText(Domain d) const {
    ViewPtr v = session_.view();
    SnapshotPtr p = session_.program();
    if (!v || !p || !p->map) return std::string();
    const InstrInfo* in = p->map->instrAt(d, v->pc[d == Domain::Main ? 0 : 1]);
    return in ? in->text : std::string();
}

DebugLocation Debugger::locationForPc(Domain d, uint32_t pc) const {
    DebugLocation l;
    SnapshotPtr p = programForMapping();
    if (!p || !p->map) return l;
    const InstrInfo* in = p->map->instrAt(d, pc);
    if (!in) return l;
    l.valid = true;
    l.domain = d;
    l.pc = pc;
    l.file = in->loc.file;
    l.line = in->loc.line;
    l.frames = in->frames;
    return l;
}

DebugLocation Debugger::location(Domain d) const {
    ViewPtr v = session_.view();
    if (!v) return DebugLocation();
    return locationOf(d, v->pc[d == Domain::Main ? 0 : 1]);
}

DebugLocation Debugger::stopLocation(const SimUpdate& u) const {
    if (!u.view) return DebugLocation();
    // "Run to line" reports the line that was asked for (an inline CALL line stops inside the procedure body).
    if (runTo_.active && u.view->pc[runTo_.domain == Domain::Main ? 0 : 1] == runTo_.pc && u.stop.reason == sim::StopReason::Breakpoint) {
        DebugLocation l = locationOf(runTo_.domain, runTo_.pc);
        if (l.valid) { l.file = runTo_.file; l.line = runTo_.line; }
        return l;
    }
    // A line breakpoint reports its own line (for an inline CALL line the stopped instruction belongs to the procedure body).
    if (u.stop.reason == sim::StopReason::Breakpoint)
        for (const sim::Breakpoint& b : u.view->breakpoints) {
            if (b.id != u.stop.id) continue;
            for (size_t k = 0; k < specList_.size() && k < specOwner_.size(); k++)
                if (specList_[k].domain == b.domain && specList_[k].pc == b.pc && specList_[k].condition == b.condition) {
                    DebugLocation l = locationOf(b.domain, b.pc);
                    if (l.valid) { l.file = bps_[specOwner_[k]].file; l.line = bps_[specOwner_[k]].line; }
                    return l;
                }
        }
    Domain d = focus_;
    if (u.stop.reason == sim::StopReason::Breakpoint || u.stop.reason == sim::StopReason::Watchpoint) {
        for (const sim::Breakpoint& b : u.view->breakpoints) if (b.id == u.stop.id) d = b.domain;
        if (u.stop.reason == sim::StopReason::Breakpoint && u.stop.detail.compare(0, 4, "peri") == 0) d = Domain::Peri;
        else if (u.stop.reason == sim::StopReason::Breakpoint && u.stop.detail.compare(0, 4, "main") == 0) d = Domain::Main;
    }
    for (int i = 0; i < 2; i++) if (u.view->hasFault[i] && u.stop.reason == sim::StopReason::Fault) d = i == 0 ? Domain::Main : Domain::Peri;
    return locationOf(d, u.view->pc[d == Domain::Main ? 0 : 1]);
}

void Debugger::collectRuntimeProblems(const SimUpdate& u) {
    std::vector<RuntimeProblem> out;
    std::string key;
    if (u.view && u.state != SimState::Empty) {
        auto add = [&](RuntimeProblem p) {
            const DebugLocation l = locationOf(p.domain, p.pc);
            if (l.valid) { p.file = l.file; p.line = l.line; }
            key += p.cls; key += p.code; key += std::to_string((int)p.domain) + ":" + std::to_string(p.pc) + "|";
            out.push_back(std::move(p));
        };
        for (int d = 0; d < 2; d++)
            for (const sim::DecodedLine& L : u.view->decoded[d]) {
                const char c = L.problemClass();
                if (!c) continue;
                RuntimeProblem p;
                p.cls = c;
                p.domain = L.domain;
                p.pc = L.pc;
                p.code = c == 'A' ? "D201" : "D205";
                p.msg = c == 'A' ? L.problem : L.specProblem;
                p.instruction = L.text;
                add(p);
            }
        for (int d = 0; d < 2; d++)
            if (u.view->hasFault[d]) {
                const sim::Fault& f = u.view->fault[d];
                RuntimeProblem p;
                p.cls = sim::faultClass(f.code);
                p.fault = true;
                p.domain = f.domain;
                p.pc = f.pc;
                p.code = f.code;
                p.msg = f.msg;
                for (const sim::DecodedLine& L : u.view->decoded[d]) if (L.pc == f.pc) p.instruction = L.text;
                add(p);
            }
    }
    if (key == runtimeKey_ && out.size() == runtime_.size()) return;
    runtimeKey_ = key;
    runtime_ = std::move(out);
    runtimeProblemsChanged.fire();
}

std::vector<asmcore::Diagnostic> Debugger::runtimeDiagnosticsFor(const std::string& file) const {
    std::vector<asmcore::Diagnostic> v;
    for (const RuntimeProblem& p : runtime_) {
        if (p.file != file || p.line < 1) continue;
        asmcore::Diagnostic d;
        d.sev = asmcore::Diagnostic::Error;
        d.loc.file = p.file;
        d.loc.line = p.line;
        d.code = p.code;
        d.msg = std::string(p.fault ? "runtime fault " : "decoder ") + p.cls + ": " + p.msg + (p.instruction.empty() ? "" : "  [" + p.instruction + "]");
        v.push_back(d);
    }
    return v;
}

void Debugger::onUpdate(const SimUpdate& u) {
    collectRuntimeProblems(u);
    if (u.state == SimState::Empty) trace_.clear();
    else if (u.rewound) trace_.truncateAfter(u.rewoundTo);                  // (the replay re-sends what is already kept)
    else { if (u.eventsReset) trace_.clear(); trace_.feed(u); }
    traceChanged.fire();
    updated.fire(u);
    if (u.stop.valid) {
        std::string why;
        saveRecording(why);                                // the recording on disk follows every stop (W-9a)
        DebugLocation where = stopLocation(u);
        runTo_.active = false;
        stopped.fire(u, where);
    }
}

}  // namespace acide
