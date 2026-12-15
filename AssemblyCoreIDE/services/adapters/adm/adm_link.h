#pragma once
// An I2cLink over one adapter of the AutoDetectDevice library (third_party/AutoDetectDevice-0.3.1, used as released, never modified).
// The anti-corruption layer between the IDE and the library: only this file pair and adm_provider.* include <adm/...>.
//
//   address    the IDE speaks 7-bit addresses; the library's burstRead / burstWrite take the 8-bit write address (addr7 << 1)
//   transfer   planRegisterXfer (xfer_plan.h) decides how a transaction is sent; one it cannot carry fails with its reason
//   errors     the library reports any failure of the vendor's address phase as AckError -- a NACK or a USB failure alike. So after
//              AckError the adapter is asked whether it is still there (isConnected): yes = the device did not answer (NACK), no = the
//              adapter is gone. A CH341 cannot see a NACK at all (R-13): every AckError of a CH341 is a failed transfer.
//   safety     every library call runs inside a catch-all (an exception never leaves this class); one transfer at a time per link.
// The adapter is opened through an Opener, so tests give it a stand-in of adm::IUsbI2cAdapter and no hardware or vendor DLL is needed.
#include <functional>
#include <memory>
#include <mutex>
#include <string>

#include "adapters/i2c_link.h"
#include "adm/Adapter.h"

namespace acide {
namespace adapters {

class AdmLink : public I2cLink {
public:
    using Opener = std::function<std::unique_ptr<adm::IUsbI2cAdapter>(std::string& why)>;
    AdmLink(std::string label, adm::Family family, int khz, bool reportsNack, Opener opener);
    ~AdmLink() override;
    bool open(std::string& error) override;
    void close() override;
    bool isOpen() const override;
    bool setSpeed(int khz) override;
    bool xfer(int addr7, const std::vector<uint8_t>& wr, int rdLen, std::vector<uint8_t>& rd, bool& ack, std::string& error) override;
    std::string label() const override { return label_; }
    bool reportsNack() const override { return nack_; }

private:
    std::string failure(const char* what);            // the library's own words for the last error, with the link's label
    std::string label_;
    adm::Family family_;
    int khz_;
    bool nack_;
    Opener opener_;
    mutable std::mutex m_;
    std::unique_ptr<adm::IUsbI2cAdapter> a_;
};

}  // namespace adapters
}  // namespace acide
