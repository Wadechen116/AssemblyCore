// AutoDetectDevice link: see adm_link.h.
#include "adapters/adm/adm_link.h"

#include <algorithm>

#include "adapters/xfer_plan.h"

namespace acide {
namespace adapters {

AdmLink::AdmLink(std::string label, adm::Family family, int khz, bool reportsNack, Opener opener)
    : label_(std::move(label)), family_(family), khz_(khz), nack_(reportsNack), opener_(std::move(opener)) {}

AdmLink::~AdmLink() { close(); }

bool AdmLink::open(std::string& error) {
    std::lock_guard<std::mutex> g(m_);
    if (a_) return true;
    std::string why;
    try {
        a_ = opener_ ? opener_(why) : nullptr;
        if (a_ && !a_->isOpen()) a_.reset();
        if (a_) a_->setSpeed((uint32_t)std::max(1, khz_));
    } catch (...) {
        a_.reset();
        why = "the adapter library failed while opening it";
    }
    if (!a_) {
        error = label_ + ": " + (why.empty() ? std::string("cannot be opened (plugged in? driver installed?)") : why);
        return false;
    }
    return true;
}

void AdmLink::close() {
    std::lock_guard<std::mutex> g(m_);
    if (!a_) return;
    try { a_->close(); } catch (...) {}
    a_.reset();
}

bool AdmLink::isOpen() const {
    std::lock_guard<std::mutex> g(m_);
    return (bool)a_;
}

bool AdmLink::setSpeed(int khz) {
    std::lock_guard<std::mutex> g(m_);
    khz_ = khz;
    if (!a_) return true;                                               // applied when it opens
    try { return a_->setSpeed((uint32_t)std::max(1, khz)); } catch (...) { return false; }
}

std::string AdmLink::failure(const char* what) {
    std::string s;
    try { s = a_ ? a_->lastErrorString() : std::string(); } catch (...) {}
    return label_ + ": " + what + (s.empty() ? std::string() : " (" + s + ")");
}

bool AdmLink::xfer(int addr7, const std::vector<uint8_t>& wr, int rdLen, std::vector<uint8_t>& rd, bool& ack, std::string& error) {
    std::lock_guard<std::mutex> g(m_);
    ack = true;
    rd.assign((size_t)std::max(0, rdLen), 0xFF);
    if (!a_) { error = label_ + " is not open"; return false; }
    const XferPlan p = planRegisterXfer(wr, rdLen);
    if (p.kind == XferPlan::Unsupported) { error = label_ + " cannot send " + p.why; return false; }
    const uint8_t addr8 = (uint8_t)((addr7 & 0x7F) << 1);
    bool ok = false;
    try {
        a_->clearError();
        if (p.kind == XferPlan::Write)
            ok = a_->burstWrite(addr8, p.reg, p.data.data(), (uint16_t)p.data.size(), false);
        else
            ok = a_->burstRead(addr8, p.reg, rd.data(), (uint16_t)p.readLen, p.kind == XferPlan::Read16);
        if (ok) return true;
        const adm::AdapterError e = a_->lastError();
        if (e == adm::AdapterError::AckError && family_ != adm::Family::CH341 && a_->isConnected()) {
            ack = false;                                                // still there: the device did not answer
            std::fill(rd.begin(), rd.end(), (uint8_t)0xFF);
            return true;
        }
        if (e == adm::AdapterError::AckError || e == adm::AdapterError::NotOpened || e == adm::AdapterError::DeviceNotFound)
            error = a_->isConnected() ? failure("the transfer failed") : label_ + " is gone (unplugged?)";
        else
            error = failure("the transfer failed");
    } catch (...) {
        error = label_ + ": the adapter library failed during the transfer";
    }
    return false;
}

}  // namespace adapters
}  // namespace acide
