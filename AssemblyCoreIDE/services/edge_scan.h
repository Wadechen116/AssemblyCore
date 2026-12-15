#pragma once
// A bus scan in the background (Edge auto-detection P4, docs/EDGE_SENSORS.md 10.19): scanConnection (live_relay.h) on a thread of its own, so
// the window stays responsive while 112 addresses are tried; progress and the result come back on the owner's thread through the dispatcher.
// The link it uses carries the lease "scan" like any other (adapters/lease_book.h). Standard C++17.
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "dispatcher.h"
#include "live_relay.h"

namespace acide {

class EdgeScan {
public:
    using Done = std::function<void(const std::string& error, const std::vector<ScanHit>& hits)>;
    explicit EdgeScan(std::shared_ptr<IDispatcher> owner);
    ~EdgeScan();                                         // stops a scan in progress and waits for it; its result is not delivered
    EdgeScan(const EdgeScan&) = delete;
    EdgeScan& operator=(const EdgeScan&) = delete;

    // Starts a scan of the adapter `pick` with the connection's type and speed. `progress(addr)` and `done` run on the owner's thread.
    // False when a scan is already running.
    bool start(const asmcore::HwConnection& c, const adapters::AdapterPick& pick, std::vector<ScanProbe> probes, std::function<void(int addr)> progress,
               Done done);
    // The address loop stops at the next address; the identity checks at each sensor's default address still run (a few reads), so a
    // stopped scan can still report a sensor sitting where it usually is. `done` still comes, with what was found.
    void cancel();
    bool running() const { return running_; }

private:
    void join();
    std::shared_ptr<IDispatcher> owner_;
    std::shared_ptr<bool> alive_;
    std::atomic<bool> cancel_{false};
    bool running_ = false;
    std::thread t_;
};

}  // namespace acide
