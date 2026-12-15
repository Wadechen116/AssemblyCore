#pragma once
// Who uses which adapter now (docs/EDGE_SENSORS.md 10.18, Edge auto-detection P3). Every link the IDE hands out (live_relay.cpp acquireLink)
// carries a Lease naming its holder -- "debug" (a debug session relays devices over it), "test" (the Hardware Designer's [Test connection]),
// "scan" ([Scan bus]) -- and gives it back when the holder lets go of the link. The adapter list (adapter_watch.h) reads the book to tell an
// adapter in use from a free one, and one pulled out while in use from one that is simply gone.
//
// Several holders may share one adapter (they share its link; the link serialises the transfers). The book does not refuse anyone: the
// library already refuses a second claim of a device it opened, and listing never touches an adapter in use (AutoDetectDevice 0.3.1,
// enumerators probe a held index without opening it). Thread-safe; `changed` hooks run on the thread that took or gave back the lease.
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "adapters/adapter_types.h"

namespace acide {
namespace adapters {

class LeaseBook {
public:
    static LeaseBook& instance();                       // the IDE's book (tests may make their own)

    // Held while it exists; given back when the last copy goes.
    class Lease {
    public:
        ~Lease();
        const AdapterId& id() const { return id_; }
        const std::string& holder() const { return holder_; }
    private:
        friend class LeaseBook;
        Lease(LeaseBook* b, int n, AdapterId id, std::string holder) : book_(b), n_(n), id_(std::move(id)), holder_(std::move(holder)) {}
        LeaseBook* book_;
        int n_;
        AdapterId id_;
        std::string holder_;
    };
    using LeasePtr = std::shared_ptr<Lease>;

    LeasePtr take(const AdapterId& id, const std::string& holder, const std::string& label = std::string());

    struct Held {
        AdapterId id;
        std::string label;                              // the link's label, for an adapter no longer listed ("CH347 #0")
        std::vector<std::string> holders;               // in the order they took it, no repeats
    };
    std::vector<Held> held() const;                     // one entry per adapter (ids that name the same adapter are merged)
    // The holders of this adapter, "" when nobody holds it ("debug, test").
    std::string holdersOf(const AdapterId& id) const;

    int onChange(std::function<void()> f);
    void removeOnChange(int id);

private:
    void give(int n);
    void fire();
    struct Entry { AdapterId id; std::string holder, label; };
    mutable std::mutex m_;
    std::map<int, Entry> leases_;
    int next_ = 0;
    std::map<int, std::function<void()>> hooks_;
    int nextHook_ = 0;
};

}  // namespace adapters
}  // namespace acide
