// A bus scan in the background: see edge_scan.h.
#include "edge_scan.h"

namespace acide {

EdgeScan::EdgeScan(std::shared_ptr<IDispatcher> owner) : owner_(std::move(owner)), alive_(std::make_shared<bool>(true)) {}

EdgeScan::~EdgeScan() {
    alive_.reset();
    cancel_ = true;
    join();
}

void EdgeScan::join() {
    if (t_.joinable()) t_.join();
}

void EdgeScan::cancel() { cancel_ = true; }

bool EdgeScan::start(const asmcore::HwConnection& c, const adapters::AdapterPick& pick, std::vector<ScanProbe> probes, std::function<void(int)> progress,
                     Done done) {
    if (running_) return false;
    join();                                              // the previous scan's thread (it has finished: running_ is false)
    cancel_ = false;
    running_ = true;
    std::weak_ptr<bool> alive = alive_;
    std::shared_ptr<IDispatcher> d = owner_;
    t_ = std::thread([this, alive, d, c, pick, probes, progress, done] {
        std::vector<ScanHit> hits;
        const std::string err = scanConnection(c, pick, probes, hits, [&](int addr) {
            if (progress && d && !alive.expired()) d->post([alive, progress, addr] { if (!alive.expired()) progress(addr); });
            return !cancel_.load();
        });
        if (!d) return;
        d->post([this, alive, done, err, hits] {
            if (alive.expired()) return;
            running_ = false;
            if (done) done(err, hits);
        });
    });
    return true;
}

}  // namespace acide
