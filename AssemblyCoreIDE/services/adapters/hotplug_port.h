#pragma once
// The port of hot-plug detection (Interface Segregation: kept apart from IAdapterProvider). It only says "something changed on USB"; which
// adapter came or went is found by listing the providers again and comparing. So one source of events serves every family, and any source
// (the operating system's notification, a detection library's watcher, a test) can be combined with any provider.
#include <functional>
#include <string>

namespace acide {
namespace adapters {

class IHotplugSource {
public:
    virtual ~IHotplugSource() {}
    virtual std::string unavailable() const = 0;                        // "" = it can watch on this PC, otherwise why not
    // Starts watching; `changed` may be called on any thread (the caller posts it to its own). false: could not start (see unavailable()).
    virtual bool start(std::function<void()> changed) = 0;
    // Stops watching; no call of `changed` begins after it returns.
    virtual void stop() = 0;
};

// No hot-plug on this PC (not Windows, or switched off): never calls back.
class NullHotplug : public IHotplugSource {
public:
    explicit NullHotplug(std::string why = "hot-plug detection is not available on this platform") : why_(std::move(why)) {}
    std::string unavailable() const override { return why_; }
    bool start(std::function<void()>) override { return false; }
    void stop() override {}
private:
    std::string why_;
};

// Hot-plug by hand: fire() plays the part of the operating system. For tests, and for a consumer that has its own notification.
class ManualHotplug : public IHotplugSource {
public:
    std::string unavailable() const override { return std::string(); }
    bool start(std::function<void()> changed) override { cb_ = std::move(changed); return true; }
    void stop() override { cb_ = nullptr; }
    void fire() { if (cb_) cb_(); }
    bool running() const { return (bool)cb_; }
private:
    std::function<void()> cb_;
};

}  // namespace adapters
}  // namespace acide
