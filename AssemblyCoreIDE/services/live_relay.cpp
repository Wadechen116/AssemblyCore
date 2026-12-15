// Live relay: see live_relay.h and docs/EDGE_SENSORS.md 10.6 / W-9g.
#include "live_relay.h"

#include <algorithm>
#include <set>
#include <cstdio>

#include "adapters/lease_book.h"
#include "adapters/link_registry.h"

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

// ---- links are shared: a second session (stop + start) or the designer's test read reuse the open adapter ------------------------------
std::mutex g_poolMutex;
std::map<std::string, std::weak_ptr<I2cLink>> g_pool;
LinkMaker g_maker;

// The link of a connection: null + why when its type is not served here (unknown, other platform, vendor library missing).
// The link comes with a lease in the IDE's lease book (adapters/lease_book.h) naming `holder`: what the caller gets is the shared link plus
// its own lease, given back when the caller lets go (an aliasing shared_ptr; the pool keeps only the link).
struct Held {
    std::shared_ptr<I2cLink> link;
    adapters::LeaseBook::LeasePtr lease;
};
std::shared_ptr<I2cLink> withLease(std::shared_ptr<I2cLink> l, const adapters::AdapterId& id, const std::string& holder) {
    if (!l) return l;
    std::shared_ptr<Held> h = std::make_shared<Held>();
    h->link = l;
    h->lease = adapters::LeaseBook::instance().take(id, holder, l->label());
    return std::shared_ptr<I2cLink>(h, l.get());
}
std::shared_ptr<I2cLink> acquireLink(const asmcore::HwConnection& c, const adapters::AdapterPick& pick, const std::string& holder,
                                     std::string* why = nullptr) {
    const adapters::AdapterId id = pick.idOf(c.type);
    std::shared_ptr<I2cLink> l;
    {
        std::lock_guard<std::mutex> g(g_poolMutex);
        if (g_maker) {
            l = g_maker(c, pick.index);
            if (!l && why) *why = adapters::LinkRegistry::notSupported(c.type);
        } else {
            const std::string key = id.key();
            l = g_pool[key].lock();
            if (l) l->setSpeed(c.speed);
            else {
                std::string w;
                l.reset(adapters::LinkRegistry::instance().makeLink(id, c.speed, &w).release());   // null: not served here
                if (!l && why) *why = w;
                if (l) g_pool[key] = l;
            }
        }
    }
    return withLease(l, id, holder);                          // outside the pool lock: the book's hooks may post to the UI
}

// The adapter of `l` was pulled out: its USB handle is dead, also once the adapter is plugged in again. The pool forgets it, so the next
// session (or test read, or scan) makes a link of its own -- even while an old simulator still holds this one (stop + start at once).
void forgetPooled(const adapters::AdapterId& id, const I2cLink* l) {
    std::lock_guard<std::mutex> g(g_poolMutex);
    auto it = g_pool.find(id.key());
    if (it != g_pool.end() && it->second.lock().get() == l) g_pool.erase(it);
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
        if (conn && conn->unplugged.load()) return linkLabel() + " (unplugged)";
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

void setLinkMakerForTests(LinkMaker m) {
    std::lock_guard<std::mutex> g(g_poolMutex);
    g_maker = std::move(m);
}

std::string liveIndexKey(const std::string& projectFile, const std::string& connection) { return "live.index." + projectFile + "." + connection; }
std::string liveSerialKey(const std::string& projectFile, const std::string& connection) { return "live.serial." + projectFile + "." + connection; }

// ---- LiveRelay ---------------------------------------------------------------------------------------------------------------------------
std::shared_ptr<LiveRelay> LiveRelay::fromHardware(const asmcore::Hardware& hw, std::function<adapters::AdapterPick(const std::string&)> index) {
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
            const adapters::AdapterPick pick = index ? index(c->name) : adapters::AdapterPick();
            cn->index = pick.index;
            cn->serial = pick.serial;
            cn->link = acquireLink(*c, pick, "debug", &cn->noLink);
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
        if (!c->link) err = c->noLink.empty() ? adapters::LinkRegistry::notSupported(c->type) : c->noLink;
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

std::vector<std::string> LiveRelay::adapterRemoved(const adapters::AdapterId& id) {
    std::vector<std::string> v;
    for (auto& c : conns_) {
        if (c->unplugged || !adapters::sameAdapter(c->adapter(), id)) continue;
        c->unplugged = true;
        if (c->link) forgetPooled(c->adapter(), c->link.get());
        v.push_back(c->name);
    }
    return v;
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

std::string scanConnection(const asmcore::HwConnection& c, const adapters::AdapterPick& pick, const std::vector<ScanProbe>& probes,
                           std::vector<ScanHit>& out, std::function<bool(int)> progress) {
    out.clear();
    std::string noLink;
    std::shared_ptr<I2cLink> l = acquireLink(c, pick, "scan", &noLink);
    if (!l) return noLink.empty() ? adapters::LinkRegistry::notSupported(c.type) : noLink;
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

std::string testLinkRead(const asmcore::HwConnection& c, const adapters::AdapterPick& pick, int addr7, int reg, int len, std::vector<uint8_t>& out) {
    std::string noLink;
    std::shared_ptr<I2cLink> l = acquireLink(c, pick, "test", &noLink);
    if (!l) return noLink.empty() ? adapters::LinkRegistry::notSupported(c.type) : noLink;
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
