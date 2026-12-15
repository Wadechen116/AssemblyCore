// The library's hot-plug watcher behind IHotplugSource: see adm_hotplug.h. With adm_link.* and adm_provider.*, the only code that includes <adm/...>.
#include "adapters/adm/adm_hotplug.h"

#include <mutex>

#include "adm/HotplugWatcher.h"

namespace acide {
namespace adapters {

namespace {

class AdmHotplug : public IHotplugSource {
public:
    ~AdmHotplug() override { stop(); }
    std::string unavailable() const override { return std::string(); }
    bool start(std::function<void()> changed) override {
        std::lock_guard<std::mutex> g(m_);
        if (w_) return true;
        try {
            std::unique_ptr<adm::HotplugWatcher> w(new adm::HotplugWatcher());
            w->setCallback([changed](adm::HotplugEvent) {           // on the library's worker thread; the receiver posts it to its own
                try {
                    if (changed) changed();
                } catch (...) {
                }
            });
            if (!w->start()) return false;
            w_ = std::move(w);
            return true;
        } catch (...) {
            return false;
        }
    }
    void stop() override {
        std::unique_ptr<adm::HotplugWatcher> w;
        {
            std::lock_guard<std::mutex> g(m_);
            w = std::move(w_);
        }
        if (!w) return;
        try {
            w->stop();                                              // waits for a report in progress: none begins after this
        } catch (...) {
        }
    }

private:
    std::mutex m_;
    std::unique_ptr<adm::HotplugWatcher> w_;
};

}  // namespace

std::shared_ptr<IHotplugSource> makeAdmHotplug() { return std::make_shared<AdmHotplug>(); }

}  // namespace adapters
}  // namespace acide
