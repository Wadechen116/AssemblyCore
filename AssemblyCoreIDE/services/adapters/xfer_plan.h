#pragma once
// How one I2cLink transaction ("write these bytes, then read that many") is carried by an adapter API that only knows register reads and
// writes (burstRead / burstWrite with an 8- or 16-bit register address), such as the AutoDetectDevice library. Pure: no adapter, no I/O.
//
//   write [reg]        then read n   ->  Read8  (START addr+W reg  RESTART addr+R n bytes  STOP)
//   write [hi, lo]     then read n   ->  Read16 (START addr+W hi lo RESTART addr+R n bytes STOP)
//   write [b0, b1 ...]               ->  Write  (register b0, data b1 ...: START addr+W b0 b1 ... STOP)
// The bytes on the wire are the same as the transaction asked for. Everything else cannot be sent through such an API and is refused with
// the reason, never guessed (docs/EDGE_SENSORS.md 10.6, "transactions an adapter cannot carry"):
//   a write of the register address alone (it only moves the device's register pointer: a register API always sends data after it),
//   a read with no register address before it (a current-address read), a read after more than 2 address bytes, an address-only transfer.
#include <cstdint>
#include <string>
#include <vector>

namespace acide {
namespace adapters {

struct XferPlan {
    enum Kind { Read8, Read16, Write, Unsupported };
    Kind kind = Unsupported;
    uint16_t reg = 0;
    std::vector<uint8_t> data;                         // Write: the bytes after the register
    int readLen = 0;                                   // Read8 / Read16
    std::string why;                                   // Unsupported: what it is and why it cannot be sent
};

XferPlan planRegisterXfer(const std::vector<uint8_t>& wr, int rdLen);

}  // namespace adapters
}  // namespace acide
