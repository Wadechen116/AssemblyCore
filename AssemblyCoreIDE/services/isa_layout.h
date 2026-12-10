#pragma once
// The ISA Top diagram as DATA: boxes, the rows of values they show, the wires between them, and which wires an instruction lights up. The picture is drawn from
// this (ui/isa_top_view); when the ISA Top design changes the text changes, not the code. The default layout is built in; a project or the user can give another
// file (same format). No Qt.
//
// Format (UTF-8 text; '#' starts a comment; words separated by spaces, "quoted text" may hold spaces):
//   canvas  W H
//   box     ID X Y W H KIND "Title" [domain=main|peri] [target=PANEL] [help="text"] [params="key key ..."]
//             KIND: code decoder data alu flags timer shared device (the colour)
//             target: the panel a click opens (memory csrs signals state watch events), or "code" = the line the sequencer is at (decoder boxes)
//             params: the simulator parameters (sim_params.h) of this part of the hardware: the right button on the box sets them
//   row     BOX "Label" SOURCE...
//             SOURCE: pc main|peri | instr main|peri | count main|peri | fault main|peri | cycle
//                     region NAME A..B     (bytes of scratch csrbuf rx slot meta opa opb out status const, as hex)
//                     signal NAME          (a number)        flag NAME   (a lamp: on / off)
//                     csrn N               (the N-th CSR the program names: NAME=0xVV)
//                     text "static text"
//   wire    ID "Label" X,Y X,Y ...         (a polyline; the arrow is at the last point)
//   path    main|peri MNEMONIC = WIRE...   (the wires lit while an instruction of that mnemonic runs; MNEMONIC is the start of the instruction text and
//                                          may be several words, e.g. "EXEC_CSR READ" or "MOV MAIN_CSR_DATA_BUF"; the longest that matches wins)
//   devslot X Y W H [cols=N] [from=BOX] [trunk=X,Y/X,Y/...] ["Caption"]
//                                         (where the device cards go, docs/EDGE_SENSORS.md 10.13: one card W x H for each kind = virtual device of the
//                                          environment, N per row (default 4), at most 8; the canvas grows to hold them. from=BOX: a line from the bottom
//                                          of that box to a bus above the cards, one branch per card; a transaction lights the branch of its device. A
//                                          layout without devslot shows no cards; with no virtual device nothing is drawn there. trunk=: the course of the
//                                          line from that box to the bus when it goes around boxes (written by Edit layout; the last point is on the bus))
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "sim_session.h"

namespace acide {

struct IsaSource {
    enum Kind { Text, Pc, Instr, Count, Fault, Cycle, Region, Signal, Flag, Csrn } kind = Text;
    int domain = 0;                       // 0 Main, 1 Peri
    std::string name, text;
    int from = 0, to = 0;                 // Region: bytes; Csrn: the index in from
};

struct IsaRow {
    std::string label;
    IsaSource src;
};

struct IsaBox {
    std::string id, title, kind, target, help;
    double x = 0, y = 0, w = 0, h = 0;
    int domain = -1;                      // -1 none, 0 main, 1 peri
    std::vector<IsaRow> rows;
    std::vector<std::string> params;      // the simulator parameters of this block of the hardware (set with the right button)
};

struct IsaWire {
    std::string id, label;
    std::vector<std::pair<double, double>> points;
};

// The device cards' area (devslot).
struct IsaDevSlot {
    bool present = false;
    double x = 0, y = 0, w = 0, h = 0;    // the first card; the others follow to the right, then on the next row
    int cols = 4;
    std::string caption, from;            // from: the box the cards' line starts at ("" = no line)
    std::vector<std::pair<double, double>> trunk;   // the line from that box to the bus, routed around boxes (empty: straight down from its bottom)
    static constexpr double kBusAbove = 16;   // the bus runs this far above the first row of cards
    static constexpr int kMaxCards = 8;
    static constexpr double kGap = 10;
    double cardX(int i) const { return x + (double)(i % cols) * (w + kGap); }
    double cardY(int i) const { return y + (double)(i / cols) * (h + kGap); }
};

struct IsaLayout {
    double width = 1200, height = 720;
    IsaDevSlot devslot;
    std::vector<IsaBox> boxes;
    std::vector<IsaWire> wires;
    std::vector<std::vector<std::pair<std::string, std::vector<std::string>>>> paths;   // [domain] -> (mnemonic, wire ids)
    std::vector<std::string> errors;      // what could not be read ("line 12: ..."); the rest of the layout is still there

    IsaLayout() : paths(2) {}
    const IsaBox* box(const std::string& id) const;
    const IsaWire* wire(const std::string& id) const;
    // The wires lit by an instruction text ("MOV CONST(..) -> ..." of domain 0 / 1): the longest mnemonic that is the start of the text wins.
    std::vector<std::string> wiresFor(int domain, const std::string& instructionText) const;
    // The boxes an instruction uses besides its decoder ("touch main ALU = alu flags" lines of the layout, by mnemonic), plus the boxes of the regions its
    // text names (a MOV: where it reads and where it writes). Only boxes the layout has.
    std::vector<std::vector<std::pair<std::string, std::vector<std::string>>>> touches{2};   // [domain] -> (mnemonic, box ids)
    std::vector<std::string> boxesFor(int domain, const std::string& instructionText) const;
    std::string mnemonicOf(int domain, const std::string& instructionText) const;
};

IsaLayout parseIsaLayout(const std::string& text);

// The I2C devices an environment file defines ([device NAME]: addr, kind, and for kind = virtual the fields with their unit and generator), for the
// device cards while nothing is debugged: nothing has happened on them (no transaction, no values). Sections it cannot read are left out.
std::vector<asmcore::sim::DeviceStatus> environmentDevices(const std::string& envText);
const std::string& defaultIsaLayoutText();

// What a row shows now. `instrAt` gives the text of the instruction at a pc ("" if unknown). Without a view (nothing is being debugged) every value is "-".
std::string isaValue(const IsaSource& s, const SimView* view, const std::function<std::string(int domain, uint32_t pc)>& instrAt);

}  // namespace acide
