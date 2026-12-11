// Live relay: see live_relay.h and docs/EDGE_SENSORS.md 10.6 / W-9g.
#include "live_relay.h"

#include <algorithm>
#include <set>
#include <cstdio>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace acide {

using asmcore::sim::Cycle;
using asmcore::sim::DeviceFieldValue;
using asmcore::sim::DeviceSpec;
using asmcore::sim::I2cDevice;
using asmcore::sim::I2cReply;
using asmcore::sim::RecordedXfer;

namespace {

std::string hex2(int v) {
    char b[8];
    std::snprintf(b, sizeof b, "%02X", v & 0xFF);
    return b;
}

// ---- CH341 ------------------------------------------------------------------------------------------------------------------------------
// Ported from AutoDetectDevice src/adapters/CH341 (CH341Api, CH341Adapter). The DLL is bound with LoadLibrary, so a PC without it still
// starts the IDE; it is loaded once and never freed (handles opened through it live as long as the IDE).
#ifdef _WIN32
struct Ch341Api {
    HANDLE (WINAPI* OpenDevice)(ULONG index) = nullptr;
    void (WINAPI* CloseDevice)(ULONG index) = nullptr;
    BOOL (WINAPI* SetStream)(ULONG index, ULONG mode) = nullptr;
    BOOL (WINAPI* StreamI2C)(ULONG index, ULONG writeLen, PVOID writeBuf, ULONG readLen, PVOID readBuf) = nullptr;
    ULONG (WINAPI* GetVerIC)(ULONG index) = nullptr;           // 0 = the device is gone (a USB control transfer, no I2C traffic)
    bool loaded = false;
};
const Ch341Api& ch341Api() {
    static Ch341Api a;
    static std::once_flag once;
    std::call_once(once, [] {
        HMODULE h = ::LoadLibraryW(L"CH341DLLA64.DLL");
        if (!h) return;
        a.OpenDevice = reinterpret_cast<decltype(a.OpenDevice)>(reinterpret_cast<void*>(::GetProcAddress(h, "CH341OpenDevice")));
        a.CloseDevice = reinterpret_cast<decltype(a.CloseDevice)>(reinterpret_cast<void*>(::GetProcAddress(h, "CH341CloseDevice")));
        a.SetStream = reinterpret_cast<decltype(a.SetStream)>(reinterpret_cast<void*>(::GetProcAddress(h, "CH341SetStream")));
        a.StreamI2C = reinterpret_cast<decltype(a.StreamI2C)>(reinterpret_cast<void*>(::GetProcAddress(h, "CH341StreamI2C")));
        a.GetVerIC = reinterpret_cast<decltype(a.GetVerIC)>(reinterpret_cast<void*>(::GetProcAddress(h, "CH341GetVerIC")));
        a.loaded = a.OpenDevice && a.CloseDevice && a.SetStream && a.StreamI2C && a.GetVerIC;   // all or none
        if (!a.loaded) ::FreeLibrary(h);
    });
    return a;
}
// The vendor DLL has been seen raising a hardware exception inside StreamI2C (CH347, same protocol): catch it. A function of its own, since
// __try cannot share a function with C++ objects that need unwinding.
BOOL safeStreamI2C(ULONG index, ULONG writeLen, PVOID writeBuf, ULONG readLen, PVOID readBuf) {
    const Ch341Api& a = ch341Api();
    if (!a.loaded) return FALSE;
#ifdef _MSC_VER
    __try {
        return a.StreamI2C(index, writeLen, writeBuf, readLen, readBuf);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return FALSE;
    }
#else
    return a.StreamI2C(index, writeLen, writeBuf, readLen, readBuf);
#endif
}
#endif

class Ch341Link : public I2cLink {
public:
    Ch341Link(int index, int khz) : index_(index), khz_(khz) {}
    ~Ch341Link() override { close(); }
    bool open(std::string& error) override {
        std::lock_guard<std::mutex> g(m_);
        if (open_) return true;
        error = ch341Unavailable();
        if (!error.empty()) return false;
#ifdef _WIN32
        const Ch341Api& a = ch341Api();
        if (index_ < 0 || index_ > 3) { error = "CH341 index " + std::to_string(index_) + " is not 0..3"; return false; }
        if (a.OpenDevice((ULONG)index_) == INVALID_HANDLE_VALUE) {
            error = "no CH341 at index " + std::to_string(index_) + " (plugged in? set to I2C mode, 1A86:5512? driver installed?)";
            return false;
        }
        open_ = true;
        applySpeed();
        return true;
#else
        return false;
#endif
    }
    void close() override {
        std::lock_guard<std::mutex> g(m_);
        if (!open_) return;
#ifdef _WIN32
        ch341Api().CloseDevice((ULONG)index_);
#endif
        open_ = false;
    }
    bool isOpen() const override { return open_; }
    bool setSpeed(int khz) override {
        std::lock_guard<std::mutex> g(m_);
        khz_ = khz;
        return applySpeed();
    }
    bool xfer(int addr7, const std::vector<uint8_t>& wr, int rdLen, std::vector<uint8_t>& rd, bool& ack, std::string& error) override {
        std::lock_guard<std::mutex> g(m_);
        ack = true;                                             // a CH341 does not report NACK (R-13)
        rd.assign((size_t)std::max(0, rdLen), 0xFF);
        if (!open_) { error = "the CH341 is not open"; return false; }
#ifdef _WIN32
        std::vector<BYTE> w;
        w.push_back((BYTE)((addr7 & 0x7F) << 1));
        w.insert(w.end(), wr.begin(), wr.end());
        if (safeStreamI2C((ULONG)index_, (ULONG)w.size(), w.data(), (ULONG)std::max(0, rdLen), rdLen > 0 ? rd.data() : nullptr) == FALSE) {
            error = ch341Api().GetVerIC((ULONG)index_) == 0 ? "the CH341 is gone (unplugged?)" : "CH341StreamI2C failed (USB error)";
            return false;
        }
        return true;
#else
        (void)addr7; (void)wr;
        error = "CH341 is supported on Windows only";
        return false;
#endif
    }
    std::string label() const override { return "CH341 #" + std::to_string(index_); }
    bool reportsNack() const override { return false; }
private:
    bool applySpeed() {                                         // CH341SetStream bits 1..0: 00 = 20 kHz, 01 = 100, 10 = 400, 11 = 750
        if (!open_) return true;
#ifdef _WIN32
        const ULONG mode = khz_ <= 20 ? 0 : khz_ <= 100 ? 1 : khz_ <= 400 ? 2 : 3;
        return ch341Api().SetStream((ULONG)index_, mode) != FALSE;
#else
        return false;
#endif
    }
    std::mutex m_;
    int index_, khz_;
    std::atomic<bool> open_{false};
};

// ---- links are shared: a second session (stop + start) or the designer's test read reuse the open adapter ------------------------------
std::mutex g_poolMutex;
std::map<std::string, std::weak_ptr<I2cLink>> g_pool;
LinkMaker g_maker;

std::shared_ptr<I2cLink> acquireLink(const asmcore::HwConnection& c, int index) {
    std::lock_guard<std::mutex> g(g_poolMutex);
    if (g_maker) return g_maker(c, index);
    const std::string key = c.type + "#" + std::to_string(index);
    if (auto l = g_pool[key].lock()) { l->setSpeed(c.speed); return l; }
    std::shared_ptr<I2cLink> l;
    if (c.type == "ch341") l = std::shared_ptr<I2cLink>(makeCh341Link(index, c.speed).release());
    if (l) g_pool[key] = l;
    return l;
}

std::vector<uint8_t> regBytes(uint32_t reg, int addrLen) {        // the register address as sent on the wire, high byte first
    std::vector<uint8_t> b;
    for (int i = addrLen - 1; i >= 0; i--) b.push_back((uint8_t)((reg >> (8 * i)) & 0xFF));
    return b;
}

// ---- the device kind "live" -------------------------------------------------------------------------------------------------------------
// State: [0] how many of this session's recorded transactions of the device lie before this point of the run, [1] 1 = it left the recording
// for its model (on_mismatch = virtual), [2..] the model's state. Everything the real sensor answered is kept in the relay's session recording
// (LiveRelay::recorded): a rewind or restart puts [0] back, and the transactions it goes over again are answered from there, not from the sensor
// (docs/EDGE_SENSORS.md 10.16, W-9f). Past the end of the recording the sensor answers again and the recording grows.
class LiveDevice : public I2cDevice {
public:
    std::shared_ptr<LiveRelay> relay;
    LiveRelay::Connection* conn = nullptr;
    int addr = 0;
    std::string onMismatch;                                      // stop (""), virtual, live
    DeviceSpec spec;
    std::unique_ptr<I2cDevice> fallback;                         // what the device would have been: answers after "use the virtual module"

    void init(std::vector<int64_t>& st) override {
        std::vector<int64_t> m;
        if (fallback) fallback->init(m);
        st.assign(2, 0);
        st.insert(st.end(), m.begin(), m.end());
    }
    I2cReply read(uint32_t reg, int addrLen, int len, std::vector<int64_t>& st, Cycle now) override {
        return answer(true, reg, addrLen, len, {}, st, now);
    }
    I2cReply write(uint32_t reg, int addrLen, const std::vector<uint8_t>& data, std::vector<int64_t>& st, Cycle now) override {
        return answer(false, reg, addrLen, 1, data, st, now);
    }
    std::string source() const override {
        if (virt()) return "virtual (" + linkLabel() + " failed)";
        return linkLabel();
    }
    std::string sourceNow(const std::vector<int64_t>& st) const override {
        if (left(st)) return "virtual (" + linkLabel() + ": left the recording)";
        return source();
    }
    bool reportsNack() const override { return virt() || (conn && conn->link && conn->link->reportsNack()); }
    std::vector<DeviceFieldValue> fieldsNow(const std::vector<int64_t>& st, Cycle now) const override {
        if (virt() || left(st)) {
            if (!fallback) return {};
            std::vector<int64_t> m = modelState(st);
            return fallback->fieldsNow(m, now);
        }
        return asmcore::sim::decodeDeviceFields(spec, registersUpTo(st));
    }
    std::vector<std::string> touchedBy(const std::vector<int64_t>& st, bool rd, uint32_t reg, int addrLen, int len, uint32_t* start) const override {
        if (virt() || left(st)) {
            if (!fallback) return {};
            std::vector<int64_t> m = modelState(st);
            return fallback->touchedBy(m, rd, reg, addrLen, len, start);
        }
        uint32_t ptr = 0;
        registersUpTo(st, &ptr);
        const uint32_t s = rd && addrLen == 0 ? ptr : reg;
        if (start) *start = s;
        if (!rd && addrLen == 0) return {};
        return asmcore::sim::deviceFieldsIn(spec, s, rd ? std::max(1, len) : 1);
    }

private:
    bool virt() const { return !conn || conn->useVirtual.load(); }
    static bool left(const std::vector<int64_t>& st) { return st.size() > 1 && st[1] != 0; }
    static std::vector<int64_t> modelState(const std::vector<int64_t>& st) { return st.size() > 2 ? std::vector<int64_t>(st.begin() + 2, st.end()) : std::vector<int64_t>(); }
    std::string linkLabel() const { return conn && conn->link ? conn->link->label() : std::string(conn ? conn->type : "?"); }
    static I2cReply nack() { I2cReply r; r.ack = false; return r; }
    I2cReply viaModel(bool read, uint32_t reg, int addrLen, int len, const std::vector<uint8_t>& data, std::vector<int64_t>& st, Cycle now) {
        if (!fallback) return nack();
        std::vector<int64_t> m = modelState(st);
        I2cReply r = read ? fallback->read(reg, addrLen, len, m, now) : fallback->write(reg, addrLen, data, m, now);
        st.resize(2);
        st.insert(st.end(), m.begin(), m.end());
        return r;
    }
    I2cReply answer(bool read, uint32_t reg, int addrLen, int len, const std::vector<uint8_t>& data, std::vector<int64_t>& st, Cycle now) {
        if (st.size() < 2) init(st);
        if (virt() || left(st)) return viaModel(read, reg, addrLen, len, data, st, now);
        const size_t i = (size_t)st[0];
        RecordedXfer x;
        if (relay->recordedAt(spec.name, i, x)) {                 // gone over again (rewind, restart): the recording answers
            const bool same = x.read == read && x.reg == reg && x.addrLen == addrLen && (read ? x.len == len : (!x.data.empty() && !data.empty() && x.data[0] == data[0]));
            if (same) {
                st[0] = (int64_t)i + 1;
                I2cReply r;
                r.ack = x.ack;
                if (read && x.ack) r.data = x.data;
                return r;
            }
            const std::string why = "transaction " + std::to_string(i + 1) + " recorded from the sensor this session is " +
                                    asmcore::sim::describeXfer(x.read, x.reg, x.addrLen, x.len, x.data) + " (cycle " + std::to_string(x.at) + "); the program now sends " +
                                    asmcore::sim::describeXfer(read, reg, addrLen, len, data);
            if (onMismatch == "virtual") {
                st[1] = 1;
                I2cReply r = viaModel(read, reg, addrLen, len, data, st, now);
                r.warning = why + "; the device's own model answers from now on";
                return r;
            }
            if (onMismatch != "live") { I2cReply r; r.ack = false; r.mismatch = why; return r; }
            relay->dropRecordedFrom(spec.name, i);                // live: this run goes another way; the sensor answers, the recording follows it
            I2cReply r = fromSensor(read, reg, addrLen, len, data, st, now);
            if (r.linkError.empty()) r.warning = why + "; the real sensor answers from now on (the rest of the recording is dropped)";
            return r;
        }
        return fromSensor(read, reg, addrLen, len, data, st, now);
    }
    I2cReply fromSensor(bool read, uint32_t reg, int addrLen, int len, const std::vector<uint8_t>& data, std::vector<int64_t>& st, Cycle now) {
        I2cReply r;
        std::vector<uint8_t> wr = regBytes(reg, addrLen), rd;
        if (!read) wr.insert(wr.end(), data.begin(), data.end());
        std::string err;
        bool ack = true;
        if (!transfer(wr, read ? len : 0, rd, ack, err)) { r.ack = false; r.linkError = err; return r; }
        r.ack = ack;
        if (read && ack) {
            rd.resize((size_t)len, 0xFF);
            r.data = rd;
        }
        RecordedXfer x;
        x.at = now;
        x.device = spec.name;
        x.read = read;
        x.ack = ack;
        x.reg = reg;
        x.addrLen = addrLen;
        x.len = read ? len : 1;
        x.data = read ? r.data : data;
        x.source = linkLabel();
        st[0] = (int64_t)relay->appendRecorded(x);
        return r;
    }
    // The registers as this session's recorded transactions before this point leave them (what the card decodes), and the register pointer.
    std::map<uint32_t, uint8_t> registersUpTo(const std::vector<int64_t>& st, uint32_t* ptrOut = nullptr) const {
        std::map<uint32_t, uint8_t> regs;
        uint32_t ptr = 0;
        const size_t n = st.empty() ? 0 : (size_t)st[0];
        for (const RecordedXfer& x : relay->recordedOf(spec.name, n)) {
            if (!x.ack) continue;
            if (x.read) {
                const uint32_t s = x.addrLen > 0 ? x.reg : ptr;
                for (size_t k = 0; k < x.data.size(); k++) regs[(s + (uint32_t)k) & 0xFFFF] = x.data[k];
                ptr = (s + (uint32_t)x.data.size()) & 0xFFFF;
            } else if (x.addrLen == 0) ptr = x.data.empty() ? 0 : x.data[0];
            else {
                if (!x.data.empty()) regs[x.reg & 0xFFFF] = x.data[0];
                ptr = (x.reg + 1) & 0xFFFF;
            }
        }
        if (ptrOut) *ptrOut = ptr;
        return regs;
    }
    bool transfer(const std::vector<uint8_t>& wr, int rdLen, std::vector<uint8_t>& rd, bool& ack, std::string& err) {
        if (!conn->link || !conn->link->isOpen()) { err = "connection " + conn->name + " is not open"; return false; }
        if (conn->link->xfer(addr, wr, rdLen, rd, ack, err)) return true;
        err = "connection " + conn->name + " (" + conn->link->label() + "): " + err;
        conn->failure = err;
        return false;
    }
};

}  // namespace

// ---- FakeLink ----------------------------------------------------------------------------------------------------------------------------
bool FakeLink::open(std::string& error) {
    if (failOpen) { error = "no " + label_ + " (fake)"; return false; }
    open_ = true;
    return true;
}
bool FakeLink::xfer(int addr7, const std::vector<uint8_t>& wr, int rdLen, std::vector<uint8_t>& rd, bool& ack, std::string& error) {
    if (!open_) { error = "not open"; return false; }
    if (failAfter >= 0 && transfers >= failAfter) { error = "USB error (fake)"; return false; }
    transfers++;
    std::string line = std::string(rdLen > 0 ? "R " : "W ") + hex2(addr7);
    for (uint8_t b : wr) line += " " + hex2(b);
    if (rdLen > 0) line += " /" + std::to_string(rdLen);
    log.push_back(line);
    rd.assign((size_t)std::max(0, rdLen), 0xFF);
    auto dev = regs.find(addr7);
    if (dev == regs.end()) { ack = !nack_; return true; }        // nobody there: a NACK, or 0xFF on a link that cannot see one
    ack = true;
    uint8_t& p = ptr_[addr7];
    if (!wr.empty()) {
        p = wr[0];
        for (size_t i = 1; i < wr.size(); i++) dev->second[p++] = wr[i];
    }
    for (int i = 0; i < rdLen; i++) {
        auto r = dev->second.find(p++);
        rd[(size_t)i] = r == dev->second.end() ? 0 : r->second;
    }
    return true;
}

std::unique_ptr<I2cLink> makeCh341Link(int index, int khz) { return std::unique_ptr<I2cLink>(new Ch341Link(index, khz)); }

std::string ch341Unavailable() {
#ifdef _WIN32
    return ch341Api().loaded ? std::string() : std::string("CH341DLLA64.DLL was not found: install the WCH CH341 driver (CH341PAR) or put the DLL next to the IDE");
#else
    return "CH341 is supported on Windows only (docs/EDGE_SENSORS.md R-16)";
#endif
}

void setLinkMakerForTests(LinkMaker m) {
    std::lock_guard<std::mutex> g(g_poolMutex);
    g_maker = std::move(m);
}

std::string liveIndexKey(const std::string& projectFile, const std::string& connection) { return "live.index." + projectFile + "." + connection; }

// ---- LiveRelay ---------------------------------------------------------------------------------------------------------------------------
std::shared_ptr<LiveRelay> LiveRelay::fromHardware(const asmcore::Hardware& hw, std::function<int(const std::string&)> index) {
    std::shared_ptr<LiveRelay> r(new LiveRelay());
    for (const asmcore::HwDataSource& d : hw.dataSources) {
        if (d.source != "live") continue;
        const asmcore::HwConnection* c = hw.findConnection(d.connection);
        const asmcore::HwDevice* dev = nullptr;
        for (const asmcore::HwDevice& x : hw.devices) if (x.name == d.device) dev = &x;
        if (!c || !dev || !dev->simulated) continue;                 // (validateHardware reports these)
        if (!r->connection(c->name)) {
            std::unique_ptr<Connection> cn(new Connection());
            cn->name = c->name;
            cn->type = c->type;
            cn->speed = c->speed;
            cn->index = index ? index(c->name) : 0;
            cn->link = acquireLink(*c, cn->index);
            r->conns_.push_back(std::move(cn));
        }
        Device x;
        x.device = d.device;
        x.connection = d.connection;
        x.addr = d.addr >= 0 ? d.addr : dev->addr;
        x.hasVirtual = dev->kind == "virtual";
        x.onMismatch = d.onMismatch;
        r->devs_.push_back(x);
    }
    if (r->devs_.empty()) return nullptr;
    return r;
}

std::vector<std::pair<std::string, std::string>> LiveRelay::openAll() {
    std::vector<std::pair<std::string, std::string>> failed;
    for (auto& c : conns_) {
        if (c->useVirtual) continue;
        std::string err;
        if (!c->link) err = "connection type '" + c->type + "' is not supported";
        else if (!c->link->isOpen() && !c->link->open(err)) {}
        else { c->link->setSpeed(c->speed); continue; }
        c->failure = err;
        failed.push_back({c->name, err});
    }
    return failed;
}

void LiveRelay::closeAll() {
    for (auto& c : conns_) if (c->link) c->link->close();
}

void LiveRelay::useVirtual(const std::string& name, const std::string& why) {
    if (Connection* c = connection(name)) {
        c->useVirtual = true;
        if (!why.empty()) c->failure = why;
    }
}

bool LiveRelay::usingVirtual(const std::string& name) const {
    for (auto& c : conns_) if (c->name == name) return c->useVirtual.load();
    return false;
}

bool LiveRelay::anyLive() const {
    for (auto& c : conns_) if (!c->useVirtual) return true;
    return false;
}

std::vector<std::string> LiveRelay::devicesOn(const std::string& name) const {
    std::vector<std::string> v;
    for (const Device& d : devs_) if (d.connection == name) v.push_back(d.device);
    return v;
}

std::string LiveRelay::connectionOf(const std::string& device) const {
    for (const Device& d : devs_) if (d.device == device) return d.connection;
    return std::string();
}

LiveRelay::Connection* LiveRelay::connection(const std::string& name) {
    for (auto& c : conns_) if (c->name == name) return c.get();
    return nullptr;
}

// ---- the session recording ------------------------------------------------------------------------------------------------------------
bool LiveRelay::recordedAt(const std::string& device, size_t i, RecordedXfer& out) const {
    std::lock_guard<std::mutex> g(recM_);
    auto it = rec_.find(device);
    if (it == rec_.end() || i >= it->second.size()) return false;
    out = it->second[i];
    return true;
}
size_t LiveRelay::appendRecorded(const RecordedXfer& x) {
    std::lock_guard<std::mutex> g(recM_);
    std::vector<RecordedXfer>& v = rec_[x.device];
    v.push_back(x);
    recRevision_++;
    return v.size();
}
void LiveRelay::dropRecordedFrom(const std::string& device, size_t i) {
    std::lock_guard<std::mutex> g(recM_);
    auto it = rec_.find(device);
    if (it != rec_.end() && i < it->second.size()) { it->second.resize(i); recRevision_++; }
}
std::vector<RecordedXfer> LiveRelay::recordedOf(const std::string& device, size_t n) const {
    std::lock_guard<std::mutex> g(recM_);
    auto it = rec_.find(device);
    if (it == rec_.end()) return {};
    return std::vector<RecordedXfer>(it->second.begin(), it->second.begin() + (long)std::min(n, it->second.size()));
}
std::vector<RecordedXfer> LiveRelay::recorded() const {
    std::vector<RecordedXfer> all;
    {
        std::lock_guard<std::mutex> g(recM_);
        for (const Device& d : devs_) {
            auto it = rec_.find(d.device);
            if (it != rec_.end()) all.insert(all.end(), it->second.begin(), it->second.end());
        }
    }
    std::stable_sort(all.begin(), all.end(), [](const RecordedXfer& a, const RecordedXfer& b) { return a.at < b.at; });
    return all;
}
size_t LiveRelay::recordedCount() const {
    std::lock_guard<std::mutex> g(recM_);
    size_t n = 0;
    for (const auto& kv : rec_) n += kv.second.size();
    return n;
}
uint64_t LiveRelay::recordingRevision() const {
    std::lock_guard<std::mutex> g(recM_);
    return recRevision_;
}
std::string LiveRelay::recordingText(const std::vector<std::pair<std::string, std::string>>& info) const {
    std::vector<std::pair<std::string, std::string>> all = info;
    for (const Device& d : devs_) {
        const Connection* c = nullptr;
        for (const auto& x : conns_) if (x->name == d.connection) c = x.get();
        all.push_back({"device", d.device + " addr=0x" + hex2(d.addr) + " connection=" + d.connection + (c && c->link ? " (" + c->link->label() + ")" : std::string())});
    }
    std::string s = asmcore::sim::formatRecordingHeader(all);
    for (const RecordedXfer& x : recorded()) s += asmcore::sim::formatRecordedXfer(x);
    return s;
}

void LiveRelay::install(asmcore::sim::Extensions& ext, std::map<std::string, std::string>& kinds) {
    std::shared_ptr<LiveRelay> self = shared_from_this();
    const asmcore::sim::Extensions builtin = asmcore::sim::Extensions::defaults();
    ext.registerDevice("live", [self, builtin](const DeviceSpec& ds, std::string& error) -> std::unique_ptr<I2cDevice> {
        const Device* d = nullptr;
        for (const Device& x : self->devs_) if (x.device == ds.name) d = &x;
        if (!d) { error = "device " + ds.name + " has no live data source"; return nullptr; }
        std::unique_ptr<LiveDevice> dev(new LiveDevice());
        dev->relay = self;
        dev->conn = self->connection(d->connection);
        dev->addr = d->addr;
        dev->onMismatch = d->onMismatch;
        dev->spec = ds;
        // what it would have been (F-4: a device whose description does not make one still gets an empty scripted model)
        DeviceSpec base = ds;
        auto bk = ds.keys.find("base_kind");
        const std::string baseKind = bk != ds.keys.end() && !bk->second.empty() ? bk->second.back() : std::string("scripted");
        base.keys.erase("base_kind");
        base.keys["kind"] = {baseKind};
        std::string ferr;
        auto f = builtin.devices().find(baseKind);
        if (f != builtin.devices().end()) dev->fallback = f->second(base, ferr);
        if (!dev->fallback) {
            DeviceSpec empty;
            empty.name = ds.name;
            empty.addr = ds.addr;
            auto s = builtin.devices().find("scripted");
            if (s != builtin.devices().end()) dev->fallback = s->second(empty, ferr);
        }
        return std::unique_ptr<I2cDevice>(dev.release());
    });
    for (const Device& d : devs_) kinds[d.device] = "live";
}

std::vector<ScanProbe> scanProbesOf(const asmcore::Hardware& hw) {
    std::vector<ScanProbe> v;
    for (const asmcore::HwSensor& s : hw.sensors) {
        if (s.idReg < 0 || s.idReg > 0xFF || s.idValue < 0) continue;
        ScanProbe p;
        p.sensor = s.name;
        p.addr = s.addr;
        p.reg = s.idReg;
        p.value = s.idValue;
        v.push_back(p);
    }
    return v;
}

std::string scanConnection(const asmcore::HwConnection& c, int index, const std::vector<ScanProbe>& probes, std::vector<ScanHit>& out,
                           std::function<bool(int)> progress) {
    out.clear();
    std::shared_ptr<I2cLink> l = acquireLink(c, index);
    if (!l) return "connection type '" + c.type + "' is not supported";
    std::string err;
    const bool wasOpen = l->isOpen();
    if (!wasOpen && !l->open(err)) return err;
    l->setSpeed(c.speed);
    struct Close { std::shared_ptr<I2cLink> l; bool was; ~Close() { if (!was) l->close(); } } closer{l, wasOpen};
    const bool nack = l->reportsNack();
    std::map<int, ScanHit> found;
    for (int a = 0x08; a <= 0x77; a++) {
        if (progress && !progress(a)) break;
        std::vector<uint8_t> rd;
        bool ack = true;
        if (!l->xfer(a, {0x00}, nack ? 1 : 2, rd, ack, err)) return "address 0x" + hex2(a) + ": " + err;
        const bool there = nack ? ack : std::any_of(rd.begin(), rd.end(), [](uint8_t b) { return b != 0xFF; });
        if (!there) continue;
        ScanHit h;
        h.addr = a;
        h.byAck = nack;
        h.bytes = rd;
        found[a] = h;
    }
    for (const ScanProbe& p : probes) {                        // identities: at every address found, and at the sensor's own address
        std::set<int> at;
        for (const auto& f : found) at.insert(f.first);
        if (p.addr >= 0x08 && p.addr <= 0x77) at.insert(p.addr);
        for (int a : at) {
            std::vector<uint8_t> rd;
            bool ack = true;
            if (!l->xfer(a, {(uint8_t)p.reg}, 1, rd, ack, err)) return "address 0x" + hex2(a) + ": " + err;
            if (!ack || rd.empty() || rd[0] != (uint8_t)p.value) continue;
            ScanHit& h = found[a];
            h.addr = a;
            h.byAck = nack;
            h.matches.push_back(p.sensor);
        }
    }
    for (auto& f : found) out.push_back(f.second);
    return std::string();
}

std::string testLinkRead(const asmcore::HwConnection& c, int index, int addr7, int reg, int len, std::vector<uint8_t>& out) {
    std::shared_ptr<I2cLink> l = acquireLink(c, index);
    if (!l) return "connection type '" + c.type + "' is not supported";
    std::string err;
    const bool wasOpen = l->isOpen();
    if (!wasOpen && !l->open(err)) return err;
    bool ack = true;
    std::vector<uint8_t> wr;
    if (reg >= 0) wr.push_back((uint8_t)reg);
    const bool ok = l->xfer(addr7, wr, len, out, ack, err);
    if (!wasOpen) l->close();
    if (!ok) return err;
    if (!ack) return "no answer (NACK) from address 0x" + hex2(addr7);
    return std::string();
}

}  // namespace acide
