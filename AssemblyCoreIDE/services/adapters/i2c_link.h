#pragma once
// One adapter between the PC and a real I2C bus, as the live relay, the bus scan and the designer's test read use it (docs/EDGE_SENSORS.md
// 10.6). Every adapter family the IDE knows is reached through this interface only; the vendor's SDK or a detection library stays inside the
// provider that makes the link (adapter_port.h), so nothing above this line knows which one it is.
#include <cstdint>
#include <string>
#include <vector>

namespace acide {

// Implementations are safe to call from several threads (one transfer at a time).
class I2cLink {
public:
    virtual ~I2cLink() {}
    virtual bool open(std::string& error) = 0;
    virtual void close() = 0;
    virtual bool isOpen() const = 0;
    virtual bool setSpeed(int khz) = 0;
    // One transaction: START, address+W, `wr` (may be empty), then -- rdLen > 0 -- repeated START, address+R, rdLen bytes; STOP.
    // false + error: the transfer failed (USB, unplugged). ack = false: the device did not answer (only a link that reportsNack()).
    virtual bool xfer(int addr7, const std::vector<uint8_t>& wr, int rdLen, std::vector<uint8_t>& rd, bool& ack, std::string& error) = 0;
    virtual std::string label() const = 0;            // "CH341 #0"
    virtual bool reportsNack() const = 0;
};

}  // namespace acide
