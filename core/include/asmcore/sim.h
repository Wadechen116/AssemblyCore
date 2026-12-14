#pragma once
// AssemblyCore simulator: a behavioural model of the Main / Peri sequencers, the objects they share, and a configurable
// external environment (CSRs, I2C devices, video timing). Standard C++17 only.
//
// Design for change (the spec is still being settled, so nothing here is hard-wired to one reading of it):
//   * Simulator is a pimpl facade; everything behind it can be restructured without touching clients.
//   * Branch conditions are DATA: a table of  condition code -> expression over named signals  (spec 7.3, 11.2 are the defaults).
//   * CSR side effects are DATA: a CSR is a kind (ram / value / action / status / const) plus a bit -> action map, configured in
//     the environment file; actions are named and can be added through Extensions.
//   * I2C devices are plug-ins (Extensions::registerDevice); the built-in "scripted" device is configured from text.
//   * Everything the simulator does is announced through EventSink objects (Observer): tracing, VCD, coverage and the debugger
//     are all just sinks.
//   * All execution state lives in one copyable value (Snapshot): rewind, state diffs and "run the same thing twice" are free.
//   * Latency comes from asmcore::Latency, the same model the assembler uses for WCET.
//
// See docs/SIM.md for the environment file format and for every place where the spec was silent and a choice was made.
#include "asmcore/sim_params.h"
#include "asmcore/eeprom.h"
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "asmcore/asmcore.h"

namespace asmcore {
namespace sim {

using Cycle = uint64_t;

// ---- events (Observer) -----------------------------------------------------------------------------------------------------
enum class EventType {
    Issue,        // an instruction starts: a = length in bytes
    Retire,       // its effects are complete
    RegionWrite,  // a data region changed: what = region name, a = offset, b = length
    CsrAccess,    // what = "read" | "write" | "set" | "clr", a = address, b = value
    Signal,       // a named signal changed: what = name, a = old, b = new
    Bus,          // an external transaction finished: what = "i2c.read" ..., a = device address, b = ack(1)/nack(0), c = bytes
    Publish,      // EXEC_PUB accepted: a = service_id, b = length
    Consume,      // MOV consumed the result slot: a = service_id
    Overrun,      // EXEC_PUB dropped (slot full or busy)
    Fault,        // what = fault code, text = message
    Inject,       // an injected environment command was applied
    Note,         // free text (scenario `log`, breakpoints...)
    HwEvent,      // hardware event (spec v31 16): what = "raise" | "dispatch" | "eret", a = event id, b = resume PC (dispatch) / handler cycles (eret)
    Stall         // an instruction found a shared resource taken and waits for it: what = "csr" | "xfer", a = cycles it waits (including the penalty), pc = the instruction
};
struct Event {
    Cycle t = 0;
    EventType type = EventType::Note;
    int domain = -1;              // 0 Main, 1 Peri, -1 system
    uint32_t pc = 0;
    std::string what, text;
    int64_t a = 0, b = 0, c = 0;
};
class EventSink {
public:
    virtual ~EventSink() {}
    virtual void onEvent(const Event& e) = 0;
};

// ---- what the I2C devices are doing (Simulator::deviceStatus) -------------------------------------------------------------------
struct DeviceTransaction {
    bool valid = false;                           // false: no transaction yet
    bool read = true, ack = true;
    uint32_t reg = 0;                             // the register address bytes sent (addrLen of them; 0 = none)
    int addrLen = 0, len = 0;
    std::vector<uint8_t> data;                    // read: the bytes returned (none on a NACK); write: the byte written
    Cycle at = 0;                                 // when it finished
    uint32_t start = 0;                           // the first register it read / wrote (addrLen = 0 read: the device's register pointer; virtual devices)
    std::vector<std::string> touched;             // virtual devices: the fields it read (or a field without a generator it wrote); none on a NACK
};
struct DeviceFieldValue {
    std::string name, unit, generator;            // virtual devices: what a read now would give (before it becomes register bytes)
    bool valid = false;                           // false: no sample yet
    double value = 0;
};
struct DeviceStatus {
    std::string name, kind;                       // [device NAME], kind = scripted | virtual | ...
    std::string source = "sim";                   // where the values come from: "sim" (the simulator's own model), "ch341 #0" (a real sensor over a
                                                  // CH341, EDGE_SENSORS W-9g), "virtual (ch341 #0 failed)" after the person chose the virtual module
    bool reportsNack = true;                      // false: the source cannot see a NACK (a CH341 always acks, R-13), the NACK count means nothing
    int addr = 0;                                 // 7-bit I2C address
    uint64_t xfers = 0, nacks = 0;
    DeviceTransaction last;
    std::vector<DeviceFieldValue> fields;         // kind = virtual only
};

// ---- recording and replay (docs/EDGE_SENSORS.md 10.16, W-9a; docs/SIM.md 4e) -----------------------------------------------------------
// One transaction a device answered, as a recording (.rec) keeps it.
struct RecordedXfer {
    Cycle at = 0;                                 // when it finished (simulator cycles)
    std::string device;                           // the [device] name
    bool read = true, ack = true;
    uint32_t reg = 0;                             // the register address bytes sent (addrLen of them)
    int addrLen = 1, len = 1;                     // len: bytes read (a write writes one byte)
    std::vector<uint8_t> data;                    // read: the bytes returned (none on a NACK); write: the byte written
    std::string source;                           // what answered: "CH341 #0", "sim", "virtual" ... (information only)
};
struct Recording {
    std::vector<std::pair<std::string, std::string>> info;   // the "#! key = value" lines: version, program, created, device ...
    std::vector<RecordedXfer> xfers;
};
// The text of a recording: a comment block, the "#! key = value" lines, then one line per transaction:
//   <cycle> <device> R|W <reg>/<addrLen> <len> ack|nack [hex bytes ...] [src=<source>]
std::string formatRecordingHeader(const std::vector<std::pair<std::string, std::string>>& info);
std::string formatRecordedXfer(const RecordedXfer& x);
// false + error "line N: ..." when it is not a recording.
bool parseRecording(const std::string& text, Recording& out, std::string& error);
// "R 0x43/1 len 6", "W 0x6B/1 = 0x00": a transaction for messages.
std::string describeXfer(bool read, uint32_t reg, int addrLen, int len, const std::vector<uint8_t>& data);
// A device that answers from a recording instead of its model (SimConfig::replays).
struct ReplaySource {
    std::string file;                             // shown on the card ("replay imu.rec") and in messages
    std::vector<RecordedXfer> xfers;              // this device's transactions, in order
    // The program sends a transaction that is not the next one recorded (or the recording has no more): stop the run (StopReason::ReplayMismatch,
    // the transaction ends as a NACK) or go on with the device's own model (the virtual module) from its initial state, with a note.
    enum class OnMismatch { Stop, Virtual } onMismatch = OnMismatch::Stop;
};

// ---- extension points ------------------------------------------------------------------------------------------------------
// What an action (the effect of one bit of a CSR) is allowed to touch.
class ActionContext {
public:
    virtual ~ActionContext() {}
    virtual Cycle now() const = 0;
    virtual int64_t signal(const std::string& name) const = 0;
    virtual void setSignal(const std::string& name, int64_t value) = 0;
    virtual void setSignalAfter(Cycle delay, const std::string& name, int64_t value) = 0;
    // Like setSignalAfter, but the change only happens if `guardSignal` still has `guardValue` when the time comes. Bump the guard
    // signal to cancel everything that was scheduled against the old value (restartable timers).
    virtual void setSignalAfterGuarded(Cycle delay, const std::string& name, int64_t value, const std::string& guardSignal, int64_t guardValue) = 0;
    virtual void note(const std::string& text) = 0;
    virtual int64_t param(const std::string&) const { return 0; }       // a hardware parameter (sim_params.h) as the simulator is running with it
};
using ActionFn = std::function<void(ActionContext& ctx, const std::string& arg)>;

// A device on an I2C bus. All mutable state lives in `state` (the simulator keeps it inside its snapshots), never in the object.
struct I2cReply {
    bool ack = true;
    std::vector<uint8_t> data;    // for reads
    int extraCycles = 0;          // device-side delay added to the bus time
    // Not empty: the device could not answer at all (a live connection failed: adapter unplugged, USB error; EDGE_SENSORS 10.6.1). The
    // transaction ends as a NACK (peri.error) and run() stops with StopReason::DeviceLink, detail "<device>: <linkError>".
    std::string linkError;
    // Not empty: the transaction is not the one a recording expected (replay, docs/SIM.md 4e): it ends as a NACK and run() stops with
    // StopReason::ReplayMismatch, detail "<device>: <mismatch>".
    std::string mismatch;
    std::string warning;          // not empty: told as a note event (e.g. "the recording ran out; the virtual module answers from now on")
};
class I2cDevice {
public:
    virtual ~I2cDevice() {}
    virtual void init(std::vector<int64_t>& /*state*/) {}
    // `reg` is the register address sent after address+W (addrLen bytes, 0 = none). Reads return `len` bytes.
    virtual I2cReply read(uint32_t reg, int addrLen, int len, std::vector<int64_t>& state, Cycle now) = 0;
    virtual I2cReply write(uint32_t reg, int addrLen, const std::vector<uint8_t>& data, std::vector<int64_t>& state, Cycle now) = 0;
    // For the ISA Top device cards (docs/SIM.md 4c). The defaults describe the built-in virtual device and nothing for any other.
    virtual std::string source() const { return "sim"; }
    virtual std::string sourceNow(const std::vector<int64_t>& /*state*/) const { return source(); }   // the source at this point of the run
    virtual bool reportsNack() const { return true; }
    // The value of each field now (nothing in `state` changes).
    virtual std::vector<DeviceFieldValue> fieldsNow(const std::vector<int64_t>& state, Cycle now) const;
    // The fields a transaction touches, from the state BEFORE it; `start` gets the first register (the pointer for a read with addrLen = 0).
    virtual std::vector<std::string> touchedBy(const std::vector<int64_t>& stateBefore, bool read, uint32_t reg, int addrLen, int len, uint32_t* start) const;
};
// The configuration lines of one [device ...] section: key -> every value given for that key, in order.
struct DeviceSpec {
    std::string name;
    int addr = 0;
    std::map<std::string, std::vector<std::string>> keys;
};
using DeviceFactory = std::function<std::unique_ptr<I2cDevice>(const DeviceSpec&, std::string& error)>;

// The fields of a [device] description (field NAME = REG FORMAT [scale=] [offset=] [unit=], docs/SIM.md 4b) decoded from register bytes: what
// the card of a device relayed to a real sensor shows (docs/EDGE_SENSORS.md W-9g). `regs`: register -> the byte last read there; a field with a
// byte never read is not valid. generator = "live". Empty when the description has no fields or they do not parse.
std::vector<DeviceFieldValue> decodeDeviceFields(const DeviceSpec& spec, const std::map<uint32_t, uint8_t>& regs);
// The fields of the description with a byte in [start, start + n).
std::vector<std::string> deviceFieldsIn(const DeviceSpec& spec, uint32_t start, int n);

// Registries handed to a Simulator. defaults() has the built-in actions and the "scripted" device.
class Extensions {
public:
    static Extensions defaults();
    void registerAction(const std::string& name, ActionFn fn) { actions_[name] = std::move(fn); }
    void registerDevice(const std::string& kind, DeviceFactory f) { devices_[kind] = std::move(f); }
    const std::map<std::string, ActionFn>& actions() const { return actions_; }
    const std::map<std::string, DeviceFactory>& devices() const { return devices_; }
private:
    std::map<std::string, ActionFn> actions_;
    std::map<std::string, DeviceFactory> devices_;
};

// ---- configuration ---------------------------------------------------------------------------------------------------------
struct SimConfig {
    Profile profile;              // layout assumptions (offset width, byte order) and latencies
    std::string env;              // environment file text (docs/SIM.md); may be empty
    SimParams params;             // hardware parameters (sim_params.h): these win over the environment file's sections and its [params]
    // Under everything else (the environment file and `params` win): the starting point of a test bench, e.g. the instruction-timing tests
    // pin fetch.read_mode = instant here without it counting as a parameter the user changed.
    SimParams baseParams;
    // The burned EEPROM the decoders fetch from (eeprom.h). Empty: the simulator makes it from the assembler result and the profile's
    // eeprom_* addresses, as asmc --eeprom would. Given: exactly these bytes (asmsim --eeprom: a binary without its source).
    std::vector<uint8_t> eepromImage;
    EepromMap eepromMap;
    // Device name -> the kind to build it as instead of the environment file's (the IDE relays a device to a real sensor this way,
    // docs/EDGE_SENSORS.md W-9g: the environment file stays as it is). The factory sees the environment's kind as key "base_kind".
    std::map<std::string, std::string> deviceKinds;
    // Device name -> the recording it answers from (kind "replay", docs/SIM.md 4e; asmsim --replay, the IDE's [datasource] DEVICE = replay FILE).
    // The device the environment file describes stays next to it for OnMismatch::Virtual.
    std::map<std::string, ReplaySource> replays;
    bool record = false;          // Simulator::recorded() keeps every transaction a device answers (asmsim --record)
};

// ---- faults, stops, breakpoints --------------------------------------------------------------------------------------------
struct Fault {
    Domain domain = Domain::Main;
    uint32_t pc = 0;
    Cycle at = 0;
    std::string code;             // e.g. "fault_cascade_step_mismatch"
    std::string msg;
};
// The kind of a fault (see DecodedInstr in disasm.h): 'A' the bytes are not a legal encoding, 'B' a legal encoding against a rule of the spec
// (both are in the bytes: the decoder's view shows them before the program runs), 'C' the state when it ran.
char faultClass(const std::string& code);
// One hardware event from detection to the return into the interrupted code (spec v31 16.9 keeps these intervals apart).
struct EventRecord {
    Domain domain = Domain::Main;
    int id = 0;
    Cycle raisedAt = 0;           // became pending
    Cycle dispatchedAt = 0;       // the event_safe BR retired and the redirect to the vector happened
    Cycle returnedAt = 0;         // BR.ERET retired
    uint32_t resumePc = 0;        // the interrupted flow's next PC (full width)
    uint32_t vectorPc = 0;
    bool dispatched = false, returned = false;
    Cycle waited() const { return dispatched ? dispatchedAt - raisedAt : 0; }       // pending -> checkpoint
    Cycle handled() const { return returned ? returnedAt - dispatchedAt : 0; }      // dispatch -> ERET
};
enum class StopReason { None, CycleLimit, InstrLimit, Breakpoint, Watchpoint, Fault, Idle, Condition, Cancelled, TimeLimit,
                        DeviceLink,        // a device could not answer (I2cReply::linkError): the live connection failed
                        ReplayMismatch };  // a transaction is not the one the recording expected (I2cReply::mismatch, docs/SIM.md 4e)
const char* stopReasonName(StopReason r);       // "cycle limit", "replay mismatch" ...
struct RunLimits {
    Cycle maxCycles = 1000000;    // relative to the cycle at which run() starts; 0 = unlimited
    uint64_t maxInstrs = 0;       // 0 = unlimited
    std::string untilExpr;        // stop when this expression becomes true (checked after every instruction)
    bool stopOnIdle = true;       // stop when neither domain can ever make progress again
    // Run-away protection for interactive use. Both are polled every few hundred events, so a stop is prompt but not instruction-exact.
    uint32_t maxMillis = 0;       // wall-clock limit of this call, 0 = none -> StopReason::TimeLimit
    std::function<bool()> cancel; // return true to stop -> StopReason::Cancelled (called from the thread that calls run())
};
struct RunResult {
    StopReason reason = StopReason::None;
    Cycle now = 0;
    int id = -1;                  // breakpoint / watchpoint id
    std::string detail;
};
struct Breakpoint {
    int id = 0;
    Domain domain = Domain::Main;
    uint32_t pc = 0;
    std::string condition;        // optional expression
    bool enabled = true;
    bool oneShot = false;
    uint64_t hits = 0;
};
// One thing the Frontend reads from the program storage to form an instruction (spec v31, Frontend-001): the opcode byte in CMD_OP_GET; the inline bytes,
// the descriptor, the DeviceMap entry and the constants in CMD_DESC_GET. The instruction byte alone ("stage 1") says only WHICH kind of instruction and
// WHICH entry of a table; what it does -- regions, offsets, lengths, the branch target, the CSR address -- is in the entry ("the descriptor"), and only
// both together are the instruction that is executed ("stage 2", the normalized command of CMD_DEC).
struct DecodeRead {
    std::string kind;                 // "opcode" | "inline" | "descriptor" | "devmap" | "const"
    std::string state;                // the Frontend state that makes the read: "CMD_OP_GET" | "CMD_DESC_GET"
    std::string table;                // "MainMoveDesc_32b" ... "DeviceMap", "MAIN_CONST_POOL"; "" for the code bytes
    int index = -1;                   // the entry of the table (the const pool: the first byte)
    std::string addressRule;          // how the Frontend finds it: "main_move_desc_offset + arg * 4"; "" for the code bytes
    uint32_t logicalAddr = 0;         // byte offset in the logical image of the domain
    uint32_t eepromAddr = 0;          // where that byte is in the EEPROM (= logicalAddr with fetch.source = sram)
    uint32_t sramWordFirst = 0, sramWordLast = 0;      // the physical words of the shared program SRAM that hold it
    int sramLane = 0;                 // the byte lane of its first byte in sramWordFirst (0..3)
    std::vector<uint8_t> bytes;       // as fetched
    uint32_t value = 0;               // a descriptor / DeviceMap entry as one number (in the byte order of the profile)
    bool present = true;              // false: the entry lies outside its table (the decoder faults)
    std::vector<std::pair<std::string, std::string>> fields;   // the fields of the entry, in the order of the bits: name -> value in words
};
// One instruction as the decoder sees it.
struct DecodedLine {
    Domain domain = Domain::Main;
    uint32_t pc = 0;
    uint32_t length = 1;              // bytes of code (the opcode and its inline bytes)
    uint32_t eepromAddr = 0;          // where the opcode byte was fetched (= pc with fetch.source = sram)
    std::vector<uint8_t> bytes;       // the code bytes as fetched
    std::string text;                 // the instruction the decoder made of them (assembler syntax; labels by name when known)
    bool valid = true;                // false: not a legal encoding (A; `problem` says why)
    std::string problem;
    std::string specProblem;          // B: a legal encoding that breaks a rule of the spec (the hardware faults when it executes it); "" = none
    char problemClass() const { return !valid ? 'A' : !specProblem.empty() ? 'B' : 0; }
    std::string source;               // the line of the program at that pc ("" when only a binary was given)
    std::string expected;             // what the assembler's image decodes to at that pc ("" without it)
    bool matches = true;              // the fetched bytes (code, descriptors, constants) are the assembler's: what runs is what was written
    // What the decoder reads from the EEPROM to make this instruction, in order: the code bytes, each descriptor (and DeviceMap entry), the
    // constants -- one contiguous read each (fetch.read_mode decides whether each is one I2C transaction or one per byte).
    std::vector<uint32_t> fetchBytes;
    // The same reads, with what each one is and holds (see DecodeRead): stage 1, the descriptor, the constants.
    int opcode = 0, arg = 0;          // the instruction byte: [7:6], [5:0]
    std::string opcodeName;           // "MOV", "EXEC_CSR" ...
    std::vector<DecodeRead> reads;
    uint64_t fetchCycles = 0;         // what reading them over the I2C bus takes with the parameters now (0 with fetch.read_mode = instant)
};
// How long each instruction of a program takes to be FETCHED before it executes, with nobody else on the bus or at the SRAM port: what the decoders
// of `cfg` (profile, parameters: fetch.source, fetch.read_mode, the I2C clock, frontend.* ...) spend reading its code bytes, its descriptors, its
// DeviceMap entry and its constants, plus main.fetch_cycles / peri.fetch_cycles. The same numbers the Decoder view shows. Waiting for the other
// sequencer is NOT in them: that depends on what the other one is doing.
struct FetchTimes {
    std::map<std::pair<int, uint32_t>, int> cycles;    // (0 Main / 1 Peri, pc) -> cycles; an instruction that costs nothing is not listed
    std::string model;                                 // in words: "I2C EEPROM, one read per region, 400000 Hz"; "" when fetching takes no time
    bool any() const { return !cycles.empty(); }
    int at(Domain d, uint32_t pc) const { auto it = cycles.find({d == Domain::Main ? 0 : 1, pc}); return it == cycles.end() ? 0 : it->second; }
};
FetchTimes fetchTimes(const Result& program, const SimConfig& cfg);
// assemble(), and when the program is good and fetching takes time, once more with those times (Options::fetchCycles), so that the WCET, the call
// costs and the event latency count executing + fetching. `opt.profile` is the profile of the simulator too (cfg.profile is replaced by it). The
// images of the two passes are the same. `used` receives the times of the second pass (empty when there was none).
Result assembleWithFetch(const std::vector<Source>& sources, const IncludeResolver& resolver, const Options& opt, SimConfig cfg, FetchTimes* used = nullptr);

// fetch.source = frontend. The seven-state Frontend of one sequencer (spec v31, Frontend-001) at this cycle: which state it is in, the instruction it is
// forming, when it entered each state, and the words of the program SRAM it reads for it. The cycle counts of the states come from the frontend.*
// parameters, which are planning values until the RTL gives them.
struct FrontendWord {
    uint32_t word = 0;                // physical word of the shared program SRAM
    bool forOpcode = false;           // read in CMD_OP_GET (else CMD_DESC_GET)
    bool buffered = false;            // no read: it is the word the opcode buffer already holds
    Cycle requested = 0, done = 0;    // ISA cycles: when the Frontend asked for it, when the response was captured
    uint32_t waitedSramCycles = 0;    // SRAM cycles it waited for the port (the other Frontend's reads)
};
struct FrontendStatus {
    bool active = false;              // fetch.source = frontend
    std::string state;                // "RESET" (boot is loading) | "CMD_HOLD" | "CMD_OP_GET" | "CMD_DESC_GET" | "CMD_DEC" | "CMD_FIRE" | "CMD_EXEC" | "CMD_FAULT"
    bool forming = false;             // an instruction is being formed or executed: the fields below are its
    uint32_t pc = 0;
    Cycle hold = 0, opGet = 0, descGet = 0, dec = 0, fire = 0, exec = 0;     // the cycle each state was / will be entered
    Cycle done = 0;                   // the cycle the execution engine completes it (0: not known yet)
    std::vector<FrontendWord> words;
    uint64_t sramReads = 0, sramWaitCycles = 0;      // since reset: word reads of this Frontend, SRAM cycles it waited for the port
};
// Boot: the two images are read from the ROM and written into the program SRAM; then the write path is locked and both sequencers are released.
struct BootStatus {
    bool active = false;              // fetch.source = frontend
    std::string phase;                // "loading Main image" | "loading Peri image" | "locked, running"
    Cycle start = 0, mainEnd = 0, periEnd = 0;       // ISA cycles (periEnd: both images valid, the sequencers are released)
    uint32_t mainWords = 0, periWords = 0, wordsWritten = 0;   // 32-bit words of each image, and how many of all are written by now
    bool done = false;
};
// Checking a burned EEPROM image against the program it should hold (verifyEepromImage).
struct EepromByteDiff {
    int region = -1;                  // EepromRegionId
    uint32_t addr = 0;                // EEPROM byte address
    uint8_t expected = 0, actual = 0;
    bool missing = false;             // the image ends before this byte
};
struct EepromVerifyReport {
    bool ok = false;                  // every byte of the six regions is what the program burns, and the map agrees
    std::vector<std::string> problems;        // what is wrong besides bytes (the map of the image places a region elsewhere, the program does not fit ...)
    std::vector<EepromByteDiff> diffs;        // every differing byte of the six regions (also the ones no instruction reads)
    uint32_t bytesCompared = 0;
    std::vector<DecodedLine> instructions;    // the instructions that do not decode to what the program says (what the decoder makes of the image)
};
struct CallFrame {
    std::string proc;
    SrcLoc callSite;
    uint32_t returnPc = 0;
    bool inlined = false;         // inline model: reconstructed from debug info, there is no runtime frame
};

class Snapshot {
public:
    Cycle time() const;
    explicit operator bool() const { return (bool)data_; }
private:
    friend class Simulator;
    std::shared_ptr<const void> data_;
};

class Simulator {
public:
    // Images and debug information are copied: `assembled` does not have to outlive the Simulator.
    Simulator(const Result& assembled, const SimConfig& cfg, const Extensions* ext = nullptr);
    ~Simulator();
    Simulator(const Simulator&) = delete;
    Simulator& operator=(const Simulator&) = delete;

    bool ok() const;                                        // false if the environment file had errors
    const std::vector<std::string>& configErrors() const;
    const SimParams& params() const;                        // the parameters the simulator runs with (environment file [params] and SimConfig::params merged)
    // New hardware parameters for a simulator that is running: nothing is reset, what is still to be timed follows the new numbers (the Frame Timing WCET
    // registers are written). A parameter that is no longer set goes back to what the environment file says.
    void setParams(const SimParams& p);
    // The video timing the simulator runs with (environment [timing] and the timing.* parameters); 0 = not set.
    struct FrameTiming { int64_t frameCycles = 0, vblankStart = 0, vblankLen = 0, lineCycles = 0, hblankStart = 0, hblankLen = 0; };
    FrameTiming frameTiming() const;
    void reset();                                           // power-on state, time 0, injections of the environment file re-armed

    // ---- running
    RunResult run(const RunLimits& limits);
    RunResult step(Domain d);                               // that domain's next instruction (anything due before it happens first)
    // "Set next statement": the domain goes on at `pc` (inside its code), from now, without its fault. False if pc is outside the code.
    bool setPc(Domain d, uint32_t pc);
    RunResult stepOver(Domain d);                           // like step, but a CALL is run to its return
    RunResult stepOut(Domain d);                            // run until the current procedure returns (outside any procedure: like step)
    // Polled by run / step / stepOver / stepOut in addition to RunLimits::cancel; lets another thread interrupt any of them.
    void setCancelHook(std::function<bool()> hook);
    RunResult runToPc(Domain d, uint32_t pc);
    Cycle now() const;

    // ---- state
    uint32_t pc(Domain d) const;
    // How many times the instruction at each pc was executed since the start (indexed by pc; shorter than the code if the end was never reached).
    const std::vector<uint32_t>& pcHits(Domain d) const;
    // Every branch condition of that sequencer (ConditionMap name, e.g. "PERI_RESULT_VALID") with whether it is true now.
    std::vector<std::pair<std::string, bool>> conditions(Domain d) const;
    bool halted(Domain d) const;                            // spinning on an unconditional branch to itself
    bool faulted(Domain d) const;
    const Fault* fault(Domain d) const;
    uint64_t instructions(Domain d) const;
    // ---- hardware events (inject "event main|peri id=N")
    bool inHandler(Domain d) const;                         // handler_active
    uint64_t pendingEvents(Domain d) const;                 // bit i = event i is pending
    std::vector<EventRecord> eventLog() const;              // every event so far, oldest first
    // What the decoder makes of the bytes it fetches (from the EEPROM through the region registers, or the image with fetch.source = sram):
    // the instruction at `pc`, and the whole code of a domain. Each line says whether it is what the assembler produced for that place.
    DecodedLine decodedAt(Domain d, uint32_t pc) const;
    // fetch.source = frontend: where each Frontend is in its seven states now, and how far boot has come (inactive with the other sources).
    FrontendStatus frontendStatus(Domain d) const;
    BootStatus bootStatus() const;
    std::vector<DecodedLine> decodedProgram(Domain d) const;
    // The I2C EEPROM the decoders fetch from, as it is now (an EXEC_XFER write changes it). 0 / 0xFF outside it.
    size_t eepromSize() const;
    uint8_t eepromByte(uint32_t addr) const;
    const EepromMap& eepromMap() const;
    // Regions: scratch, csrbuf, opa, opb, out, status, rx, slot, meta, const
    int regionSize(const std::string& region) const;        // bytes, or -1 for an unknown region (const depends on the program)
    std::vector<uint8_t> readRegion(const std::string& region, int off, int len) const;
    bool writeRegion(const std::string& region, int off, const std::vector<uint8_t>& bytes);
    int64_t signal(const std::string& name) const;
    bool setSignal(const std::string& name, int64_t value);
    std::vector<std::string> signalNames() const;
    uint8_t csr(uint32_t addr) const;                       // stored value (ram CSRs); side-effect free
    // The I2C devices of the environment and what has happened on each (docs/SIM.md 4c; the ISA Top device cards). Part of the state:
    // a rewind gives the counts and the last transaction of that moment. Side-effect free.
    std::vector<DeviceStatus> deviceStatus() const;
    // SimConfig::record: every transaction a device answered, in the order this object ran them (a rewind does not take any back: asmsim runs once).
    const std::vector<RecordedXfer>& recorded() const;
    // The first replay mismatch of this object's runs ("" = none): "<device>: <what>". asmsim exits with 3 when there was one.
    const std::string& replayMismatch() const;
    bool lookupLabel(Domain d, const std::string& name, uint32_t& pc) const;   // a label of the assembled program
    bool eval(const std::string& expr, int64_t& value, std::string& error) const;   // expressions over everything above

    // ---- debugging
    int addBreakpoint(Domain d, uint32_t pc, const std::string& condition = "");
    bool removeBreakpoint(int id);
    std::vector<Breakpoint> breakpoints() const;
    // target: "scratch[8..9]" | "csrbuf[0]" | "csr 0x120" | "signal slot.valid" | any expression (watched for change)
    int addWatch(const std::string& target, const std::string& condition, std::string& error);
    bool removeWatch(int id);
    std::vector<CallFrame> callStack(Domain d) const;       // innermost first
    std::string dumpState() const;
    static std::string diffDumps(const std::string& before, const std::string& after);
    Snapshot snapshot() const;
    void restore(const Snapshot& s);
    // Keep a snapshot every `interval` cycles (at most `keep` of them); rewindTo restores the newest one at or before the target and
    // runs forward (the model is deterministic, injections are part of the state).
    void enableHistory(Cycle interval, size_t keep);
    bool rewindTo(Cycle t);

    // ---- environment control
    // Commands: "nack dev=0 count=1", "signal NAME=value", "slot_busy cycles=N", "fault_clear main|peri", ... (docs/SIM.md)
    bool inject(Cycle at, const std::string& command, std::string& error);
    bool injectNow(const std::string& command, std::string& error);          // apply at the current cycle, before anything else runs
    void addSink(std::shared_ptr<EventSink> sink);

    struct Impl;
private:
    friend FetchTimes fetchTimes(const Result& program, const SimConfig& cfg);
    std::unique_ptr<Impl> p_;
};

// ---- ready-made sinks ------------------------------------------------------------------------------------------------------
std::shared_ptr<EventSink> makeTextTrace(std::string* out, bool instructionsOnly = false);   // appends lines to *out
std::shared_ptr<EventSink> makeCsvTrace(std::string* out);
// Value-change dump of pc / status signals; call finish() after the run and take the text from *out.
class VcdSink : public EventSink {
public:
    explicit VcdSink(std::string* out);
    void onEvent(const Event& e) override;
    void finish(Cycle end);
private:
    struct Rep;
    std::shared_ptr<Rep> r_;
};

// ---- scenarios -------------------------------------------------------------------------------------------------------------
struct ScenarioResult {
    bool pass = true;
    int checks = 0, failures = 0;
    std::vector<std::string> log;
};
// A scenario command added by the caller: receives the words of the line (the command name first); returns false to fail the line.
using ScenarioCommand = std::function<bool(Simulator& sim, const std::vector<std::string>& words, std::string& message)>;
// A scenario is a text script (docs/SIM.md): run / step / break / inject / expect / dump / log ...
// `extra` adds commands (lower-case names); a built-in command of the same name wins.
ScenarioResult runScenario(Simulator& sim, const std::string& script, const std::map<std::string, ScenarioCommand>* extra = nullptr);
const char* scenarioStopName(StopReason r);   // the name a scenario prints and expect_stop takes: "cycle_limit", "replay_mismatch" ... (docs/SIM.md)

// Compares a burned EEPROM image with the one `program` burns (placed by cfg.profile's eeprom_* addresses): byte by byte over the six regions,
// then instruction by instruction through the decoders. `imageMap`, when given, is the map that came with the image: a region it places
// elsewhere is reported. The image is not run.
EepromVerifyReport verifyEepromImage(const Result& program, const SimConfig& cfg, const std::vector<uint8_t>& image, const EepromMap* imageMap = nullptr);

}  // namespace sim
}  // namespace asmcore
