#pragma once
// The port of one adapter family (Ports and Adapters): what the IDE needs from "something that reaches USB-to-I2C adapters of type T".
// One implementation per way of reaching them -- the vendor's SDK (ch341_sdk_provider), a detection library, a fake for tests -- registered
// in the LinkRegistry under the connection type it serves. Only the file that implements a provider may include the vendor's or the
// library's headers (AssemblyCoreIDE/docs/ARCHITECTURE.md, dependency rule of the adapter layer).
#include <memory>
#include <string>
#include <vector>

#include "adapters/adapter_types.h"
#include "adapters/i2c_link.h"

namespace acide {
namespace adapters {

class IAdapterProvider {
public:
    virtual ~IAdapterProvider() {}
    virtual std::string type() const = 0;                               // the connection type it serves: "ch341"
    // "" when it can work on this PC, otherwise why not (not Windows, the vendor DLL is missing). Cheap; may load the DLL once.
    virtual std::string unavailable() const = 0;
    // The adapters of this family plugged in now. false + why: this provider cannot list them (then `out` is empty).
    virtual bool list(std::vector<AdapterInfo>& out, std::string& why) = 0;
    // A link to one adapter, not opened yet. Null when this provider cannot make one for `id` (wrong type).
    virtual std::unique_ptr<I2cLink> makeLink(const AdapterId& id, int khz) = 0;
};

// The provider of a type nobody serves (or a family switched off): makes nothing and says why. Callers never need a null check.
class NullProvider : public IAdapterProvider {
public:
    NullProvider(std::string type, std::string why) : type_(std::move(type)), why_(std::move(why)) {}
    std::string type() const override { return type_; }
    std::string unavailable() const override { return why_; }
    bool list(std::vector<AdapterInfo>& out, std::string& why) override { out.clear(); why = why_; return false; }
    std::unique_ptr<I2cLink> makeLink(const AdapterId&, int) override { return nullptr; }
private:
    std::string type_, why_;
};

}  // namespace adapters
}  // namespace acide
