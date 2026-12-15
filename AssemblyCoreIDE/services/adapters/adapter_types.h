#pragma once
// Value objects of the adapter layer (docs/EDGE_SENSORS.md 10.6, AssemblyCoreIDE/docs/ARCHITECTURE.md "Adapter layer"). Plain data: no
// vendor type, no detection-library type and no Qt type ever appears here, so the layers above stay independent of how an adapter is reached.
#include <string>

namespace acide {
namespace adapters {

// Which physical adapter: its connection type ("ch341"), and its serial number when the family has one, otherwise the index the vendor's
// driver gives it. key() is what identifies it across a replug.
struct AdapterId {
    std::string type;
    std::string serial;
    int index = 0;
    std::string key() const { return type + ":" + (serial.empty() ? "#" + std::to_string(index) : serial); }
    bool operator==(const AdapterId& o) const { return key() == o.key(); }
    bool operator!=(const AdapterId& o) const { return !(*this == o); }
};

// One adapter that is plugged in, as a provider lists it.
struct AdapterInfo {
    AdapterId id;
    std::string label;                                 // "CH341 #0"
    bool reportsNack = true;                           // false: the adapter cannot see a NACK (CH341, R-13)
};

enum class AdapterEvent { Arrived, Removed };

}  // namespace adapters
}  // namespace acide
