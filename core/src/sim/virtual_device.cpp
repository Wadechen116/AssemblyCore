// The built-in "virtual" I2C device (virtual I2C module). See virtual_device.h and docs/SIM.md section 4b.
//
//   [device imu]
//   kind = virtual
//   addr = 0x68
//   default = 0x00                       every register not otherwise described
//   init 0x75 = 0x68                     initial register contents (several bytes: consecutive registers)
//   readonly 0x75 = 0xFF                 bits a write does not change
//   w1c 0x3A = 0x01                      bits a write of 1 clears
//   autoinc = true                       the register pointer moves on after every byte (default true)
//   field gyro_x = 0x43 s16be scale=0.00763 offset=0 unit=dps
//   gen gyro_x = sine center=0 amp=500 period=270000 + noise amp=5
//   seed = 1
//   measure = continuous period=27000 [ready=0x3A:0]
//   measure = on_write 0x2C delay=405000 [ready=0x00:7]
//   fault nack_every = 0 | fault stuck = FIELD after=T | fault jump = FIELD at=T value=V [for=D]
//   extra_cycles = 0
#include "virtual_device.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <map>

#include "../util.h"

namespace asmcore {
namespace sim {

namespace {

const double kPi = 3.14159265358979323846;

bool intOf(const std::string& s, int64_t& v) {
    std::string e;
    return !trim(s).empty() && evalExpr(trim(s), nullptr, v, e);
}
bool realOf(const std::string& s0, double& v) {
    const std::string s = trim(s0);
    if (s.empty()) return false;
    int64_t i = 0;
    if (intOf(s, i)) { v = (double)i; return true; }
    char* end = nullptr;
    v = std::strtod(s.c_str(), &end);
    return end && *end == 0 && std::isfinite(v);
}
std::vector<std::string> words(const std::string& s) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (std::isspace((unsigned char)c)) { if (!cur.empty()) out.push_back(cur), cur.clear(); }
        else cur += c;
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}
// "name=value" words -> map; other words -> `plain`
std::map<std::string, std::string> options(const std::vector<std::string>& w, size_t from, std::vector<std::string>* plain) {
    std::map<std::string, std::string> m;
    for (size_t i = from; i < w.size(); i++) {
        const size_t eq = w[i].find('=');
        if (eq == std::string::npos) { if (plain) plain->push_back(lower(w[i])); }
        else m[lower(w[i].substr(0, eq))] = w[i].substr(eq + 1);
    }
    return m;
}

uint64_t mix(uint64_t x) {                       // splitmix64
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}
double unit(uint64_t seed, uint64_t a, uint64_t b, uint64_t c) {   // [0, 1)
    const uint64_t h = mix(seed ^ mix(a * 0x100000001B3ull ^ mix(b ^ mix(c))));
    return (double)(h >> 11) * (1.0 / 9007199254740992.0);
}

struct Format {
    int bytes = 1;
    bool sign = false, big = true;
    int64_t lo() const { return sign ? -((int64_t)1 << (bytes * 8 - 1)) : 0; }
    int64_t hi() const { return sign ? ((int64_t)1 << (bytes * 8 - 1)) - 1 : (int64_t)(((uint64_t)1 << (bytes * 8)) - 1); }
};
bool formatOf(const std::string& t0, Format& f) {
    const std::string t = lower(t0);
    if (t == "u8" || t == "s8") { f.bytes = 1; f.sign = t[0] == 's'; return true; }
    if (t.size() != 5 || (t[0] != 'u' && t[0] != 's')) return false;
    const std::string w = t.substr(1, 2), e = t.substr(3);
    if ((w != "16" && w != "24" && w != "32") || (e != "be" && e != "le")) return false;
    f.bytes = w == "16" ? 2 : w == "24" ? 3 : 4;
    f.sign = t[0] == 's';
    f.big = e == "be";
    return true;
}

struct Term {
    enum Kind { Fixed, Ramp, Sine, Noise, Random, Table } kind = Fixed;
    double a = 0, b = 0, c = 0, d = 0;           // fixed: a | ramp: from to time (d=1 repeat) | sine: center amp period phase | noise: amp (d=1 normal)
                                                  // random: min max | table: -
    enum Every { Sample, Read, Cycles } every = Sample;
    int64_t everyN = 1;
    bool step = false;                            // table: hold each value until the next point
    std::vector<std::pair<double, double>> points;
};

struct Field {
    std::string name;
    uint32_t addr = 0;
    Format fmt;
    double scale = 1, offset = 0;
    std::string unit;
    std::vector<Term> gen;                        // empty: no generator, the registers are read as they are
    bool stuck = false;
    int64_t stuckAfter = 0;
    struct Jump { int64_t at, len; double value; };
    std::vector<Jump> jumps;
};

// State layout (std::vector<int64_t>, kept in the simulator's snapshots):
enum : size_t { S_PTR, S_XFERS, S_TRIGS, S_TRIG_AT, S_PREV_TS, S_READY_SEEN, S_FIXED };
//   then per field: its read counter (random every=read), then per field: the last value it produced (double bits),
//   then (address, value) pairs of the registers written since reset.

class VirtualDevice : public I2cDevice {
public:
    std::map<uint32_t, uint8_t> initVals, ro, w1c;
    uint8_t dflt = 0;
    bool autoinc = true;
    std::vector<Field> fields;
    uint64_t seed = 1;
    bool triggered = false;                       // measure = on_write
    int64_t period = 1;                           // continuous: one sample every `period` cycles
    uint32_t trigReg = 0;
    int64_t delay = 0;
    bool hasReady = false;
    uint32_t readyReg = 0;
    int readyBit = 0;
    int64_t nackEvery = 0;
    int extra = 0;

    size_t base() const { return S_FIXED + 2 * fields.size(); }

    void init_(std::vector<int64_t>& st) const { if (st.size() < base()) st.assign(base(), 0); }
    void init(std::vector<int64_t>& st) override { st.assign(base(), 0); }

    // the current sample: false when there is none yet (on_write before the first measurement completed)
    bool sample(const std::vector<int64_t>& st, Cycle now, int64_t& ts, int64_t& k) const {
        if (!triggered) { k = (int64_t)now / period; ts = k * period; return true; }
        const int64_t trigs = st[S_TRIGS];
        if (trigs == 0) return false;
        if ((int64_t)now >= st[S_TRIG_AT] + delay) { ts = st[S_TRIG_AT] + delay; k = trigs; return true; }
        if (trigs >= 2 && st[S_PREV_TS] >= 0) { ts = st[S_PREV_TS]; k = trigs - 1; return true; }
        return false;
    }

    double termValue(const Term& t, size_t fi, size_t ti, int64_t ts, int64_t k, int64_t reads) const {
        switch (t.kind) {
            case Term::Fixed: return t.a;
            case Term::Ramp: {
                double f = (double)ts / t.c;
                if (t.d != 0) f -= std::floor(f);
                else f = std::min(1.0, f);
                return t.a + (t.b - t.a) * f;
            }
            case Term::Sine: return t.a + t.b * std::sin(2 * kPi * ((double)ts + t.d) / t.c);
            case Term::Noise: {
                const double u = unit(seed, fi, ti, (uint64_t)k);
                if (t.d == 0) return (2 * u - 1) * t.a;
                const double u2 = unit(seed ^ 0x5DEECE66Dull, fi, ti, (uint64_t)k);
                return t.a * std::sqrt(-2 * std::log(1 - u)) * std::cos(2 * kPi * u2);
            }
            case Term::Random: {
                const int64_t idx = t.every == Term::Read ? reads : t.every == Term::Cycles ? ts / t.everyN : k;
                return t.a + unit(seed, fi, ti + 1000, (uint64_t)idx) * (t.b - t.a);
            }
            case Term::Table: {
                const auto& p = t.points;
                const double x = (double)ts;
                if (x <= p.front().first) return p.front().second;
                if (x >= p.back().first) return p.back().second;
                size_t i = 1;
                while (p[i].first < x) i++;
                if (t.step) return p[i - 1].second;
                const double f = (x - p[i - 1].first) / (p[i].first - p[i - 1].first);
                return p[i - 1].second + (p[i].second - p[i - 1].second) * f;
            }
        }
        return 0;
    }
    double fieldValue(size_t fi, int64_t ts, int64_t k, int64_t reads) const {
        const Field& f = fields[fi];
        for (const Field::Jump& j : f.jumps)
            if (ts >= j.at && (j.len < 0 || ts < j.at + j.len)) return j.value;
        if (f.stuck && ts > f.stuckAfter) { ts = f.stuckAfter; k = f.stuckAfter / std::max<int64_t>(1, triggered ? std::max<int64_t>(1, delay) : period); reads = 0; }
        double v = 0;
        for (size_t ti = 0; ti < f.gen.size(); ti++) v += termValue(f.gen[ti], fi, ti, ts, k, reads);
        return v;
    }
    int64_t raw(size_t fi, double v) const {
        const Field& f = fields[fi];
        const double r = std::round((v - f.offset) / f.scale);
        return (int64_t)std::max((double)f.fmt.lo(), std::min((double)f.fmt.hi(), r));
    }
    uint8_t rawByte(const Field& f, int64_t r, uint32_t a) const {
        const int i = (int)(a - f.addr);
        const int shift = f.fmt.big ? (f.fmt.bytes - 1 - i) * 8 : i * 8;
        return (uint8_t)(((uint64_t)r >> shift) & 0xFF);
    }

    int stored(const std::vector<int64_t>& st, uint32_t a) const {          // index of a written register, -1 if none
        for (size_t i = base(); i + 1 < st.size(); i += 2) if ((uint32_t)st[i] == a) return (int)i;
        return -1;
    }
    uint8_t plain(const std::vector<int64_t>& st, uint32_t a) const {
        const int i = stored(st, a);
        if (i >= 0) return (uint8_t)st[(size_t)i + 1];
        auto it = initVals.find(a);
        return it != initVals.end() ? it->second : dflt;
    }
    bool ready(const std::vector<int64_t>& st, Cycle now) const {
        if (triggered) return st[S_TRIGS] > 0 && (int64_t)now >= st[S_TRIG_AT] + delay;
        return ((int64_t)now / period) + 1 > st[S_READY_SEEN];
    }
    const Field* fieldAt(uint32_t a, size_t* idx) const {
        for (size_t i = 0; i < fields.size(); i++)
            if (!fields[i].gen.empty() && a >= fields[i].addr && a < fields[i].addr + (uint32_t)fields[i].fmt.bytes) { *idx = i; return &fields[i]; }
        return nullptr;
    }
    bool nackNow(std::vector<int64_t>& st) const {
        const int64_t n = ++st[S_XFERS];
        return nackEvery > 0 && n % nackEvery == 0;
    }
    uint32_t wrap(uint32_t a) const { return a & 0xFFFF; }

    std::vector<std::string> touched(const std::vector<int64_t>& st0, bool rd, uint32_t reg, int addrLen, int len, uint32_t* startOut) const {
        std::vector<int64_t> st = st0;
        init_(st);
        std::vector<std::string> out;
        if (!rd && addrLen == 0) { if (startOut) *startOut = reg; return out; }     // a write without an address only sets the pointer
        const uint32_t start = rd ? (addrLen > 0 ? wrap(reg) : (uint32_t)st[S_PTR]) : wrap(reg);
        if (startOut) *startOut = start;
        const int n = rd ? (autoinc ? std::max(1, len) : 1) : 1;
        for (size_t fi = 0; fi < fields.size(); fi++) {
            const Field& f = fields[fi];
            if (!rd && !f.gen.empty()) continue;
            bool hit = false;
            for (int i = 0; i < n && !hit; i++) {
                const uint32_t a = wrap(start + (uint32_t)i);
                hit = a >= f.addr && a < f.addr + (uint32_t)f.fmt.bytes;
            }
            if (hit) out.push_back(f.name);
        }
        return out;
    }

    std::vector<VirtualFieldNow> valuesNow(const std::vector<int64_t>& st0, Cycle now) const {
        std::vector<int64_t> st = st0;
        init_(st);
        static const char* const kTermNames[] = {"fixed", "ramp", "sine", "noise", "random", "table"};
        std::vector<VirtualFieldNow> out;
        int64_t ts = 0, k = 0;
        const bool have = sample(st, now, ts, k);
        for (size_t fi = 0; fi < fields.size(); fi++) {
            const Field& f = fields[fi];
            VirtualFieldNow v;
            v.name = f.name;
            v.unit = f.unit;
            for (size_t ti = 0; ti < f.gen.size(); ti++) v.generator += (ti ? " + " : "") + std::string(kTermNames[f.gen[ti].kind]);
            if (f.gen.empty()) {                                 // the registers as they are, decoded
                v.generator = "registers";
                uint64_t r = 0;
                for (int i = 0; i < f.fmt.bytes; i++) {
                    const uint8_t b = plain(st, wrap(f.addr + (uint32_t)i));
                    const int shift = f.fmt.big ? (f.fmt.bytes - 1 - i) * 8 : i * 8;
                    r |= (uint64_t)b << shift;
                }
                int64_t x = (int64_t)r;
                if (f.fmt.sign && (r >> (f.fmt.bytes * 8 - 1)) & 1) x -= (int64_t)((uint64_t)1 << (f.fmt.bytes * 8));
                v.valid = true;
                v.value = (double)x * f.scale + f.offset;
            } else if (have) {
                v.valid = true;
                v.value = fieldValue(fi, ts, k, st[S_FIXED + fi]);
            }
            out.push_back(v);
        }
        return out;
    }

    I2cReply read(uint32_t reg, int addrLen, int len, std::vector<int64_t>& st, Cycle now) override {
        init_(st);
        I2cReply r;
        r.extraCycles = extra;
        if (nackNow(st)) { r.ack = false; return r; }
        const uint32_t start = addrLen > 0 ? reg : (uint32_t)st[S_PTR];
        int64_t ts = 0, k = 0;
        const bool have = sample(st, now, ts, k);
        std::map<size_t, int64_t> rawOf;                 // a field read in this transaction: one value for all its bytes
        bool readyRead = false;
        for (int i = 0; i < len; i++) {
            const uint32_t a = wrap(autoinc ? start + (uint32_t)i : start);
            uint8_t v = plain(st, a);
            size_t fi = 0;
            if (const Field* f = have ? fieldAt(a, &fi) : nullptr) {
                auto it = rawOf.find(fi);
                if (it == rawOf.end()) {
                    const double val = fieldValue(fi, ts, k, st[S_FIXED + fi]);
                    double bitsD = val;
                    int64_t bits = 0;
                    static_assert(sizeof bits == sizeof bitsD, "double is 64-bit");
                    std::memcpy(&bits, &bitsD, sizeof bits);
                    st[S_FIXED + fields.size() + fi] = bits;
                    it = rawOf.emplace(fi, raw(fi, val)).first;
                }
                v = rawByte(*f, it->second, a);
            }
            if (hasReady && a == readyReg) {
                v = (uint8_t)(ready(st, now) ? (v | (1u << readyBit)) : (v & ~(1u << readyBit)));
                readyRead = true;
            }
            r.data.push_back(v);
        }
        for (auto& kv : rawOf) st[S_FIXED + kv.first]++;
        if (readyRead && !triggered) st[S_READY_SEEN] = ((int64_t)now / period) + 1;
        st[S_PTR] = wrap(autoinc ? start + (uint32_t)len : start);
        return r;
    }

    I2cReply write(uint32_t reg, int addrLen, const std::vector<uint8_t>& data, std::vector<int64_t>& st, Cycle now) override {
        init_(st);
        I2cReply r;
        r.extraCycles = extra;
        if (nackNow(st)) { r.ack = false; return r; }
        const uint8_t d = data.empty() ? 0 : data[0];
        uint32_t target = 0;
        if (addrLen == 0) {                               // the byte after the address is the register pointer
            st[S_PTR] = d;
            target = d;
        } else {
            const uint32_t a = wrap(reg);
            const uint8_t old = plain(st, a);
            const uint8_t keep = ro.count(a) ? ro.at(a) : 0, clr = w1c.count(a) ? w1c.at(a) : 0;
            uint8_t v = (uint8_t)((old & keep) | (d & ~keep));
            v = (uint8_t)((v & ~clr) | (old & clr & ~d & ~keep) | (old & clr & keep));
            const int i = stored(st, a);
            if (i >= 0) st[(size_t)i + 1] = v;
            else { st.push_back(a); st.push_back(v); }
            st[S_PTR] = wrap(autoinc ? a + 1 : a);
            target = a;
        }
        if (triggered && target == trigReg) {
            if (st[S_TRIGS] > 0) {
                const int64_t done = st[S_TRIG_AT] + delay;
                if ((int64_t)now >= done) st[S_PREV_TS] = done;
            } else st[S_PREV_TS] = -1;
            st[S_TRIG_AT] = (int64_t)now;
            st[S_TRIGS]++;
        }
        return r;
    }
};

bool parseTerm(const std::string& text, Term& t, std::string& why) {
    std::vector<std::string> plain;
    const std::vector<std::string> w = words(text);
    if (w.empty()) { why = "empty generator"; return false; }
    const std::string kind = lower(w[0]);
    auto need = [&](const std::map<std::string, std::string>& o, const char* k, double& out, bool required, double dflt) {
        auto it = o.find(k);
        if (it == o.end()) { out = dflt; if (required) why = kind + ": '" + k + "=' is required"; return !required; }
        if (!realOf(it->second, out)) { why = kind + ": '" + k + "=" + it->second + "' is not a number"; return false; }
        return true;
    };
    if (kind == "table") {
        t.kind = Term::Table;
        std::string rest = trim(text.substr(text.find(w[0]) + w[0].size()));
        std::vector<std::string> parts = splitTop(rest);
        if (!parts.empty()) {                                           // a trailing "step" / "linear" after the last point
            std::vector<std::string> lw = words(parts.back());
            if (lw.size() == 2 && (lower(lw[1]) == "step" || lower(lw[1]) == "linear")) { t.step = lower(lw[1]) == "step"; parts.back() = lw[0]; }
        }
        for (const std::string& p0 : parts) {
            const std::string p = trim(p0);
            if (p.empty()) continue;
            const size_t c = p.find(':');
            double x = 0, y = 0;
            if (c == std::string::npos || !realOf(p.substr(0, c), x) || !realOf(p.substr(c + 1), y)) { why = "table: '" + p + "' is not <cycle>:<value>"; return false; }
            if (!t.points.empty() && x <= t.points.back().first) { why = "table: the cycles must increase ('" + p + "')"; return false; }
            t.points.push_back({x, y});
        }
        if (t.points.empty()) { why = "table: no points"; return false; }
        return true;
    }
    const std::map<std::string, std::string> o = options(w, 1, &plain);
    if (kind == "fixed") {
        t.kind = Term::Fixed;
        return need(o, "value", t.a, true, 0);
    }
    if (kind == "ramp") {
        t.kind = Term::Ramp;
        if (!need(o, "from", t.a, true, 0) || !need(o, "to", t.b, true, 0) || !need(o, "time", t.c, true, 0)) return false;
        if (t.c <= 0) { why = "ramp: time must be > 0"; return false; }
        for (const std::string& p : plain) { if (p == "repeat") t.d = 1; else if (p != "hold") { why = "ramp: unknown word '" + p + "' (hold or repeat)"; return false; } }
        return true;
    }
    if (kind == "sine") {
        t.kind = Term::Sine;
        if (!need(o, "center", t.a, false, 0) || !need(o, "amp", t.b, true, 0) || !need(o, "period", t.c, true, 0) || !need(o, "phase", t.d, false, 0)) return false;
        if (t.c <= 0) { why = "sine: period must be > 0"; return false; }
        return true;
    }
    if (kind == "noise") {
        t.kind = Term::Noise;
        if (!need(o, "amp", t.a, true, 0)) return false;
        auto it = o.find("dist");
        if (it != o.end()) {
            const std::string dd = lower(it->second);
            if (dd == "normal") t.d = 1; else if (dd != "uniform") { why = "noise: dist must be uniform or normal"; return false; }
        }
        return true;
    }
    if (kind == "random") {
        t.kind = Term::Random;
        if (!need(o, "min", t.a, true, 0) || !need(o, "max", t.b, true, 0)) return false;
        if (t.a > t.b) { why = "random: min must not be above max"; return false; }
        auto it = o.find("every");
        if (it != o.end()) {
            const std::string e = lower(it->second);
            if (e == "read") t.every = Term::Read;
            else if (e == "sample") t.every = Term::Sample;
            else if (intOf(e, t.everyN) && t.everyN > 0) t.every = Term::Cycles;
            else { why = "random: every must be read, sample or a number of cycles > 0"; return false; }
        }
        return true;
    }
    why = "unknown generator '" + w[0] + "' (fixed, ramp, sine, noise, random, table)";
    return false;
}

// Parses everything; `warn` (may be null) collects range warnings.
std::unique_ptr<VirtualDevice> build(const DeviceSpec& s, std::string& error, std::vector<std::string>* warn) {
    std::unique_ptr<VirtualDevice> d(new VirtualDevice());
    auto bad = [&](const std::string& m) { error = m; return nullptr; };
    std::map<std::string, size_t> byName;
    // fields first: gen and fault refer to them
    for (auto& kv : s.keys) {
        if (kv.first.compare(0, 6, "field ") != 0) continue;
        const std::string name = trim(kv.first.substr(6));
        if (!isIdent(name)) return bad("'" + kv.first + "': the field name must be a name");
        if (byName.count(name) || kv.second.size() > 1) return bad("field '" + name + "' is defined twice");
        std::vector<std::string> plain;
        const std::vector<std::string> w = words(kv.second.back());
        Field f;
        f.name = name;
        int64_t a = 0;
        if (w.size() < 2 || !intOf(w[0], a) || a < 0 || a > 0xFFFF) return bad("field " + name + " = <register> <format> [scale=] [offset=] [unit=]");
        if (!formatOf(w[1], f.fmt)) return bad("field " + name + ": unknown format '" + w[1] + "' (u8 s8 u16be s16be u16le s16le u24be ... s32le)");
        f.addr = (uint32_t)a;
        const auto o = options(w, 2, &plain);
        if (!plain.empty()) return bad("field " + name + ": unexpected '" + plain[0] + "'");
        for (auto& p : o) {
            if (p.first == "scale") { if (!realOf(p.second, f.scale) || f.scale == 0) return bad("field " + name + ": scale must be a number other than 0"); }
            else if (p.first == "offset") { if (!realOf(p.second, f.offset)) return bad("field " + name + ": offset must be a number"); }
            else if (p.first == "unit") f.unit = p.second;
            else return bad("field " + name + ": unknown option '" + p.first + "'");
        }
        for (const Field& g : d->fields)
            if (f.addr < g.addr + (uint32_t)g.fmt.bytes && g.addr < f.addr + (uint32_t)f.fmt.bytes) return bad("field " + name + " overlaps field " + g.name);
        byName[name] = d->fields.size();
        d->fields.push_back(f);
    }
    for (auto& kv : s.keys) {
        const std::string& key = kv.first;
        const std::string& last = kv.second.back();
        const size_t sp = key.find(' ');
        const std::string head = key.substr(0, sp), arg = sp == std::string::npos ? "" : trim(key.substr(sp + 1));
        auto addrArg = [&](uint32_t& out) { int64_t a = 0; if (!intOf(arg, a) || a < 0 || a > 0xFFFF) return false; out = (uint32_t)a; return true; };
        if (key == "addr" || key == "kind" || head == "field") continue;
        if (key == "default") { int64_t v; if (!intOf(last, v) || v < 0 || v > 255) return bad("default must be a byte value"); d->dflt = (uint8_t)v; }
        else if (key == "autoinc") { const std::string t = lower(trim(last)); if (t != "true" && t != "false") return bad("autoinc must be true or false"); d->autoinc = t == "true"; }
        else if (key == "seed") { int64_t v; if (!intOf(last, v)) return bad("seed must be a number"); d->seed = (uint64_t)v; }
        else if (key == "extra_cycles") { int64_t v; if (!intOf(last, v) || v < 0) return bad("extra_cycles must be a number >= 0"); d->extra = (int)v; }
        else if (head == "init") {
            uint32_t a;
            if (!addrArg(a)) return bad("'" + key + "': the register address must be a number 0..0xFFFF");
            for (const std::string& line : kv.second) {
                std::string norm = line;
                std::replace(norm.begin(), norm.end(), ',', ' ');
                uint32_t at = a;
                for (const std::string& t : words(norm)) {
                    int64_t v;
                    if (!intOf(t, v) || v < 0 || v > 255) return bad("'" + key + "': " + t + " is not a byte value (0..255)");
                    d->initVals[at++] = (uint8_t)v;
                }
            }
        } else if (head == "readonly" || head == "w1c") {
            uint32_t a; int64_t m;
            if (!addrArg(a)) return bad("'" + key + "': the register address must be a number 0..0xFFFF");
            if (!intOf(last, m) || m < 0 || m > 255) return bad("'" + key + "': the value is a bit mask 0..0xFF");
            (head == "readonly" ? d->ro : d->w1c)[a] = (uint8_t)m;
        } else if (head == "gen") {
            auto it = byName.find(arg);
            if (it == byName.end()) return bad("'" + key + "': no field '" + arg + "' (define it with field " + arg + " = ...)");
            if (kv.second.size() > 1) return bad("'" + key + "' is given twice");
            Field& f = d->fields[it->second];
            // terms are separated by " + "
            std::string rest = last;
            size_t from = 0;
            while (true) {
                const size_t p = rest.find(" + ", from);
                const std::string part = rest.substr(from, p == std::string::npos ? std::string::npos : p - from);
                Term t;
                std::string why;
                if (!parseTerm(part, t, why)) return bad("gen " + arg + ": " + why);
                f.gen.push_back(t);
                if (p == std::string::npos) break;
                from = p + 3;
            }
        } else if (key == "measure") {
            std::vector<std::string> plain;
            const std::vector<std::string> w = words(last);
            if (w.empty()) return bad("measure = continuous [period=N] [ready=REG:BIT]  or  measure = on_write REG [delay=N] [ready=REG:BIT]");
            const std::string m = lower(w[0]);
            size_t optFrom = 1;
            if (m == "on_write") {
                int64_t a;
                if (w.size() < 2 || !intOf(w[1], a) || a < 0 || a > 0xFFFF) return bad("measure = on_write <register> [delay=N] [ready=REG:BIT]");
                d->triggered = true;
                d->trigReg = (uint32_t)a;
                optFrom = 2;
            } else if (m != "continuous") return bad("measure: continuous or on_write");
            const auto o = options(w, optFrom, &plain);
            if (!plain.empty()) return bad("measure: unexpected '" + plain[0] + "'");
            for (auto& p : o) {
                int64_t v;
                if (p.first == "period" && !d->triggered) { if (!intOf(p.second, v) || v < 1) return bad("measure: period must be >= 1 cycle"); d->period = v; }
                else if (p.first == "delay" && d->triggered) { if (!intOf(p.second, v) || v < 0) return bad("measure: delay must be >= 0 cycles"); d->delay = v; }
                else if (p.first == "ready") {
                    const size_t c = p.second.find(':');
                    int64_t ra = 0, rb = 0;
                    if (c == std::string::npos || !intOf(p.second.substr(0, c), ra) || !intOf(p.second.substr(c + 1), rb) || ra < 0 || ra > 0xFFFF || rb < 0 || rb > 7)
                        return bad("measure: ready=<register>:<bit 0..7>");
                    d->hasReady = true;
                    d->readyReg = (uint32_t)ra;
                    d->readyBit = (int)rb;
                } else return bad("measure: unknown option '" + p.first + "'");
            }
        } else if (head == "fault") {
            if (arg == "nack_every") { int64_t v; if (!intOf(last, v) || v < 0) return bad("fault nack_every must be a number >= 0 (0 = never)"); d->nackEvery = v; continue; }
            if (arg != "stuck" && arg != "jump") return bad("unknown fault '" + arg + "' (nack_every, stuck, jump)");
            for (const std::string& line : kv.second) {
                std::vector<std::string> plain;
                const std::vector<std::string> w = words(line);
                if (w.empty() || !byName.count(lower(w[0]))) return bad("fault " + arg + ": the first word must be a field name");
                Field& f = d->fields[byName[lower(w[0])]];
                const auto o = options(w, 1, &plain);
                if (!plain.empty()) return bad("fault " + arg + ": unexpected '" + plain[0] + "'");
                if (arg == "stuck") {
                    int64_t v;
                    auto it = o.find("after");
                    if (it == o.end() || !intOf(it->second, v) || v < 0 || o.size() != 1) return bad("fault stuck = <field> after=<cycle>");
                    f.stuck = true;
                    f.stuckAfter = v;
                } else {
                    Field::Jump j{0, -1, 0};
                    auto at = o.find("at"), val = o.find("value"), len = o.find("for");
                    if (at == o.end() || val == o.end() || !intOf(at->second, j.at) || j.at < 0 || !realOf(val->second, j.value)) return bad("fault jump = <field> at=<cycle> value=<v> [for=<cycles>]");
                    if (len != o.end() && (!intOf(len->second, j.len) || j.len < 1)) return bad("fault jump: for must be >= 1 cycle");
                    for (auto& p : o) if (p.first != "at" && p.first != "value" && p.first != "for") return bad("fault jump: unknown option '" + p.first + "'");
                    f.jumps.push_back(j);
                }
            }
        } else return bad("unknown key '" + key + "' for kind = virtual");
    }
    if (d->hasReady)
        for (const Field& f : d->fields)
            if (!f.gen.empty() && d->readyReg >= f.addr && d->readyReg < f.addr + (uint32_t)f.fmt.bytes) return bad("measure: the ready register is inside field " + f.name);
    if (warn) {
        for (const Field& f : d->fields) {
            if (f.gen.empty()) continue;
            double lo = 0, hi = 0;
            for (const Term& t : f.gen) {
                double a = 0, b = 0;
                switch (t.kind) {
                    case Term::Fixed: a = b = t.a; break;
                    case Term::Ramp: a = std::min(t.a, t.b); b = std::max(t.a, t.b); break;
                    case Term::Sine: a = t.a - std::fabs(t.b); b = t.a + std::fabs(t.b); break;
                    case Term::Noise: a = -std::fabs(t.a) * (t.d ? 4 : 1); b = -a; break;
                    case Term::Random: a = t.a; b = t.b; break;
                    case Term::Table: a = b = t.points[0].second; for (auto& p : t.points) { a = std::min(a, p.second); b = std::max(b, p.second); } break;
                }
                lo += a; hi += b;
            }
            for (const Field::Jump& j : f.jumps) { lo = std::min(lo, j.value); hi = std::max(hi, j.value); }
            double r1 = (lo - f.offset) / f.scale, r2 = (hi - f.offset) / f.scale;
            if (r1 > r2) std::swap(r1, r2);
            if (r1 < (double)f.fmt.lo() - 0.5 || r2 > (double)f.fmt.hi() + 0.5)
                warn->push_back("field " + f.name + ": the generator can give values outside what the format holds (raw " + std::to_string(f.fmt.lo()) + ".." +
                                std::to_string(f.fmt.hi()) + "); they are clamped");
        }
    }
    return d;
}

}  // namespace

std::unique_ptr<I2cDevice> makeVirtualDevice(const DeviceSpec& spec, std::string& error) {
    std::unique_ptr<VirtualDevice> d = build(spec, error, nullptr);
    return std::unique_ptr<I2cDevice>(d.release());
}

std::vector<VirtualFieldNow> virtualDeviceNow(const I2cDevice& dev, const std::vector<int64_t>& state, Cycle now) {
    const VirtualDevice* v = dynamic_cast<const VirtualDevice*>(&dev);
    return v ? v->valuesNow(state, now) : std::vector<VirtualFieldNow>();
}

std::vector<std::string> virtualDeviceTouched(const I2cDevice& dev, const std::vector<int64_t>& stateBefore, bool read, uint32_t reg, int addrLen, int len,
                                              uint32_t* start) {
    const VirtualDevice* v = dynamic_cast<const VirtualDevice*>(&dev);
    if (!v) { if (start) *start = reg; return {}; }
    return v->touched(stateBefore, read, reg, addrLen, len, start);
}

namespace {
// Only the field lines of a description: enough for build() to know the fields, whatever kind the device is.
std::unique_ptr<VirtualDevice> fieldsOnly(const DeviceSpec& spec) {
    DeviceSpec f;
    f.name = spec.name;
    f.addr = spec.addr;
    for (auto& kv : spec.keys) if (kv.first.compare(0, 6, "field ") == 0) f.keys[kv.first] = kv.second;
    std::string error;
    return build(f, error, nullptr);
}
}  // namespace

std::vector<DeviceFieldValue> decodeDeviceFields(const DeviceSpec& spec, const std::map<uint32_t, uint8_t>& regs) {
    std::vector<DeviceFieldValue> out;
    std::unique_ptr<VirtualDevice> d = fieldsOnly(spec);
    if (!d) return out;
    for (const Field& f : d->fields) {
        DeviceFieldValue v;
        v.name = f.name;
        v.unit = f.unit;
        v.generator = "live";
        uint64_t r = 0;
        bool all = true;
        for (int i = 0; i < f.fmt.bytes && all; i++) {
            auto it = regs.find(d->wrap(f.addr + (uint32_t)i));
            if (it == regs.end()) { all = false; break; }
            const int shift = f.fmt.big ? (f.fmt.bytes - 1 - i) * 8 : i * 8;
            r |= (uint64_t)it->second << shift;
        }
        if (all) {
            int64_t x = (int64_t)r;
            if (f.fmt.sign && (r >> (f.fmt.bytes * 8 - 1)) & 1) x -= (int64_t)((uint64_t)1 << (f.fmt.bytes * 8));
            v.valid = true;
            v.value = (double)x * f.scale + f.offset;
        }
        out.push_back(v);
    }
    return out;
}

std::vector<std::string> deviceFieldsIn(const DeviceSpec& spec, uint32_t start, int n) {
    std::vector<std::string> out;
    std::unique_ptr<VirtualDevice> d = fieldsOnly(spec);
    if (!d) return out;
    for (const Field& f : d->fields) {
        bool hit = false;
        for (int i = 0; i < n && !hit; i++) {
            const uint32_t a = d->wrap(start + (uint32_t)i);
            hit = a >= f.addr && a < f.addr + (uint32_t)f.fmt.bytes;
        }
        if (hit) out.push_back(f.name);
    }
    return out;
}

std::vector<std::string> virtualDeviceWarnings(const DeviceSpec& spec) {
    std::vector<std::string> w;
    std::string error;
    if (!build(spec, error, &w)) return {};
    return w;
}

}  // namespace sim
}  // namespace asmcore
