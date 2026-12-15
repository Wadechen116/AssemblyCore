#pragma once
// The adapters plugged into this PC, kept up to date (docs/EDGE_SENSORS.md 10.18, Edge auto-detection P3).
//
//   hot-plug source (IHotplugSource: the library's watcher, or none)  ->  list every type again (IAdapterProvider::list)
//   ->  compare with the last list: arrived / removed  ->  each adapter's state from the lease book (who uses it)
//
// States: Free (plugged in, nobody uses it), InUse (a debug session, a test read or a scan holds it), Unplugged (held, but no longer
// listed: pulled out while in use). An adapter neither listed nor held is not in the list at all. A type whose provider cannot list
// (not served on this platform, its vendor DLL missing, the CH341 through WCH's SDK) is in problems() instead.
//
// Threads: the hot-plug report comes on the source's thread; the listing runs there (it may take a moment: the vendor DLLs enumerate) and
// the result is applied on the owner's thread through the dispatcher, where every signal fires. rescan() lists on the calling (owner) thread.
// Standard C++17, no vendor or library type: the providers and the hot-plug source are ports.
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "adapters/adapter_types.h"
#include "adapters/hotplug_port.h"
#include "adapters/lease_book.h"
#include "adapters/link_registry.h"
#include "dispatcher.h"
#include "signal.h"

namespace acide {
namespace adapters {

enum class AdapterState { Free, InUse, Unplugged };
const char* adapterStateName(AdapterState s);              // "free" "in use" "unplugged"

struct AdapterStatus {
    AdapterInfo info;
    AdapterState state = AdapterState::Free;
    std::string holders;                                     // "debug, test" ("" when free)
};

class AdapterWatch {
public:
    AdapterWatch(LinkRegistry& registry, std::shared_ptr<IDispatcher> owner, std::shared_ptr<IHotplugSource> hotplug,
                 LeaseBook& book = LeaseBook::instance());
    ~AdapterWatch();
    AdapterWatch(const AdapterWatch&) = delete;
    AdapterWatch& operator=(const AdapterWatch&) = delete;

    // Lists the adapters now and follows plug-ins from then on. False + why when the source cannot watch here (the list is still made, and
    // rescan() refreshes it by hand).
    bool start(std::string& why);
    void stop();                                             // stops following (the list stays as it was)
    bool watching() const { return watching_; }
    std::string hotplugUnavailable() const;                  // "" when this PC can watch

    void rescan();                                           // list every type now, on the calling (owner) thread
    bool scanned() const { return scanned_; }                // at least one list has been made

    const std::vector<AdapterStatus>& adapters() const { return statuses_; }
    std::vector<AdapterStatus> adaptersOf(const std::string& type) const;
    const AdapterStatus* find(const AdapterId& id) const;    // listed, or held while unplugged; null otherwise
    const std::map<std::string, std::string>& problems() const { return problems_; }    // type -> why it cannot be listed

    Signal<const AdapterInfo&> arrived;                      // plugged in (not fired for the first list)
    Signal<const AdapterInfo&> removed;                      // pulled out
    Signal<> changed;                                        // the list or a state changed (after arrived / removed)

private:
    struct Listing {
        std::vector<AdapterInfo> found;
        std::map<std::string, std::string> problems;
    };
    Listing collect();                                       // any thread
    void apply(const Listing& l);                            // owner thread
    void recompute();                                        // owner thread: states from the lease book; fires changed when they differ
    bool restate();                                          // owner thread: states from the lease book; true when they differ

    LinkRegistry& registry_;
    std::shared_ptr<IDispatcher> owner_;
    std::shared_ptr<IHotplugSource> hotplug_;
    LeaseBook& book_;
    int hook_ = 0;
    std::shared_ptr<bool> alive_;
    std::mutex listM_;
    bool watching_ = false, scanned_ = false;
    std::vector<AdapterInfo> listed_;
    std::map<std::string, std::string> problems_;
    std::vector<AdapterStatus> statuses_;
};

}  // namespace adapters
}  // namespace acide
