#include "isa_top_view.h"

#include <QContextMenuEvent>
#include <QMenu>

#include "instr_params.h"
#include "sim_panels.h"
#include "hardware_link.h"
#include "settings_catalog.h"

#include <algorithm>
#include <cctype>
#include <tuple>
#include <fstream>
#include <sstream>

#include <QApplication>
#include <QCoreApplication>
#include <QLabel>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QCursor>
#include <QScrollBar>
#include <QFileDialog>
#include <QMessageBox>
#include <QToolButton>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QToolTip>
#include <QVBoxLayout>
#include <QWheelEvent>

#include "text_util.h"

namespace acide {

// Room above the diagram, in its own units: a wire may run along the top edge (EXEC_CSR does, 8 units under it) and its name is written above it,
// which was outside the canvas (cut off under the header of the panel).
static const double kTopRoom = 16;

namespace {

const qint64 kLitMs = 700, kPulseMs = 500, kFlashMs = 800, kCardMs = 700;
const QColor kNackColour("#ff3b3b");                                              // a transaction that was not acknowledged
const double kWireWidth = 3.2, kLitWidth = 6.5;                                   // the connecting lines: thick, so that they can be followed at a glance

QColor kindColour(const QString& kind, int domain) {
    if (kind == "decoder") return domain == 1 ? QColor("#14707d") : QColor("#8a6414");
    if (kind == "code") return domain == 1 ? QColor("#2d6068") : QColor("#6b5a2a");
    if (kind == "alu") return QColor("#6f4a96");
    if (kind == "flags") return QColor("#8e4a5c");
    if (kind == "data") return QColor("#3b6a4a");
    if (kind == "timer") return QColor("#6a6a2c");
    if (kind == "shared") return QColor("#505c6c");
    return QColor("#5e4a3a");                                                // device
}
QColor domainColour(bool peri) { return peri ? QColor("#19c8e0") : QColor("#ffb300"); }
std::string joinWords(const std::vector<std::string>& v) {
    std::string s;
    for (const std::string& x : v) s += (s.empty() ? "" : ", ") + x;
    return s;
}

}  // namespace

// The surface the diagram is drawn on, at the zoom of its view.
class IsaCanvas : public QWidget {
public:
    explicit IsaCanvas(IsaTopView& v) : v_(v) {
        setMouseTracking(true);
        ui_ = font();
        ui_.setPixelSize(13);
        mono_ = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        mono_.setPixelSize(11);
    }
    double scale() const { return v_.zoom_; }
    const IsaBox* boxAtPoint(const QPoint& p) const {
        const double s = scale();
        const double x = p.x() / s, y = p.y() / s - kTopRoom;
        const IsaBox* hit = nullptr;
        for (const IsaBox& b : v_.layout_.boxes) if (x >= b.x && x <= b.x + b.w && y >= b.y && y <= b.y + b.h) hit = &b;
        return hit;
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QPalette& pal = palette();
        p.fillRect(rect(), pal.color(QPalette::Window));
        const bool dark = pal.color(QPalette::Window).lightness() < 128;
        p.scale(scale(), scale());
        p.translate(0, kTopRoom);                                                          // (room above the diagram: see kTopRoom)
        const qint64 now = v_.clock_.elapsed();
        const IsaLayout& L = v_.layout_;
        if (v_.editing_) {                                                                  // Edit layout: the grid boxes snap to
            p.setPen(QPen(dark ? QColor(255, 255, 255, 18) : QColor(0, 0, 0, 18), 1));
            const double h = v_.fullHeight(), cw = v_.canvasWidth();
            for (double x = 0; x <= cw; x += 20) p.drawLine(QPointF(x, -kTopRoom), QPointF(x, h));
            for (double y = 0; y <= h; y += 20) p.drawLine(QPointF(0, y), QPointF(cw, y));
        }
        // wires
        const QColor wire = dark ? QColor("#8794a6") : QColor("#6b7686");
        const std::map<std::string, IsaRect> labels = isaLabelPlaces(L);
        for (const IsaWire& w : L.wires) {
            QPainterPath path;
            for (size_t i = 0; i < w.points.size(); i++) {
                const QPointF q(w.points[i].first, w.points[i].second);
                if (i == 0) path.moveTo(q); else path.lineTo(q);
            }
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(wire, kWireWidth));
            p.drawPath(path);
            const QPointF a(w.points[w.points.size() - 2].first, w.points[w.points.size() - 2].second), b(w.points.back().first, w.points.back().second);
            arrow(p, a, b, wire);
            const auto lab = labels.find(w.id);                                          // (where: services/isa_route.h isaLabelPlaces)
            if (lab != labels.end()) {
                QFont f = ui_;
                f.setPixelSize(10);
                p.setFont(f);
                p.setPen(dark ? QColor("#b4bdc9") : QColor("#4b5563"));
                p.drawText(QRectF(lab->second.x, lab->second.y, lab->second.w + 40, lab->second.h), Qt::AlignLeft | Qt::AlignVCenter, QString::fromUtf8(w.label.c_str()));
            }
        }
        for (const auto& kv : v_.lit_) {                                                   // the wires of the instruction that runs
            const IsaWire* w = L.wire(kv.first);
            const qint64 age = now - kv.second.first;
            if (!w || age >= kLitMs) continue;
            QColor c = domainColour(kv.second.second);
            c.setAlphaF(1.0 - (double)age / kLitMs);
            QPainterPath path;
            for (size_t i = 0; i < w->points.size(); i++) {
                const QPointF q(w->points[i].first, w->points[i].second);
                if (i == 0) path.moveTo(q); else path.lineTo(q);
            }
            QPen pen(c, kLitWidth);
            pen.setStyle(Qt::CustomDashLine);
            pen.setDashPattern({2.2, 1.4});                                                // (in pen widths)
            pen.setDashOffset(-(double)age / 60.0);                                        // flows towards the arrow
            p.setPen(pen);
            p.setBrush(Qt::NoBrush);
            p.drawPath(path);
            arrow(p, QPointF(w->points[w->points.size() - 2].first, w->points[w->points.size() - 2].second), QPointF(w->points.back().first, w->points.back().second), c);
        }
        // boxes
        for (size_t bi = 0; bi < L.boxes.size(); bi++) {
            const IsaBox& b = L.boxes[bi];
            const QRectF r(b.x, b.y, b.w, b.h);
            const QColor fill = kindColour(QString::fromStdString(b.kind), b.domain);
            p.setPen(QPen(fill.darker(150), 1));
            p.setBrush(fill);
            p.drawRoundedRect(r, 6, 6);
            QPainterPath bar;
            bar.addRoundedRect(QRectF(b.x, b.y, b.w, 24), 6, 6);
            bar.addRect(QRectF(b.x, b.y + 12, b.w, 12));
            p.setPen(Qt::NoPen);
            p.setBrush(fill.darker(135));
            p.drawPath(bar.simplified());
            const bool stepTag = v_.live_ && b.kind == "decoder" && b.domain >= 0 && v_.ctx_.debugger.focus() == (b.domain == 1 ? asmcore::Domain::Peri : asmcore::Domain::Main);
            p.setPen(Qt::white);
            QFont tf = ui_;
            tf.setBold(true);
            p.setFont(tf);
            const int gear = b.params.empty() ? 0 : 18;                                    // a box with parameters (the right button sets them): a gear, amber when one is changed
            p.drawText(QRectF(b.x + 8, b.y, b.w - 16, 24), Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(tf).elidedText(QString::fromUtf8(b.title.c_str()), Qt::ElideRight, (int)b.w - 16 - gear - (stepTag ? 64 : 0)));
            if (gear) {
                bool changed = false;
                for (const std::string& k : b.params) if (!v_.ctx_.debugger.simParams().params().atDefault(k)) changed = true;
                QFont gf = ui_;
                gf.setPixelSize(13);
                p.setFont(gf);
                p.setPen(changed ? QColor("#ffcf3f") : QColor(255, 255, 255, 150));
                p.drawText(QRectF(b.x + b.w - 8 - gear - (stepTag ? 64 : 0), b.y, gear, 24), Qt::AlignCenter, QString::fromUtf8("\xE2\x9A\x99"));
            }
            // rows
            for (size_t ri = 0; ri < b.rows.size(); ri++) {
                const double y = b.y + 28 + 20 * (double)ri;
                const qint64 age = bi < v_.changedAt_.size() && ri < v_.changedAt_[bi].size() ? now - v_.changedAt_[bi][ri] : kFlashMs;
                if (age < kFlashMs) {
                    QColor f("#ffe14d");
                    f.setAlphaF(0.75 * (1.0 - (double)age / kFlashMs));
                    p.setPen(Qt::NoPen);
                    p.setBrush(f);
                    p.drawRoundedRect(QRectF(b.x + 3, y, b.w - 6, 19), 3, 3);
                }
                const QString label = QString::fromUtf8(b.rows[ri].label.c_str());
                const QString value = bi < v_.values_.size() && ri < v_.values_[bi].size() ? QString::fromUtf8(v_.values_[bi][ri].c_str()) : QString("-");
                p.setFont(ui_);
                p.setPen(QColor(255, 255, 255, 190));
                p.drawText(QRectF(b.x + 8, y, b.w - 16, 19), Qt::AlignLeft | Qt::AlignVCenter, label);
                const int lw = QFontMetrics(ui_).horizontalAdvance(label) + 10;
                p.setFont(mono_);
                p.setPen(Qt::white);
                p.drawText(QRectF(b.x + 8 + lw, y, b.w - 16 - lw, 19), Qt::AlignRight | Qt::AlignVCenter, QFontMetrics(mono_).elidedText(value, Qt::ElideLeft, (int)(b.w - 16 - lw)));
            }
            if (stepTag) {                                                                  // the one Step acts on
                QFont sf = ui_;
                sf.setPixelSize(10);
                sf.setBold(true);
                p.setFont(sf);
                const QRectF tag(b.x + b.w - 62, b.y + 4, 56, 16);
                p.setPen(QPen(Qt::white, 1.5));
                p.setBrush(domainColour(b.domain == 1));
                p.drawRoundedRect(tag, 4, 4);
                p.setPen(QColor(20, 24, 32));
                p.drawText(tag, Qt::AlignCenter, QString::fromUtf8("STEP \xE2\x96\xB6"));
            }
            const auto pu = v_.pulse_.find(b.id);                                          // a decoder that just executed
            if (pu != v_.pulse_.end() && now - pu->second.first < kPulseMs) {
                QColor c = domainColour(pu->second.second);
                c.setAlphaF(1.0 - (double)(now - pu->second.first) / kPulseMs);
                p.setPen(QPen(c, 4));
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(r.adjusted(-2, -2, 2, 2), 8, 8);
            }
            if (b.id == hover_ && (!b.target.empty())) {
                p.setPen(QPen(QColor(255, 255, 255, 220), 2, Qt::DashLine));
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(r.adjusted(-1, -1, 1, 1), 7, 7);
            }
        }
        drawCards(p, now, dark);
        if (v_.editing_ && !v_.drag_.empty() && v_.dragMoved_) {                               // where the dragged thing would go
            QRectF r;
            if (v_.drag_ == "devslot") {
                IsaLayout c = L;
                c.devslot.x = v_.dragAt_.x();
                c.devslot.y = v_.dragAt_.y();
                const IsaRect a = isaDevslotArea(c);
                r = QRectF(a.x, a.y, a.w, a.h);
            } else if (const IsaBox* b = L.box(v_.drag_)) r = QRectF(v_.dragAt_.x(), v_.dragAt_.y(), b->w, b->h);
            const QColor c = v_.dragOk_ ? QColor("#3fd27a") : QColor("#ff4d4d");
            QColor f = c;
            f.setAlphaF(0.18f);
            p.setPen(QPen(c, 2, Qt::DashLine));
            p.setBrush(f);
            p.drawRoundedRect(r, 6, 6);
        }
    }
    // the device cards (docs/EDGE_SENSORS.md 10.13)
    void drawCards(QPainter& p, qint64 now, bool dark) {
        const IsaDevSlot& S = v_.layout_.devslot;
        if (!S.present || v_.cards_.empty()) return;
        drawCardWires(p, now, dark);
        {
            QFont cf = ui_;
            cf.setBold(true);
            p.setFont(cf);
            QString cap = QString::fromUtf8(S.caption.c_str());
            if (v_.hiddenCards_ > 0) cap += QCoreApplication::translate("IsaTopView", "  (+%1 not shown)").arg(v_.hiddenCards_);
            const double capY = S.y - IsaDevSlot::kBusAbove - 20;                          // above the bus
            p.setPen(dark ? QColor("#b4bdc9") : QColor("#4b5563"));
            const double capW = QFontMetrics(cf).horizontalAdvance(cap) + 12;
            if (!cap.isEmpty()) p.drawText(QRectF(S.x, capY, capW, 18), Qt::AlignLeft | Qt::AlignVCenter, cap);
            if (v_.cardsStale_) {
                p.setPen(QColor("#e0a000"));
                p.drawText(QRectF(S.x + capW, capY, 600, 18), Qt::AlignLeft | Qt::AlignVCenter, QCoreApplication::translate("IsaTopView", "(hardware changed: restart to apply)"));
            }
        }
        for (size_t i = 0; i < v_.cards_.size(); i++) {
            const IsaTopView::Card& c = v_.cards_[i];
            // virtual (simulated): blue; a real sensor: green; virtual after its connection failed: amber
            const QColor fill = IsaTopView::cardColour(c.source, "fill", dark);
            const QRectF r(S.cardX((int)i), S.cardY((int)i), S.w, S.h);
            const bool real = c.source == 1 || c.source == 4;                               // a real Edge device: a thick outline of its own colour
            p.setPen(QPen(IsaTopView::cardColour(c.source, "outline", dark), real ? 2.5 : 1));
            p.setBrush(fill);
            p.drawRoundedRect(r, 6, 6);
            QPainterPath bar;
            bar.addRoundedRect(QRectF(r.x(), r.y(), r.width(), 24), 6, 6);
            bar.addRect(QRectF(r.x(), r.y() + 12, r.width(), 12));
            p.setPen(Qt::NoPen);
            p.setBrush(fill.darker(135));
            p.drawPath(bar.simplified());
            QFont sf = ui_;                                                                 // the badge
            sf.setPixelSize(10);
            sf.setBold(true);
            const QString badge = QString::fromUtf8(c.badge.c_str());
            const int bw = std::min((int)(r.width() / 2), QFontMetrics(sf).horizontalAdvance(badge) + 10);
            const QRectF tag(r.right() - bw - 6, r.y() + 4, bw, 16);
            p.setBrush(IsaTopView::cardColour(c.source, "tag", dark));
            p.drawRoundedRect(tag, 4, 4);
            p.setFont(sf);
            p.setPen(QColor(10, 20, 40));
            p.drawText(tag, Qt::AlignCenter, QFontMetrics(sf).elidedText(badge, Qt::ElideRight, bw - 6));
            QFont tf = ui_;
            tf.setBold(true);
            p.setFont(tf);
            p.setPen(Qt::white);
            p.drawText(QRectF(r.x() + 8, r.y(), r.width() - 20 - bw, 24), Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(tf).elidedText(QString::fromUtf8(c.title.c_str()), Qt::ElideRight, (int)r.width() - 20 - bw));
            // lines: sensor, last transaction, fields..., counts (at the bottom)
            const double lh = 17;
            double y = r.y() + 27;
            const auto rowsAt = v_.cardRowAt_.find(c.name);
            auto line = [&](const QString& label, const QString& value, bool monoValue, const std::string& key = std::string()) {
                if (!key.empty() && rowsAt != v_.cardRowAt_.end()) {                          // touched by the last transaction: yellow, fading
                    const auto at = rowsAt->second.find(key);
                    if (at != rowsAt->second.end() && now - at->second < kFlashMs) {
                        QColor f("#ffe14d");
                        f.setAlphaF(0.75 * (1.0 - (double)(now - at->second) / kFlashMs));
                        p.setPen(Qt::NoPen);
                        p.setBrush(f);
                        p.drawRoundedRect(QRectF(r.x() + 3, y, r.width() - 6, lh), 3, 3);
                    }
                }
                p.setFont(ui_);
                p.setPen(QColor(255, 255, 255, 190));
                const int lw = label.isEmpty() ? 0 : QFontMetrics(ui_).horizontalAdvance(label) + 8;
                if (lw) p.drawText(QRectF(r.x() + 8, y, r.width() - 16, lh), Qt::AlignLeft | Qt::AlignVCenter, label);
                const QFont& vf = monoValue ? mono_ : ui_;
                p.setFont(vf);
                p.setPen(Qt::white);
                p.drawText(QRectF(r.x() + 8 + lw, y, r.width() - 16 - lw, lh), (lw ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter,
                           QFontMetrics(vf).elidedText(value, Qt::ElideRight, (int)(r.width() - 16 - lw)));
                y += lh;
            };
            line(QString(), QString::fromUtf8(c.sensor.c_str()), false);
            line(QCoreApplication::translate("IsaTopView", "last"), QString::fromUtf8(c.last.c_str()), true, "last");
            const int room = std::max(0, (int)((r.bottom() - lh - 4 - y) / lh));
            for (size_t f = 0; f < c.fields.size() && (int)f < room; f++) {
                if ((int)f == room - 1 && c.fields.size() > (size_t)room) {
                    line(QString(), QCoreApplication::translate("IsaTopView", "+%1 more fields (tooltip)").arg((int)(c.fields.size() - f)), false);
                    break;
                }
                line(QString::fromUtf8(c.fields[f].first.c_str()), QString::fromUtf8(c.fields[f].second.c_str()), true, c.fields[f].first);
            }
            y = r.bottom() - lh - 4;
            if (rowsAt != v_.cardRowAt_.end()) {
                const auto at = rowsAt->second.find("stats");
                if (at != rowsAt->second.end() && now - at->second < kFlashMs) {
                    QColor f("#ffe14d");
                    f.setAlphaF(0.75 * (1.0 - (double)(now - at->second) / kFlashMs));
                    p.setPen(Qt::NoPen);
                    p.setBrush(f);
                    p.drawRoundedRect(QRectF(r.x() + 3, y, r.width() - 6, lh), 3, 3);
                }
            }
            p.setFont(ui_);
            p.setPen(QColor(255, 255, 255, 170));
            p.drawText(QRectF(r.x() + 8, y, r.width() - 16, lh), Qt::AlignLeft | Qt::AlignVCenter, QString::fromUtf8(c.stats.c_str()));
            const auto fl = v_.cardFlash_.find(c.addr);                                     // an EXEC_XFER talked to it (red: not acknowledged)
            if (fl != v_.cardFlash_.end() && now - fl->second.first < kCardMs) {
                QColor k = fl->second.second ? kNackColour : domainColour(true);
                k.setAlphaF(1.0 - (double)(now - fl->second.first) / kCardMs);
                p.setPen(QPen(k, 4));
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(r.adjusted(-2, -2, 2, 2), 8, 8);
            }
            if (hoverCard_ == (int)i) {
                p.setPen(QPen(QColor(255, 255, 255, 220), 2, Qt::DashLine));
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(r.adjusted(-1, -1, 1, 1), 7, 7);
            }
        }
    }
    // the line from the devslot's box to the cards: trunk down to a bus above the cards, one branch per card (docs/EDGE_SENSORS.md 10.13.6)
    void drawCardWires(QPainter& p, qint64 now, bool dark) {
        const QColor wire = dark ? QColor("#8794a6") : QColor("#6b7686");
        std::vector<std::vector<QPointF>> lines;
        std::vector<std::pair<qint64, bool>> when;                                          // per line: lit at, NACK
        if (!v_.cardLines(lines, when)) return;
        for (size_t i = 0; i < lines.size(); i++) {
            QPainterPath path;
            path.moveTo(lines[i][0]);
            for (size_t k = 1; k < lines[i].size(); k++) path.lineTo(lines[i][k]);
            // the branch to a real Edge device's card has the real devices' colour; the trunk, the bus and virtual branches stay grey
            const int src = i >= 2 && i - 2 < v_.cards_.size() ? v_.cards_[i - 2].source : 0;
            const QColor own = src == 1 || src == 4 ? IsaTopView::cardColour(src, "wire", dark) : wire;
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(own, kWireWidth));
            p.drawPath(path);
            if (i >= 2) arrow(p, lines[i][lines[i].size() - 2], lines[i].back(), own);   // (the branches end in an arrow at their card)
            const qint64 age = now - when[i].first;
            if (age >= kLitMs) continue;
            QColor c = when[i].second ? kNackColour : domainColour(true);
            c.setAlphaF(1.0 - (double)age / kLitMs);
            QPen pen(c, kLitWidth);
            pen.setStyle(Qt::CustomDashLine);
            pen.setDashPattern({2.2, 1.4});
            pen.setDashOffset(-(double)age / 60.0);
            p.setPen(pen);
            p.drawPath(path);
            if (i >= 2) arrow(p, lines[i][lines[i].size() - 2], lines[i].back(), c);
        }
    }
    int cardAtPoint(const QPoint& pt) const { const double s = scale(); return v_.cardAt(pt.x() / s, pt.y() / s - kTopRoom); }
    // Edit layout: what is under p that can be dragged ("devslot" = the cards' area), and where (canvas units)
    std::string draggableAt(const QPoint& pt, QPointF& at) const {
        const double s = scale();
        at = QPointF(pt.x() / s, pt.y() / s - kTopRoom);
        if (const IsaBox* b = boxAtPoint(pt)) return b->id;
        if (v_.layout_.devslot.present) {
            const IsaRect a = isaDevslotArea(v_.layout_);
            if (at.x() >= a.x && at.x() <= a.x + a.w && at.y() >= a.y && at.y() <= a.y + a.h) return "devslot";
        }
        return std::string();
    }
    void mousePressEvent(QMouseEvent* e) override {
        if (!v_.editing_ || e->button() != Qt::LeftButton) { QWidget::mousePressEvent(e); return; }
        setFocus(Qt::MouseFocusReason);                                                    // (Esc and Ctrl+Z come here)
        QPointF at;
        const std::string id = draggableAt(e->pos(), at);
        if (id.empty()) return;
        const QPointF from = id == "devslot" ? QPointF(v_.layout_.devslot.x, v_.layout_.devslot.y)
                                             : QPointF(v_.layout_.box(id)->x, v_.layout_.box(id)->y);
        v_.drag_ = id;
        v_.dragFrom_ = from;
        v_.dragAt_ = from;
        v_.dragGrab_ = at - from;
        v_.dragOk_ = true;
        v_.dragMoved_ = false;
        v_.pressAt_ = e->pos();
        v_.scrollTimer_.start();
        e->accept();
    }
    void mouseMoveEvent(QMouseEvent* e) override {
        if (v_.editing_) {
            if (!v_.drag_.empty()) {
                if ((e->pos() - v_.pressAt_).manhattanLength() >= 4) v_.dragMoved_ = true;
                if (!v_.dragMoved_) return;
                v_.dragTo(e->pos());
                return;
            }
            QPointF at;
            setCursor(draggableAt(e->pos(), at).empty() ? Qt::ArrowCursor : Qt::SizeAllCursor);
            if (!hover_.empty() || hoverCard_ >= 0) { hover_.clear(); hoverCard_ = -1; update(); }
            return;
        }
        const int card = cardAtPoint(e->pos());
        const IsaBox* b = card >= 0 ? nullptr : boxAtPoint(e->pos());
        const std::string id = b ? b->id : std::string();
        if (id != hover_ || card != hoverCard_) { hover_ = id; hoverCard_ = card; setCursor(card >= 0 || (b && !b->target.empty()) ? Qt::PointingHandCursor : Qt::ArrowCursor); update(); }
    }
    void leaveEvent(QEvent*) override { if (!hover_.empty() || hoverCard_ >= 0) { hover_.clear(); hoverCard_ = -1; update(); } }
    void mouseReleaseEvent(QMouseEvent* e) override {
        if (e->button() != Qt::LeftButton) return;
        if (v_.editing_) {                                                                 // a drop; a click opens nothing while editing
            if (v_.drag_.empty()) return;
            const std::string id = v_.drag_;
            const bool moved = v_.dragMoved_ && v_.dragOk_ && v_.dragAt_ != v_.dragFrom_;
            const QPointF to = v_.dragAt_;
            v_.drag_.clear();
            v_.scrollTimer_.stop();
            v_.dragMoved_ = false;
            if (moved) v_.moveBox(id, to.x(), to.y());
            update();
            return;
        }
        const int card = cardAtPoint(e->pos());
        if (card >= 0) v_.activateCard(v_.cards_[(size_t)card].name);
        else if (const IsaBox* b = boxAtPoint(e->pos())) v_.activate(*b);
        else if (e->type() == QEvent::MouseButtonDblClick) v_.fit();
    }
    void mouseDoubleClickEvent(QMouseEvent* e) override { if (!v_.editing_ && !boxAtPoint(e->pos()) && cardAtPoint(e->pos()) < 0) v_.fit(); }
    void keyPressEvent(QKeyEvent* e) override {
        if (v_.editing_ && e->key() == Qt::Key_Escape && !v_.drag_.empty()) {               // the drag is called off
            v_.drag_.clear();
            v_.scrollTimer_.stop();
            v_.dragMoved_ = false;
            update();
            return;
        }
        if (v_.editing_ && e->matches(QKeySequence::Undo)) { v_.undoMove(); return; }
        QWidget::keyPressEvent(e);
    }
    // the wire under a point (within 5 units of it), for its name as a tool tip
    const IsaWire* wireAtPoint(const QPoint& pt) const {
        const double s = scale();
        const double x = pt.x() / s, y = pt.y() / s - kTopRoom;
        for (const IsaWire& w : v_.layout_.wires)
            for (size_t k = 0; k + 1 < w.points.size(); k++) {
                const double x0 = std::min(w.points[k].first, w.points[k + 1].first), x1 = std::max(w.points[k].first, w.points[k + 1].first);
                const double y0 = std::min(w.points[k].second, w.points[k + 1].second), y1 = std::max(w.points[k].second, w.points[k + 1].second);
                if (x >= x0 - 5 && x <= x1 + 5 && y >= y0 - 5 && y <= y1 + 5) return &w;
            }
        return nullptr;
    }
    // the right button: a box -> its parameters (and what a click does); the empty canvas -> the parameters of no box, every parameter
    void contextMenuEvent(QContextMenuEvent* e) override {
        QMenu m(this);
        m.setObjectName("isaTopMenu");
        const IsaBox* b = boxAtPoint(e->pos());
        const QPoint at = e->globalPos();
        if (b) {
            const std::string id = b->id;
            QAction* set = m.addAction(QCoreApplication::translate("IsaTopView", "Set parameters..."));
            set->setObjectName("isaSetParams");
            set->setEnabled(!b->params.empty());
            QObject::connect(set, &QAction::triggered, this, [this, id, at] { v_.editParams(id, at); });
            if (!b->target.empty()) {
                QAction* open = m.addAction(b->target == "code" ? QCoreApplication::translate("IsaTopView", "Show the line it is at") : QCoreApplication::translate("IsaTopView", "Open its panel"));
                QObject::connect(open, &QAction::triggered, this, [this, id] { if (const IsaBox* x = v_.layout_.box(id)) v_.activate(*x); });
            }
            m.addSeparator();
        }
        QAction* global = m.addAction(QCoreApplication::translate("IsaTopView", "Overall parameters (clock, pace, scheduling)..."));
        global->setObjectName("isaGlobalParams");
        QObject::connect(global, &QAction::triggered, this, [this, at] { v_.editParams(std::string(), at); });
        QAction* all = m.addAction(QCoreApplication::translate("IsaTopView", "All parameters..."));
        QObject::connect(all, &QAction::triggered, this, [this] { showAllParams(v_.ctx_, this); });
        m.exec(at);
        e->accept();
    }
    bool event(QEvent* e) override {
        if (e->type() == QEvent::ShortcutOverride && v_.editing_) {                         // Ctrl+Z and Esc belong to the drawing while editing it
            auto* k = static_cast<QKeyEvent*>(e);
            if (k->matches(QKeySequence::Undo) || k->key() == Qt::Key_Escape) { e->accept(); return true; }
        }
        if (e->type() == QEvent::ToolTip) {
            const auto* he = static_cast<QHelpEvent*>(e);
            const int card = cardAtPoint(he->pos());
            if (card >= 0) {
                QToolTip::showText(he->globalPos(), QString::fromUtf8(v_.cards_[(size_t)card].tip.c_str()), this);
                return true;
            }
            const IsaBox* b = boxAtPoint(he->pos());
            if (b && (!b->help.empty() || !b->params.empty())) {
                QString t = QString::fromUtf8(b->help.c_str());
                if (!b->params.empty()) {
                    const QString more = QCoreApplication::translate("IsaTopView", "Right button: Set parameters... (parameters: %1)").arg((int)b->params.size());
                    t += t.isEmpty() ? more : "\n" + more;
                }
                QToolTip::showText(he->globalPos(), t, this);
            }
            else if (const IsaWire* w = wireAtPoint(he->pos())) {                          // a wire: its name (also when there is no room to write it)
                QString t = QString::fromUtf8(w->label.c_str());
                if (t.isEmpty()) t = QString::fromUtf8(w->id.c_str());
                if (std::find(v_.unrouted_.begin(), v_.unrouted_.end(), w->id) != v_.unrouted_.end())
                    t += "\n" + QCoreApplication::translate("IsaTopView", "No course around the boxes was found: drawn straight");
                QToolTip::showText(he->globalPos(), t, this);
            }
            else QToolTip::hideText();
            return true;
        }
        return QWidget::event(e);
    }

private:
    static void arrow(QPainter& p, const QPointF& a, const QPointF& b, const QColor& c) {
        const QPointF d = b - a;
        const double len = std::hypot(d.x(), d.y());
        if (len < 1) return;
        const QPointF u(d.x() / len, d.y() / len), n(-u.y(), u.x());
        QPolygonF poly;
        poly << b << (b - u * 15 + n * 7.5) << (b - u * 15 - n * 7.5);
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawPolygon(poly);
    }
    friend class IsaTopView;
    IsaTopView& v_;
    QFont ui_, mono_;
    std::string hover_;
    int hoverCard_ = -1;
};

IsaTopView::IsaTopView(AppContext& ctx, QWidget* parent) : QScrollArea(parent), ctx_(ctx) {
    setObjectName("isaTopView");
    clock_.start();
    IsaLayout base = parseIsaLayout(defaultIsaLayoutText());
    std::string key = "builtin";
    const std::string file = ctx.settings.get("isatop.layout");                          // another drawing, same format
    if (!file.empty()) {
        std::ifstream in(file, std::ios::binary);
        std::stringstream ss;
        ss << in.rdbuf();
        IsaLayout l = parseIsaLayout(ss.str());
        if (in && l.errors.empty() && !l.boxes.empty()) { base = l; key = file; }
        else ctx.log.fire(QString("isatop.layout %1: %2").arg(fromStd(file), l.errors.empty() ? QString("cannot be read") : fromStd(l.errors[0])));
    }
    canvas_ = new IsaCanvas(*this);
    canvas_->setObjectName("isaTopCanvas");
    loadBase(base, key);
    setWidget(canvas_);
    setWidgetResizable(false);
    setFrameShape(QFrame::NoFrame);
    setMinimumHeight(120);
    scrollTimer_.setInterval(30);
    connect(&scrollTimer_, &QTimer::timeout, this, [this] {
        if (drag_.empty()) { scrollTimer_.stop(); return; }
        autoScrollStep(viewport()->mapFromGlobal(QCursor::pos()));
    });
    timer_.setInterval(40);
    connect(&timer_, &QTimer::timeout, this, [this] { tick(); });
    conns_.add(ctx.debugger.updated, [this](const SimUpdate& u) { feed(u); });
    conns_.add(ctx.debugger.focusChanged, [this](asmcore::Domain) { canvas_->update(); });
    conns_.add(ctx.debugger.simParams().changed, [this] { canvas_->update(); });
    // the device cards follow the environment file while nothing is debugged (a device added or removed in the Hardware Designer shows at once)
    conns_.add(ctx.workspace.documentChanged, [this](const std::string&) { refreshValues(); });
    conns_.add(ctx.workspace.projectChanged, [this] { refreshValues(); });            // the gear of a box turns amber when one of its parameters is changed
    refreshValues();
    rescale();
}

IsaTopView::~IsaTopView() = default;

QWidget* IsaTopView::canvas() const { return canvas_; }

void IsaTopView::loadBase(const IsaLayout& base, const std::string& key) {
    base_ = base;
    key_ = key;
    layout_ = base;
    ends_ = isaWireEnds(base_);
    undo_.clear();
    unrouted_.clear();
    drag_.clear();
    const std::string kept = key_.empty() ? std::string() : ctx_.settings.get("isatop.edits." + key_);
    if (!kept.empty() && !restoreIsaEdits(layout_, ends_, kept))
        ctx_.log.fire(QCoreApplication::translate("IsaTopView", "ISA Top: the kept layout edits cannot be read; the layout as loaded is shown"));
}

void IsaTopView::saveEdits() {
    if (!key_.empty()) ctx_.settings.set("isatop.edits." + key_, formatIsaEdits(base_, layout_));
}

bool IsaTopView::edited() const { return !formatIsaEdits(base_, layout_).empty(); }

void IsaTopView::resetLayout() {
    if (!edited()) return;
    IsaLayout before = layout_;
    layout_ = base_;
    unrouted_.clear();
    changed(std::move(before));
}

bool IsaTopView::exportLayout(const std::string& path, std::string& error) const {
    std::ofstream out(path, std::ios::binary);
    out << formatIsaLayout(layout_);
    out.close();
    if (!out) { error = "cannot write " + path; return false; }
    return true;
}

bool IsaTopView::importLayout(const std::string& path, std::string& error) {
    std::ifstream in(path, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    if (!in && ss.str().empty()) { error = "cannot read " + path; return false; }
    IsaLayout l = parseIsaLayout(ss.str());
    if (!l.errors.empty()) { error = l.errors[0]; return false; }
    if (l.boxes.empty()) { error = "it has no box"; return false; }
    ctx_.settings.set("isatop.layout", path);
    loadBase(l, path);
    values_.clear();
    changedAt_.clear();
    refreshValues();
    rescale();
    if (onEdited) onEdited();
    return true;
}

void IsaTopView::useBuiltinLayout() {
    ctx_.settings.set("isatop.layout", "");
    loadBase(parseIsaLayout(defaultIsaLayoutText()), "builtin");
    values_.clear();
    changedAt_.clear();
    refreshValues();
    rescale();
    if (onEdited) onEdited();
}

void IsaTopView::setLayout(const IsaLayout& l) {
    base_ = l;
    key_.clear();                                                                        // (another diagram for a test: nothing is kept)
    layout_ = l;
    ends_ = isaWireEnds(layout_);
    undo_.clear();
    unrouted_.clear();
    drag_.clear();
    lit_.clear();
    pulse_.clear();
    values_.clear();
    changedAt_.clear();
    cards_.clear();
    cardFlash_.clear();
    refreshValues();
    rescale();
}

void IsaTopView::setEditing(bool on) {
    if (on == editing_) return;
    editing_ = on;
    drag_.clear();
    dragMoved_ = false;
    canvas_->setCursor(Qt::ArrowCursor);
    canvas_->setFocusPolicy(on ? Qt::ClickFocus : Qt::NoFocus);
    scrollTimer_.stop();
    if (hint_) hint_->setVisible(!live_ && !editing_);
    rescale();                                                                            // (the room to drag into comes and goes)
    if (onEdited) onEdited();
}

void IsaTopView::changed(IsaLayout before) {
    undo_.push_back(std::move(before));
    if (undo_.size() > 50) undo_.erase(undo_.begin());
    saveEdits();
    rescale();                                                                            // (the canvas may have grown)
    if (onEdited) onEdited();
}

bool IsaTopView::moveBox(const std::string& id, double x, double y) {
    if (!isaPlacementOk(layout_, id, x, y)) return false;
    IsaLayout before = layout_;
    IsaPositions p;
    p[id] = {x, y};
    unrouted_ = applyIsaPositions(layout_, ends_, p);
    if (!unrouted_.empty()) ctx_.log.fire(QCoreApplication::translate("IsaTopView", "ISA Top: no course around the boxes for %1 (drawn straight)").arg(fromStd(joinWords(unrouted_))));
    changed(std::move(before));
    return true;
}

bool IsaTopView::undoMove() {
    if (undo_.empty()) return false;
    layout_ = undo_.back();
    undo_.pop_back();
    unrouted_.clear();
    saveEdits();
    rescale();
    if (onEdited) onEdited();
    return true;
}

void IsaTopView::rerouteAll() {
    IsaLayout before = layout_;
    unrouted_ = routeAllIsaWires(layout_, ends_);
    if (!unrouted_.empty()) ctx_.log.fire(QCoreApplication::translate("IsaTopView", "ISA Top: no course around the boxes for %1 (drawn straight)").arg(fromStd(joinWords(unrouted_))));
    changed(std::move(before));
}

void IsaTopView::fit() {
    fit_ = true;
    fitAll_ = true;
    rescale();
}

void IsaTopView::fitWidth() {
    fit_ = true;
    fitAll_ = false;
    rescale();
}

void IsaTopView::setZoom(double z) {
    fit_ = false;
    fitAll_ = false;
    zoom_ = std::max(0.2, std::min(3.0, z));
    rescale();
}

void IsaTopView::rescale() {
    if (fit_) {
        double z = (double)(viewport()->width() - 2) / canvasWidth();
        if (fitAll_) z = std::min(z, (double)(viewport()->height() - 2) / (fullHeight() + kTopRoom));
        zoom_ = std::max(0.2, std::min(1.5, z));
    }
    canvas_->resize((int)(canvasWidth() * zoom_), (int)((fullHeight() + kTopRoom) * zoom_));
    canvas_->update();
}

void IsaTopView::resizeEvent(QResizeEvent* e) {
    QScrollArea::resizeEvent(e);
    if (fit_) rescale();
}

void IsaTopView::wheelEvent(QWheelEvent* e) {
    if (e->modifiers() & Qt::ControlModifier) {
        setZoom(zoom_ * (e->angleDelta().y() > 0 ? 1.1 : 1 / 1.1));
        e->accept();
        return;
    }
    QScrollArea::wheelEvent(e);
}

std::string IsaTopView::instrAt(int domain, uint32_t pc) {
    SnapshotPtr prog = ctx_.debugger.session().program();
    if (prog.get() != instrsFor_) {                                                      // another program: the table is made again
        instrs_.clear();
        instrsFor_ = prog.get();
        if (prog) for (const asmcore::InstrInfo& i : prog->result.instrs) instrs_[{i.domain == asmcore::Domain::Main ? 0 : 1, i.pc}] = i.text;
    }
    const auto it = instrs_.find({domain, pc});
    return it == instrs_.end() ? std::string() : it->second;
}

void IsaTopView::refreshValues() {
    ViewPtr view = ctx_.debugger.session().view();
    live_ = view && ctx_.debugger.active();
    if (hint_) hint_->setVisible(!live_);
    const qint64 now = clock_.elapsed();
    if (values_.size() != layout_.boxes.size()) {
        values_.assign(layout_.boxes.size(), {});
        changedAt_.assign(layout_.boxes.size(), {});
    }
    bool changed = false;
    for (size_t bi = 0; bi < layout_.boxes.size(); bi++) {
        const IsaBox& b = layout_.boxes[bi];
        const bool first = values_[bi].size() != b.rows.size();
        if (first) { values_[bi].assign(b.rows.size(), std::string()); changedAt_[bi].assign(b.rows.size(), -1000000); }
        for (size_t ri = 0; ri < b.rows.size(); ri++) {
            const std::string v = isaValue(b.rows[ri].src, live_ ? view.get() : nullptr, [this](int d, uint32_t pc) { return instrAt(d, pc); });
            if (v != values_[bi][ri]) {
                if (!first && !values_[bi][ri].empty() && values_[bi][ri] != "-" && v != "-") changedAt_[bi][ri] = now;           // (not the first reading, not from or to "nothing")
                values_[bi][ri] = v;
                changed = true;
            }
        }
    }
    const size_t cardsBefore = cards_.size();
    const std::string before = cardsText();
    refreshCards(live_ ? view.get() : nullptr);
    if (cards_.size() != cardsBefore) rescale();                                         // the canvas grows / shrinks with the cards
    if (cardsText() != before) changed = true;
    if (changed || animating()) { canvas_->update(); if (animating() && !timer_.isActive()) timer_.start(); }
}

void IsaTopView::feed(const SimUpdate& u) {
    const qint64 now = clock_.elapsed();
    if (u.eventsReset || u.state == SimState::Empty) { lit_.clear(); pulse_.clear(); cardFlash_.clear(); }
    // the I2C transactions of the whole update (they are few, and at speed the last 300 events can be nothing but instructions): the card of that
    // address and its branch flash (b = ack)
    for (const asmcore::sim::Event& e : u.events) if (e.type == asmcore::sim::EventType::Bus) cardFlash_[(int)e.a] = {now, e.b == 0};
    const size_t from = u.events.size() > 300 ? u.events.size() - 300 : 0;
    for (size_t i = from; i < u.events.size(); i++) {
        const asmcore::sim::Event& e = u.events[i];
        if (e.type != asmcore::sim::EventType::Issue || (e.domain != 0 && e.domain != 1)) continue;
        for (const std::string& w : layout_.wiresFor(e.domain, e.what)) lit_[w] = {now, e.domain == 1};
        for (const IsaBox& b : layout_.boxes) if (b.kind == "decoder" && b.domain == e.domain) pulse_[b.id] = {now, e.domain == 1};
        // the units the instruction uses flash with it: the ALU on an ALU operation, where a MOV reads and writes, the arbiter and the CSRs on EXEC_CSR ...
        for (const std::string& id : layout_.boxesFor(e.domain, e.what)) pulse_[id] = {now, e.domain == 1};
    }
    refreshValues();
    if (animating() && !timer_.isActive()) timer_.start();
}

bool IsaTopView::animating() const {
    const qint64 now = clock_.elapsed();
    for (const auto& kv : lit_) if (now - kv.second.first < kLitMs) return true;
    for (const auto& kv : pulse_) if (now - kv.second.first < kPulseMs) return true;
    for (const auto& row : changedAt_) for (qint64 t : row) if (now - t < kFlashMs) return true;
    for (const Card& c : cards_) { auto f = cardFlash_.find(c.addr); if (f != cardFlash_.end() && now - f->second.first < std::max(kCardMs, kLitMs)) return true; }
    for (const auto& d : cardRowAt_) for (const auto& r : d.second) if (now - r.second < kFlashMs) return true;
    return false;
}

void IsaTopView::tick() {
    canvas_->update();
    if (!animating()) timer_.stop();
}

std::vector<std::string> IsaTopView::litWires() const {
    std::vector<std::string> v;
    const qint64 now = clock_.elapsed();
    for (const auto& kv : lit_) if (now - kv.second.first < kLitMs) v.push_back(kv.first);
    return v;
}
std::vector<std::string> IsaTopView::pulsingBoxes() const {
    std::vector<std::string> v;
    const qint64 now = clock_.elapsed();
    for (const auto& kv : pulse_) if (now - kv.second.first < kPulseMs) v.push_back(kv.first);
    return v;
}
std::vector<std::string> IsaTopView::flashingRows() const {
    std::vector<std::string> v;
    const qint64 now = clock_.elapsed();
    for (size_t bi = 0; bi < changedAt_.size() && bi < layout_.boxes.size(); bi++)
        for (size_t ri = 0; ri < changedAt_[bi].size() && ri < layout_.boxes[bi].rows.size(); ri++)
            if (now - changedAt_[bi][ri] < kFlashMs) v.push_back(layout_.boxes[bi].id + "/" + layout_.boxes[bi].rows[ri].label);
    for (const Card& c : cards_) {                                                       // (cards drawn now only)
        auto d = cardRowAt_.find(c.name);
        if (d == cardRowAt_.end()) continue;
        for (const auto& r : d->second) if (now - r.second < kFlashMs) v.push_back("card:" + c.name + "/" + r.first);
    }
    return v;
}
std::string IsaTopView::valueOf(const std::string& box, const std::string& label) const {
    for (size_t bi = 0; bi < layout_.boxes.size() && bi < values_.size(); bi++)
        if (layout_.boxes[bi].id == box)
            for (size_t ri = 0; ri < layout_.boxes[bi].rows.size() && ri < values_[bi].size(); ri++)
                if (layout_.boxes[bi].rows[ri].label == label) return values_[bi][ri];
    return "<none>";
}
QRect IsaTopView::boxRect(const std::string& id) const {
    if (const IsaBox* b = layout_.box(id)) return QRect((int)(b->x * zoom_), (int)((b->y + kTopRoom) * zoom_), (int)(b->w * zoom_), (int)(b->h * zoom_));
    return QRect();
}

void IsaTopView::editParams(const std::string& boxId, const QPoint& globalPos) {
    if (boxId.empty()) {
        showParamSet(ctx_, this, QCoreApplication::translate("IsaTopView", "Overall parameters"), globalParamKeys(), {}, QString(), QString(), globalPos);
        return;
    }
    const IsaBox* b = layout_.box(boxId);
    if (!b) return;
    showParamSet(ctx_, this, QCoreApplication::translate("IsaTopView", "%1: parameters").arg(QString::fromUtf8(b->title.c_str())), b->params, {}, QString(), QString(), globalPos);
}

void IsaTopView::activate(const IsaBox& b) {
    if (b.target.empty()) return;
    if (b.target == "code") {
        const asmcore::Domain d = b.domain == 1 ? asmcore::Domain::Peri : asmcore::Domain::Main;
        const DebugLocation loc = ctx_.debugger.location(d);
        if (!loc.valid) { ctx_.status.fire(QCoreApplication::translate("IsaTopView", "Start debugging to see where the %1 decoder is").arg(b.domain == 1 ? "Peri" : "Main")); return; }
        Location l;
        l.file = loc.file;
        l.line = loc.line;
        ctx_.showExecution.fire(l);
        return;
    }
    ctx_.showPanel.fire(QString::fromStdString(b.target));
}

// ---- the device cards (docs/EDGE_SENSORS.md 10.13) ----------------------------------------------------------------------------------------------------

namespace {
std::string hexOf(uint32_t v, int digits) {
    char b[16];
    std::snprintf(b, sizeof b, "0x%0*X", digits, v);
    return b;
}
std::string numberText(double v) {
    char b[32];
    std::snprintf(b, sizeof b, "%.2f", v);
    return b;
}
}  // namespace

std::string IsaTopView::Card::text() const {
    std::string t = title + "  [" + badge + "]\n" + sensor + "\n" + last;
    for (const auto& f : fields) t += "\n" + f.first + " " + f.second;
    return t + "\n" + stats;
}

std::string IsaTopView::cardsText() const {
    std::string t;
    for (const Card& c : cards_) t += c.text() + "\n--\n";
    return t;
}

// The sensor definition each device of the project's hardware description uses (read again after each build).
void IsaTopView::loadSensorInfo() {
    if (ctx_.workspace.revision() == sensorFor_) return;
    sensorFor_ = ctx_.workspace.revision();
    sensorOf_.clear();
    liveOf_.clear();
    if (!ctx_.workspace.hasProject() || ctx_.workspace.project().hardware.empty()) return;
    asmcore::Hardware hw;
    std::vector<std::string> errors;
    if (!loadHardware(ctx_.workspace, ctx_.workspace.project().absolute(ctx_.workspace.project().hardware), hw, errors)) return;
    for (const asmcore::HwDevice& d : hw.devices) {
        if (d.sensor.empty()) continue;
        const asmcore::HwSensor* s = hw.findSensor(d.sensor);
        sensorOf_[d.name] = s && !s->type.empty() ? d.sensor + " (" + s->type + ")" : d.sensor;
    }
    for (const asmcore::HwDataSource& d : hw.dataSources) {
        if (d.source == "replay") {
            liveOf_[d.device] = "replay " + d.file.substr(d.file.find_last_of("/\\") + 1);
            continue;
        }
        const asmcore::HwConnection* c = hw.findConnection(d.connection);
        std::string type = c ? c->type : std::string("?");
        for (char& ch : type) ch = (char)std::toupper((unsigned char)ch);
        liveOf_[d.device] = type + " " + d.connection;
    }
}

void IsaTopView::refreshCards(const SimView* view) {
    cards_.clear();
    hiddenCards_ = 0;
    cardsStale_ = false;
    if (!layout_.devslot.present) return;
    // the devices of the environment file now (the Hardware Designer writes it as soon as a device is added or removed)
    if (envFor_ != ctx_.workspace.revision()) {                                           // (read again only when the workspace changed)
        envFor_ = ctx_.workspace.revision();
        envDevices_.clear();
        if (ctx_.workspace.hasProject() && !ctx_.workspace.project().environment.empty()) {
            const std::string path = ctx_.workspace.project().absolute(ctx_.workspace.project().environment);
            std::string env;
            if (Document* d = ctx_.workspace.find(path)) env = d->text;
            else ctx_.workspace.fileSystem()->read(path, env);
            envDevices_ = environmentDevices(env);
        }
    }
    const std::vector<asmcore::sim::DeviceStatus>& fromEnv = envDevices_;
    loadSensorInfo();
    // a card for each virtual device (2) and each device relayed to a real sensor (4) (U-10; scripted devices and the EEPROM have none)
    auto carded = [this](const asmcore::sim::DeviceStatus& d) { return d.kind == "virtual" || d.kind == "live" || d.kind == "replay" || liveOf_.count(d.name) != 0; };
    auto cardSet = [&](const std::vector<asmcore::sim::DeviceStatus>& v, bool fromFile) {
        std::vector<std::tuple<std::string, int, bool>> out;
        for (const auto& d : v)
            if (carded(d)) out.push_back(std::make_tuple(d.name, d.addr, fromFile ? liveOf_.count(d.name) != 0 : d.kind == "live" || d.kind == "replay"));
        return out;
    };
    const bool live = view != nullptr;
    const std::vector<asmcore::sim::DeviceStatus>& devices = live ? view->devices : fromEnv;   // debugging: what is simulated
    if (live && ctx_.workspace.hasProject()) cardsStale_ = cardSet(fromEnv, true) != cardSet(view->devices, false);
    // a device whose transaction count rose since the view before had a transaction: its card and branch flash (red if a NACK came with it). (Events
    // alone would miss some: at speed an update carries only the newest events.) A count that went down is a rewind or a restart: no flash.
    if (live) {
        const qint64 now = clock_.elapsed();
        std::map<std::string, std::pair<uint64_t, uint64_t>> seen;
        for (const asmcore::sim::DeviceStatus& d : devices) {
            seen[d.name] = {d.xfers, d.nacks};
            auto b = seenXfers_.find(d.name);
            if (b != seenXfers_.end() && d.xfers > b->second.first) {
                cardFlash_[d.addr] = {now, d.nacks > b->second.second};
                std::map<std::string, qint64>& rows = cardRowAt_[d.name];               // the rows it touched flash yellow, as the boxes' rows do
                rows["last"] = now;
                rows["stats"] = now;
                for (const std::string& f : d.last.touched) rows[f] = now;
            }
        }
        seenXfers_.swap(seen);
    } else { seenXfers_.clear(); cardRowAt_.clear(); }
    for (const asmcore::sim::DeviceStatus& d : devices) {
        if (!carded(d)) continue;
        if ((int)cards_.size() >= IsaDevSlot::kMaxCards) { hiddenCards_++; continue; }
        Card c;
        c.name = d.name;
        c.addr = d.addr;
        const auto lv = liveOf_.find(d.name);
        if (live && (d.kind == "live" || d.kind == "replay")) {
            const bool virt = d.source.compare(0, 7, "virtual") == 0;
            c.source = virt ? 2 : d.kind == "replay" ? 3 : 1;
            const std::string unplugged = " (unplugged)";
            if (!virt && d.source.size() > unplugged.size() && d.source.compare(d.source.size() - unplugged.size(), unplugged.size(), unplugged) == 0) {
                c.source = 4;                                                     // its adapter was pulled out (docs/EDGE_SENSORS.md 10.18)
                c.badge = QCoreApplication::translate("IsaTopView", "%1 (pulled out)")
                              .arg(QString::fromStdString(d.source.substr(0, d.source.size() - unplugged.size()))).toStdString();
            } else if (!virt) c.badge = d.source;
            else if (d.source.find(" failed)") != std::string::npos)
                c.badge = QCoreApplication::translate("IsaTopView", "virtual (%1 failed)").arg(QString::fromStdString(d.source.substr(d.source.find('(') + 1, d.source.find(" failed") - d.source.find('(') - 1))).toStdString();
            else c.badge = QCoreApplication::translate("IsaTopView", "virtual (left the recording)").toStdString();
        } else if (!live && lv != liveOf_.end()) {
            c.source = lv->second.compare(0, 7, "replay ") == 0 ? 3 : 1;
            c.badge = lv->second;
        } else c.badge = QCoreApplication::translate("IsaTopView", "virtual").toStdString();
        c.title = d.name + "  " + hexOf((uint32_t)d.addr, 2);
        auto s = sensorOf_.find(d.name);
        c.sensor = s != sensorOf_.end() ? s->second : QCoreApplication::translate("IsaTopView", "no sensor definition").toStdString();
        if (!live) c.last = "-";
        else if (!d.last.valid) c.last = QCoreApplication::translate("IsaTopView", "no XFER yet").toStdString();
        else {
            c.last = d.last.read ? "R " : "W ";
            c.last += d.last.addrLen > 0 ? hexOf(d.last.reg, d.last.addrLen > 1 ? 4 : 2) : (d.last.read ? "ptr " + hexOf(d.last.start, 2) : std::string("ptr"));
            if (d.last.read) c.last += " x" + std::to_string(d.last.len);
            if (!d.last.ack) c.last += "  NACK";
            else {
                c.last += " :";
                for (size_t i = 0; i < d.last.data.size() && i < 8; i++) { char b[4]; std::snprintf(b, sizeof b, " %02X", d.last.data[i]); c.last += b; }
                if (d.last.data.size() > 8) c.last += " ..";
            }
        }
        c.tip = d.name + " @ " + hexOf((uint32_t)d.addr, 2) + "  [" + c.sensor + "]  " + c.badge + "\n" +
                (c.source == 3 ? QCoreApplication::translate("IsaTopView", "Recording: the values are the bytes recorded up to this point, decoded:").toStdString()
                 : c.source == 1 || c.source == 4 ? QCoreApplication::translate("IsaTopView", "Real sensor: the values are the bytes it gave last, decoded:").toStdString()
                               : QCoreApplication::translate("IsaTopView", "What a read in this cycle would give (before it becomes register bytes):").toStdString());
        for (const asmcore::sim::DeviceFieldValue& f : d.fields) {
            std::string v = !live ? "- " + f.unit
                            : f.valid ? numberText(f.value) + (f.unit.empty() ? std::string() : " " + f.unit)
                            : c.source == 1 || c.source == 3 || c.source == 4 ? QCoreApplication::translate("IsaTopView", "- (not read yet)").toStdString()
                                            : QCoreApplication::translate("IsaTopView", "- (not measured yet)").toStdString();
            while (!v.empty() && v.back() == ' ') v.pop_back();
            c.fields.push_back({f.name, v});
            c.tip += "\n  " + f.name + " = " + v + "   (" + f.generator + ")";
        }
        c.stats = !live ? QCoreApplication::translate("IsaTopView", "start debugging (F5) for values").toStdString()
                  : d.reportsNack ? QCoreApplication::translate("IsaTopView", "XFER %1   NACK %2").arg((qulonglong)d.xfers).arg((qulonglong)d.nacks).toStdString()
                                  : QCoreApplication::translate("IsaTopView", "XFER %1   NACK -").arg((qulonglong)d.xfers).toStdString();
        if (live && !d.reportsNack)
            c.tip += "\n" + QCoreApplication::translate("IsaTopView", "This connection cannot see a NACK (CH341): a sensor that is not connected reads 0xFF.").toStdString();
        if (d.last.valid) c.stats += "   @" + std::to_string((unsigned long long)d.last.at);
        c.tip += "\n" + QCoreApplication::translate("IsaTopView", "Click: show it in the Hardware Designer").toStdString();
        cards_.push_back(c);
    }
}

// The cards' line: [0] trunk (from the bottom of the devslot's box down to the bus), [1] the bus, [2..] one branch per card; with when each was lit.
QColor IsaTopView::cardColour(int source, const std::string& part, bool dark) {
    switch (source) {
    case 1:                                                                          // a real Edge device (live): green
        if (part == "fill") return QColor("#2e6e4a");
        if (part == "tag") return QColor("#5fd38a");
        if (part == "outline") return QColor("#5fd38a");
        return dark ? QColor("#4fc27e") : QColor("#2f9a5c");
    case 4:                                                                          // a real Edge device whose adapter was pulled out: red
        if (part == "fill") return QColor("#7a2e2e");
        if (part == "tag") return QColor("#ff6b6b");
        if (part == "outline") return QColor("#ff6b6b");
        return dark ? QColor("#e05a5a") : QColor("#c03a3a");
    case 2:                                                                          // virtual after its connection failed: amber
        if (part == "fill") return QColor("#7a5c1c");
        if (part == "tag") return QColor("#ffc44d");
        break;
    case 3:                                                                          // replay: purple
        if (part == "fill") return QColor("#57407e");
        if (part == "tag") return QColor("#b98cff");
        break;
    default:                                                                         // virtual (the simulator's module): blue
        if (part == "fill") return QColor("#2f5d8a");
        if (part == "tag") return QColor("#4fa3ff");
        break;
    }
    if (part == "outline") return cardColour(source, "fill", dark).darker(150);
    return dark ? QColor("#8794a6") : QColor("#6b7686");                            // the wire of a virtual device: grey, as the bus
}

int IsaTopView::cardSource(const std::string& device) const {
    for (const Card& c : cards_) if (c.name == device) return c.source;
    return -1;
}

bool IsaTopView::cardLines(std::vector<std::vector<QPointF>>& lines, std::vector<std::pair<qint64, bool>>& when) const {
    const IsaDevSlot& S = layout_.devslot;
    const IsaBox* from = S.present && !S.from.empty() ? layout_.box(S.from) : nullptr;
    if (!from || cards_.empty()) return false;
    const double busY = S.y - IsaDevSlot::kBusAbove;
    const bool routed = S.trunk.size() >= 2;                                              // Edit layout routed it around boxes
    const double fx = routed ? S.trunk.back().first : from->x + from->w / 2;
    double lo = fx, hi = fx;
    std::pair<qint64, bool> any{-1000000, false};
    std::vector<std::pair<qint64, bool>> branch;
    for (size_t i = 0; i < cards_.size(); i++) {
        const double cx = S.cardX((int)i) + S.w / 2;
        lo = std::min(lo, cx);
        hi = std::max(hi, cx);
        auto f = cardFlash_.find(cards_[i].addr);
        branch.push_back(f == cardFlash_.end() ? std::make_pair((qint64)-1000000, false) : f->second);
        if (branch.back().first > any.first) any = branch.back();
    }
    if (routed) {
        std::vector<QPointF> t;
        for (const auto& q : S.trunk) t.push_back(QPointF(q.first, q.second));
        lines.push_back(t);
    } else lines.push_back({QPointF(fx, from->y + from->h), QPointF(fx, busY)});
    lines.push_back({QPointF(lo, busY), QPointF(hi, busY)});
    when.push_back(any);
    when.push_back(any);
    for (size_t i = 0; i < cards_.size(); i++) {
        const double cx = S.cardX((int)i) + S.w / 2;
        lines.push_back({QPointF(cx, busY), QPointF(cx, S.cardY((int)i))});
        when.push_back(branch[i]);
    }
    return true;
}

std::vector<std::string> IsaTopView::litDeviceWires() const {
    std::vector<std::string> v;
    std::vector<std::vector<QPointF>> lines;
    std::vector<std::pair<qint64, bool>> when;
    if (!cardLines(lines, when)) return v;
    const qint64 now = clock_.elapsed();
    for (size_t i = 0; i < when.size(); i++) {
        if (now - when[i].first >= kLitMs) continue;
        std::string n = i == 0 ? "trunk" : i == 1 ? "bus" : "branch:" + cards_[i - 2].name;
        if (when[i].second) n += " nack";
        v.push_back(n);
    }
    return v;
}

int IsaTopView::cardAt(double x, double y) const {
    const IsaDevSlot& S = layout_.devslot;
    for (size_t i = 0; i < cards_.size(); i++)
        if (x >= S.cardX((int)i) && x <= S.cardX((int)i) + S.w && y >= S.cardY((int)i) && y <= S.cardY((int)i) + S.h) return (int)i;
    return -1;
}

double IsaTopView::canvasHeight() const {
    const IsaDevSlot& S = layout_.devslot;
    if (!S.present || cards_.empty()) return layout_.height;
    return std::max(layout_.height, S.cardY((int)cards_.size() - 1) + S.h + 20);
}

double IsaTopView::canvasWidth() const {
    double w = base_.width > 0 ? base_.width : layout_.width;                           // (never narrower than the layout as drawn)
    for (const IsaBox& b : layout_.boxes) w = std::max(w, b.x + b.w + 20);
    for (const IsaWire& x : layout_.wires) for (const auto& q : x.points) w = std::max(w, q.first + 20);
    if (layout_.devslot.present) {
        const IsaRect a = isaDevslotArea(layout_);
        w = std::max(w, a.x + a.w + 20);
    }
    return w + (editing_ ? kRoomW : 0);
}

double IsaTopView::fullHeight() const {
    double h = std::max(canvasHeight(), base_.height);
    for (const IsaBox& b : layout_.boxes) h = std::max(h, b.y + b.h + 20);
    for (const IsaWire& x : layout_.wires) for (const auto& q : x.points) h = std::max(h, q.second + 20);
    if (editing_ && layout_.devslot.present) {                                            // (the whole cards' area can be taken and dragged)
        const IsaRect a = isaDevslotArea(layout_);
        h = std::max(h, a.y + a.h + 20);
    }
    return h + (editing_ ? kRoomH : 0);
}

void IsaTopView::dragTo(const QPoint& canvasPos) {
    if (drag_.empty()) return;
    const QPointF at(canvasPos.x() / zoom_, canvasPos.y() / zoom_ - kTopRoom);
    const QPointF tl = at - dragGrab_;
    dragAt_ = QPointF(std::round(tl.x() / 10) * 10, std::round(tl.y() / 10) * 10);       // (snapped to the grid of 10)
    dragOk_ = isaPlacementOk(layout_, drag_, dragAt_.x(), dragAt_.y());
    canvas_->update();
}

bool IsaTopView::autoScrollStep(const QPoint& vp) {
    if (drag_.empty()) return false;
    const int edge = 30, step = 20;
    const int dx = vp.x() < edge ? -step : vp.x() > viewport()->width() - edge ? step : 0;
    const int dy = vp.y() < edge ? -step : vp.y() > viewport()->height() - edge ? step : 0;
    const int h0 = horizontalScrollBar()->value(), v0 = verticalScrollBar()->value();
    if (dx) horizontalScrollBar()->setValue(h0 + dx);
    if (dy) verticalScrollBar()->setValue(v0 + dy);
    const bool moved = horizontalScrollBar()->value() != h0 || verticalScrollBar()->value() != v0;
    if (moved) {                                                                          // the mouse stands still over the canvas that moved under it
        dragMoved_ = true;
        dragTo(canvas_->mapFrom(viewport(), vp));
    }
    return moved;
}

void IsaTopView::activateCard(const std::string& device) { ctx_.showDevice.fire(device); }

std::vector<std::string> IsaTopView::deviceCards() const {
    std::vector<std::string> v;
    for (const Card& c : cards_) v.push_back(c.name);
    return v;
}
std::string IsaTopView::cardText(const std::string& device) const {
    for (const Card& c : cards_) if (c.name == device) return c.text();
    return "<none>";
}
std::vector<std::string> IsaTopView::flashingCards() const {
    std::vector<std::string> v;
    const qint64 now = clock_.elapsed();
    for (const Card& c : cards_) { auto f = cardFlash_.find(c.addr); if (f != cardFlash_.end() && now - f->second.first < kCardMs) v.push_back(c.name); }
    return v;
}
QRect IsaTopView::cardRect(const std::string& device) const {
    const IsaDevSlot& S = layout_.devslot;
    for (size_t i = 0; i < cards_.size(); i++)
        if (cards_[i].name == device) return QRect((int)(S.cardX((int)i) * zoom_), (int)((S.cardY((int)i) + kTopRoom) * zoom_), (int)(S.w * zoom_), (int)(S.h * zoom_));
    return QRect();
}

QWidget* createIsaTopPanel(AppContext& ctx) {
    auto* page = new QWidget;
    page->setObjectName("isaTopPanel");
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);
    auto* top = new QHBoxLayout;
    top->setContentsMargins(4, 2, 4, 2);
    auto* title = new QLabel(QCoreApplication::translate("IsaTopView", "ISA Top"));
    QFont f = title->font();
    f.setBold(true);
    title->setFont(f);
    top->addWidget(title);
    // what was written on the diagram itself (over its top wire): while nothing is debugged
    auto* hint = new QLabel(QCoreApplication::translate("IsaTopView", "Start debugging (F5) to see the diagram live: the values below are what the simulator holds."));
    hint->setObjectName("isaTopHint");
    hint->setStyleSheet("color: #b8860b;");
    hint->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);                    // (a narrow page cuts it instead of pushing the buttons out)
    hint->setToolTip(hint->text());
    top->addSpacing(10);
    top->addWidget(hint, 1);
    auto* fit = new QPushButton(QCoreApplication::translate("IsaTopView", "Fit"));
    fit->setObjectName("isaTopFit");
    fit->setToolTip(QCoreApplication::translate("IsaTopView", "The whole diagram in the view (double click on the empty canvas does the same; Ctrl+wheel zooms)"));
    auto* one = new QPushButton("100%");
    one->setObjectName("isaTopActual");
    auto* wide = new QPushButton(QCoreApplication::translate("IsaTopView", "Fit width"));
    wide->setObjectName("isaTopFitWidth");
    wide->setToolTip(QCoreApplication::translate("IsaTopView", "The whole width of the diagram in the view, readable; the rest scrolls"));
    auto* params = new QPushButton(QCoreApplication::translate("IsaTopView", "All parameters..."));
    params->setObjectName("isaTopAllParams");
    params->setToolTip(QCoreApplication::translate("IsaTopView", "Every simulator parameter: search, the parameter file, restart with them. The parameters of one part: the right button on its box (a box with \xE2\x9A\x99 has some)"));
    // the time line under the diagram (run controls, the cycle slider, the sequencers) on / off: off = the whole page for the diagram
    auto* timeline = new QPushButton(QCoreApplication::translate("IsaTopView", "Time line"));
    timeline->setObjectName("isaTopTimeline");
    timeline->setCheckable(true);
    timeline->setChecked(settingBool(ctx.settings, "simulator.timeline"));
    timeline->setToolTip(QCoreApplication::translate("IsaTopView", "Show or hide what is under the diagram: the run controls, the cycle slider and the sequencers. Hidden, the diagram has the whole page"));
    // Edit layout (docs/SIM_VISUAL_DESIGN.md S4): drag the boxes; the menu next to it has what goes with it
    auto* edit = new QPushButton(QCoreApplication::translate("IsaTopView", "Edit layout"));
    edit->setObjectName("isaTopEdit");
    edit->setCheckable(true);
    edit->setToolTip(QCoreApplication::translate("IsaTopView", "Drag the boxes (and the device cards) to other places; the wires go around them. A click opens nothing while it is on. Ctrl+Z undoes a move, Esc calls a drag off"));
    auto* layoutMenu = new QToolButton;
    layoutMenu->setObjectName("isaTopLayoutMenu");
    layoutMenu->setText(QCoreApplication::translate("IsaTopView", "Layout"));
    layoutMenu->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(layoutMenu);
    QAction* undoAct = menu->addAction(QCoreApplication::translate("IsaTopView", "Undo the last change"));
    undoAct->setObjectName("isaTopUndo");
    undoAct->setShortcut(QKeySequence::Undo);
    undoAct->setShortcutContext(Qt::WidgetShortcut);                                       // (shown in the menu; the drawing handles Ctrl+Z itself)
    QAction* rerouteAct = menu->addAction(QCoreApplication::translate("IsaTopView", "Route every wire again"));
    rerouteAct->setObjectName("isaTopReroute");
    rerouteAct->setToolTip(QCoreApplication::translate("IsaTopView", "Every wire takes the course the router finds, not only those that touch a moved box"));
    menu->addSeparator();
    QAction* resetAct = menu->addAction(QCoreApplication::translate("IsaTopView", "Reset the layout"));
    resetAct->setObjectName("isaTopReset");
    resetAct->setToolTip(QCoreApplication::translate("IsaTopView", "Back to the layout as loaded (the built-in one or the layout file): every box where it was drawn"));
    QAction* exportAct = menu->addAction(QCoreApplication::translate("IsaTopView", "Export the layout..."));
    exportAct->setObjectName("isaTopExport");
    QAction* importAct = menu->addAction(QCoreApplication::translate("IsaTopView", "Import a layout..."));
    importAct->setObjectName("isaTopImport");
    QAction* builtinAct = menu->addAction(QCoreApplication::translate("IsaTopView", "Use the built-in layout"));
    builtinAct->setObjectName("isaTopBuiltin");
    layoutMenu->setMenu(menu);
    auto* editHint = new QLabel(QCoreApplication::translate("IsaTopView", "Editing the layout: drag a box; Ctrl+Z undoes; Edit layout again to finish"));
    editHint->setObjectName("isaTopEditHint");
    editHint->setStyleSheet("color: #3fa06a;");
    editHint->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    editHint->setVisible(false);
    top->insertWidget(top->indexOf(hint) + 1, editHint, 1);
    top->addWidget(edit);
    top->addWidget(layoutMenu);
    top->addSpacing(12);
    top->addWidget(timeline);
    top->addWidget(params);
    top->addSpacing(12);
    top->addWidget(wide);
    top->addWidget(fit);
    top->addWidget(one);
    lay->addLayout(top);
    auto* view = new IsaTopView(ctx);
    lay->addWidget(view, 1);
    view->setHint(hint);
    QObject::connect(fit, &QPushButton::clicked, view, [view] { view->fit(); });
    QObject::connect(wide, &QPushButton::clicked, view, [view] { view->fitWidth(); });
    QObject::connect(one, &QPushButton::clicked, view, [view] { view->setZoom(1.0); });
    QObject::connect(params, &QPushButton::clicked, view, [&ctx, view] { showAllParams(ctx, view); });
    QObject::connect(edit, &QPushButton::toggled, view, [view](bool on) { view->setEditing(on); });
    QObject::connect(undoAct, &QAction::triggered, view, [view] { view->undoMove(); });
    QObject::connect(rerouteAct, &QAction::triggered, view, [view] { view->rerouteAll(); });
    QObject::connect(resetAct, &QAction::triggered, view, [view] { view->resetLayout(); });
    QObject::connect(exportAct, &QAction::triggered, view, [view] {
        const QString f = QFileDialog::getSaveFileName(view, QCoreApplication::translate("IsaTopView", "Export the layout"), QString("isa_top.layout"),
                                                       QCoreApplication::translate("IsaTopView", "ISA Top layouts (*.layout);;All files (*)"));
        std::string err;
        if (!f.isEmpty() && !view->exportLayout(toStd(f), err))
            QMessageBox::warning(view, QCoreApplication::translate("IsaTopView", "Export the layout"), fromStd(err));
    });
    QObject::connect(importAct, &QAction::triggered, view, [view] {
        const QString f = QFileDialog::getOpenFileName(view, QCoreApplication::translate("IsaTopView", "Import a layout"), QString(),
                                                       QCoreApplication::translate("IsaTopView", "ISA Top layouts (*.layout);;All files (*)"));
        std::string err;
        if (!f.isEmpty() && !view->importLayout(toStd(f), err))
            QMessageBox::warning(view, QCoreApplication::translate("IsaTopView", "Import a layout"), QCoreApplication::translate("IsaTopView", "It cannot be used: %1").arg(fromStd(err)));
    });
    QObject::connect(builtinAct, &QAction::triggered, view, [view] { view->useBuiltinLayout(); });
    auto sync = [view, undoAct, editHint, edit, resetAct, builtinAct] {
        undoAct->setEnabled(view->canUndo());
        resetAct->setEnabled(view->edited());
        builtinAct->setEnabled(!view->layoutFile().empty());
        editHint->setVisible(view->editing());
        if (edit->isChecked() != view->editing()) edit->setChecked(view->editing());
    };
    view->onEdited = sync;
    sync();
    return page;
}

}  // namespace acide
