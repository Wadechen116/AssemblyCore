// Replays the chapter-5 Hardware Designer steps on the same model the designer edits (asmcore::Hardware) and writes what it would save.
#include <cstdio>
#include <fstream>
#include <sstream>
#include "asmcore/hardware.h"
int main(int argc, char** argv) {
  asmcore::Hardware hw; hw.name = "board";                                        // File > Hardware > New Hardware Description... (createHardware)
  asmcore::HwDevice d; d.name = "new_device"; d.addr = 0x50; d.index = 0; d.symbol = "DEV_NEW_DEVICE";   // Add > I2C device (addComponent("device"))
  std::printf("new device: name=%s addr=0x%02X index=%d symbol=%s kind=%s\n", d.name.c_str(), d.addr, d.index, d.symbol.c_str(), d.kind.c_str());
  d.name = "temp"; d.symbol = "DEV_TEMP"; d.addr = 0x48; d.kind = "virtual";
  d.keys.push_back({"field value", "0x00 s16be scale=0.0625 unit=degC"});
  d.keys.push_back({"gen value", "fixed value=25"});
  hw.devices.push_back(d);
  asmcore::HwService s; s.name = "NEW_SERVICE"; s.id = 1;                         // Add > Service (addComponent("service"))
  std::printf("new service: name=%s id=%d len=%d wire=%c\n", s.name.c_str(), s.id, s.len, s.wire);
  s.name = "SID_TEMP"; s.len = 2; s.wire = 'B';
  hw.services.push_back(s);
  const std::string text = asmcore::serializeHardware(hw);
  std::ofstream("designer.achw") << text;
  std::ifstream in(argv[1]); std::stringstream ss; ss << in.rdbuf();
  asmcore::Hardware mine; std::vector<std::string> errs;
  bool ok = asmcore::parseHardware(ss.str(), mine, errs);
  std::printf("hand-written %s parses: %s; designer text == hand-written (normalised): %s\n", argv[1], ok ? "yes" : "no", asmcore::serializeHardware(mine) == text ? "yes" : "NO");
  std::printf("generated env identical: %s\n", asmcore::generateEnv(mine, "board.achw") == asmcore::generateEnv(hw, "board.achw") ? "yes" : "NO");
}
