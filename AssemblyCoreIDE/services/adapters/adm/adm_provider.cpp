// AutoDetectDevice providers: see adm_provider.h. With adm_link.*, the only code that includes <adm/...>.
#include "adapters/adm/adm_provider.h"

#include <mutex>

#include "adapters/adm/adm_link.h"
#include "adapters/link_registry.h"
#include "adm/DeviceManager.h"
#include "asmcore/hardware.h"

namespace acide {
namespace adapters {

namespace {

struct FamilyInfo {
    const char* type;
    adm::Family family;
    const char* dlls;                                   // what the vendor's support needs next to the IDE
};
const FamilyInfo kFamilies[] = {
    {"ch341", adm::Family::CH341, "CH341DLLA64.DLL"},
    {"ch347", adm::Family::CH347, "CH347DLLA64.DLL"},
    {"ftdi", adm::Family::FTDI, "libmpsse.dll and ftd2xx.dll"},
    {"ft4222", adm::Family::FT4222, "LibFT4222-64.dll and ftd2xx.dll"},
    {"cp2112", adm::Family::CP2112, "SLABHIDtoSMBus.dll and SLABHIDDevice.dll"},
    {"mcp2221", adm::Family::MCP2221, "mcp2221_dll_um_x64.dll"},
    {"ft260", adm::Family::FT260, "LibFT260.dll"},
};

// One DeviceManager for the whole IDE (every family registered once; the library keeps which device index is in use). Never destroyed:
// links may still be closing during static destruction.
std::mutex& managerMutex() {
    static std::mutex m;
    return m;
}
adm::DeviceManager& manager() {
    static adm::DeviceManager* dm = new adm::DeviceManager();
    return *dm;
}

class AdmProvider : public IAdapterProvider {
public:
    explicit AdmProvider(const FamilyInfo& f) : f_(f) {
        const asmcore::HwConnectionType* t = asmcore::findHwConnectionType(f.type);
        title_ = t ? t->title : std::string(f.type);
        nack_ = t ? t->reportsNack : true;
    }
    std::string type() const override { return f_.type; }
    std::string unavailable() const override {
        try {
            std::lock_guard<std::mutex> g(managerMutex());
            for (adm::Family x : manager().availableFamilies())
                if (x == f_.family) return std::string();
        } catch (...) {
            return title_ + ": the adapter library failed";
        }
        return title_ + ": the vendor's library (" + f_.dlls + ") was not found next to the IDE";
    }
    bool list(std::vector<AdapterInfo>& out, std::string& why) override {
        out.clear();
        why = unavailable();
        if (!why.empty()) return false;
        try {
            std::lock_guard<std::mutex> g(managerMutex());
            for (const adm::DeviceEntry& e : manager().scanFamily(f_.family)) {
                if (!e.info) continue;
                AdapterInfo a;
                a.id.type = f_.type;
                a.id.serial = e.info->serial();
                a.id.index = e.info->index();
                a.label = title_ + " #" + std::to_string(a.id.index);
                a.description = e.info->description();
                a.reportsNack = nack_;
                out.push_back(a);
            }
        } catch (...) {
            why = title_ + ": the adapter library failed while listing";
            out.clear();
            return false;
        }
        return true;
    }
    std::unique_ptr<I2cLink> makeLink(const AdapterId& id, int khz) override {
        if (id.type != f_.type) return nullptr;
        const FamilyInfo f = f_;
        const std::string title = title_;
        AdmLink::Opener opener = [f, id, title](std::string& why) -> std::unique_ptr<adm::IUsbI2cAdapter> {
            std::lock_guard<std::mutex> g(managerMutex());
            for (adm::DeviceEntry& e : manager().scanFamily(f.family)) {
                if (!e.info) continue;
                const bool match = id.serial.empty() ? e.info->index() == id.index : e.info->serial() == id.serial;
                if (match) {
                    adm::AdapterPtr a = manager().open(e);
                    if (!a) why = "the library could not open it (in use by another program?)";
                    return std::unique_ptr<adm::IUsbI2cAdapter>(a.release());
                }
            }
            why = "no " + title + " " + (id.serial.empty() ? "#" + std::to_string(id.index) : id.serial) + " is plugged in";
            return nullptr;
        };
        // the label names the adapter the way the connection does: by serial number when it is bound to one
        const std::string label = id.serial.empty() ? title_ + " #" + std::to_string(id.index) : title_ + " " + id.serial;
        return std::unique_ptr<I2cLink>(new AdmLink(label, f_.family, khz, nack_, std::move(opener)));
    }

private:
    FamilyInfo f_;
    std::string title_;
    bool nack_ = true;
};

}  // namespace

void registerAdmProviders(LinkRegistry& r) {
    for (const FamilyInfo& f : kFamilies) r.add(std::make_shared<AdmProvider>(f));
}

std::shared_ptr<IAdapterProvider> admCh341Provider() { return std::make_shared<AdmProvider>(kFamilies[0]); }

}  // namespace adapters
}  // namespace acide
