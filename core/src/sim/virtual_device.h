#pragma once
// The built-in "virtual" I2C device (virtual I2C module, docs/SIM.md section 4b, docs/EDGE_SENSORS.md 10.2.1): a register file that writes
// change, a register pointer, fields whose values come from generators (fixed, ramp, sine, noise, random, table), a measurement model
// (continuous or triggered by a write, with a ready bit) and fault injection. Everything that changes lives in the simulator's per-device
// state, so snapshots and rewind restore it; the generators are pure functions of (seed, sample time, sample index), so a run is repeatable.
#include <memory>
#include <string>
#include <vector>

#include "asmcore/sim.h"

namespace asmcore {
namespace sim {

// The factory registered as kind "virtual" (Extensions::defaults). Keys are those of a [device] section (lower case, as the environment
// reader gives them). Returns nullptr and sets `error` when the description is wrong.
std::unique_ptr<I2cDevice> makeVirtualDevice(const DeviceSpec& spec, std::string& error);

// What is legal but probably not meant: a generator whose values can leave the range of its field's format (they are clamped).
// Empty when `spec` does not parse (makeVirtualDevice reports that).
std::vector<std::string> virtualDeviceWarnings(const DeviceSpec& spec);

// What each field of a virtual device produces at `now`: the value a read in this cycle would return, before it is turned into register
// bytes (docs/EDGE_SENSORS.md 10.13, the ISA Top device cards). Nothing in `state` changes. A field without a generator shows its registers
// decoded (scale, offset); `valid` is false while there is no sample yet (measure = on_write before the first measurement completes).
// Empty when `dev` is not a virtual device.
struct VirtualFieldNow {
    std::string name, unit, generator;           // generator: "sine + noise", "fixed" ...; "registers" for a field without one
    bool valid = false;
    double value = 0;
};
std::vector<VirtualFieldNow> virtualDeviceNow(const I2cDevice& dev, const std::vector<int64_t>& state, Cycle now);

// The fields a transaction touches, worked out from the device's state BEFORE it (the ISA Top cards flash those rows). A read touches every
// field whose bytes it reads (from `reg`, or from the register pointer when addrLen = 0; one address only when autoinc is off); a write touches
// only a field without a generator at the address written (its value changes; a generated field still reads as generated). `start` gets the
// first register (the pointer for addrLen = 0). Not a virtual device: empty, start = reg.
std::vector<std::string> virtualDeviceTouched(const I2cDevice& dev, const std::vector<int64_t>& stateBefore, bool read, uint32_t reg, int addrLen, int len,
                                              uint32_t* start);

}  // namespace sim
}  // namespace asmcore
