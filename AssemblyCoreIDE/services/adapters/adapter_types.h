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
    std::string description;                           // what the vendor's driver calls it ("" when it says nothing)
    bool reportsNack = true;                           // false: the adapter cannot see a NACK (CH341, R-13)
};

enum class AdapterEvent { Arrived, Removed };

// Whether two ids name the same adapter: the same type, and the same serial number when both have one, otherwise the same index. A connection
// bound to an index (no serial known) still finds an adapter that has a serial.
inline bool sameAdapter(const AdapterId& a, const AdapterId& b) {
    if (a.type != b.type) return false;
    if (!a.serial.empty() && !b.serial.empty()) return a.serial == b.serial;
    return a.index == b.index;
}

// Which adapter a connection uses on this PC (local settings live.serial.* / live.index.*, docs/EDGE_SENSORS.md 10.18): its serial number when
// it has one -- the adapter is found by it wherever and whenever it is plugged in -- otherwise its index (0 = the first of its type).
struct AdapterPick {
    int index = 0;
    std::string serial;
    AdapterPick(int i = 0) : index(i) {}                // an index alone (what every caller passed before serials existed)
    AdapterPick(int i, std::string s) : index(i), serial(std::move(s)) {}
    AdapterId idOf(const std::string& type) const { AdapterId a; a.type = type; a.index = index; a.serial = serial; return a; }
};

}  // namespace adapters
}  // namespace acide
