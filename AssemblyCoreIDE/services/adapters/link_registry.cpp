// Link registry: see link_registry.h.
#include "adapters/link_registry.h"

#include "adapters/ch341_sdk_provider.h"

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
    std::shared_ptr<IAdapterProvider> p = provider(type);
    AdapterId id;
    id.type = type;
    id.index = index;
    std::unique_ptr<I2cLink> l = p->makeLink(id, khz);
    if (!l && why) *why = has(type) ? p->type() + ": no link for adapter " + id.key() : notSupported(type);
    return l;
}

std::string LinkRegistry::notSupported(const std::string& type) { return "connection type '" + type + "' is not supported"; }

void registerBuiltInProviders(LinkRegistry& r) {
    r.add(std::make_shared<Ch341SdkProvider>());
}

}  // namespace adapters
}  // namespace acide
