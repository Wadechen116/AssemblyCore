// Edge auto-detection plans: see edge_plan.h.
#include "edge_plan.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <set>

namespace acide {

namespace {

std::string hex2(int v) {
    char b[8];
    std::snprintf(b, sizeof b, "0x%02X", v & 0xFF);
    return b;
}

std::string lower(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

// a name the description accepts: letters, digits, underscore, not starting with a digit
std::string identOf(const std::string& s) {
    std::string o;
    for (char c : s) o += std::isalnum((unsigned char)c) ? (char)std::tolower((unsigned char)c) : '_';
    while (o.find("__") != std::string::npos) o.erase(o.find("__"), 1);
    while (!o.empty() && o.back() == '_') o.pop_back();
    if (o.empty() || std::isdigit((unsigned char)o[0])) o = "x" + o;
    return o;
}

std::string unique(const std::string& base, const std::set<std::string>& taken) {
    if (!taken.count(base)) return base;
    for (int i = 2;; i++)
        if (!taken.count(base + "_" + std::to_string(i))) return base + "_" + std::to_string(i);
}

}  // namespace

adapters::AdapterPick edgePick(const adapters::AdapterInfo& a) { return adapters::AdapterPick(a.id.index, a.id.serial); }

bool edgeAdapterUsed(const asmcore::Hardware& hw, const adapters::AdapterInfo& a,
                     const std::function<adapters::AdapterPick(const std::string&)>& pick) {
    for (const asmcore::HwConnection& c : hw.connections) {
        const adapters::AdapterPick p = pick ? pick(c.name) : adapters::AdapterPick();
        if (adapters::sameAdapter(p.idOf(c.type), a.id)) return true;
    }
    return false;
}

std::vector<ScanProbe> edgeProbes(const asmcore::Hardware& hw, const std::vector<asmcore::HwSensor>& library) {
    std::vector<ScanProbe> v = scanProbesOf(hw);
    asmcore::Hardware lib;
    for (const asmcore::HwSensor& s : library)
        if (!hw.findSensor(s.name)) lib.sensors.push_back(s);
    for (const ScanProbe& p : scanProbesOf(lib)) v.push_back(p);
    return v;
}

EdgePlan planEdge(const asmcore::Hardware& hw, const adapters::AdapterInfo& adapter, const std::vector<ScanHit>& hits,
                  const std::vector<asmcore::HwSensor>& library) {
    EdgePlan plan;
    plan.adapter = adapter;
    plan.library = library;
    const asmcore::HwConnectionType* t = asmcore::findHwConnectionType(adapter.id.type);
    // the connection
    std::set<std::string> conns;
    for (const asmcore::HwConnection& c : hw.connections) conns.insert(c.name);
    plan.connection.name = unique(identOf(adapter.id.type + "_" + (adapter.id.serial.empty() ? std::to_string(adapter.id.index) : adapter.id.serial)), conns);
    plan.connection.type = adapter.id.type;
    plan.connection.speed = 100;
    if (t && !t->speeds.empty() && std::find(t->speeds.begin(), t->speeds.end(), 100) == t->speeds.end()) plan.connection.speed = t->speeds.front();
    plan.connection.description = "added when " + (adapter.label.empty() ? adapter.id.type : adapter.label) +
                                  (adapter.id.serial.empty() ? std::string() : " (" + adapter.id.serial + ")") + " was plugged in";
    // what is already taken
    std::set<std::string> names;
    std::set<int> indexes, addrs;
    for (const asmcore::HwDevice& d : hw.devices) {
        names.insert(d.name);
        if (d.index >= 0) indexes.insert(d.index);
        if (d.simulated) addrs.insert(d.addr);
    }
    for (const ScanHit& h : hits) {
        if (h.matches.empty()) {
            EdgePlan::Unknown u;
            u.addr = h.addr;
            u.bytes = h.bytes;
            plan.unknown.push_back(u);
            continue;
        }
        const std::string sensor = h.matches[0];                      // the project's definitions come first (edgeProbes)
        const asmcore::HwSensor* own = hw.findSensor(sensor);
        const bool fromLibrary = !own;
        if (fromLibrary && std::none_of(library.begin(), library.end(), [&](const asmcore::HwSensor& s) { return s.name == sensor; })) {
            EdgePlan::Skipped s{h.addr, sensor, "no definition of " + sensor + " in the project or the library"};
            plan.skipped.push_back(s);
            continue;
        }
        int index = -1;
        for (int i = 0; i <= 7 && index < 0; i++)
            if (!indexes.count(i)) index = i;
        if (index < 0) {
            plan.skipped.push_back(EdgePlan::Skipped{h.addr, sensor, "the DeviceMap has no free entry (0..7 are all used)"});
            continue;
        }
        int sim = h.addr;
        std::string note;
        if (addrs.count(sim)) {
            std::string holder;
            for (const asmcore::HwDevice& d : hw.devices) if (d.simulated && d.addr == sim) holder = d.name;
            for (const EdgePlan::Device& d : plan.devices) if (d.device.addr == sim) holder = d.device.name;
            int a = -1;
            for (int k = 1; k < 0x70 && a < 0; k++) {
                const int c = 0x08 + ((h.addr - 0x08 + k) % 0x70);           // the next free one, wrapping in 0x08..0x77
                if (!addrs.count(c)) a = c;
            }
            if (a < 0) {
                plan.skipped.push_back(EdgePlan::Skipped{h.addr, sensor, "no free I2C address left on the simulated bus"});
                continue;
            }
            sim = a;
            note = "simulated at " + hex2(sim) + ": " + hex2(h.addr) + " is " + (holder.empty() ? std::string("taken") : holder + "'s");
        }
        EdgePlan::Device d;
        d.device.name = unique(identOf(lower(sensor)), names);
        d.device.addr = sim;
        d.device.index = index;
        d.device.simulated = true;
        d.device.kind = "virtual";
        d.device.sensor = sensor;
        d.device.description = sensor + " found at " + hex2(h.addr) + " on " + plan.connection.name;
        d.source.device = d.device.name;
        d.source.source = "live";
        d.source.connection = plan.connection.name;
        d.source.addr = sim == h.addr ? -1 : h.addr;
        d.realAddr = h.addr;
        d.fromLibrary = fromLibrary;
        d.note = note;
        names.insert(d.device.name);
        indexes.insert(index);
        addrs.insert(sim);
        plan.devices.push_back(d);
    }
    return plan;
}

bool applyEdgePlan(asmcore::Hardware& hw, const EdgePlan& plan, std::vector<std::string>& messages, std::string& error) {
    asmcore::Hardware out = hw;
    std::vector<std::string> msg;
    bool any = false;
    for (const EdgePlan::Device& d : plan.devices) any |= d.include;
    if (!any) {
        error = "nothing to add";
        return false;
    }
    out.connections.push_back(plan.connection);
    msg.push_back("connection " + plan.connection.name + " (" + plan.connection.type + ", " + std::to_string(plan.connection.speed) + " kHz)");
    for (const EdgePlan::Device& d : plan.devices) {
        if (!d.include) continue;
        if (!out.findSensor(d.device.sensor)) {
            for (const asmcore::HwSensor& s : plan.library)
                if (s.name == d.device.sensor) {
                    out.sensors.push_back(s);
                    msg.push_back("sensor definition " + s.name + " (from the library)");
                }
        }
        out.devices.push_back(d.device);
        out.dataSources.push_back(d.source);
        msg.push_back("device " + d.device.name + " (" + d.device.sensor + ", DeviceMap " + std::to_string(d.device.index) + ", real address " +
                      hex2(d.realAddr) + (d.note.empty() ? std::string() : "; " + d.note) + ") = live " + plan.connection.name);
    }
    for (const asmcore::HwProblem& p : asmcore::validateHardware(out))
        if (p.error) {
            error = p.where.empty() ? p.message : p.where + ": " + p.message;
            return false;
        }
    hw = out;
    messages = msg;
    return true;
}

}  // namespace acide
