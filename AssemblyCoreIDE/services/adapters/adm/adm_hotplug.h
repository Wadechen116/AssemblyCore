#pragma once
// The IDE's hot-plug source in a build with the AutoDetectDevice library: the library's own watcher (adm::HotplugWatcher) behind the port
// IHotplugSource (adapters/hotplug_port.h). It never opens a device, coalesces a burst of events into one report and waits 250 ms for the
// driver to settle (all the library's doing); the IDE then lists the adapters again (adapters/adapter_watch.h). Windows + ACIDE_WITH_ADM only.
#include <memory>

#include "adapters/hotplug_port.h"

namespace acide {
namespace adapters {

std::shared_ptr<IHotplugSource> makeAdmHotplug();

}  // namespace adapters
}  // namespace acide
