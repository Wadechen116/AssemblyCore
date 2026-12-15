// The adapters plugged into this PC: see adapter_watch.h.
#include "adapters/adapter_watch.h"

#include <algorithm>

#include "asmcore/hardware.h"

namespace acide {
namespace adapters {

const char* adapterStateName(AdapterState s) {
    switch (s) {
        case AdapterState::Free: return "free";
        case AdapterState::InUse: return "in use";
        case AdapterState::Unplugged: return "unplugged";
    }
    return "?";
}

namespace {
int typeOrder(const std::string& t) {
    const auto& v = asmcore::hwConnectionTypes();
    for (size_t i = 0; i < v.size(); i++) if (v[i].name == t) return (int)i;
    return (int)v.size();
}
bool before(const AdapterInfo& a, const AdapterInfo& b) {
    const int ta = typeOrder(a.id.type), tb = typeOrder(b.id.type);
    if (ta != tb) return ta < tb;
    if (a.id.index != b.id.index) return a.id.index < b.id.index;
    return a.id.serial < b.id.serial;
}
std::string signature(const std::vector<AdapterStatus>& v) {
    std::string s;
    for (const AdapterStatus& a : v) s += a.info.id.key() + "|" + a.info.label + "|" + adapterStateName(a.state) + "|" + a.holders + "\n";
    return s;
}
}  // namespace

AdapterWatch::AdapterWatch(LinkRegistry& registry, std::shared_ptr<IDispatcher> owner, std::shared_ptr<IHotplugSource> hotplug, LeaseBook& book)
    : registry_(registry), owner_(std::move(owner)), hotplug_(hotplug ? std::move(hotplug) : std::make_shared<NullHotplug>()), book_(book),
      alive_(std::make_shared<bool>(true)) {
    std::weak_ptr<bool> alive = alive_;
    std::shared_ptr<IDispatcher> d = owner_;
    hook_ = book_.onChange([this, alive, d] {                // any thread: bring it to the owner's
        if (!d || alive.expired()) return;
        d->post([this, alive] {
            if (!alive.expired()) recompute();
        });
    });
}

AdapterWatch::~AdapterWatch() {
    stop();
    book_.removeOnChange(hook_);
    alive_.reset();
}

std::string AdapterWatch::hotplugUnavailable() const { return hotplug_->unavailable(); }

bool AdapterWatch::start(std::string& why) {
    why.clear();
    rescan();
    if (watching_) return true;
    why = hotplug_->unavailable();
    if (!why.empty()) return false;
    std::weak_ptr<bool> alive = alive_;
    std::shared_ptr<IDispatcher> d = owner_;
    watching_ = hotplug_->start([this, alive, d] {          // the source's thread: list there, apply on the owner's
        if (alive.expired()) return;
        Listing l = collect();
        if (!d) return;
        d->post([this, alive, l] {
            if (!alive.expired()) apply(l);
        });
    });
    if (!watching_) why = "the hot-plug watcher could not be started";
    return watching_;
}

void AdapterWatch::stop() {
    if (!watching_) return;
    hotplug_->stop();
    watching_ = false;
}

void AdapterWatch::rescan() { apply(collect()); }

AdapterWatch::Listing AdapterWatch::collect() {
    std::lock_guard<std::mutex> g(listM_);                   // one listing at a time (the vendor DLLs do not like two)
    Listing l;
    for (const std::string& t : registry_.types()) {
        std::vector<AdapterInfo> found;
        std::string why;
        bool ok = false;
        try {
            ok = registry_.provider(t)->list(found, why);
        } catch (...) {
            why = t + ": listing failed";
        }
        if (!ok) {
            l.problems[t] = why.empty() ? t + ": cannot be listed" : why;
            continue;
        }
        for (AdapterInfo& a : found) {
            if (a.id.type.empty()) a.id.type = t;
            l.found.push_back(a);
        }
    }
    std::sort(l.found.begin(), l.found.end(), before);
    return l;
}

void AdapterWatch::apply(const Listing& l) {
    std::vector<AdapterInfo> in, out;
    const bool first = !scanned_;
    for (const AdapterInfo& a : l.found)
        if (std::none_of(listed_.begin(), listed_.end(), [&](const AdapterInfo& b) { return sameAdapter(a.id, b.id); })) in.push_back(a);
    for (const AdapterInfo& b : listed_)
        if (std::none_of(l.found.begin(), l.found.end(), [&](const AdapterInfo& a) { return sameAdapter(a.id, b.id); })) out.push_back(b);
    const bool problemsChanged = problems_ != l.problems;
    listed_ = l.found;
    problems_ = l.problems;
    scanned_ = true;
    const bool differ = restate();
    if (!first) {
        for (const AdapterInfo& a : out) removed.fire(a);
        for (const AdapterInfo& a : in) arrived.fire(a);
    }
    if (differ || problemsChanged || first) changed.fire();
}

void AdapterWatch::recompute() {
    if (restate()) changed.fire();
}

bool AdapterWatch::restate() {
    std::vector<AdapterStatus> v;
    const std::vector<LeaseBook::Held> held = book_.held();
    for (const AdapterInfo& a : listed_) {
        AdapterStatus s;
        s.info = a;
        for (const LeaseBook::Held& h : held) {
            if (!sameAdapter(h.id, a.id)) continue;
            for (const std::string& x : h.holders) s.holders += (s.holders.empty() ? "" : ", ") + x;
        }
        s.state = s.holders.empty() ? AdapterState::Free : AdapterState::InUse;
        v.push_back(s);
    }
    if (scanned_) {
        for (const LeaseBook::Held& h : held) {
            if (problems_.count(h.id.type) || !registry_.has(h.id.type)) continue;      // a type that cannot be listed: its presence is unknown
            if (std::any_of(listed_.begin(), listed_.end(), [&](const AdapterInfo& a) { return sameAdapter(h.id, a.id); })) continue;
            AdapterStatus s;
            s.info.id = h.id;
            s.info.label = !h.label.empty() ? h.label : h.id.type + " " + (h.id.serial.empty() ? "#" + std::to_string(h.id.index) : h.id.serial);
            const asmcore::HwConnectionType* t = asmcore::findHwConnectionType(h.id.type);
            s.info.reportsNack = t ? t->reportsNack : true;
            s.state = AdapterState::Unplugged;
            for (const std::string& x : h.holders) s.holders += (s.holders.empty() ? "" : ", ") + x;
            v.push_back(s);
        }
    }
    std::stable_sort(v.begin(), v.end(), [](const AdapterStatus& a, const AdapterStatus& b) { return before(a.info, b.info); });
    const bool differ = signature(v) != signature(statuses_);
    statuses_ = std::move(v);
    return differ;
}

std::vector<AdapterStatus> AdapterWatch::adaptersOf(const std::string& type) const {
    std::vector<AdapterStatus> v;
    for (const AdapterStatus& s : statuses_) if (s.info.id.type == type) v.push_back(s);
    return v;
}

const AdapterStatus* AdapterWatch::find(const AdapterId& id) const {
    for (const AdapterStatus& s : statuses_) if (sameAdapter(s.info.id, id)) return &s;
    return nullptr;
}

}  // namespace adapters
}  // namespace acide
