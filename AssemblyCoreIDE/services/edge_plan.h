#pragma once
// Edge auto-detection P4 (docs/EDGE_SENSORS.md 10.19): from a scan of a newly plugged-in adapter to the changes of the hardware description.
//
//   adapter plugged in (adapters/adapter_watch.h)  ->  scan its bus (live_relay.h scanConnection, with the identities of the project's sensor
//   definitions and of the sensor library)  ->  planEdge(): what to add  ->  the person confirms (and may leave devices out)  ->  applyEdgePlan()
//
// What a plan adds: one [connection] for the adapter (named after its type and serial number, the type's default speed); for every address
// whose identity register matched a sensor definition, a new device of that sensor (kind virtual: its virtual I2C module answers when the
// connection fails) with [datasource] DEVICE = live CONNECTION; the sensor definition itself when it comes from the library. Never changes a
// device that is already there (user decision 2b: a new device every time). Addresses that answer without a known identity are only listed
// (3a). Everything is checked with validateHardware before it is applied.
//
// Placement: device name = the sensor's name in lower case (mpu6050, mpu6050_2 ...); DeviceMap entry = the first free of 0..7 (none free:
// the device is skipped, with why); simulated address = the real one, or the next free one when a simulated device already has it -- then
// [datasource] addr= keeps the real address. Standard C++17.
#include <functional>
#include <string>
#include <vector>

#include "adapters/adapter_types.h"
#include "asmcore/hardware.h"
#include "live_relay.h"

namespace acide {

struct EdgePlan {
    adapters::AdapterInfo adapter;
    asmcore::HwConnection connection;                    // added (bound to the adapter by the local settings, see edgePick)
    struct Device {
        asmcore::HwDevice device;                        // kind virtual, sensor = the matched definition
        asmcore::HwDataSource source;                    // live over `connection`
        int realAddr = 0;                                // where it answered on the real bus
        bool fromLibrary = false;                        // its sensor definition comes from the library (added with it)
        std::string note;                                // e.g. "simulated at 0x69: 0x68 is mpu6050's"
        bool include = true;                             // the person may leave it out
    };
    std::vector<Device> devices;
    struct Unknown {
        int addr = 0;
        std::vector<uint8_t> bytes;                      // what registers 0x00, 0x01 read (empty: found by its acknowledge)
    };
    std::vector<Unknown> unknown;                        // answered, identity not known: listed only
    struct Skipped {
        int addr = 0;
        std::string sensor, why;
    };
    std::vector<Skipped> skipped;                        // matched, but cannot be added (no free DeviceMap entry, no free address)
    std::vector<asmcore::HwSensor> library;              // the library's definitions the devices may need
    bool empty() const { return devices.empty(); }
};

// The identities to scan for: the project's sensor definitions, then the library's that the project does not define.
std::vector<ScanProbe> edgeProbes(const asmcore::Hardware& hw, const std::vector<asmcore::HwSensor>& library);

EdgePlan planEdge(const asmcore::Hardware& hw, const adapters::AdapterInfo& adapter, const std::vector<ScanHit>& hits,
                  const std::vector<asmcore::HwSensor>& library);

// Adds what the plan includes to `hw`. False (and `hw` unchanged) with `error` when the result does not pass validateHardware;
// `messages` says what was added, one line each.
bool applyEdgePlan(asmcore::Hardware& hw, const EdgePlan& plan, std::vector<std::string>& messages, std::string& error);

// How the new connection finds its adapter on this PC: its serial number, or its index when it has none.
adapters::AdapterPick edgePick(const adapters::AdapterInfo& a);

// Whether some connection of `hw` already uses this adapter on this PC (`pick` gives each connection's local choice).
bool edgeAdapterUsed(const asmcore::Hardware& hw, const adapters::AdapterInfo& a,
                     const std::function<adapters::AdapterPick(const std::string& connection)>& pick);

}  // namespace acide
