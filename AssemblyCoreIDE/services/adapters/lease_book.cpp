// Who uses which adapter: see lease_book.h.
#include "adapters/lease_book.h"

#include <algorithm>

namespace acide {
namespace adapters {

LeaseBook& LeaseBook::instance() {
    static LeaseBook* b = new LeaseBook();             // never destroyed: leases may be given back during static destruction
    return *b;
}

LeaseBook::Lease::~Lease() {
    if (book_) book_->give(n_);
}

LeaseBook::LeasePtr LeaseBook::take(const AdapterId& id, const std::string& holder, const std::string& label) {
    int n;
    {
        std::lock_guard<std::mutex> g(m_);
        n = ++next_;
        leases_[n] = Entry{id, holder, label};
    }
    fire();
    return LeasePtr(new Lease(this, n, id, holder));
}

void LeaseBook::give(int n) {
    {
        std::lock_guard<std::mutex> g(m_);
        if (!leases_.erase(n)) return;
    }
    fire();
}

std::vector<LeaseBook::Held> LeaseBook::held() const {
    std::lock_guard<std::mutex> g(m_);
    std::vector<Held> v;
    for (const auto& e : leases_) {
        auto it = std::find_if(v.begin(), v.end(), [&](const Held& h) { return sameAdapter(h.id, e.second.id); });
        if (it == v.end()) {
            Held h;
            h.id = e.second.id;
            h.label = e.second.label;
            v.push_back(h);
            it = v.end() - 1;
        }
        if (it->id.serial.empty() && !e.second.id.serial.empty()) it->id = e.second.id;     // the more exact id wins
        if (it->label.empty()) it->label = e.second.label;
        if (std::find(it->holders.begin(), it->holders.end(), e.second.holder) == it->holders.end()) it->holders.push_back(e.second.holder);
    }
    return v;
}

std::string LeaseBook::holdersOf(const AdapterId& id) const {
    std::string s;
    for (const Held& h : held()) {
        if (!sameAdapter(h.id, id)) continue;
        for (const std::string& x : h.holders) s += (s.empty() ? "" : ", ") + x;
    }
    return s;
}

int LeaseBook::onChange(std::function<void()> f) {
    std::lock_guard<std::mutex> g(m_);
    hooks_[++nextHook_] = std::move(f);
    return nextHook_;
}

void LeaseBook::removeOnChange(int id) {
    std::lock_guard<std::mutex> g(m_);
    hooks_.erase(id);
}

void LeaseBook::fire() {
    std::map<int, std::function<void()>> copy;
    {
        std::lock_guard<std::mutex> g(m_);
        copy = hooks_;
    }
    for (auto& h : copy) if (h.second) h.second();
}

}  // namespace adapters
}  // namespace acide
