#pragma once
// CH341 through WCH's own SDK (CH341DLLA64.DLL, bound with LoadLibrary): the provider of connection type "ch341". The only file that talks to
// the vendor DLL is ch341_sdk_provider.cpp. A CH341 cannot see a NACK (docs/EDGE_SENSORS.md R-13); Windows only (R-16).
#include <memory>
#include <string>

#include "adapters/adapter_port.h"

namespace acide {

// A CH341 (index 0..3 as the WCH driver numbers them). The DLL is loaded the first time one is opened.
std::unique_ptr<I2cLink> makeCh341Link(int index, int khz);
// Whether CH341 support can work on this PC: "" = yes, otherwise why not (not Windows, CH341DLLA64.DLL not found).
std::string ch341Unavailable();

namespace adapters {

class Ch341SdkProvider : public IAdapterProvider {
public:
    std::string type() const override { return "ch341"; }
    std::string unavailable() const override { return ch341Unavailable(); }
    // Not offered: finding which indexes hold a CH341 means opening each one, and opening an index another part of the IDE holds would
    // disturb it. The adapter in use is chosen by its index (the local setting live.index.*).
    bool list(std::vector<AdapterInfo>& out, std::string& why) override;
    std::unique_ptr<I2cLink> makeLink(const AdapterId& id, int khz) override;
};

}  // namespace adapters
}  // namespace acide
