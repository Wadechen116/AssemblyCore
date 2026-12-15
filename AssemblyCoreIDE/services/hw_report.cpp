// The adapter diagnostic report: see hw_report.h.
#include "hw_report.h"

#include <cstdio>
#include <ctime>
#include <sstream>

namespace acide {

namespace {
std::string hx(int v) {
    char b[8];
    std::snprintf(b, sizeof b, "0x%02X", v & 0xFF);
    return b;
}
std::string bx(int v) {
    char b[4];
    std::snprintf(b, sizeof b, "%02X", v & 0xFF);
    return b;
}
}  // namespace

std::string hwReportNow() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char b[32];
    std::strftime(b, sizeof b, "%Y-%m-%d %H:%M:%S", &tm);
    return b;
}

std::vector<std::string> formatScanLines(const HwReport::Scan& s) {
    std::vector<std::string> v;
    std::string head = "scan of " + (s.adapter.label.empty() ? s.adapter.id.type : s.adapter.label);
    if (!s.adapter.id.serial.empty()) head += " (serial " + s.adapter.id.serial + ")";
    if (s.khz > 0) head += " at " + std::to_string(s.khz) + " kHz";
    if (!s.when.empty()) head += ", " + s.when;
    if (!s.adapter.reportsNack) head += " -- this adapter cannot see a NACK: found by what the registers read";
    v.push_back(head);
    if (!s.error.empty()) {
        v.push_back("  failed: " + s.error);
        return v;
    }
    if (s.hits.empty()) v.push_back("  no address answered");
    for (const ScanHit& h : s.hits) {
        std::string l = "  " + hx(h.addr) + (h.byAck ? "  ack " : "  read");
        std::string bytes;
        for (size_t i = 0; i < h.bytes.size(); i++) bytes += (i ? " " : "") + bx((int)i) + "=" + bx(h.bytes[i]);
        l += "  " + (bytes.empty() ? std::string("-") : bytes);
        if (h.matches.empty()) l += "  (identity not known)";
        else {
            l += " ";
            for (const std::string& m : h.matches) l += " " + m;
        }
        v.push_back(l);
    }
    return v;
}

std::string formatHwReport(const HwReport& r) {
    std::ostringstream o;
    o << "USB-I2C adapter report\n";
    o << "program: " << r.program << "\n";
    o << "platform: " << r.platform << "\n";
    o << "time: " << hwReportNow() << "\n";
    o << "AutoDetectDevice library: " << (r.libraryLinked ? "linked" : "not in this build") << "\n";
    if (!r.ch341Driver.empty()) o << "CH341 driver: " << r.ch341Driver << "\n";
    o << "plug-in watching: " << (r.hotplug.empty() ? std::string("on") : "off -- " + r.hotplug) << "\n";
    o << "connection types: ";
    for (size_t i = 0; i < r.types.size(); i++) o << (i ? " " : "") << r.types[i];
    o << "\n\n[adapters] " << r.adapters.size() << "\n";
    for (const adapters::AdapterStatus& a : r.adapters) {
        o << "  " << (a.info.label.empty() ? a.info.id.type : a.info.label) << "  type=" << a.info.id.type << " index=" << a.info.id.index
          << " serial=" << (a.info.id.serial.empty() ? std::string("-") : a.info.id.serial) << " state=" << adapters::adapterStateName(a.state);
        if (!a.holders.empty()) o << " (" << a.holders << ")";
        if (!a.info.reportsNack) o << " no-nack";
        if (!a.info.description.empty()) o << "  \"" << a.info.description << "\"";
        o << "\n";
    }
    if (!r.problems.empty()) {
        o << "\n[types that cannot be listed] " << r.problems.size() << "\n";
        for (const auto& p : r.problems) o << "  " << p.first << ": " << p.second << "\n";
    }
    o << "\n[settings]\n";
    if (r.settings.empty()) o << "  (none)\n";
    for (const auto& s : r.settings) o << "  " << s.first << " = " << s.second << "\n";
    o << "\n[project] " << (r.project.empty() ? std::string("(none)") : r.project) << "\n";
    for (const HwReport::Connection& c : r.connections) {
        o << "  connection " << c.name << "  type=" << c.type << " adapter=";
        if (!c.pick.serial.empty()) o << "serial " << c.pick.serial;
        else o << "index " << c.pick.index;
        o << (c.found ? "  plugged in" : "  not plugged in") << "\n";
    }
    if (!r.scans.empty()) {
        o << "\n[scans] " << r.scans.size() << "\n";
        for (const HwReport::Scan& s : r.scans)
            for (const std::string& l : formatScanLines(s)) o << "  " << l << "\n";
    }
    return o.str();
}

}  // namespace acide
