// CH341 through the WCH SDK: see ch341_sdk_provider.h. Moved here unchanged from live_relay.cpp (the adapter layer, P1 of the Edge
// auto-detection plan in AssemblyCoreIDE/docs/IDE_PLAN.md).
#include "adapters/ch341_sdk_provider.h"

#include <algorithm>
#include <atomic>
#include <mutex>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace acide {

namespace {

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

}  // namespace

std::unique_ptr<I2cLink> makeCh341Link(int index, int khz) { return std::unique_ptr<I2cLink>(new Ch341Link(index, khz)); }

std::string ch341Unavailable() {
#ifdef _WIN32
    return ch341Api().loaded ? std::string() : std::string("CH341DLLA64.DLL was not found: install the WCH CH341 driver (CH341PAR) or put the DLL next to the IDE");
#else
    return "CH341 is supported on Windows only (docs/EDGE_SENSORS.md R-16)";
#endif
}

namespace adapters {

bool Ch341SdkProvider::list(std::vector<AdapterInfo>& out, std::string& why) {
    out.clear();
    why = "listing CH341 adapters is not offered: it would open every index (choose the index in the connection's settings)";
    return false;
}

std::unique_ptr<I2cLink> Ch341SdkProvider::makeLink(const AdapterId& id, int khz) {
    if (id.type != type()) return nullptr;
    return makeCh341Link(id.index, khz);
}

}  // namespace adapters
}  // namespace acide
