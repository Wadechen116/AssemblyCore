#pragma once
// Which provider serves which connection type (Registry + Factory). The live relay asks it for a link instead of naming an adapter family,
// so a new family is a registration, not an edit of the relay (open/closed). The built-in providers are registered the first time the
// registry is used; a test may replace one or add a fake type.
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "adapters/adapter_port.h"
#include "adapters/hotplug_port.h"

namespace acide {
namespace adapters {

class LinkRegistry {
public:
    // The registry the IDE uses, with the built-in providers in it.
    static LinkRegistry& instance();

    // Adds `p` for p->type(), replacing a provider already there (returns that one, so a test can put it back).
    std::shared_ptr<IAdapterProvider> add(std::shared_ptr<IAdapterProvider> p);
    // Removes the provider of `type`; a later provider() of it gives a NullProvider.
    void remove(const std::string& type);
    // The provider of `type`; never null (a NullProvider that says the type is not supported).
    std::shared_ptr<IAdapterProvider> provider(const std::string& type) const;
    bool has(const std::string& type) const;
    std::vector<std::string> types() const;                             // registered, sorted

    // A link of `type` to the adapter with this index on this PC; null + why when the type is not served.
    std::unique_ptr<I2cLink> makeLink(const std::string& type, int index, int khz, std::string* why = nullptr) const;
    // A link to this adapter (by its serial number when the id has one, otherwise by index); null + why when the type is not served.
    std::unique_ptr<I2cLink> makeLink(const AdapterId& id, int khz, std::string* why = nullptr) const;

    static std::string notSupported(const std::string& type);           // "connection type 'x' is not supported"

private:
    mutable std::mutex m_;
    std::map<std::string, std::shared_ptr<IAdapterProvider>> byType_;
};

// The built-in providers: what instance() starts with. A function of its own so a test can build a registry like the IDE's.
//   built with ACIDE_WITH_ADM (Windows + third_party/AutoDetectDevice-0.3.1): every type of the core's table through the library, CH341
//     through the library too (selectCh341Driver switches it to WCH's SDK)
//   otherwise: ch341 through WCH's SDK (it says itself when it cannot work here); the other types get a NullProvider that says why
void registerBuiltInProviders(LinkRegistry& r);

// Where the IDE learns that a USB device was plugged in or pulled out: the library's watcher (adm::HotplugWatcher) in a build with it,
// otherwise a NullHotplug that says why (the adapter list is then refreshed by hand).
std::shared_ptr<IHotplugSource> makeBuiltInHotplug();

// Whether this build has the AutoDetectDevice library (ACIDE_WITH_ADM).
bool builtWithAdapterLibrary();
// Which code reaches a CH341 (setting live.ch341_driver): "library" (AutoDetectDevice; only in a build with it) or "sdk" (WCH's
// CH341DLLA64.DLL directly). Links opened from then on use it. Any value but "sdk" means the library (the default); a build without the
// library always uses the SDK.
// Returns the driver now in use.
std::string selectCh341Driver(LinkRegistry& r, const std::string& driver);

}  // namespace adapters
}  // namespace acide
