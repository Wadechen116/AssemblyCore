// Register-API transaction plan: see xfer_plan.h.
#include "adapters/xfer_plan.h"

namespace acide {
namespace adapters {

XferPlan planRegisterXfer(const std::vector<uint8_t>& wr, int rdLen) {
    XferPlan p;
    if (rdLen < 0 || rdLen > 0xFFFF) {
        p.why = "a read of " + std::to_string(rdLen) + " bytes (1..65535)";
        return p;
    }
    if (rdLen > 0) {
        if (wr.size() == 1) {
            p.kind = XferPlan::Read8;
            p.reg = wr[0];
        } else if (wr.size() == 2) {
            p.kind = XferPlan::Read16;
            p.reg = (uint16_t)((wr[0] << 8) | wr[1]);
        } else if (wr.empty()) {
            p.why = "a read with no register address before it (current-address read): this adapter only reads after a register address";
            return p;
        } else {
            p.why = "a read after " + std::to_string(wr.size()) + " address bytes: this adapter sends 1 or 2";
            return p;
        }
        p.readLen = rdLen;
        return p;
    }
    if (wr.size() >= 2) {
        if (wr.size() - 1 > 0xFFFF) { p.why = "a write of more than 65535 data bytes"; return p; }
        p.kind = XferPlan::Write;
        p.reg = wr[0];
        p.data.assign(wr.begin() + 1, wr.end());
        return p;
    }
    if (wr.size() == 1) p.why = "a write of the register address alone (it only sets the register pointer): this adapter always sends data after the address";
    else p.why = "an address-only transfer: this adapter always sends a register address";
    return p;
}

}  // namespace adapters
}  // namespace acide
