#pragma once
// Hardware description (the "Hardware Designer" model): the things the target board has that the ISA spec only NAMES --
// CSRs (address, bit meanings), I2C devices, services (payload contract), constants, simulation options.
//
// One file (PREFIX.achw) is the single source of truth. From it two plain files are generated, which every other tool already understands:
//   generateInc()  -> assembler definitions (.csr .csrbit .service .devmap .const .equ)   -- include it / list it as the first source
//   generateEnv()  -> simulator environment file (docs/SIM.md)
// importHardware() goes the other way (existing defs.inc + environment file -> model), so a project can adopt the designer without retyping.
// Standard C++17, no Qt, no file I/O: the CLI (asmhw) and the IDE both use it.
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace asmcore {

struct HwCsr {
    std::string name;
    int addr = -1;                                   // 0..0xFFF
    std::string kind = "ram";                        // ram | value | action | status | const   (docs/SIM.md section 3)
    int reset = 0;                                   // ram
    std::string bind;                                // value: the signal it reads / writes
    int bytes = 1;                                   // value: how many bytes of the signal the CSR spans
    long long constVal = 0;                          // const
    std::string bit[8];                              // action: "name[:arg]";  status: an expression;  "" = unused
    std::string role[8];                             // assembler meaning of a bit (.csrbit): timer_start | timer_clear | poll_arm | poll_clear
    bool simulated = true;                           // false: only a .csr NAME for the assembler (e.g. the second byte of a 2-byte value CSR), no [csr] in the environment
    std::string description;
};

struct HwDevice {
    std::string name;                                // the environment section name ([device name])
    std::string symbol;                              // DeviceMap name for EXEC_XFER dev=...  (default DEV_<NAME>)
    int addr = 0x68;                                 // 7-bit I2C address
    int index = -1;                                  // DeviceMap entry 0..7, -1 = not in the DeviceMap
    bool simulated = true;                           // false: only a DeviceMap entry for the assembler, no [device] in the environment (the simulator NACKs it)
    std::string kind = "scripted";
    std::vector<std::pair<std::string, std::string>> keys;    // reg / regseq / block / default / nack / extra_cycles ... (as in docs/SIM.md section 4)
    std::string sensor;                              // name of a [sensor] definition ("" = none): its fields / generators fill a virtual device
    std::string description;
};

// A user-defined sensor (docs/EDGE_SENSORS.md 10.2.2, docs/HARDWARE.md): type, name, output unit, default address, the registers its
// values live in and how they are encoded, optionally an identity register and default generators for the virtual I2C module. There is
// no built-in list: the person defines what they use; lib/sensors holds examples.
struct HwSensorField {
    std::string name;                                // lower case identifier (environment keys are lower case)
    int reg = 0;                                     // register address of the first byte
    std::string format = "u8";                       // u8 s8 u16be s16be u16le s16le u24.. s24.. u32.. s32..  (docs/SIM.md 4b)
    std::string scale, offset, unit;                 // as written ("" = 1 / 0 / the sensor's unit)
    std::string gen;                                 // default generator of the virtual I2C module ("" = none)
};

struct HwSensor {
    std::string name;
    std::string type;                                // free text: gyroscope, temperature, humidity ...
    std::string unit;                                // default output unit of the fields
    int addr = -1;                                   // default 7-bit I2C address, -1 = not given
    int idReg = -1, idValue = -1;                    // identity register and the value it reads (WHO_AM_I), -1 = none
    std::vector<HwSensorField> fields;
    std::vector<std::pair<std::string, std::string>> keys;    // other virtual-module keys used as defaults: measure, init, readonly, w1c, default, autoinc, seed
    std::string description;

    const HwSensorField* findField(const std::string& n) const;
};

struct HwService {
    std::string name;
    int id = 1;                                      // 1..15
    int len = -1;                                    // payload bytes 1..32, -1 = not declared
    char wire = '?';                                 // 'B' high byte first, 'L' low byte first, '?' not declared
    std::string description;
};

struct HwConst {
    std::string name;
    int width = 1;                                   // 1 (db) or 2 (dw)
    std::vector<std::string> values;                 // expressions
    std::string description;
};

struct HwEqu {
    std::string name, value, description;
};

// Device data sources (docs/EDGE_SENSORS.md 10.3, W-9b / W-9g): where the IDE's simulation gets a device's answers from. They only change
// how the IDE simulates; the generated .inc / environment file do not contain them, and asmsim ignores them (it has no live connections).
// The adapter index (which CH341 on this PC) is a local setting of the IDE, not part of the file.
struct HwConnection {                                // [connection NAME]: one adapter between the PC and a real I2C bus
    std::string name;
    std::string type = "ch341";                      // one of hwConnectionTypes(): ch341 ch347 ftdi ft4222 cp2112 mcp2221 ft260
    int speed = 100;                                 // I2C clock in kHz, one of the type's speeds (ch341 20 / 100 / 400 / 750)
    std::string description;
};
// The connection types a description may name, with what the checks and the designer need to know about each (docs/HARDWARE.md, "Device
// data sources"). Data only: which code reaches an adapter of a type is the IDE's business (AssemblyCoreIDE/services/adapters).
struct HwConnectionType {
    std::string name;                                // the type as written: ch341
    std::string title;                               // as shown: CH341
    std::vector<int> speeds;                         // the I2C clocks it runs at, kHz, ascending
    bool reportsNack = true;                         // false: a device that is not there reads 0xFF instead of a NACK (R-13)
    int maxIndex = 3;                                // adapters of this type on one PC are numbered 0..maxIndex
};
const std::vector<HwConnectionType>& hwConnectionTypes();
const HwConnectionType* findHwConnectionType(const std::string& name);    // null: not a known type

// One line of [datasource]:
//   DEVICE = live CONNECTION [addr=0x68] [on_mismatch=stop|virtual|live]   a real sensor over a connection (W-9g)
//   DEVICE = replay FILE [on_mismatch=stop|virtual]                        answers from a recording (.rec, docs/SIM.md 4e; W-9a)
// on_mismatch: what happens when the program sends a transaction the recording does not have next -- a replay, or (live) the transactions a
// rewind or restart goes over again, which the session's own recording answers (W-9f). stop (default): the run stops with an error; virtual:
// the device's simulator model answers from then on; live: the real sensor answers from then on.
struct HwDataSource {
    std::string device;                              // a [device] name
    std::string source = "live";                     // live | replay; the simulator's own model needs no line
    std::string connection;                          // live
    int addr = -1;                                   // live: 7-bit address on the real bus, -1 = the device's address
    std::string file;                                // replay: the recording, relative to the .achw file (quoted when it has spaces)
    std::string onMismatch;                          // "" = stop
};

// Environment sections the designer does not model field by field ([sim] [timing] [latency] [bus] [signal] [condition] [inject]):
// kept as written and written out again.
struct HwSection {
    std::string kind, name;
    std::vector<std::pair<std::string, std::string>> kv;
};

struct Hardware {
    std::string name;
    std::string description;
    // Where the generated files go, relative to the .achw (empty: PREFIX.gen.inc / PREFIX.gen.env.cfg next to it). Pointing them at the
    // files a project already uses (defs.inc, imu_env.cfg) lets a project adopt the designer without touching a single source line.
    std::string includeFile, envFile;
    std::vector<HwEqu> equs;
    std::vector<HwConst> consts;
    std::vector<HwCsr> csrs;
    std::vector<HwDevice> devices;
    std::vector<HwSensor> sensors;
    std::vector<HwService> services;
    std::vector<HwSection> env;
    std::vector<HwConnection> connections;
    std::vector<HwDataSource> dataSources;
    std::vector<std::string> rawInc;                 // assembler lines the designer does not understand (kept verbatim)

    HwCsr* findCsr(const std::string& n);
    const HwCsr* findCsr(const std::string& n) const;
    HwDevice* findDevice(const std::string& n);
    HwService* findService(const std::string& n);
    HwSensor* findSensor(const std::string& n);
    const HwSensor* findSensor(const std::string& n) const;
    const HwConnection* findConnection(const std::string& n) const;
    const HwDataSource* findDataSource(const std::string& device) const;
};

// ---- the .achw file ------------------------------------------------------------------------------------------------------------------
// INI-like, same style as the environment file: [hardware] [csr NAME] [device NAME] [service NAME] [const NAME] [equ NAME] [raw_inc]
// [connection NAME] [datasource] plus the environment sections above. Errors carry the line number.
bool parseHardware(const std::string& text, Hardware& out, std::vector<std::string>& errors);
std::string serializeHardware(const Hardware& hw);

// Full paths of the generated files for a description stored at `achwPath` ('/' or '\\' separated; absolute entries are kept).
std::string hardwareIncludePath(const std::string& achwPath, const Hardware& hw);
std::string hardwareEnvPath(const std::string& achwPath, const Hardware& hw);

// ---- sensor definitions -------------------------------------------------------------------------------------------------------------
// The keys a device gives the simulator: its own keys, and -- for kind = virtual with a sensor -- the sensor's fields, generators, other
// keys and identity register wherever the device does not say otherwise (a device key with the same name wins).
std::vector<std::pair<std::string, std::string>> deviceSimKeys(const Hardware& hw, const HwDevice& d);
// The value of a `field NAME = ...` key for a sensor field ("0x43 s16be scale=0.00763 unit=dps"; the sensor's unit when the field has none).
std::string sensorFieldSpec(const HwSensor& s, const HwSensorField& f);
// The register names a device gets from its sensor in the generated include: DEVICE_FIELD = register, DEVICE_ID = identity register.
std::vector<std::pair<std::string, int>> sensorRegisterNames(const std::string& prefix, const HwSensor& s);
// lib/sensors/<NAME>.inc: the register names of one sensor (NAME_FIELD, NAME_ID, NAME_ADDR) for programs that do not use a description.
std::string generateSensorInc(const HwSensor& s, const std::string& sourceName = "");

// ---- generated files (deterministic; the first line says where they come from and that they are generated) --------------------------
std::string generateInc(const Hardware& hw, const std::string& sourceName = "");
std::string generateEnv(const Hardware& hw, const std::string& sourceName = "");

// ---- existing files -> model ---------------------------------------------------------------------------------------------------------
// `incText` and `envText` may be empty. Lines that cannot be modelled are kept (rawInc / env sections), so nothing is lost.
bool importHardware(const std::string& incText, const std::string& envText, Hardware& out, std::vector<std::string>& errors);

// ---- checking ------------------------------------------------------------------------------------------------------------------------
struct HwProblem {
    bool error = true;                               // false: a warning
    std::string where;                               // "csr AE_CTRL", "device imu", "service GYRO", "" for the whole file
    std::string message;
    int line = 0;                                    // line in the .achw if known (0 = unknown)
};
// Model-level rules with messages written for the person filling in the form.
std::vector<HwProblem> validateHardware(const Hardware& hw);
// The safety net: the generated files are really assembled and loaded by the real assembler and simulator; whatever they reject is
// reported too (so a rule that validateHardware does not know can never produce files the tools refuse).
std::vector<HwProblem> checkHardwareWithTools(const Hardware& hw);

}  // namespace asmcore
