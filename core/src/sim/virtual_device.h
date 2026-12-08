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

}  // namespace sim
}  // namespace asmcore
