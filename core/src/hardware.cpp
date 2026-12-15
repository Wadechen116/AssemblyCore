// Hardware description: file format, generators, importer, validation. See include/asmcore/hardware.h.
#include "asmcore/hardware.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <sstream>

#include "asmcore/asmcore.h"
#include "asmcore/sim.h"
#include "sim/ini.h"
#include "sim/virtual_device.h"
#include "util.h"

namespace asmcore {

namespace {

bool parseNum(const std::string& text, long long& out) {
    std::string s = trim(text);
    if (s.empty()) return false;
    bool neg = false;
    size_t i = 0;
    if (s[0] == '-') { neg = true; i = 1; }
    int base = 10;
    if (s.size() > i + 2 && s[i] == '0' && (s[i + 1] == 'x' || s[i + 1] == 'X')) { base = 16; i += 2; }
    else if (s.size() > i + 2 && s[i] == '0' && (s[i + 1] == 'b' || s[i + 1] == 'B')) { base = 2; i += 2; }
    if (i >= s.size()) return false;
    long long v = 0;
    for (; i < s.size(); i++) {
        int d;
        char c = s[i];
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
        else return false;
        if (d >= base) return false;
        v = v * base + d;
        if (v > (1LL << 40)) return false;
    }
    out = neg ? -v : v;
    return true;
}

std::string hex(long long v, int digits) {
    char b[32];
    std::snprintf(b, sizeof b, "0x%0*llX", digits, (unsigned long long)v);
    return b;
}

bool identOk(const std::string& s) {
    if (s.empty() || !(std::isalpha((unsigned char)s[0]) || s[0] == '_')) return false;
    for (char c : s) if (!(std::isalnum((unsigned char)c) || c == '_')) return false;
    return true;
}

const char* const kRoles[] = {"timer_start", "timer_clear", "poll_arm", "poll_clear"};
bool roleOk(const std::string& r) { for (const char* x : kRoles) if (r == x) return true; return false; }

const char* const kEnvKinds[] = {"sim", "timing", "latency", "bus", "signal", "condition", "inject"};
bool envKind(const std::string& k) { for (const char* x : kEnvKinds) if (k == x) return true; return false; }

// "; text" at the end of a line -> the text; the line without it
std::string splitComment(const std::string& line, std::string& comment) {
    size_t at = line.find(';');
    if (at == std::string::npos) { comment.clear(); return line; }
    comment = trim(line.substr(at + 1));
    return line.substr(0, at);
}

std::string withNote(const std::string& line, const std::string& description) {
    return description.empty() ? line : line + "    ; " + description;
}

}  // namespace

HwCsr* Hardware::findCsr(const std::string& n) { for (auto& c : csrs) if (c.name == n) return &c; return nullptr; }
const HwCsr* Hardware::findCsr(const std::string& n) const { for (auto& c : csrs) if (c.name == n) return &c; return nullptr; }
HwDevice* Hardware::findDevice(const std::string& n) { for (auto& d : devices) if (d.name == n) return &d; return nullptr; }
HwService* Hardware::findService(const std::string& n) { for (auto& s : services) if (s.name == n) return &s; return nullptr; }
HwSensor* Hardware::findSensor(const std::string& n) { for (auto& s : sensors) if (s.name == n) return &s; return nullptr; }
const HwSensor* Hardware::findSensor(const std::string& n) const { for (auto& s : sensors) if (s.name == n) return &s; return nullptr; }
const HwSensorField* HwSensor::findField(const std::string& n) const { for (auto& f : fields) if (f.name == n) return &f; return nullptr; }

namespace {
// the virtual-module keys a sensor may carry as defaults besides its fields and generators
bool sensorKeyOk(const std::string& head) {
    static const char* const k[] = {"measure", "init", "readonly", "w1c", "default", "autoinc", "seed"};
    for (const char* x : k) if (head == x) return true;
    return false;
}
std::string fieldSpec(const HwSensorField& f, const std::string& unitFallback) {
    std::string r = hex(f.reg, f.reg > 0xFF ? 4 : 2) + " " + f.format;
    if (!f.scale.empty()) r += " scale=" + f.scale;
    if (!f.offset.empty()) r += " offset=" + f.offset;
    const std::string u = f.unit.empty() ? unitFallback : f.unit;
    if (!u.empty()) r += " unit=" + u;
    return r;
}
// "init 0x75" and "init 117" name the same register: compare keys with their address as a number
std::string keyId(const std::string& key) {
    const std::string k = lower(trim(key));
    const size_t sp = k.find(' ');
    long long v = 0;
    if (sp != std::string::npos && parseNum(k.substr(sp + 1), v)) return k.substr(0, sp) + " " + std::to_string(v);
    return k;
}
// every key a sensor gives a virtual device: identity register, other keys, fields, generators
std::vector<std::pair<std::string, std::string>> sensorKeys(const HwSensor& s) {
    std::vector<std::pair<std::string, std::string>> kv;
    if (s.idReg >= 0 && s.idValue >= 0) kv.push_back({"init " + hex(s.idReg, s.idReg > 0xFF ? 4 : 2), hex(s.idValue, 2)});
    for (auto& p : s.keys) kv.push_back(p);
    for (auto& f : s.fields) kv.push_back({"field " + f.name, fieldSpec(f, s.unit)});
    for (auto& f : s.fields) if (!f.gen.empty()) kv.push_back({"gen " + f.name, f.gen});
    return kv;
}
}  // namespace

std::string sensorFieldSpec(const HwSensor& s, const HwSensorField& f) { return fieldSpec(f, s.unit); }

std::vector<std::pair<std::string, std::string>> deviceSimKeys(const Hardware& hw, const HwDevice& d) {
    if (d.kind != "virtual" || d.sensor.empty()) return d.keys;
    const HwSensor* s = hw.findSensor(d.sensor);
    if (!s) return d.keys;
    std::set<std::string> own;
    for (auto& kv : d.keys) own.insert(keyId(kv.first));
    std::vector<std::pair<std::string, std::string>> out;
    for (auto& kv : sensorKeys(*s)) if (!own.count(keyId(kv.first))) out.push_back(kv);
    for (auto& kv : d.keys) out.push_back(kv);
    return out;
}

std::vector<std::pair<std::string, int>> sensorRegisterNames(const std::string& prefix, const HwSensor& s) {
    std::vector<std::pair<std::string, int>> r;
    const std::string p = upper(prefix);
    for (auto& f : s.fields) r.push_back({p + "_" + upper(f.name), f.reg});
    if (s.idReg >= 0) r.push_back({p + "_ID", s.idReg});
    return r;
}

std::string generateSensorInc(const HwSensor& s, const std::string& sourceName) {
    std::ostringstream o;
    o << "; Register names of the sensor " << s.name << (sourceName.empty() ? "" : " (from " + sourceName + ")") << " -- generated by the AssemblyCore Hardware Designer.\n";
    if (!s.type.empty() || !s.description.empty()) o << "; " << s.type << (s.type.empty() || s.description.empty() ? "" : ": ") << s.description << "\n";
    o << "\n";
    if (s.addr >= 0) o << ".equ " << upper(s.name) << "_ADDR = " << hex(s.addr, 2) << "    ; default 7-bit I2C address\n";
    for (auto& n : sensorRegisterNames(s.name, s)) {
        std::string note;
        for (auto& f : s.fields) if (upper(s.name) + "_" + upper(f.name) == n.first) note = f.format + (f.unit.empty() && s.unit.empty() ? "" : ", " + (f.unit.empty() ? s.unit : f.unit));
        if (note.empty() && s.idReg >= 0 && n.second == s.idReg && s.idValue >= 0) note = "identity register, reads " + hex(s.idValue, 2);
        o << withNote(".equ " + n.first + " = " + hex(n.second, n.second > 0xFF ? 4 : 2), note) << "\n";
    }
    return o.str();
}

// ---- parse ---------------------------------------------------------------------------------------------------------------------------
bool parseHardware(const std::string& text, Hardware& out, std::vector<std::string>& errors) {
    out = Hardware();
    std::vector<std::string> perr;
    std::vector<sim::IniSection> secs = sim::parseIni(text, perr);
    bool ok = perr.empty();
    for (auto& e : perr) errors.push_back(e);
    auto err = [&](const sim::IniSection& s, const std::string& m) {
        errors.push_back("line " + std::to_string(s.line) + " [" + s.kind + (s.name.empty() ? "" : " " + s.name) + "]: " + m);
        ok = false;
    };
    for (const sim::IniSection& s : secs) {
        if (s.kind == "hardware") {
            for (auto& kv : s.kv) {
                if (kv.first == "name") out.name = kv.second;
                else if (kv.first == "description") out.description = kv.second;
                else if (kv.first == "include_file") out.includeFile = kv.second;
                else if (kv.first == "env_file") out.envFile = kv.second;
                else err(s, "unknown key '" + kv.first + "'");
            }
        } else if (s.kind == "equ") {
            HwEqu e;
            e.name = s.name;
            for (auto& kv : s.kv) {
                if (kv.first == "value") e.value = kv.second;
                else if (kv.first == "description") e.description = kv.second;
                else err(s, "unknown key '" + kv.first + "'");
            }
            out.equs.push_back(e);
        } else if (s.kind == "const") {
            HwConst c;
            c.name = s.name;
            for (auto& kv : s.kv) {
                long long v = 0;
                if (kv.first == "width") { if (!parseNum(kv.second, v) || (v != 1 && v != 2)) err(s, "width must be 1 or 2"); else c.width = (int)v; }
                else if (kv.first == "values") for (const std::string& x : splitTop(kv.second)) c.values.push_back(trim(x));
                else if (kv.first == "description") c.description = kv.second;
                else err(s, "unknown key '" + kv.first + "'");
            }
            out.consts.push_back(c);
        } else if (s.kind == "csr") {
            HwCsr c;
            c.name = s.name;
            for (auto& kv : s.kv) {
                long long v = 0;
                const std::string& k = kv.first;
                if (k == "addr") { if (!parseNum(kv.second, v)) err(s, "addr must be a number"); else c.addr = (int)v; }
                else if (k == "kind") c.kind = lower(kv.second);
                else if (k == "reset") { if (!parseNum(kv.second, v)) err(s, "reset must be a number"); else c.reset = (int)v; }
                else if (k == "bind") c.bind = kv.second;
                else if (k == "bytes") { if (!parseNum(kv.second, v)) err(s, "bytes must be a number"); else c.bytes = (int)v; }
                else if (k == "const") { if (!parseNum(kv.second, v)) err(s, "const must be a number"); else c.constVal = v; }
                else if (k == "description") c.description = kv.second;
                else if (k == "simulated") c.simulated = lower(kv.second) != "false";
                else if (k.size() == 4 && k.compare(0, 3, "bit") == 0 && k[3] >= '0' && k[3] <= '7') c.bit[k[3] - '0'] = kv.second;
                else if (k.size() == 5 && k.compare(0, 4, "role") == 0 && k[4] >= '0' && k[4] <= '7') c.role[k[4] - '0'] = lower(kv.second);
                else err(s, "unknown key '" + k + "'");
            }
            out.csrs.push_back(c);
        } else if (s.kind == "device") {
            HwDevice d;
            d.name = s.name;
            for (auto& kv : s.kv) {
                long long v = 0;
                const std::string& k = kv.first;
                if (k == "addr") { if (!parseNum(kv.second, v)) err(s, "addr must be a number"); else d.addr = (int)v; }
                else if (k == "index") { if (!parseNum(kv.second, v)) err(s, "index must be a number"); else d.index = (int)v; }
                else if (k == "symbol") d.symbol = kv.second;
                else if (k == "kind") d.kind = lower(kv.second);
                else if (k == "simulated") d.simulated = lower(kv.second) != "false";
                else if (k == "description") d.description = kv.second;
                else if (k == "sensor") d.sensor = kv.second;
                else d.keys.push_back(kv);
            }
            out.devices.push_back(d);
        } else if (s.kind == "sensor") {
            HwSensor sn;
            sn.name = s.name;
            std::vector<std::pair<std::string, std::string>> gens;
            for (auto& kv : s.kv) {
                long long v = 0;
                const std::string& k = kv.first;
                const std::string head = k.substr(0, k.find(' '));
                const std::string arg = k.find(' ') == std::string::npos ? "" : trim(k.substr(k.find(' ') + 1));
                if (k == "type") sn.type = kv.second;
                else if (k == "unit") sn.unit = kv.second;
                else if (k == "description") sn.description = kv.second;
                else if (k == "addr") { if (!parseNum(kv.second, v)) err(s, "addr must be a number"); else sn.addr = (int)v; }
                else if (k == "id") {
                    const size_t c = kv.second.find(':');
                    long long r = 0;
                    if (c == std::string::npos || !parseNum(kv.second.substr(0, c), r) || !parseNum(kv.second.substr(c + 1), v)) err(s, "id = <register>:<value>, e.g. 0x75:0x68");
                    else { sn.idReg = (int)r; sn.idValue = (int)v; }
                } else if (head == "field") {
                    HwSensorField f;
                    f.name = arg;
                    std::istringstream in(kv.second);
                    std::string reg, tok;
                    in >> reg >> f.format;
                    if (arg.empty() || !parseNum(reg, v) || f.format.empty()) { err(s, "field NAME = <register> <format> [scale=] [offset=] [unit=]"); continue; }
                    f.reg = (int)v;
                    f.format = lower(f.format);
                    bool good = true;
                    while (in >> tok) {
                        const size_t e = tok.find('=');
                        const std::string o = e == std::string::npos ? "" : lower(tok.substr(0, e)), val = e == std::string::npos ? "" : tok.substr(e + 1);
                        if (o == "scale") f.scale = val;
                        else if (o == "offset") f.offset = val;
                        else if (o == "unit") f.unit = val;
                        else { err(s, "field " + arg + ": unknown option '" + tok + "' (scale= offset= unit=)"); good = false; }
                    }
                    if (good) sn.fields.push_back(f);
                } else if (head == "gen") gens.push_back({arg, kv.second});
                else if (sensorKeyOk(head)) sn.keys.push_back(kv);
                else err(s, "unknown key '" + k + "'");
            }
            for (auto& g : gens) {
                bool found = false;
                for (auto& f : sn.fields) if (f.name == g.first) { f.gen = g.second; found = true; }
                if (!found) err(s, "gen " + g.first + ": there is no field " + g.first);
            }
            out.sensors.push_back(sn);
        } else if (s.kind == "service") {
            HwService sv;
            sv.name = s.name;
            for (auto& kv : s.kv) {
                long long v = 0;
                const std::string& k = kv.first;
                if (k == "id") { if (!parseNum(kv.second, v)) err(s, "id must be a number"); else sv.id = (int)v; }
                else if (k == "len") { if (!parseNum(kv.second, v)) err(s, "len must be a number"); else sv.len = (int)v; }
                else if (k == "wire") {
                    std::string w = lower(kv.second);
                    if (w == "big") sv.wire = 'B';
                    else if (w == "little") sv.wire = 'L';
                    else err(s, "wire must be big or little");
                } else if (k == "description") sv.description = kv.second;
                else err(s, "unknown key '" + k + "'");
            }
            out.services.push_back(sv);
        } else if (s.kind == "connection") {
            HwConnection c;
            c.name = s.name;
            for (auto& kv : s.kv) {
                long long v = 0;
                if (kv.first == "type") c.type = lower(kv.second);
                else if (kv.first == "speed") { if (!parseNum(kv.second, v)) err(s, "speed must be a number (kHz)"); else c.speed = (int)v; }
                else if (kv.first == "description") c.description = kv.second;
                else err(s, "unknown key '" + kv.first + "'");
            }
            out.connections.push_back(c);
        } else if (s.kind == "datasource") {
            for (auto& kv : s.kv) {
                HwDataSource d;
                d.device = kv.first;
                std::istringstream in(kv.second);
                std::string tok, what;
                in >> d.source;
                d.source = lower(d.source);
                in >> std::ws;
                if (in.peek() == '"') {                              // a quoted file name (spaces)
                    in.get();
                    std::getline(in, what, '"');
                } else in >> what;
                if (d.source == "replay") d.file = what;
                else d.connection = what;
                bool good = !d.source.empty() && !what.empty();
                while (good && in >> tok) {
                    long long v = 0;
                    if (d.source != "replay" && lower(tok.substr(0, 5)) == "addr=" && parseNum(tok.substr(5), v)) d.addr = (int)v;
                    else if (lower(tok.substr(0, 12)) == "on_mismatch=") d.onMismatch = lower(tok.substr(12));
                    else good = false;
                }
                if (!good) err(s, kv.first + ": DEVICE = live CONNECTION [addr=0x68] [on_mismatch=stop|virtual|live], or DEVICE = replay FILE [on_mismatch=stop|virtual]");
                else out.dataSources.push_back(d);
            }
        } else if (s.kind == "raw_inc") {
            for (auto& kv : s.kv) {
                if (kv.first == "line") out.rawInc.push_back(kv.second);
                else err(s, "unknown key '" + kv.first + "'");
            }
        } else if (envKind(s.kind)) {
            HwSection h;
            h.kind = s.kind;
            h.name = s.name;
            h.kv = s.kv;
            out.env.push_back(h);
        } else {
            err(s, "unknown section kind");
        }
    }
    return ok;
}

// ---- serialize -----------------------------------------------------------------------------------------------------------------------
namespace {

void writeSection(std::ostringstream& o, const std::string& head, const std::vector<std::pair<std::string, std::string>>& kv) {
    o << "\n[" << head << "]\n";
    for (auto& p : kv) o << p.first << " = " << p.second << "\n";
}

std::vector<std::pair<std::string, std::string>> csrKeys(const HwCsr& c, bool forEnv) {
    std::vector<std::pair<std::string, std::string>> kv;
    if (!c.description.empty() && !forEnv) kv.push_back({"description", c.description});
    if (c.addr >= 0) kv.push_back({"addr", hex(c.addr, 3)});
    if (!c.simulated && !forEnv) kv.push_back({"simulated", "false"});
    kv.push_back({"kind", c.kind});
    if (c.kind == "ram" && c.reset != 0) kv.push_back({"reset", std::to_string(c.reset)});
    if (c.kind == "value") {
        kv.push_back({"bind", c.bind});
        if (c.bytes != 1) kv.push_back({"bytes", std::to_string(c.bytes)});
    }
    if (c.kind == "const") kv.push_back({"const", hex(c.constVal, 2)});
    for (int b = 0; b < 8; b++) if (!c.bit[b].empty()) kv.push_back({"bit" + std::to_string(b), c.bit[b]});
    if (!forEnv) for (int b = 0; b < 8; b++) if (!c.role[b].empty()) kv.push_back({"role" + std::to_string(b), c.role[b]});
    return kv;
}

}  // namespace

std::string serializeHardware(const Hardware& hw) {
    std::ostringstream o;
    o << "; AssemblyCore hardware description. Edited with the Hardware Designer (or by hand); `asmhw` generates the .inc and the environment file from it.\n";
    std::vector<std::pair<std::string, std::string>> head;
    if (!hw.name.empty()) head.push_back({"name", hw.name});
    if (!hw.description.empty()) head.push_back({"description", hw.description});
    if (!hw.includeFile.empty()) head.push_back({"include_file", hw.includeFile});
    if (!hw.envFile.empty()) head.push_back({"env_file", hw.envFile});
    writeSection(o, "hardware", head);
    for (const HwEqu& e : hw.equs) {
        std::vector<std::pair<std::string, std::string>> kv{{"value", e.value}};
        if (!e.description.empty()) kv.push_back({"description", e.description});
        writeSection(o, "equ " + e.name, kv);
    }
    for (const HwConst& c : hw.consts) {
        std::string vals;
        for (size_t i = 0; i < c.values.size(); i++) vals += (i ? ", " : "") + c.values[i];
        std::vector<std::pair<std::string, std::string>> kv{{"width", std::to_string(c.width)}, {"values", vals}};
        if (!c.description.empty()) kv.push_back({"description", c.description});
        writeSection(o, "const " + c.name, kv);
    }
    for (const HwCsr& c : hw.csrs) writeSection(o, "csr " + c.name, csrKeys(c, false));
    for (const HwDevice& d : hw.devices) {
        std::vector<std::pair<std::string, std::string>> kv;
        if (!d.description.empty()) kv.push_back({"description", d.description});
        kv.push_back({"addr", hex(d.addr, 2)});
        if (d.index >= 0) kv.push_back({"index", std::to_string(d.index)});
        if (!d.symbol.empty()) kv.push_back({"symbol", d.symbol});
        if (d.kind != "scripted") kv.push_back({"kind", d.kind});
        if (!d.simulated) kv.push_back({"simulated", "false"});
        if (!d.sensor.empty()) kv.push_back({"sensor", d.sensor});
        for (auto& p : d.keys) kv.push_back(p);
        writeSection(o, "device " + d.name, kv);
    }
    for (const HwSensor& sn : hw.sensors) {
        std::vector<std::pair<std::string, std::string>> kv;
        if (!sn.description.empty()) kv.push_back({"description", sn.description});
        kv.push_back({"type", sn.type});
        if (!sn.unit.empty()) kv.push_back({"unit", sn.unit});
        if (sn.addr >= 0) kv.push_back({"addr", hex(sn.addr, 2)});
        if (sn.idReg >= 0) kv.push_back({"id", hex(sn.idReg, sn.idReg > 0xFF ? 4 : 2) + ":" + hex(sn.idValue < 0 ? 0 : sn.idValue, 2)});
        for (auto& f : sn.fields) kv.push_back({"field " + f.name, fieldSpec(f, "")});
        for (auto& f : sn.fields) if (!f.gen.empty()) kv.push_back({"gen " + f.name, f.gen});
        for (auto& p : sn.keys) kv.push_back(p);
        writeSection(o, "sensor " + sn.name, kv);
    }
    for (const HwService& s : hw.services) {
        std::vector<std::pair<std::string, std::string>> kv{{"id", std::to_string(s.id)}};
        if (s.len >= 0) kv.push_back({"len", std::to_string(s.len)});
        if (s.wire == 'B') kv.push_back({"wire", "big"});
        if (s.wire == 'L') kv.push_back({"wire", "little"});
        if (!s.description.empty()) kv.push_back({"description", s.description});
        writeSection(o, "service " + s.name, kv);
    }
    for (const HwSection& s : hw.env) writeSection(o, s.kind + (s.name.empty() ? "" : " " + s.name), s.kv);
    for (const HwConnection& c : hw.connections) {
        std::vector<std::pair<std::string, std::string>> kv;
        if (!c.description.empty()) kv.push_back({"description", c.description});
        kv.push_back({"type", c.type});
        kv.push_back({"speed", std::to_string(c.speed)});
        writeSection(o, "connection " + c.name, kv);
    }
    if (!hw.dataSources.empty()) {
        std::vector<std::pair<std::string, std::string>> kv;
        for (const HwDataSource& d : hw.dataSources) {
            std::string v = d.source + " ";
            if (d.source == "replay") v += d.file.find(' ') != std::string::npos ? "\"" + d.file + "\"" : d.file;
            else v += d.connection + (d.addr >= 0 ? " addr=" + hex(d.addr, 2) : std::string());
            if (!d.onMismatch.empty()) v += " on_mismatch=" + d.onMismatch;
            kv.push_back({d.device, v});
        }
        writeSection(o, "datasource", kv);
    }
    if (!hw.rawInc.empty()) {
        std::vector<std::pair<std::string, std::string>> kv;
        for (auto& l : hw.rawInc) kv.push_back({"line", l});
        writeSection(o, "raw_inc", kv);
    }
    return o.str();
}

namespace {
std::string pathStem(const std::string& path) {              // directory part (with the separator) and file name without extension
    size_t slash = path.find_last_of("/\\");
    std::string file = slash == std::string::npos ? path : path.substr(slash + 1);
    size_t dot = file.rfind('.');
    return (slash == std::string::npos ? "" : path.substr(0, slash + 1)) + (dot == std::string::npos ? file : file.substr(0, dot));
}
std::string joinRel(const std::string& achwPath, const std::string& rel) {
    if (rel.empty()) return rel;
    const bool absolute = rel[0] == '/' || rel[0] == '\\' || (rel.size() > 1 && rel[1] == ':');
    if (absolute) return rel;
    size_t slash = achwPath.find_last_of("/\\");
    return (slash == std::string::npos ? "" : achwPath.substr(0, slash + 1)) + rel;
}
}  // namespace

std::string hardwareIncludePath(const std::string& achwPath, const Hardware& hw) { return hw.includeFile.empty() ? pathStem(achwPath) + ".gen.inc" : joinRel(achwPath, hw.includeFile); }
std::string hardwareEnvPath(const std::string& achwPath, const Hardware& hw) { return hw.envFile.empty() ? pathStem(achwPath) + ".gen.env.cfg" : joinRel(achwPath, hw.envFile); }

// ---- generators ----------------------------------------------------------------------------------------------------------------------
std::string generateInc(const Hardware& hw, const std::string& sourceName) {
    std::ostringstream o;
    o << "; Generated by the AssemblyCore Hardware Designer" << (sourceName.empty() ? "" : " from " + sourceName) << " -- do not edit; change the description and generate again.\n";
    if (!hw.name.empty()) o << "; Hardware: " << hw.name << "\n";
    if (!hw.equs.empty()) o << "\n";
    for (const HwEqu& e : hw.equs) o << withNote(".equ " + e.name + " = " + e.value, e.description) << "\n";
    if (!hw.consts.empty()) o << "\n";
    for (const HwConst& c : hw.consts) {
        std::string vals;
        for (size_t i = 0; i < c.values.size(); i++) vals += (i ? ", " : "") + c.values[i];
        o << withNote(".const " + c.name + (c.width == 2 ? " dw " : " db ") + vals, c.description) << "\n";
    }
    if (!hw.csrs.empty()) o << "\n";
    for (const HwCsr& c : hw.csrs) o << withNote(".csr " + c.name + " = " + hex(c.addr < 0 ? 0 : c.addr, 3), c.description) << "\n";
    bool anyRole = false;
    for (const HwCsr& c : hw.csrs) for (int b = 0; b < 8; b++) if (!c.role[b].empty()) {
        if (!anyRole) o << "\n; which CSR bits start / clear the timer and arm / clear the poll evaluator (lets the assembler check the flows)\n";
        anyRole = true;
        o << ".csrbit " << c.name << "[" << b << "] = " << c.role[b] << "\n";
    }
    if (!hw.services.empty()) o << "\n";
    for (const HwService& s : hw.services) {
        std::string line = ".service " + s.name + " = " + std::to_string(s.id);
        if (s.len >= 0) line += ", len=" + std::to_string(s.len);
        if (s.wire == 'B') line += ", big";
        if (s.wire == 'L') line += ", little";
        o << withNote(line, s.description) << "\n";
    }
    std::vector<const HwDevice*> mapped;
    for (const HwDevice& d : hw.devices) if (d.index >= 0) mapped.push_back(&d);
    std::sort(mapped.begin(), mapped.end(), [](const HwDevice* a, const HwDevice* b) { return a->index < b->index; });
    if (!mapped.empty()) o << "\n; DeviceMap: the physical endpoints EXEC_XFER dev=... selects\n";
    for (const HwDevice* d : mapped) {
        const std::string sym = d->symbol.empty() ? "DEV_" + upper(d->name) : d->symbol;
        o << withNote(".devmap " + std::to_string(d->index) + ", I2C, " + hex(d->addr, 2) + ", " + sym, d->description) << "\n";
    }
    bool anySensor = false;
    for (const HwDevice& d : hw.devices) {
        const HwSensor* sn = d.sensor.empty() ? nullptr : hw.findSensor(d.sensor);
        if (!sn) continue;
        if (!anySensor) o << "\n; sensor registers: DEVICE_FIELD = register (from the [sensor] definitions)\n";
        anySensor = true;
        for (auto& n : sensorRegisterNames(d.name, *sn))
            o << withNote(".equ " + n.first + " = " + hex(n.second, n.second > 0xFF ? 4 : 2), d.name + ": " + sn->name) << "\n";
    }
    if (!hw.rawInc.empty()) o << "\n";
    for (const std::string& l : hw.rawInc) o << l << "\n";
    return o.str();
}

std::string generateEnv(const Hardware& hw, const std::string& sourceName) {
    std::ostringstream o;
    o << "; Generated by the AssemblyCore Hardware Designer" << (sourceName.empty() ? "" : " from " + sourceName) << " -- do not edit; change the description and generate again.\n";
    auto emitKind = [&](const char* kind) {
        for (const HwSection& s : hw.env) if (s.kind == kind) writeSection(o, s.kind + (s.name.empty() ? "" : " " + s.name), s.kv);
    };
    for (const char* k : {"sim", "timing", "latency", "bus", "signal"}) emitKind(k);
    for (const HwCsr& c : hw.csrs) {
        if (c.simulated) writeSection(o, "csr " + c.name, csrKeys(c, true));
    }
    for (const HwDevice& d : hw.devices) {
        if (!d.simulated) continue;
        std::vector<std::pair<std::string, std::string>> kv;
        kv.push_back({"addr", hex(d.addr, 2)});
        if (d.kind != "scripted") kv.push_back({"kind", d.kind});
        for (auto& p : deviceSimKeys(hw, d)) kv.push_back(p);
        writeSection(o, "device " + d.name, kv);
    }
    emitKind("condition");
    emitKind("inject");
    return o.str();
}

// ---- import --------------------------------------------------------------------------------------------------------------------------
bool importHardware(const std::string& incText, const std::string& envText, Hardware& out, std::vector<std::string>& errors) {
    out = Hardware();
    bool ok = true;
    struct PendingBit { std::string csr; int bit; std::string role; int line; };
    std::vector<PendingBit> pendingBits;
    {
        std::istringstream in(incText);
        std::string raw;
        int n = 0;
        while (std::getline(in, raw)) {
            n++;
            std::string note;
            std::string line = trim(splitComment(raw, note));
            if (line.empty()) continue;
            auto bad = [&](const std::string& m) { errors.push_back("defs line " + std::to_string(n) + ": " + m); ok = false; };
            std::string low = lower(line);
            auto after = [&](size_t len) { return trim(line.substr(len)); };
            if (low.compare(0, 5, ".equ ") == 0) {
                std::string r = after(5);
                size_t eq = r.find('=');
                std::vector<std::string> a = eq != std::string::npos && r.find(',') == std::string::npos ? std::vector<std::string>{trim(r.substr(0, eq)), trim(r.substr(eq + 1))} : splitTop(r);
                if (a.size() != 2) { out.rawInc.push_back(line); continue; }
                out.equs.push_back({trim(a[0]), trim(a[1]), note});
            } else if (low.compare(0, 5, ".csr ") == 0) {
                std::string r = after(5);
                size_t eq = r.find('=');
                long long v = 0;
                if (eq == std::string::npos || !parseNum(r.substr(eq + 1), v)) { bad(".csr needs NAME = number"); out.rawInc.push_back(line); continue; }
                HwCsr c;
                c.name = trim(r.substr(0, eq));
                c.addr = (int)v;
                c.description = note;
                out.csrs.push_back(c);
            } else if (low.compare(0, 8, ".csrbit ") == 0) {
                std::string r = after(8);
                size_t lb = r.find('['), rb = r.find(']'), eq = r.find('=');
                long long bit = 0;
                if (lb == std::string::npos || rb == std::string::npos || eq == std::string::npos || !parseNum(r.substr(lb + 1, rb - lb - 1), bit) || bit < 0 || bit > 7) { bad(".csrbit CSR[bit] = role"); out.rawInc.push_back(line); continue; }
                pendingBits.push_back({trim(r.substr(0, lb)), (int)bit, lower(trim(r.substr(eq + 1))), n});
            } else if (low.compare(0, 9, ".service ") == 0) {
                std::string r = after(9);
                size_t eq = r.find('=');
                if (eq == std::string::npos) { bad(".service NAME = id"); out.rawInc.push_back(line); continue; }
                std::vector<std::string> a = splitTop(r.substr(eq + 1));
                long long id = 0;
                if (a.empty() || !parseNum(a[0], id)) { bad("the service id must be a number"); out.rawInc.push_back(line); continue; }
                HwService s;
                s.name = trim(r.substr(0, eq));
                s.id = (int)id;
                s.description = note;
                for (size_t k = 1; k < a.size(); k++) {
                    std::string o2 = lower(trim(a[k]));
                    long long len = 0;
                    if (o2 == "big") s.wire = 'B';
                    else if (o2 == "little") s.wire = 'L';
                    else if (o2.compare(0, 4, "len=") == 0 && parseNum(o2.substr(4), len)) s.len = (int)len;
                    else bad("unknown .service option '" + o2 + "'");
                }
                out.services.push_back(s);
            } else if (low.compare(0, 8, ".devmap ") == 0) {
                std::vector<std::string> a = splitTop(after(8));
                long long idx = 0, addr = 0;
                if (a.size() < 3 || !parseNum(a[0], idx) || !parseNum(a[2], addr)) { bad(".devmap index, I2C, addr [, NAME]"); out.rawInc.push_back(line); continue; }
                HwDevice d;
                d.index = (int)idx;
                d.addr = (int)addr;
                d.symbol = a.size() > 3 ? trim(a[3]) : "";
                d.name = d.symbol.empty() ? "dev" + std::to_string(idx) : lower(d.symbol.compare(0, 4, "DEV_") == 0 ? d.symbol.substr(4) : d.symbol);
                d.description = note;
                d.simulated = false;                                   // until an environment [device] with this address says otherwise
                out.devices.push_back(d);
            } else if (low.compare(0, 7, ".const ") == 0) {
                std::string r = after(7);
                size_t sp = r.find_first_of(" \t");
                if (sp == std::string::npos) { out.rawInc.push_back(line); continue; }
                std::string rest = trim(r.substr(sp));
                size_t sp2 = rest.find_first_of(" \t");
                if (sp2 == std::string::npos) { out.rawInc.push_back(line); continue; }
                std::string w = lower(rest.substr(0, sp2));
                if (w != "db" && w != "dw") { out.rawInc.push_back(line); continue; }
                HwConst c;
                c.name = r.substr(0, sp);
                c.width = w == "dw" ? 2 : 1;
                for (const std::string& v : splitTop(rest.substr(sp2))) c.values.push_back(trim(v));
                c.description = note;
                out.consts.push_back(c);
            } else {
                out.rawInc.push_back(line);                            // .include, comments are gone, anything else stays as it is
            }
        }
    }
    for (const PendingBit& p : pendingBits) {
        HwCsr* c = out.findCsr(p.csr);
        if (!c) { errors.push_back("defs line " + std::to_string(p.line) + ": .csrbit names the CSR '" + p.csr + "', which is not defined"); ok = false; continue; }
        c->role[p.bit] = p.role;
    }
    if (!envText.empty()) {
        std::set<std::string> inEnv;
        std::vector<std::string> perr;
        std::vector<sim::IniSection> secs = sim::parseIni(envText, perr);
        for (auto& e : perr) { errors.push_back("environment " + e); ok = false; }
        for (const sim::IniSection& s : secs) {
            if (s.kind == "csr") {
                HwCsr* c = out.findCsr(s.name);
                HwCsr fresh;
                if (!c) { fresh.name = s.name; out.csrs.push_back(fresh); c = &out.csrs.back(); }
                inEnv.insert(s.name);
                for (auto& kv : s.kv) {
                    long long v = 0;
                    const std::string& k = kv.first;
                    if (k == "addr" && parseNum(kv.second, v)) c->addr = (int)v;
                    else if (k == "kind") c->kind = lower(kv.second);
                    else if (k == "reset" && parseNum(kv.second, v)) c->reset = (int)v;
                    else if (k == "bind") c->bind = kv.second;
                    else if (k == "bytes" && parseNum(kv.second, v)) c->bytes = (int)v;
                    else if (k == "const" && parseNum(kv.second, v)) c->constVal = v;
                    else if (k.size() == 4 && k.compare(0, 3, "bit") == 0 && k[3] >= '0' && k[3] <= '7') c->bit[k[3] - '0'] = kv.second;
                    else { errors.push_back("environment line " + std::to_string(s.line) + " [csr " + s.name + "]: cannot keep '" + k + " = " + kv.second + "'"); ok = false; }
                }
            } else if (s.kind == "device") {
                long long v = 0;
                const std::string* a = s.get("addr");
                if (!a || !parseNum(*a, v)) { errors.push_back("environment line " + std::to_string(s.line) + " [device " + s.name + "]: addr is required"); ok = false; continue; }
                HwDevice* d = nullptr;
                for (HwDevice& x : out.devices) if (x.addr == (int)v && !x.simulated) d = &x;           // the DeviceMap entry of the same endpoint
                HwDevice fresh;
                if (!d) { out.devices.push_back(fresh); d = &out.devices.back(); }
                d->name = s.name;
                d->addr = (int)v;
                d->simulated = true;
                for (auto& kv : s.kv) {
                    if (kv.first == "addr") continue;
                    if (kv.first == "kind") { d->kind = lower(kv.second); continue; }
                    d->keys.push_back(kv);
                }
            } else if (envKind(s.kind)) {
                HwSection h;
                h.kind = s.kind;
                h.name = s.name;
                h.kv = s.kv;
                out.env.push_back(h);
            } else {
                errors.push_back("environment line " + std::to_string(s.line) + ": unknown section kind '" + s.kind + "'");
                ok = false;
            }
        }
        // a .csr name for the second byte of a multi-byte value CSR must not become a CSR of its own in the environment
        for (HwCsr& c : out.csrs) {
            if (inEnv.count(c.name)) continue;
            for (const HwCsr& o2 : out.csrs)
                if (&o2 != &c && inEnv.count(o2.name) && o2.kind == "value" && c.addr > o2.addr && c.addr < o2.addr + o2.bytes) c.simulated = false;
        }
    }
    return ok;
}

// ---- validation ----------------------------------------------------------------------------------------------------------------------
std::vector<HwProblem> validateHardware(const Hardware& hw) {
    std::vector<HwProblem> p;
    auto err = [&](const std::string& where, const std::string& m) { p.push_back({true, where, m, 0}); };
    auto warn = [&](const std::string& where, const std::string& m) { p.push_back({false, where, m, 0}); };
    const sim::Extensions ext = sim::Extensions::defaults();

    // names that live in the assembler's one symbol table
    std::map<std::string, std::string> symbols;
    auto symbol = [&](const std::string& name, const std::string& where) {
        if (!identOk(name)) { err(where, "'" + name + "' is not a valid name (letters, digits and _, not starting with a digit)"); return; }
        auto it = symbols.find(name);
        if (it != symbols.end()) err(where, "the name '" + name + "' is already used by " + it->second + ": every CSR, service, constant, DeviceMap name and .equ shares one namespace");
        else symbols[name] = where;
    };
    for (const HwEqu& e : hw.equs) {
        symbol(e.name, "equ " + e.name);
        if (trim(e.value).empty()) err("equ " + e.name, "the value is empty");
    }
    for (const HwConst& c : hw.consts) {
        const std::string w = "const " + c.name;
        symbol(c.name, w);
        if (c.values.empty()) err(w, "give at least one value");
        for (const std::string& v : c.values) {
            long long x = 0;
            if (parseNum(v, x)) {
                const long long lo = c.width == 1 ? -128 : -32768, hi = c.width == 1 ? 255 : 65535;
                if (x < lo || x > hi) err(w, "the value " + v + " does not fit " + (c.width == 1 ? "a byte (-128..255)" : "16 bits (-32768..65535)"));
            } else if (trim(v).empty()) err(w, "an empty value");
        }
    }
    int pool = 0;
    for (const HwConst& c : hw.consts) pool += c.width * (int)c.values.size();
    if (pool > 256) err("", "the constants take " + std::to_string(pool) + " bytes; MAIN_CONST_POOL holds 256");

    // CSRs
    std::map<int, std::string> csrAddr;
    for (const HwCsr& c : hw.csrs) {
        const std::string w = "csr " + c.name;
        symbol(c.name, w);
        if (c.addr < 0 || c.addr > 0xFFF) err(w, "the address must be 0x000..0xFFF (12 bits)");
        static const char* const kinds[] = {"ram", "value", "action", "status", "const"};
        bool kindOk = false;
        for (const char* k : kinds) if (c.kind == k) kindOk = true;
        if (!kindOk) err(w, "kind '" + c.kind + "' is not ram, value, action, status or const");
        const int span = c.kind == "value" ? std::max(1, c.bytes) : 1;
        if (c.addr >= 0 && c.addr <= 0xFFF && c.simulated)
            for (int k = 0; k < span; k++) {
                auto it = csrAddr.find(c.addr + k);
                if (it != csrAddr.end()) err(w, "address " + hex(c.addr + k, 3) + " is already taken by " + it->second);
                else csrAddr[c.addr + k] = w;
            }
        if (c.kind == "ram" && (c.reset < 0 || c.reset > 255)) err(w, "the reset value must fit a byte (0..255)");
        if (c.kind == "value") {
            if (c.bind.empty()) err(w, "a value CSR needs 'bind': the signal it reads and writes (e.g. timer_period)");
            if (c.bytes < 1 || c.bytes > 4) err(w, "bytes must be 1..4");
        }
        if (c.kind == "const" && (c.constVal < 0 || c.constVal > 255)) err(w, "the constant must fit a byte (0..255)");
        for (int b = 0; b < 8; b++) {
            const std::string bw = w + " bit " + std::to_string(b);
            if (!c.bit[b].empty() && c.kind == "action") {
                std::string nm = c.bit[b].substr(0, c.bit[b].find(':'));
                if (nm != "set" && nm != "clr" && !ext.actions().count(nm)) err(bw, "unknown action '" + nm + "'");
            }
            if (!c.bit[b].empty() && c.kind != "action" && c.kind != "status") warn(bw, "a bit meaning is only used by action and status CSRs");
            if (!c.role[b].empty()) {
                if (!roleOk(c.role[b])) err(bw, "role '" + c.role[b] + "' is not timer_start, timer_clear, poll_arm or poll_clear");
                else if (c.kind == "action" && c.bit[b].empty()) warn(bw, "has the role " + c.role[b] + " but no action: the simulator will do nothing when it is written");
                else if (c.kind == "action") {
                    const std::string act = c.bit[b].substr(0, c.bit[b].find(':'));
                    if (act != c.role[b]) warn(bw, "role " + c.role[b] + " but the simulator action is " + act + ": the assembler and the simulator disagree on what this bit does");
                }
            }
        }
    }

    // devices
    std::set<int> i2c;
    std::map<int, std::string> index;
    std::set<std::string> dnames;
    for (const HwDevice& d : hw.devices) {
        const std::string w = "device " + d.name;
        if (!identOk(d.name)) err(w, "'" + d.name + "' is not a valid name");
        if (!dnames.insert(d.name).second) err(w, "two devices are called " + d.name);
        if (d.addr < 0 || d.addr > 0x7F) err(w, "the I2C address must be a 7-bit value (0x00..0x7F)");
        else if (d.simulated && !i2c.insert(d.addr).second) err(w, "I2C address " + hex(d.addr, 2) + " is used by another device");
        if (d.index >= 0) {
            if (d.index > 7) err(w, "the DeviceMap has 8 entries: index 0..7");
            else if (index.count(d.index)) err(w, "DeviceMap entry " + std::to_string(d.index) + " is already used by " + index[d.index]);
            else index[d.index] = w;
            symbol(d.symbol.empty() ? "DEV_" + upper(d.name) : d.symbol, w + " (DeviceMap name)");
        } else {
            warn(w, "is not in the DeviceMap (no index): EXEC_XFER cannot address it");
        }
        if (!ext.devices().count(d.kind)) err(w, "unknown device kind '" + d.kind + "'");
        if (!d.sensor.empty()) {
            if (const HwSensor* sn = hw.findSensor(d.sensor))
                for (auto& n : sensorRegisterNames(d.name, *sn)) symbol(n.first, w + " (register name from the sensor " + sn->name + ")");
            else err(w, "uses the sensor definition '" + d.sensor + "', which does not exist");
        }
        if (d.kind == "scripted")
            for (auto& kv : d.keys) {
                const std::string& k = kv.first;
                const std::string head = k.substr(0, k.find(' '));
                long long v = 0;
                if (head == "reg" || head == "regseq" || head == "block") {
                    if (k.find(' ') == std::string::npos || !parseNum(k.substr(k.find(' ') + 1), v) || v < 0 || v > 0xFFFF) err(w, "'" + k + "': the register address must be a number");
                    std::string vals = kv.second;
                    std::replace(vals.begin(), vals.end(), ' ', ',');                                   // block 0x43 = 0x0A 0x00 ...  uses spaces
                    for (const std::string& x : splitTop(vals))
                        if (!trim(x).empty() && (!parseNum(x, v) || v < 0 || v > 255)) err(w, "'" + k + "': " + trim(x) + " is not a byte value (0..255)");
                } else if (k == "default" || k == "extra_cycles") {
                    if (!parseNum(kv.second, v) || v < 0) err(w, "'" + k + "' must be a number");
                } else if (k == "nack" || k == "write_nack") {
                    const std::string t = lower(kv.second);
                    if (t != "true" && t != "false") err(w, "'" + k + "' must be true or false");
                } else err(w, "unknown device key '" + k + "'");
            }
        else if (d.kind == "virtual") {                  // the device's own parser says what is wrong (the same one the simulator uses)
            sim::DeviceSpec ds;
            ds.name = d.name;
            ds.addr = d.addr;
            for (auto& kv : deviceSimKeys(hw, d)) ds.keys[lower(trim(kv.first))].push_back(trim(kv.second));
            std::string e;
            if (!sim::makeVirtualDevice(ds, e)) err(w, e);
            else for (const std::string& x : sim::virtualDeviceWarnings(ds)) warn(w, x);
        }
    }

    // sensor definitions
    std::set<std::string> snames;
    for (const HwSensor& sn : hw.sensors) {
        const std::string w = "sensor " + sn.name;
        if (!identOk(sn.name)) err(w, "'" + sn.name + "' is not a valid name (letters, digits and _, not starting with a digit)");
        if (!snames.insert(sn.name).second) err(w, "two sensor definitions are called " + sn.name);
        if (trim(sn.type).empty()) err(w, "give the type (e.g. gyroscope, temperature, humidity)");
        if (sn.unit.find_first_of(" \t") != std::string::npos) err(w, "the unit must not contain spaces");
        if (sn.addr != -1 && (sn.addr < 0 || sn.addr > 0x7F)) err(w, "the I2C address must be a 7-bit value (0x00..0x7F)");
        if (sn.idReg != -1 && (sn.idReg < 0 || sn.idReg > 0xFFFF)) err(w, "the identity register must be 0x0000..0xFFFF");
        if (sn.idReg != -1 && (sn.idValue < 0 || sn.idValue > 255)) err(w, "the identity value must be a byte (0..255)");
        if (sn.fields.empty()) warn(w, "has no fields: nothing to read or to show");
        std::set<std::string> fn;
        for (const HwSensorField& f : sn.fields) {
            const std::string fw = w + " field " + f.name;
            if (!identOk(f.name) || f.name != lower(f.name)) err(fw, "a field name is a lower-case name (letters, digits and _)");
            if (!fn.insert(f.name).second) err(fw, "two fields are called " + f.name);
            if (f.unit.find_first_of(" \t") != std::string::npos) err(fw, "the unit must not contain spaces");
            if (f.reg < 0 || f.reg > 0xFFFF) { err(fw, "the register must be 0x0000..0xFFFF"); continue; }
            if (f.reg > 0x3FF) warn(fw, "register " + hex(f.reg, 4) + " is above 0x3FF: EXEC_XFER cannot write it (the write address has 10 bits, docs/EDGE_SENSORS.md NO-2); reading needs the address bytes in ext=[...]");
        }
        {   // the virtual module addresses bytes: a multi-byte field takes several addresses, which nothing else may use
            auto width = [](const std::string& fmt) { return fmt.find("32") != std::string::npos ? 4 : fmt.find("24") != std::string::npos ? 3 : fmt.find("16") != std::string::npos ? 2 : 1; };
            std::map<int, std::string> taken;
            for (const HwSensorField& f : sn.fields)
                for (int b = 0; b < width(f.format) && f.reg >= 0; b++) {
                    auto it = taken.find(f.reg + b);
                    if (it != taken.end() && it->second != f.name) { warn(w + " field " + f.name, "byte " + hex(f.reg + b, 2) + " is also part of the field " + it->second + " (each address holds one byte)"); break; }
                    taken[f.reg + b] = f.name;
                }
            if (sn.idReg >= 0 && taken.count(sn.idReg)) warn(w, "the identity register " + hex(sn.idReg, 2) + " is a byte of the field " + taken[sn.idReg]);
        }
        bool keysOk = true;
        for (auto& kv : sn.keys) {
            const std::string k = lower(trim(kv.first));
            if (!sensorKeyOk(k.substr(0, k.find(' ')))) { err(w, "'" + kv.first + "' is not a key a sensor may carry (measure, init, readonly, w1c, default, autoinc, seed)"); keysOk = false; }
        }
        for (const HwSensorField& f : sn.fields) if (f.reg < 0 || f.reg > 0xFFFF) keysOk = false;
        if (!keysOk) continue;
        sim::DeviceSpec ds;                              // the fields, generators and keys must make a valid virtual device
        ds.name = sn.name;
        ds.addr = sn.addr < 0 ? 0x50 : sn.addr;
        for (auto& kv : sensorKeys(sn)) ds.keys[lower(trim(kv.first))].push_back(trim(kv.second));
        std::string e;
        if (!sim::makeVirtualDevice(ds, e)) err(w, e);
        else for (const std::string& x : sim::virtualDeviceWarnings(ds)) warn(w, x);
    }

    // services
    std::map<int, std::string> ids;
    for (const HwService& s : hw.services) {
        const std::string w = "service " + s.name;
        symbol(s.name, w);
        if (s.id < 1 || s.id > 15) err(w, "the service id must be 1..15 (0 is reserved)");
        else if (ids.count(s.id)) err(w, "service id " + std::to_string(s.id) + " is already used by " + ids[s.id]);
        else ids[s.id] = w;
        if (s.len != -1 && (s.len < 1 || s.len > 32)) err(w, "the payload length must be 1..32 bytes (the result slot holds 32)");
        if (s.len == -1) warn(w, "no payload length declared: the assembler cannot check that Peri publishes and Main consumes the same number of bytes");
        if (s.wire == '?' && s.len >= 2) warn(w, "no byte order declared for a multi-byte payload: the assembler cannot warn about a missing byte swap (W514)");
    }

    // device data sources (docs/EDGE_SENSORS.md 10.3: rules M-4, H-c)
    std::set<std::string> conns;
    for (const HwConnection& c : hw.connections) {
        const std::string w = "connection " + c.name;
        if (!identOk(c.name)) err(w, "'" + c.name + "' is not a valid name (letters, digits and _, not starting with a digit)");
        else if (!conns.insert(c.name).second) err(w, "there is already a connection named " + c.name);
        const HwConnectionType* t = findHwConnectionType(c.type);
        if (!t) {
            std::string names;
            for (const HwConnectionType& x : hwConnectionTypes()) names += (names.empty() ? "" : ", ") + x.name;
            err(w, "type '" + c.type + "' is not supported (" + names + ")");
            continue;
        }
        if (std::find(t->speeds.begin(), t->speeds.end(), c.speed) == t->speeds.end()) {
            std::string list;
            for (size_t i = 0; i < t->speeds.size(); i++)
                list += (i == 0 ? "" : i + 1 == t->speeds.size() ? " or " : ", ") + std::to_string(t->speeds[i]);
            err(w, "a " + t->title + " runs at " + list + " kHz");
        }
        if (!t->reportsNack) warn(w, "a " + t->title + " does not report NACK: a device that is not connected reads 0xFF (docs/EDGE_SENSORS.md R-13)");
    }
    std::set<std::string> sourced;
    std::map<std::string, std::map<int, std::string>> busAddr;          // connection -> real address -> device
    for (const HwDataSource& d : hw.dataSources) {
        const std::string w = "datasource " + d.device;
        const HwDevice* dev = nullptr;
        for (const HwDevice& x : hw.devices) if (x.name == d.device) dev = &x;
        if (!dev) { err(w, "there is no device named " + d.device); continue; }
        if (!dev->simulated) err(w, "device " + d.device + " is not simulated (simulated = false): it has no place in the simulator to answer from");
        if (!sourced.insert(d.device).second) err(w, "device " + d.device + " has two data sources");
        if (d.source == "replay") {
            if (d.file.empty()) err(w, "replay needs the recording: DEVICE = replay FILE");
            if (!d.onMismatch.empty() && d.onMismatch != "stop" && d.onMismatch != "virtual") err(w, "on_mismatch of a replay is stop or virtual");
            continue;
        }
        if (d.source != "live") { err(w, "source '" + d.source + "' is not supported (live, replay)"); continue; }
        if (!d.onMismatch.empty() && d.onMismatch != "stop" && d.onMismatch != "virtual" && d.onMismatch != "live") err(w, "on_mismatch of a live device is stop, virtual or live");
        if (!hw.findConnection(d.connection)) err(w, "there is no connection named " + d.connection);
        const int a = d.addr >= 0 ? d.addr : dev->addr;
        if (a < 0 || a > 0x7F) { err(w, "the address must be a 7-bit address (0x00..0x7F)"); continue; }
        auto& used = busAddr[d.connection];
        if (used.count(a)) err(w, "address " + hex(a, 2) + " on connection " + d.connection + " is already used by " + used[a] + ": two devices at one address on a real bus answer together");
        else used[a] = d.device;
    }
    return p;
}

const std::vector<HwConnectionType>& hwConnectionTypes() {
    // CH341: CH341SetStream selects 20 / 100 / 400 / 750 kHz; it cannot see a NACK (R-13); the WCH driver numbers up to 4 of them.
    // The others are reached through the AutoDetectDevice library (Windows; AssemblyCoreIDE/services/adapters/adm): the speeds are the
    // ones its adapters set exactly (CH347: modes 100 / 400 only; CP2112, MCP2221: up to 400; the FTDI parts and FT260 also 1000).
    static const std::vector<HwConnectionType> types = {
        {"ch341", "CH341", {20, 100, 400, 750}, false, 3},
        {"ch347", "CH347", {100, 400}, true, 7},
        {"ftdi", "FT2232H/FT4232H", {100, 400, 1000}, true, 7},
        {"ft4222", "FT4222", {100, 400, 1000}, true, 7},
        {"cp2112", "CP2112", {100, 400}, true, 7},
        {"mcp2221", "MCP2221", {100, 400}, true, 7},
        {"ft260", "FT260", {100, 400, 1000}, true, 7},
    };
    return types;
}

const HwConnectionType* findHwConnectionType(const std::string& name) {
    for (const HwConnectionType& t : hwConnectionTypes())
        if (t.name == name) return &t;
    return nullptr;
}

const HwConnection* Hardware::findConnection(const std::string& n) const {
    for (const HwConnection& c : connections) if (c.name == n) return &c;
    return nullptr;
}
const HwDataSource* Hardware::findDataSource(const std::string& device) const {
    for (const HwDataSource& d : dataSources) if (d.device == device) return &d;
    return nullptr;
}

// ---- tool-based check ----------------------------------------------------------------------------------------------------------------
std::vector<HwProblem> checkHardwareWithTools(const Hardware& hw) {
    std::vector<HwProblem> p;
    std::vector<Source> src{Source{"hardware.inc", generateInc(hw)}, Source{"probe.asm", ".main\nprobe_loop: JMP probe_loop\n"}};
    Options opt;
    opt.dataflow = DataflowMode::Off;
    Result r = assemble(src, nullptr, opt);
    for (const Diagnostic& d : r.diags) {
        if (d.sev != Diagnostic::Error && d.sev != Diagnostic::Warning) continue;
        HwProblem x;
        x.error = d.sev == Diagnostic::Error;
        x.where = "generated definitions";
        x.message = "the assembler says (" + d.code + ", line " + std::to_string(d.loc.line) + "): " + d.msg;
        p.push_back(x);
    }
    if (!r.ok) return p;
    sim::SimConfig cfg;
    cfg.env = generateEnv(hw);
    sim::Simulator sim(r, cfg);
    for (const std::string& e : sim.configErrors()) {
        HwProblem x;
        x.where = "generated environment";
        x.message = "the simulator says: " + e;
        p.push_back(x);
    }
    return p;
}

}  // namespace asmcore
