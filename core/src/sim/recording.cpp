// Recordings (.rec) and the device that answers from one (docs/SIM.md 4e, docs/EDGE_SENSORS.md 10.16, W-9a).
#include <cstdio>
#include <cstdlib>
#include <sstream>

#include "impl.h"

namespace asmcore {
namespace sim {

const char* stopReasonName(StopReason r) {
    switch (r) {
    case StopReason::None: return "none";
    case StopReason::CycleLimit: return "cycle limit";
    case StopReason::InstrLimit: return "instruction limit";
    case StopReason::Breakpoint: return "breakpoint";
    case StopReason::Watchpoint: return "watchpoint";
    case StopReason::Fault: return "fault";
    case StopReason::Idle: return "idle";
    case StopReason::Condition: return "condition";
    case StopReason::Cancelled: return "cancelled";
    case StopReason::TimeLimit: return "time limit";
    case StopReason::DeviceLink: return "device link failed";
    case StopReason::ReplayMismatch: return "replay mismatch";
    }
    return "?";
}

namespace {
std::string hex2(unsigned v) {
    char b[8];
    std::snprintf(b, sizeof b, "%02X", v & 0xFF);
    return b;
}
std::string hexAddr(uint32_t v) {
    char b[16];
    std::snprintf(b, sizeof b, "0x%02X", (unsigned)v);
    return b;
}
bool parseNum(const std::string& t, long long& v, int base = 0) {
    if (t.empty()) return false;
    char* e = nullptr;
    v = std::strtoll(t.c_str(), &e, base);
    return e && *e == 0;
}
}  // namespace

std::string formatRecordingHeader(const std::vector<std::pair<std::string, std::string>>& info) {
    std::string s =
        "# AssemblyCore recording (docs/SIM.md 4e): the transactions the I2C devices answered, in order.\n"
        "# <cycle> <device> R|W <reg>/<addrLen> <len> ack|nack [bytes ...] [src=<what answered>]\n";
    for (const auto& kv : info) s += "#! " + kv.first + " = " + kv.second + "\n";
    return s;
}

std::string formatRecordedXfer(const RecordedXfer& x) {
    std::string s = std::to_string(x.at) + " " + x.device + " " + (x.read ? "R " : "W ") + hexAddr(x.reg) + "/" + std::to_string(x.addrLen) + " " +
                    std::to_string(x.len) + (x.ack ? " ack" : " nack");
    for (uint8_t b : x.data) s += " " + hex2(b);
    if (!x.source.empty()) {
        std::string src = x.source;
        for (char& c : src) if (c == ' ') c = '_';                  // (one token)
        s += " src=" + src;
    }
    return s + "\n";
}

bool parseRecording(const std::string& text, Recording& out, std::string& error) {
    Recording r;
    std::istringstream in(text);
    std::string line;
    int n = 0;
    auto bad = [&](const std::string& m) { error = "line " + std::to_string(n) + ": " + m; return false; };
    while (std::getline(in, line)) {
        n++;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t f = line.find_first_not_of(" \t");
        if (f == std::string::npos) continue;
        if (line.compare(f, 2, "#!") == 0) {
            const std::string kv = line.substr(f + 2);
            const size_t eq = kv.find('=');
            auto trim = [](std::string t) {
                const size_t a = t.find_first_not_of(" \t"), b = t.find_last_not_of(" \t");
                return a == std::string::npos ? std::string() : t.substr(a, b - a + 1);
            };
            if (eq == std::string::npos) return bad("expected #! key = value");
            r.info.push_back({trim(kv.substr(0, eq)), trim(kv.substr(eq + 1))});
            continue;
        }
        if (line[f] == '#') continue;
        std::istringstream ls(line);
        std::vector<std::string> t;
        for (std::string w; ls >> w;) t.push_back(w);
        if (t.size() < 6) return bad("expected <cycle> <device> R|W <reg>/<addrLen> <len> ack|nack [bytes ...]");
        RecordedXfer x;
        long long v = 0;
        if (!parseNum(t[0], v, 10) || v < 0) return bad("the cycle is not a number: " + t[0]);
        x.at = (Cycle)v;
        x.device = t[1];
        if (t[2] != "R" && t[2] != "W" && t[2] != "r" && t[2] != "w") return bad("expected R or W, not " + t[2]);
        x.read = t[2] == "R" || t[2] == "r";
        const size_t sl = t[3].find('/');
        long long a = 0;
        if (sl == std::string::npos || !parseNum(t[3].substr(0, sl), v) || !parseNum(t[3].substr(sl + 1), a, 10) || v < 0 || a < 0 || a > 4)
            return bad("expected <reg>/<addrLen>, e.g. 0x43/1, not " + t[3]);
        x.reg = (uint32_t)v;
        x.addrLen = (int)a;
        if (!parseNum(t[4], v, 10) || v < 0 || v > 4096) return bad("the length is not a number: " + t[4]);
        x.len = (int)v;
        if (t[5] != "ack" && t[5] != "nack") return bad("expected ack or nack, not " + t[5]);
        x.ack = t[5] == "ack";
        for (size_t i = 6; i < t.size(); i++) {
            if (t[i].compare(0, 4, "src=") == 0) { x.source = t[i].substr(4); continue; }
            if (t[i].size() > 2 || !parseNum(t[i], v, 16) || v < 0 || v > 255) return bad("not a byte in hex: " + t[i]);
            x.data.push_back((uint8_t)v);
        }
        if (!x.read && x.data.size() != 1) return bad("a write records the one byte written");
        if (x.read && x.ack && (int)x.data.size() != x.len) return bad("a read of " + std::to_string(x.len) + " byte(s) records " + std::to_string(x.len) + " byte(s)");
        r.xfers.push_back(x);
    }
    out = std::move(r);
    return true;
}

std::string describeXfer(bool read, uint32_t reg, int addrLen, int len, const std::vector<uint8_t>& data) {
    std::string s = std::string(read ? "R " : "W ") + hexAddr(reg) + "/" + std::to_string(addrLen);
    if (read) return s + " len " + std::to_string(len);
    return s + " = " + (data.empty() ? std::string("?") : "0x" + hex2(data[0]));
}

// ---- the device kind "replay" -------------------------------------------------------------------------------------------------------------
// State: [0] the next recorded transaction, [1] 1 = the recording was left (OnMismatch::Virtual): the model answers, [2..] the model's state.
namespace {
class ReplayDevice : public I2cDevice {
public:
    ReplayDevice(const DeviceSpec& spec, ReplaySource src, std::unique_ptr<I2cDevice> model) : spec_(spec), src_(std::move(src)), model_(std::move(model)) {
        const size_t sl = src_.file.find_last_of("/\\");
        label_ = "replay " + (sl == std::string::npos ? src_.file : src_.file.substr(sl + 1));
    }
    void init(std::vector<int64_t>& st) override {
        std::vector<int64_t> m;
        if (model_) model_->init(m);
        st.assign(2, 0);
        st.insert(st.end(), m.begin(), m.end());
    }
    I2cReply read(uint32_t reg, int addrLen, int len, std::vector<int64_t>& st, Cycle now) override {
        return answer(true, reg, addrLen, len, {}, st, now);
    }
    I2cReply write(uint32_t reg, int addrLen, const std::vector<uint8_t>& data, std::vector<int64_t>& st, Cycle now) override {
        return answer(false, reg, addrLen, 1, data, st, now);
    }
    std::string source() const override { return label_; }
    std::string sourceNow(const std::vector<int64_t>& st) const override {
        return st.size() > 1 && st[1] ? "virtual (" + label_ + " left)" : label_;
    }
    std::vector<DeviceFieldValue> fieldsNow(const std::vector<int64_t>& st, Cycle now) const override {
        if (st.size() > 1 && st[1]) return model_ ? withModel(st, [&](std::vector<int64_t>& m) { return model_->fieldsNow(m, now); }) : std::vector<DeviceFieldValue>();
        return decodeDeviceFields(spec_, registersUpTo(st.empty() ? 0 : (size_t)st[0]));
    }
    std::vector<std::string> touchedBy(const std::vector<int64_t>& st, bool rd, uint32_t reg, int addrLen, int len, uint32_t* start) const override {
        if (st.size() > 1 && st[1])
            return model_ ? withModel(st, [&](std::vector<int64_t>& m) { return model_->touchedBy(m, rd, reg, addrLen, len, start); }) : std::vector<std::string>();
        uint32_t ptr = 0;
        registersUpTo(st.empty() ? 0 : (size_t)st[0], &ptr);
        const uint32_t s = rd && addrLen == 0 ? ptr : reg;
        if (start) *start = s;
        if (!rd && addrLen == 0) return {};
        return deviceFieldsIn(spec_, s, rd ? std::max(1, len) : 1);
    }

private:
    template <class F>
    auto withModel(const std::vector<int64_t>& st, F f) const -> decltype(f(std::declval<std::vector<int64_t>&>())) {
        std::vector<int64_t> m(st.begin() + 2, st.end());
        return f(m);
    }
    I2cReply viaModel(bool read, uint32_t reg, int addrLen, int len, const std::vector<uint8_t>& data, std::vector<int64_t>& st, Cycle now) {
        I2cReply r;
        if (!model_) { r.ack = false; return r; }
        std::vector<int64_t> m(st.begin() + 2, st.end());
        r = read ? model_->read(reg, addrLen, len, m, now) : model_->write(reg, addrLen, data, m, now);
        st.resize(2);
        st.insert(st.end(), m.begin(), m.end());
        return r;
    }
    I2cReply answer(bool read, uint32_t reg, int addrLen, int len, const std::vector<uint8_t>& data, std::vector<int64_t>& st, Cycle now) {
        if (st.size() < 2) init(st);
        if (st[1]) return viaModel(read, reg, addrLen, len, data, st, now);
        const size_t i = (size_t)st[0];
        std::string why;
        if (i >= src_.xfers.size()) why = "the recording has no more transactions (" + std::to_string(src_.xfers.size()) + " used); the program sent " + describeXfer(read, reg, addrLen, len, data);
        else {
            const RecordedXfer& x = src_.xfers[i];
            const bool same = x.read == read && x.reg == reg && x.addrLen == addrLen && (read ? x.len == len : (!x.data.empty() && !data.empty() && x.data[0] == data[0]));
            if (!same) why = "transaction " + std::to_string(i + 1) + " of the recording is " + describeXfer(x.read, x.reg, x.addrLen, x.len, x.data) + " (cycle " +
                             std::to_string(x.at) + "); the program sent " + describeXfer(read, reg, addrLen, len, data);
        }
        if (!why.empty()) {
            if (src_.onMismatch == ReplaySource::OnMismatch::Stop) { I2cReply r; r.ack = false; r.mismatch = why; return r; }
            st[1] = 1;
            I2cReply r = viaModel(read, reg, addrLen, len, data, st, now);
            r.warning = why + "; the device's own model answers from now on";
            return r;
        }
        const RecordedXfer& x = src_.xfers[i];
        st[0] = (int64_t)i + 1;
        I2cReply r;
        r.ack = x.ack;
        if (read && x.ack) r.data = x.data;
        return r;
    }
    // The registers as the recorded transactions before `n` left them (what the card decodes), and the register pointer.
    std::map<uint32_t, uint8_t> registersUpTo(size_t n, uint32_t* ptrOut = nullptr) const {
        std::map<uint32_t, uint8_t> regs;
        uint32_t ptr = 0;
        for (size_t i = 0; i < n && i < src_.xfers.size(); i++) {
            const RecordedXfer& x = src_.xfers[i];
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
    DeviceSpec spec_;
    ReplaySource src_;
    std::unique_ptr<I2cDevice> model_;
    std::string label_;
};
}  // namespace

std::unique_ptr<I2cDevice> makeReplayDevice(const DeviceSpec& spec, const ReplaySource& src, std::unique_ptr<I2cDevice> model) {
    return std::unique_ptr<I2cDevice>(new ReplayDevice(spec, src, std::move(model)));
}

}  // namespace sim
}  // namespace asmcore
