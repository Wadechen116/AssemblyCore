#pragma once
// Live relay (docs/EDGE_SENSORS.md 10.6, W-9g): a device of the simulation answers from a real sensor on a USB-to-I2C adapter.
//
//   .achw  [connection bench] type = ch341, speed = 400        which adapter, how fast       (the project)
//          [datasource]       imu = live bench addr=0x68        which device goes over it      (the project)
//   settings  live.serial.<project>.<connection> = A1B2C3      which adapter on this PC: by its serial number when it has one,
//             live.index.<project>.<connection> = 0             otherwise by index            (local, not in the project; 10.18)
//
// The IDE builds one LiveRelay per debug session. It opens the connections, registers the device kind "live" and names the relayed devices in
// SimConfig::deviceKinds, so the environment file stays as it is (asmsim and the samples check never see a real sensor, R-7). A relayed device
// keeps the device it would have been (its virtual module or scripted model) next to it: when its connection fails and the person chooses to
// go on with the virtual module (10.6.1, F-1..F-7), that one answers from its own initial state for the rest of this session.
//
// A CH341 cannot see a NACK (R-13): every transfer that reaches the bus "succeeds", a missing sensor reads 0xFF. The link says so
// (reportsNack) and the card shows it. Only USB failures (unplugged, the DLL refused) count as a failed connection.
//
// Standard C++17. The link of a connection comes from the adapter layer (adapters/link_registry.h): the registry maps the connection type to
// the provider that serves it (CH341: adapters/ch341_sdk_provider, WCH's CH341DLLA64.DLL through LoadLibrary, "not supported" off Windows).
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "adapters/adapter_types.h"
#include "adapters/ch341_sdk_provider.h"
#include "adapters/i2c_link.h"
#include "asmcore/hardware.h"
#include "asmcore/sim.h"

namespace acide {

// For tests and for trying the IDE without hardware: registers per 7-bit address, write-then-read like a register sensor.
class FakeLink : public I2cLink {
public:
    explicit FakeLink(std::string label = "fake #0", bool nack = true) : label_(std::move(label)), nack_(nack) {}
    std::map<int, std::map<uint8_t, uint8_t>> regs;    // address -> register -> value (an address not here does not answer)
    bool failOpen = false;
    int failAfter = -1;                                // the transfer after this many fails (USB error), -1 = never
    int transfers = 0;
    std::vector<std::string> log;                      // "W 68 6B 00", "R 68 43 /6"
    bool open(std::string& error) override;
    void close() override { open_ = false; }
    bool isOpen() const override { return open_; }
    bool setSpeed(int) override { return true; }
    bool xfer(int addr7, const std::vector<uint8_t>& wr, int rdLen, std::vector<uint8_t>& rd, bool& ack, std::string& error) override;
    std::string label() const override { return label_; }
    bool reportsNack() const override { return nack_; }
private:
    std::string label_;
    bool nack_;
    bool open_ = false;
    std::map<int, uint8_t> ptr_;
};

// Who makes the link of a connection. The default asks the link registry for the provider of the connection's type; tests put fakes in its place.
using LinkMaker = std::function<std::shared_ptr<I2cLink>(const asmcore::HwConnection& c, int index)>;
void setLinkMakerForTests(LinkMaker m);                // empty = the real drivers

// The local settings that say which adapter a connection uses on this PC: its serial number (when it has one) and its index.
std::string liveIndexKey(const std::string& projectFile, const std::string& connection);
std::string liveSerialKey(const std::string& projectFile, const std::string& connection);

class LiveRelay : public std::enable_shared_from_this<LiveRelay> {
public:
    struct Connection {
        std::string name, type;
        int index = 0, speed = 100;
        std::shared_ptr<I2cLink> link;
        std::atomic<bool> useVirtual{false};           // the person chose the virtual module after a failure (this session only, F-3)
        std::string failure;                           // why it failed (shown in the log and on the card)
        std::string noLink;                            // why there is no link (type not served here: platform, vendor library)
        std::string serial;                            // the adapter's serial number when the connection is bound to one (10.18)
        std::atomic<bool> unplugged{false};            // its adapter was pulled out during this session (it is not taken back, 10.18)
        adapters::AdapterId adapter() const { return adapters::AdapterPick(index, serial).idOf(type); }
    };
    struct Device {
        std::string device, connection;
        int addr = -1;                                 // on the real bus (the device's own address unless [datasource] says addr=)
        bool hasVirtual = false;                       // kind = virtual: there is a virtual I2C module to go on with (F-4)
        std::string onMismatch;                        // [datasource] on_mismatch: stop (""), virtual, live
    };

    // The devices the description relays and their connections; `index` gives each connection's adapter (local settings: serial number or
    // index). Null when the description relays nothing. The links carry a lease "debug" (adapters/lease_book.h) while the relay lives.
    static std::shared_ptr<LiveRelay> fromHardware(const asmcore::Hardware& hw,
                                                   std::function<adapters::AdapterPick(const std::string& connection)> index);

    // Opens every connection that is not open yet; the ones that failed: connection -> why.
    std::vector<std::pair<std::string, std::string>> openAll();
    void closeAll();
    // From now on the devices of this connection answer from their virtual module (or simulator model) -- 10.6.1 "use the virtual I2C module".
    void useVirtual(const std::string& connection, const std::string& why);
    bool usingVirtual(const std::string& connection) const;
    // True while some device still answers from a real sensor (a restart or rewind would read and write it again).
    bool anyLive() const;
    // The adapter `id` was pulled out (adapters/adapter_watch.h): its connections are marked unplugged -- their cards say so, the next transfer
    // fails as any USB failure does (10.6.1). Returns the connections newly marked. Plugging it back in does not take it back this session.
    std::vector<std::string> adapterRemoved(const adapters::AdapterId& id);

    std::vector<std::string> devicesOn(const std::string& connection) const;
    std::string connectionOf(const std::string& device) const;
    Connection* connection(const std::string& name);
    const std::vector<std::unique_ptr<Connection>>& connections() const { return conns_; }
    const std::vector<Device>& devices() const { return devs_; }

    // What a simulator needs to relay: the device kind "live" and the device -> kind table.
    void install(asmcore::sim::Extensions& ext, std::map<std::string, std::string>& deviceKinds);

    // The session recording (W-9a / W-9f): every transaction a real sensor answered in this debug session, per device in the order of the run.
    // A rewind or restart goes over them again from the recording (the device keeps its place in the simulator state); a run that goes another
    // way meets the device's on_mismatch. The IDE writes it to a .rec file (recordingText) when the simulation stops.
    bool recordedAt(const std::string& device, size_t i, asmcore::sim::RecordedXfer& out) const;
    size_t appendRecorded(const asmcore::sim::RecordedXfer& x);           // returns the device's count
    void dropRecordedFrom(const std::string& device, size_t i);
    std::vector<asmcore::sim::RecordedXfer> recordedOf(const std::string& device, size_t n) const;   // the first n of a device
    std::vector<asmcore::sim::RecordedXfer> recorded() const;             // every device, by cycle
    size_t recordedCount() const;
    uint64_t recordingRevision() const;                                   // changes with every append / drop
    std::string recordingText(const std::vector<std::pair<std::string, std::string>>& info) const;   // a .rec file (docs/SIM.md 4e)

private:
    std::vector<std::unique_ptr<Connection>> conns_;
    std::vector<Device> devs_;
    mutable std::mutex recM_;
    std::map<std::string, std::vector<asmcore::sim::RecordedXfer>> rec_;
    uint64_t recRevision_ = 0;
};

// Scanning a connection for devices (docs/EDGE_SENSORS.md 10.3 step 3, W-9e). Every 7-bit address 0x08..0x77 is tried once:
//   a link that reports NACK (reportsNack): a device is there when it acknowledges a 1-byte read of register 0x00;
//   a CH341 (it cannot see a NACK, R-13): every read "succeeds" and nothing there reads 0xFF, so a device is there when the 2 bytes read from
//   register 0x00 are not both 0xFF. This can miss a device whose registers 0x00..0x01 read 0xFF.
// Then each identity of `probes` (a sensor definition's WHO_AM_I register and value) is read at every address found and at the sensor's own
// address; a match names the sensor, and an address found only by its identity counts too. Only register pointers are written (no data).
struct ScanProbe {
    std::string sensor;                                // the [sensor] name
    int addr = -1;                                     // its default address (-1 = none): tried even when nothing was found there
    int reg = 0, value = 0;                            // identity register and the value it reads
};
struct ScanHit {
    int addr = 0;
    bool byAck = false;                                // found because it acknowledged (a link that reports NACK)
    std::vector<uint8_t> bytes;                        // what registers 0x00, 0x01 read (empty on a NACK)
    std::vector<std::string> matches;                  // sensors whose identity register reads their value here
};
// "" when the scan ran (hits in `out`, by address), otherwise why not (the adapter could not be opened, a USB error). `progress(addr)` is called
// before each address; returning false stops the scan (what was found so far is kept).
std::string scanConnection(const asmcore::HwConnection& c, const adapters::AdapterPick& pick, const std::vector<ScanProbe>& probes,
                           std::vector<ScanHit>& out, std::function<bool(int addr)> progress = nullptr);
// The identities of the description's sensor definitions (those that have one).
std::vector<ScanProbe> scanProbesOf(const asmcore::Hardware& hw);

// A test read through a connection for the Hardware Designer's [Test connection]: open, read `len` bytes from register `reg` of `addr7`, close.
// "" when it worked (bytes in `out`), otherwise why not.
std::string testLinkRead(const asmcore::HwConnection& c, const adapters::AdapterPick& pick, int addr7, int reg, int len, std::vector<uint8_t>& out);

}  // namespace acide
