// The Build summary panel (U7, docs/ASM_SYNTAX.md "build summary"): what asmc --summary prints, for the newest build, with an explanation of every
// number in its tool tip. The numbers come from asmcore::buildSummary; this file only words and colours them.
#include <QColor>
#include <QCoreApplication>
#include <QHeaderView>
#include <QLabel>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "asmcore/readiness.h"
#include "asmcore/summary.h"
#include "panel_registry.h"
#include "text_util.h"

namespace acide {
namespace {

class BuildSummaryPanel : public QWidget {
    Q_DECLARE_TR_FUNCTIONS(BuildSummaryPanel)
public:
    enum { kWhat = 0, kUsed, kLimit, kShare, kFrom, kColumns };

    explicit BuildSummaryPanel(AppContext& ctx) : ctx_(ctx) {
        setObjectName("buildSummary");
        auto* lay = new QVBoxLayout(this);
        lay->setContentsMargins(4, 4, 4, 4);
        head_ = new QLabel;
        head_->setObjectName("summaryHead");
        head_->setWordWrap(true);
        head_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        lay->addWidget(head_);
        tree_ = new QTreeWidget;
        tree_->setObjectName("summaryTree");
        tree_->setColumnCount(kColumns);
        tree_->setHeaderLabels({tr("Item"), tr("Used"), tr("Limit"), tr("Share"), tr("Limit from (profile)")});
        tree_->headerItem()->setToolTip(kFrom, tr("The profile key that sets the limit: change it in the project's profile when the hardware has more room"));
        tree_->setRootIsDecorated(true);
        tree_->setUniformRowHeights(true);
        tree_->header()->setStretchLastSection(true);
        lay->addWidget(tree_, 1);
        verdict_ = new QLabel;
        verdict_->setObjectName("summaryVerdict");
        verdict_->setWordWrap(true);
        lay->addWidget(verdict_);
        conns_.add(ctx.snapshotChanged, [this](SnapshotPtr s) { show(s); });
        show(ctx.snapshot);
    }

private:
    static QString n(int64_t v) { return QString::number((qlonglong)v); }

    QString unitText(const std::string& u) const {
        if (u == "bytes") return tr("bytes");
        if (u == "words") return tr("words");
        return tr("entries");
    }

    QString whatText(const asmcore::SummaryUse& u) const {
        const QString d = fromStd(u.domain);
        if (u.id.rfind("table.", 0) == 0) return fromStd(u.name);
        if (u.id == "main.image" || u.id == "peri.image") return tr("%1 image").arg(d);
        if (u.id == "main.code" || u.id == "peri.code") return tr("%1 code").arg(d);
        if (u.id == "sram.main" || u.id == "sram.peri") return tr("%1 SRAM window").arg(d);
        if (u.id == "sram.total") return tr("Program SRAM (both images)");
        if (u.id == "eeprom") return tr("EEPROM");
        return fromStd(u.name);
    }

    QString explain(const asmcore::SummaryUse& u) const {
        const QString d = fromStd(u.domain), from = fromStd(u.limitFrom);
        if (u.id == "main.image" || u.id == "peri.image")
            return tr("Bytes of the %1 logical image: its code, the descriptor tables and the constant pool / DeviceMap. The limit is the SRAM window reserved "
                      "for it (profile %2); a bigger image is error E312.").arg(d, from);
        if (u.id == "main.code" || u.id == "peri.code")
            return tr("Bytes of executable %1 code. The limit is the smaller of max_code_bytes and what the PC can address (profile %2); more is error E302. "
                      "A branch target must also lie in the first 256 bytes (E310).").arg(d, from);
        if (u.id == "sram.main" || u.id == "sram.peri")
            return tr("32-bit words of the shared program SRAM the %1 image occupies, against the window reserved for it (profile %2).").arg(d, from);
        if (u.id == "sram.total")
            return tr("Words both images occupy of the whole program SRAM (profile sram_depth_words). The two windows themselves must fit the SRAM and not overlap (E311).");
        if (u.id == "eeprom")
            return tr("Bytes the EEPROM image reaches (the end of its last region) against the size of the EEPROM (profile eeprom_capacity).");
        if (u.name == "MAIN_CONST_POOL")
            return tr("Bytes of the Main constant pool against const_pool_max (a MOV source offset is 8 bits). Identical constants are shared; a full pool is error E308.");
        if (u.name == "DeviceMap")
            return tr("DeviceMap entries against device_map_depth (EXEC_XFER dev_sel is 3 bits, so at most 8).");
        return tr("Distinct descriptors in %1 against the depth the profile allows (%2). Instructions with identical descriptors share one entry; a full "
                  "table is error E207.").arg(fromStd(u.name), from);
    }

    void tint(QTreeWidgetItem* it, int level) const {
        if (!level) return;
        const QColor c = level == 2 ? QColor(230, 60, 60, 110) : QColor(255, 196, 0, 90);
        for (int i = 0; i < kColumns; i++) it->setBackground(i, c);
    }

    QTreeWidgetItem* group(const QString& title, const QString& tip) {
        auto* g = new QTreeWidgetItem(tree_, {title});
        QFont f = g->font(kWhat);
        f.setBold(true);
        g->setFont(kWhat, f);
        g->setToolTip(kWhat, tip);
        g->setFirstColumnSpanned(true);
        g->setExpanded(true);
        return g;
    }

    void addUse(QTreeWidgetItem* parent, const asmcore::SummaryUse& u) {
        auto* it = new QTreeWidgetItem(parent);
        it->setData(kWhat, Qt::UserRole, fromStd(u.id));
        it->setText(kWhat, whatText(u));
        it->setText(kUsed, n(u.used) + " " + unitText(u.unit));
        it->setTextAlignment(kUsed, Qt::AlignRight | Qt::AlignVCenter);
        if (u.limit > 0) {
            it->setText(kLimit, n(u.limit));
            it->setTextAlignment(kLimit, Qt::AlignRight | Qt::AlignVCenter);
            QString share = QString("%1%").arg(u.percent());
            if (u.level() == 2) share += tr("  over the limit");
            else if (u.level() == 1) share += tr("  near the limit");
            it->setText(kShare, share);
        }
        it->setText(kFrom, fromStd(u.limitFrom));
        const QString tip = explain(u);
        for (int i = 0; i < kColumns; i++) it->setToolTip(i, tip);
        tint(it, u.level());
    }

    void show(const SnapshotPtr& s) {
        tree_->clear();
        if (!s) {
            head_->setText(tr("No build yet: the summary appears after the first build."));
            verdict_->clear();
            return;
        }
        asmcore::BuildSummary sum = asmcore::buildSummary(s->result, s->profile);
        sum.readinessLevel = s->readiness.level;                      // the IDE's readiness also knows the hardware parameters
        sum.readinessMissing = (int)s->readiness.missing.size();
        QString h = sum.ok ? tr("Built") : tr("Build failed");
        h += tr(" - %1 error(s), %2 warning(s), %3 ms").arg(sum.errors).arg(sum.warnings).arg(s->milliseconds, 0, 'f', 0);
        h += tr(" - readiness L%1").arg(sum.readinessLevel);
        if (sum.readinessMissing) h += tr(" (%1 item(s) missing for L2: click the readiness level in the status bar)").arg(sum.readinessMissing);
        if (!sum.profileId.empty()) h += tr(" - profile %1").arg(fromStd(sum.profileId));
        head_->setText(h);

        QTreeWidgetItem* g = group(tr("Program size"), tr("Whether the program fits: each image, its code, the program SRAM and the EEPROM"));
        for (const asmcore::SummaryUse& u : sum.sizes) addUse(g, u);
        if (!sum.eepromNote.empty()) {
            auto* it = new QTreeWidgetItem(g, {tr("EEPROM"), tr("not placed")});
            it->setToolTip(kWhat, sum.ok ? fromStd(sum.eepromNote) : tr("The EEPROM image is only placed when the build succeeds"));
            it->setToolTip(kUsed, it->toolTip(kWhat));
        }
        g = group(tr("Descriptor tables (the fullest first)"), tr("Every descriptor table, the constant pool and the DeviceMap against the depth the profile allows"));
        for (const asmcore::SummaryUse& u : sum.tables) addUse(g, u);

        g = group(tr("WCET (planning values)"), tr("Worst-case cycles of the .wcet queries. The cycle numbers are planning values, not confirmed against the RTL: "
                                                   "use them to compare, not as a timing signoff"));
        if (sum.wcet.empty()) {
            auto* it = new QTreeWidgetItem(g, {tr("None asked")});
            it->setToolTip(kWhat, tr("Add '.wcet NAME FROM TO' to the program to get the worst-case cycles between two labels"));
        }
        for (const asmcore::WcetResult& w : sum.wcet) {
            auto* it = new QTreeWidgetItem(g);
            it->setText(kWhat, QString("%1  (%2 -> %3)").arg(fromStd(w.name), fromStd(w.from), fromStd(w.to)));
            QString tip;
            if (w.bounded) {
                it->setText(kUsed, tr("%1 cycles").arg(w.cycles));
                if (w.fetchCycles) it->setText(kFrom, tr("%1 executing + %2 fetching").arg(w.cycles - w.fetchCycles).arg(w.fetchCycles));
                tip = tr("Worst-case cycles from %1 to %2 on the longest path, executing and fetching the instructions. Waiting for the other sequencer "
                         "(shared bus, arbiters) is not counted.").arg(fromStd(w.from), fromStd(w.to));
                if (!s->fetchModel.empty()) tip += tr(" Fetching counted as: %1.").arg(fromStd(s->fetchModel));
            } else {
                it->setText(kUsed, tr("no upper bound"));
                tip = tr("No upper bound: some path from %1 to %2 can repeat without limit (a polling loop, for example).").arg(fromStd(w.from), fromStd(w.to));
                tint(it, 1);
            }
            for (int i = 0; i < kColumns; i++) it->setToolTip(i, tip);
        }
        for (const asmcore::BuildSummary::Events& e : sum.events) {
            auto* it = new QTreeWidgetItem(g, {tr("%1 events (%2 handler(s))").arg(fromStd(e.domain)).arg(e.handlers),
                                               e.bounded ? tr("%1 cycles").arg(e.worstCycles) : tr("no upper bound")});
            const QString tip = tr("The worst time from an event becoming pending to the end of its handler (next event_safe branch, dispatch, handler, ERET)");
            for (int i = 0; i < kColumns; i++) it->setToolTip(i, tip);
            if (!e.bounded) tint(it, 1);
        }

        g = group(tr("Calls"), tr("How CALL / RET are made and what that costs"));
        auto* cm = new QTreeWidgetItem(g, {tr("Call model"), fromStd(sum.callModel)});
        cm->setToolTip(kWhat, sum.callModel == "softret"
                                  ? tr("softret: each procedure has its code once and returns through a return slot in the scratchpad (smaller code, a few more cycles)")
                                  : tr("inline: every CALL copies the procedure's code in place (no scratchpad used, more code)"));
        cm->setToolTip(kUsed, cm->toolTip(kWhat));
        new QTreeWidgetItem(g, {tr("Procedures"), sum.callModel == "softret" ? tr("%1 (%2 with code of their own)").arg(sum.procedures).arg(sum.emittedProcedures) : n(sum.procedures)});
        new QTreeWidgetItem(g, {tr("Deepest call chain"), n(sum.maxCallDepth)});
        for (const auto& r : sum.reservedScratchpad) {
            auto* it = new QTreeWidgetItem(g, {tr("Reserved for softret"), QString("MAIN_SCRATCHPAD[%1..%2]").arg(r.first).arg(r.first + r.second - 1)});
            const QString tip = tr("softret keeps its return slots and the return-id staging here (profile ret_slot_base / ret_stage_base): keep your own data "
                                   "out of these bytes, or the build reports E306");
            for (int i = 0; i < kColumns; i++) it->setToolTip(i, tip);
        }
        for (int i = 0; i < kFrom; i++) tree_->resizeColumnToContents(i);

        const int w = sum.worstLevel();
        if (!sum.ok) verdict_->setText(tr("The build failed: the sizes above are only what was placed before the errors (see Problems)."));
        else if (w == 2) verdict_->setText(tr("Something does not fit: see the red rows."));
        else if (w == 1) verdict_->setText(tr("Everything fits; the yellow rows are at 90% of their limit or more."));
        else verdict_->setText(tr("Everything fits."));
        verdict_->setProperty("level", sum.ok ? w : 2);
    }

    AppContext& ctx_;
    QLabel *head_ = nullptr, *verdict_ = nullptr;
    QTreeWidget* tree_ = nullptr;
    ConnectionBag conns_;
};

}  // namespace

QWidget* makeBuildSummaryPanel(AppContext& c) { return new BuildSummaryPanel(c); }

}  // namespace acide
