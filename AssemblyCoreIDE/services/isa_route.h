#pragma once
// Moving the boxes of the ISA Top diagram and routing its wires around them (docs/SIM_VISUAL_DESIGN.md S4 "Edit layout"). No Qt.
//
// What a wire connects is read once from where its ends lie in the layout as written (isaWireEnds): an end on the edge of a box is attached to that
// box; an end on another wire is a branch of it (w_mtimer joins the frame wire; w_bus_arb / w_bus_xfer leave the end of w_peri_bus, whose own end
// is then a junction). When boxes move (applyIsaPositions), the wires that touch them -- an end on a moved box, a branch of a wire routed again, or
// a wire the moved box now covers -- are routed again (routeIsaWires); every other wire keeps the course it was drawn with.
//
// The router: horizontal and vertical lines only, on a grid of 10 units plus the edges of the boxes and the existing wires; never through a box (5 units
// of room around each); fewest bends, then fewest crossings, then shortest; running along another wire costs a lot, so wires that go the same way
// end up on neighbouring lines instead of on top of each other. A wire leaves and enters a box at right angles, on the side that faces the other end
// when it can, away from the ends of other wires on that side. A branch starts (or ends) on the nearest point of its wire.
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "isa_layout.h"

namespace acide {

struct IsaEnd {
    enum Kind { Point, Box, Wire, Junction } kind = Point;
    std::string id;                       // Box: the box; Wire: the wire this one branches from (or joins)
    char side = 0;                        // Box: 'L' 'R' 'T' 'B' (as drawn; routing picks again)
    double x = 0, y = 0;                  // where it is in the layout it was read from (Point: stays there)
};
struct IsaWireEnds {
    IsaEnd from, to;                      // to.kind = Junction: branches leave its end (it has no box at that end)
};
using IsaEnds = std::map<std::string, IsaWireEnds>;

// What every wire connects, read from the geometry of the layout.
IsaEnds isaWireEnds(const IsaLayout& L);

// Route these wires again (parents before their branches, whatever the order given). The rest stay as they are and are kept away from.
// Returns the wires no route was found for (drawn as a plain elbow; they cross something).
std::vector<std::string> routeIsaWires(IsaLayout& L, const IsaEnds& ends, std::vector<std::string> ids);
// Every wire.
std::vector<std::string> routeAllIsaWires(IsaLayout& L, const IsaEnds& ends);

// Where the boxes are: box id -> (x, y); "devslot" = the device cards' area.
using IsaPositions = std::map<std::string, std::pair<double, double>>;
IsaPositions isaPositionsOf(const IsaLayout& L);
std::string formatIsaPositions(const IsaPositions& p);                 // "alu=540,20;devslot=20,800"
bool parseIsaPositions(const std::string& text, IsaPositions& out);    // false: not that format (out unchanged)
// Move the boxes named in `p` (the others stay) and route what the move touches; the canvas grows to hold everything. `ends` is what isaWireEnds gave
// for the layout as first read. Returns the wires no route was found for.
std::vector<std::string> applyIsaPositions(IsaLayout& L, const IsaEnds& ends, const IsaPositions& p);
// The wires a move of these boxes touches (see above), in the layout as it is now (the boxes already moved).
std::vector<std::string> isaWiresTouching(const IsaLayout& L, const IsaEnds& ends, const std::set<std::string>& moved);

// May box `id` (or "devslot") go to (x, y)? No: it would come closer than `gap` to another box / the cards' area, or leave the canvas at the left or top.
bool isaPlacementOk(const IsaLayout& L, const std::string& id, double x, double y, double gap = 20);

// The cards' area as the router keeps wires out of it: room for the most cards a layout shows, the bus and the caption above them.
struct IsaRect { double x = 0, y = 0, w = 0, h = 0; };
IsaRect isaDevslotArea(const IsaLayout& L);
// The y of the bus above the cards.
double isaDevslotBusY(const IsaLayout& L);

// Where each wire's name is written: wire -> its rectangle (an estimate of the text's size). On the longest segment that has room (90 units across,
// 34 down) and where the name covers no box and no other name; a wire not in the map shows its name only as a tool tip.
std::map<std::string, IsaRect> isaLabelPlaces(const IsaLayout& L);

// What is wrong with the wires (for tests): a segment that is not horizontal or vertical, one through a box, an end that is not where `ends` says.
std::vector<std::string> isaWireProblems(const IsaLayout& L, const IsaEnds& ends);

// The local edits of a layout (the IDE keeps them in a setting): what differs from `base` -- box positions, the courses of wires, the cards' line --
// as one line: "b:csrbuf=1220,330;w:w_csr_buf=1010,250/1220,250;d=40,840;t=905,600/905,784". "" = no edits.
std::string formatIsaEdits(const IsaLayout& base, const IsaLayout& now);
// Put saved edits on `L` (the base they were made on). A saved course that no longer fits (the base changed since: a wire gone, its box elsewhere,
// through a box now) is routed again, so is a wire of the base that a moved box now covers. false: not that format (L unchanged).
bool restoreIsaEdits(IsaLayout& L, const IsaEnds& ends, const std::string& text);

// The layout as text in the format of isa_layout.h (export); parseIsaLayout reads it back to the same layout. Comments are not kept.
std::string formatIsaLayout(const IsaLayout& L);

}  // namespace acide
