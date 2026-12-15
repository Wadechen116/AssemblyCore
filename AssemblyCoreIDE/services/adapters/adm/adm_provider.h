#pragma once
// The providers of the connection types the AutoDetectDevice library serves (Windows, built with ACIDE_WITH_ADM): ch341 ch347 ftdi ft4222
// cp2112 mcp2221 ft260. One process-wide adm::DeviceManager lists and opens the adapters; the link of an adapter is an AdmLink.
#include <memory>
#include <string>

#include "adapters/adapter_port.h"

namespace acide {
namespace adapters {

class LinkRegistry;

// Registers a provider for every type above. ch341 too: whether CH341 goes through the library or WCH's SDK is chosen afterwards with
// selectCh341Driver (link_registry.h).
void registerAdmProviders(LinkRegistry& r);
// The library's provider of ch341 (to put back after the SDK one was chosen); null in a build without the library.
std::shared_ptr<IAdapterProvider> admCh341Provider();

}  // namespace adapters
}  // namespace acide
