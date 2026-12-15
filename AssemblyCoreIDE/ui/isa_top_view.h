#pragma once
// The ISA Top diagram, live: the boxes of services/isa_layout drawn on a canvas, their rows showing what the simulator holds now, the wires of the path an
// instruction takes lit while it runs (Main's colour amber, Peri's cyan), a row that changed flashing. A click on a box opens the panel it stands for (the
// Memory panel for the scratchpad ...) or shows the line a decoder is at. While nothing is debugged the diagram is there with "-" for every value.
// Device cards (docs/EDGE_SENSORS.md 10.13): while debugging, every kind = virtual device of the environment gets a card in the layout's devslot -- its
// name, address, sensor definition, last transaction, what each field produces now (value, unit, generator) and its counts. The card of the device an
// EXEC_XFER talks to flashes; a click shows the device in the Hardware Designer. A rewind shows the cards of that moment.
#include <functional>
#include <map>
#include <string>
#include <vector>

#include <QElapsedTimer>
#include <QPointF>
#include <QScrollArea>
#include <QTimer>

#include "app_context.h"
#include "isa_layout.h"
#include "isa_route.h"

namespace acide {

class IsaCanvas;

class IsaTopView : public QScrollArea {
public:
    explicit IsaTopView(AppContext& ctx, QWidget* parent = nullptr);
    ~IsaTopView() override;

    const IsaLayout& layout() const { return layout_; }
    void setLayout(const IsaLayout& l);                       // another diagram (tests, a layout file)
    void fit();                                               // the whole diagram in the view (width and height)
    void fitWidth();                                          // the whole width (the default: readable, the rest scrolls)
    void setZoom(double z);                                   // 1 = canvas pixels
    double zoom() const { return zoom_; }

    // what is going on, for tests
    std::vector<std::string> litWires() const;                // glowing now
    std::vector<std::string> pulsingBoxes() const;            // a decoder that just executed
    std::vector<std::string> flashingRows() const;            // "box/label" of a row whose value just changed; "card:<device>/<row>" of a card row a transaction touched
    std::string valueOf(const std::string& box, const std::string& label) const;
    QRect boxRect(const std::string& id) const;               // in the coordinates of canvas()
    // the device cards, for tests
    std::vector<std::string> deviceCards() const;             // device names, in the order drawn
    std::string cardText(const std::string& device) const;    // every line of the card, '\n' between them; "<none>" if there is no such card
    std::vector<std::string> flashingCards() const;           // device names whose card flashes now
    QRect cardRect(const std::string& device) const;          // in the coordinates of canvas()
    // Colours of a card by where its answers come from (Card::source): a real Edge device (1 live, 4 pulled out) has its own fill, outline and
    // wire, so it never looks like a virtual one (0, 2 after a failed connection, 3 replay). Part: "fill", "tag", "outline", "wire".
    static QColor cardColour(int source, const std::string& part, bool dark = true);
    int cardSource(const std::string& device) const;          // Card::source of the device's card, -1 if there is no such card
    int hiddenCards() const { return hiddenCards_; }          // virtual devices beyond the most a layout shows
    bool cardsStale() const { return cardsStale_; }           // debugging, and the environment's devices are no longer those being simulated
    // the cards' line (devslot from=) lit now: "trunk", "bus", "branch:<device>"; " nack" appended when that transaction was not acknowledged
    std::vector<std::string> litDeviceWires() const;
    double canvasHeight() const;                              // the layout's height, or more to hold the cards
    // The size of the drawing surface: everything drawn, and while editing the layout room to the right (kRoomW) and below (kRoomH) of it to drag
    // boxes into -- the room moves out as boxes are put there. Fit / Fit width / 100 % count the room too.
    static constexpr double kRoomW = 400, kRoomH = 300;
    double canvasWidth() const;
    double fullHeight() const;
    // While a box is dragged near an edge of the view, the view scrolls that way (every 30 ms). One step at viewport point `vp`; true if it scrolled.
    bool autoScrollStep(const QPoint& vp);
    void activateCard(const std::string& device);             // what a click on a card does
    QWidget* canvas() const;
    void feed(const SimUpdate& u);                            // what Debugger::updated delivers
    void refreshValues();                                     // read every row again from the simulator's current state
    // the parameters of a box (its params) in a small window near globalPos; "" = the overall ones (instr_params.h: globalParamKeys)
    void editParams(const std::string& boxId, const QPoint& globalPos);
    void setHint(QWidget* w) { hint_ = w; if (w) w->setVisible(!live_ && !editing_); }   // shown while nothing is debugged (the panel's header has it)

    // Edit layout (docs/SIM_VISUAL_DESIGN.md S4): while on, a box (or the cards' area) is dragged to another place, snapped to 10 units, and the wires
    // that touch it are routed again (services/isa_route.h); a click opens nothing. Where it may not go (closer than 20 to another box, into the
    // cards' area, off the left or top) its outline is red and it stays where it was.
    void setEditing(bool on);
    bool editing() const { return editing_; }
    bool moveBox(const std::string& id, double x, double y);  // "devslot" = the cards' area; false (nothing changes) where it may not go
    bool undoMove();                                          // back to before the last change; false if there is none
    bool canUndo() const { return !undo_.empty(); }
    void rerouteAll();                                        // every wire routed again (can be undone)
    std::string dragging() const { return drag_; }            // what is being dragged now ("" none), for tests
    bool dragAllowed() const { return dragOk_; }              // where it is being dragged to may take it, for tests
    std::vector<std::string> unroutedWires() const { return unrouted_; }   // no course was found after the last change (drawn straight)
    std::function<void()> onEdited;                           // after the layout changed by editing, and when editing turns on or off
    // The edits are kept in the local settings (isatop.edits.builtin, or isatop.edits.<layout file>) and put back when the IDE starts.
    void resetLayout();                                       // back to the layout as loaded (the built-in one or the layout file); can be undone
    bool exportLayout(const std::string& path, std::string& error) const;   // the layout as it is now, as a layout file (isa_layout.h)
    bool importLayout(const std::string& path, std::string& error);         // use that layout file from now on (setting isatop.layout)
    void useBuiltinLayout();                                  // the built-in layout again (with its own kept edits)
    std::string layoutFile() const { return key_ == "builtin" ? std::string() : key_; }   // "" = the built-in layout
    bool edited() const;                                      // differs from the layout as loaded

protected:
    void resizeEvent(QResizeEvent* e) override;
    void wheelEvent(QWheelEvent* e) override;

private:
    friend class IsaCanvas;
    void rescale();
    void tick();
    bool animating() const;
    std::string instrAt(int domain, uint32_t pc);
    void activate(const IsaBox& b);
    void refreshCards(const SimView* view);
    std::string cardsText() const;
    void loadSensorInfo();
    struct Card {
        std::string name, title, sensor, last, stats, tip;
        std::string badge;                                     // virtual | CH341 #0 | virtual (CH341 #0 failed)
        int source = 0;                                        // 0 the simulator's virtual module, 1 a real sensor (live relay), 2 virtual after a failed connection
                                                               // (or after leaving a recording), 3 a recording (replay), 4 a real sensor
                                                               // whose adapter was pulled out (red)
        int addr = 0;
        std::vector<std::pair<std::string, std::string>> fields;   // label, value with its unit
        std::string text() const;
    };
    int cardAt(double x, double y) const;
    bool cardLines(std::vector<std::vector<QPointF>>& lines, std::vector<std::pair<qint64, bool>>& when) const;                     // canvas units (without the room above); -1 none

    AppContext& ctx_;
    IsaLayout layout_;
    // editing the layout
    void changed(IsaLayout before);                           // keep `before` for undo, redraw, tell the page
    void saveEdits();                                         // into the local settings
    void dragTo(const QPoint& canvasPos);                     // the dragged thing follows the mouse (snapped; red where it may not go)
    QTimer scrollTimer_;                                      // auto scroll while dragging
    void loadBase(const IsaLayout& base, const std::string& key);   // a layout as loaded, and the edits kept for it
    IsaLayout base_;                                          // the layout as loaded (built-in or file), before any edit
    std::string key_;                                         // "builtin", a layout file's path, or "" (setLayout: nothing kept)
    bool editing_ = false;
    IsaEnds ends_;                                            // what each wire connects, read when the layout was set
    std::vector<IsaLayout> undo_;
    std::string drag_;
    QPointF dragGrab_, dragAt_, dragFrom_;                    // where in the thing it was taken; the top left it would go to; where it is
    bool dragOk_ = true, dragMoved_ = false;
    QPoint pressAt_;
    std::vector<std::string> unrouted_;
    IsaCanvas* canvas_ = nullptr;
    QElapsedTimer clock_;
    QTimer timer_;
    double zoom_ = 1;
    bool fit_ = true, fitAll_ = false;
    bool live_ = false;
    QWidget* hint_ = nullptr;
    std::map<std::string, std::pair<qint64, bool>> lit_;      // wire -> (when, peri?)
    std::map<std::string, std::pair<qint64, bool>> pulse_;    // box -> (when, peri?)
    std::vector<std::vector<std::string>> values_;            // [box][row]
    std::vector<std::vector<qint64>> changedAt_;
    std::map<std::pair<int, uint32_t>, std::string> instrs_;
    std::vector<Card> cards_;
    int hiddenCards_ = 0;
    std::map<int, std::pair<qint64, bool>> cardFlash_;        // I2C address -> (when a transaction with it finished, NACK?)
    bool cardsStale_ = false;
    std::map<std::string, std::map<std::string, qint64>> cardRowAt_;   // device -> row ("last", "stats", a field) -> when a transaction touched it
    std::map<std::string, std::pair<uint64_t, uint64_t>> seenXfers_;   // device -> (transactions, NACKs) of the view before (a rise flashes its card)
    std::vector<asmcore::sim::DeviceStatus> envDevices_;     // the environment file's devices, read at workspace revision envFor_
    uint64_t envFor_ = ~0ull;
    std::map<std::string, std::string> sensorOf_;             // device -> "SENSOR (type)" of the project's hardware description
    std::map<std::string, std::string> liveOf_;               // device -> "CH341 bench": the description relays it to a real sensor ([datasource])
    uint64_t sensorFor_ = ~0ull;                              // the workspace revision sensorOf_ was read at
    const void* instrsFor_ = nullptr;
    ConnectionBag conns_;
};

// The page the Simulator tab holds: the view with a small header (fit / 100 %).
QWidget* createIsaTopPanel(AppContext& ctx);

}  // namespace acide
