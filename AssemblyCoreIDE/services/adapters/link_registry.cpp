// Link registry: see link_registry.h.
#include "adapters/link_registry.h"

#include "adapters/ch341_sdk_provider.h"
#include "asmcore/hardware.h"
#ifdef ACIDE_WITH_ADM
#include "adapters/adm/adm_hotplug.h"
#include "adapters/adm/adm_provider.h"
#endif

namespace acide {
namespace adapters {

LinkRegistry& LinkRegistry::instance() {
    static LinkRegistry* r = [] {
        LinkRegistry* x = new LinkRegistry();                           // never destroyed: links may outlive static destruction order
        registerBuiltInProviders(*x);
        return x;
    }();
    return *r;
}

std::shared_ptr<IAdapterProvider> LinkRegistry::add(std::shared_ptr<IAdapterProvider> p) {
    if (!p) return nullptr;
    std::lock_guard<std::mutex> g(m_);
    std::shared_ptr<IAdapterProvider>& slot = byType_[p->type()];
    std::shared_ptr<IAdapterProvider> old = slot;
    slot = std::move(p);
    return old;
}

void LinkRegistry::remove(const std::string& type) {
    std::lock_guard<std::mutex> g(m_);
    byType_.erase(type);
}

std::shared_ptr<IAdapterProvider> LinkRegistry::provider(const std::string& type) const {
    {
        std::lock_guard<std::mutex> g(m_);
        auto it = byType_.find(type);
        if (it != byType_.end() && it->second) return it->second;
    }
    return std::make_shared<NullProvider>(type, notSupported(type));
}

bool LinkRegistry::has(const std::string& type) const {
    std::lock_guard<std::mutex> g(m_);
    auto it = byType_.find(type);
    return it != byType_.end() && it->second;
}

std::vector<std::string> LinkRegistry::types() const {
    std::lock_guard<std::mutex> g(m_);
    std::vector<std::string> v;
    for (const auto& e : byType_) if (e.second) v.push_back(e.first);
    return v;
}

std::unique_ptr<I2cLink> LinkRegistry::makeLink(const std::string& type, int index, int khz, std::string* why) const {
    AdapterId id;
    id.type = type;
    id.index = index;
    return makeLink(id, khz, why);
}

std::unique_ptr<I2cLink> LinkRegistry::makeLink(const AdapterId& id, int khz, std::string* why) const {
    std::shared_ptr<IAdapterProvider> p = provider(id.type);
    std::unique_ptr<I2cLink> l = p->makeLink(id, khz);
    if (!l && why) {
        const std::string u = p->unavailable();
        *why = !u.empty() ? u : has(id.type) ? p->type() + ": no link for adapter " + id.key() : notSupported(id.type);
    }
    return l;
}

std::string LinkRegistry::notSupported(const std::string& type) { return "connection type '" + type + "' is not supported"; }

void registerBuiltInProviders(LinkRegistry& r) {
#ifdef ACIDE_WITH_ADM
    registerAdmProviders(r);
#else
    r.add(std::make_shared<Ch341SdkProvider>());
    for (const asmcore::HwConnectionType& t : asmcore::hwConnectionTypes())
        if (!r.has(t.name))
            r.add(std::make_shared<NullProvider>(t.name, t.title + " needs the Windows build of the IDE with the AutoDetectDevice library"
#ifndef _WIN32
                                                                   " (it is not supported on this platform)"
#endif
                                                         ));
#endif
}

std::shared_ptr<IHotplugSource> makeBuiltInHotplug() {
#ifdef ACIDE_WITH_ADM
    return makeAdmHotplug();
#else
    return std::make_shared<NullHotplug>("watching for adapters being plugged in needs the Windows build of the IDE with the AutoDetectDevice library");
#endif
}

bool builtWithAdapterLibrary() {
#ifdef ACIDE_WITH_ADM
    return true;
#else
    return false;
#endif
}

std::string selectCh341Driver(LinkRegistry& r, const std::string& driver) {
#ifdef ACIDE_WITH_ADM
    if (driver != "sdk") {
        r.add(admCh341Provider());
        return "library";
    }
#else
    (void)driver;
#endif
    r.add(std::make_shared<Ch341SdkProvider>());
    return "sdk";
}

}  // namespace adapters
}  // namespace acide
