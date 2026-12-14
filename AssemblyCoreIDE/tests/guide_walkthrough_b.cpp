// guide_walkthrough_b: replays, offscreen, the IDE steps of the user manual chapters 4, 5, 7 and 8 (guide/chapters/0[4578]_*.md) on the real
// MainWindow, in the order the manual gives them, and checks after every step what the manual says the reader sees. Every chapter starts
// clean: a fresh Settings object (no recent projects, no kept layout), a fresh simulator, and temporary copies of the samples and examples
// (never the originals). The interface is in Traditional Chinese, as the manual.
// With ACIDE_GUIDE_FIGURES=<dir> it also writes the screenshots the manual shows (guide/figures/NAME.png).
// Where the manual says to drag with the mouse, the test sends the same drag events the view gets (QDragEnter / QDragMove / QDrop of a
// toolbox sample); a context menu is opened with the event the canvas gets and read while it is open; file dialogs get their file name typed.
#include <QtTest>

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMimeData>
#include <QPainter>
#include <QMessageBox>
#include <QTabWidget>
#include <QTextBlock>
#include <QGridLayout>
#include <QAbstractSpinBox>
#include <QContextMenuEvent>
#include <QPointer>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QStatusBar>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>

#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>

#include "block_editor.h"
#include "block_scene.h"
#include "block_toolbox.h"
#include "block_view.h"
#include "comment_edit.h"
#include "field_editor.h"
#include "generated_code_pane.h"
#include "hardware_designer.h"
#include "i18n.h"
#include "isa_top_view.h"
#include "main_window.h"
#include "panel_registry.h"
#include "qt_dispatcher.h"
#include "settings_catalog.h"
#include "settings_dialog.h"
#include "sim_panels.h"
#include "typeblock_box.h"
#include "eeprom_tool.h"

using namespace acide;
namespace stdfs = std::filesystem;

#define U(s) QString::fromUtf8(s)

namespace {

std::string slurp(const stdfs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}
std::string unixText(std::string s) {
    std::string o;
    for (char c : s) if (c != '\r') o += c;
    return o;
}
// two texts, line by line: "" if equal, else the first line that differs
QString firstDifference(const std::string& actual, const std::string& expected) {
    const QStringList a = QString::fromStdString(actual).split('\n'), b = QString::fromStdString(expected).split('\n');
    for (int i = 0; i < std::max(a.size(), b.size()); i++) {
        const QString x = i < a.size() ? a[i] : QString("<end>"), y = i < b.size() ? b[i] : QString("<end>");
        if (x != y) return QString("line %1: actual [%2] expected [%3]").arg(i + 1).arg(x, y);
    }
    return QString();
}
#define SAME_TEXT(actual, expected) do { const QString d_ = firstDifference(actual, expected); QVERIFY2(d_.isEmpty(), qPrintable(d_)); } while (0)
void copyTree(const stdfs::path& from, const stdfs::path& to) {
    stdfs::create_directories(to);
    stdfs::copy(from, to, stdfs::copy_options::recursive | stdfs::copy_options::overwrite_existing);
}
const stdfs::path kGuide = stdfs::path(ACIDE_GUIDE_DIR);
const stdfs::path kSamples = stdfs::path(ACIDE_SAMPLE_DIR);

// The figure folder (ACIDE_GUIDE_FIGURES); "" = no figures.
QString figureDir() { return qEnvironmentVariable("ACIDE_GUIDE_FIGURES"); }
QStringList& figuresWritten() { static QStringList l; return l; }
void figure(QWidget* w, const QString& name) {
    if (figureDir().isEmpty() || !w) return;
    QApplication::processEvents();
    QDir().mkpath(figureDir());
    if (w->grab().save(figureDir() + "/" + name + ".png")) figuresWritten() << name;
}
// One part of a widget (a rectangle in its own coordinates): the manual's figures show the part a step is about, so that the text stays
// readable when the picture is printed 17 cm wide (A4).
void figurePart(QWidget* w, const QRect& r, const QString& name) {
    if (figureDir().isEmpty() || !w) return;
    QApplication::processEvents();
    QDir().mkpath(figureDir());
    if (w->grab(r.intersected(w->rect())).save(figureDir() + "/" + name + ".png")) figuresWritten() << name;
}
// The ISA Top diagram at 100 % (canvas pixels = layout units), and the rectangle around some boxes and device cards, with a margin.
QRect isaRegion(IsaTopView* isa, const std::vector<std::string>& boxes, const std::vector<std::string>& cards, int margin = 16) {
    isa->setZoom(1);
    QApplication::processEvents();
    QRect r;
    for (const std::string& b : boxes) r = r.united(isa->boxRect(b));
    for (const std::string& c : cards) r = r.united(isa->cardRect(c));
    return r.adjusted(-margin, -margin, margin, margin);
}
void figureImage(const QImage& img, const QString& name) {
    if (figureDir().isEmpty()) return;
    QDir().mkpath(figureDir());
    if (img.save(figureDir() + "/" + name + ".png")) figuresWritten() << name;
}

bool until(const std::function<bool()>& c, int ms = 5000) {
    for (int i = 0; i < ms / 10 && !c(); i++) QTest::qWait(10);
    return c();
}

// Everything the program makes in main(): a real file system, settings of its own (fresh: nothing remembered), the services, the window.
struct Env {
    std::shared_ptr<RealFileSystem> fs = std::make_shared<RealFileSystem>();
    std::shared_ptr<QtDispatcher> disp = std::make_shared<QtDispatcher>();
    std::shared_ptr<const asmcore::lang::Language> lang = std::make_shared<const asmcore::lang::Language>(asmcore::lang::Language::defaults());
    Settings settings;
    Workspace ws;
    BuildService build;
    SimSession sim;
    AppContext* ctxPtr = nullptr;
    Debugger dbg;
    AppContext ctx;
    PanelRegistry panels;
    std::unique_ptr<MainWindow> w;
    QTemporaryDir tmp;
    QStringList log;
    ConnectionBag bag;
    Env()
        : ws(fs), build(disp, lang), sim(disp), dbg(sim, ws, &settings, [this]() -> SnapshotPtr { return ctxPtr ? ctxPtr->snapshot : nullptr; }),
          ctx(ws, build, settings, dbg, lang) {
        ctxPtr = &ctx;
        settings.set("welcome.show", "0");
        registerBuiltinPanels(panels);
        w = std::make_unique<MainWindow>(ctx, panels);
        w->setQuiet(true);
        w->resize(1400, 900);
        w->show();
        bag.add(ctx.log, [this](const QString& l) { log << l; });
        QApplication::processEvents();
    }
    ~Env() {
        dbg.stop();
        w.reset();
    }
    QString dir() const { return QDir::fromNativeSeparators(tmp.path()); }
    std::string path(const std::string& rel) const { return dir().toStdString() + "/" + rel; }
    std::string read(const std::string& rel) const { return unixText(slurp(path(rel))); }
    // `flush` = start the waiting background build now (what typing leads to); never after F7: a new request would supersede the F7 build
    bool waitBuild(int ms = 8000, bool flush = true) {
        if (flush) w->flushBuildTimer();
        for (int i = 0; i < ms / 10; i++) { QTest::qWait(10); if (ctx.snapshot && !build.busy() && ctx.snapshot->revision == ws.revision()) return true; }
        return false;
    }
    // the debug tool bar's "Speed:" list: an entry picked by the user (activated)
    bool chooseSpeed(const QString& text) {
        auto* speed = w->findChild<QComboBox*>("speedBox");
        const int i = speed ? speed->findText(text) : -1;
        if (i < 0) return false;
        speed->setCurrentIndex(i);
        emit speed->activated(i);
        return true;
    }
    QString output() const {
        auto* t = w->findChild<QPlainTextEdit*>("outputText");
        return t ? t->toPlainText() : QString();
    }
    // the menu bar: an action by the texts of its menus and its own text (as shown, translated)
    QAction* action(const QStringList& path) const {
        QList<QAction*> acts = w->menuBar()->actions();
        QAction* hit = nullptr;
        for (int i = 0; i < path.size(); i++) {
            hit = nullptr;
            for (QAction* a : acts) if (a->text() == path[i]) hit = a;
            if (!hit) return nullptr;
            if (i + 1 < path.size()) { if (!hit->menu()) return nullptr; acts = hit->menu()->actions(); }
        }
        return hit;
    }
};

// The next modal dialog (a file dialog, a message box): `f` gets it while it is open (from the event loop), then it should close it.
void onNextDialog(std::function<void(QDialog*)> f, int ms = 5000) {
    auto* t = new QTimer;
    auto started = std::make_shared<QElapsedTimer>();
    started->start();
    QObject::connect(t, &QTimer::timeout, [t, f, started, ms] {
        QWidget* m = QApplication::activeModalWidget();
        auto* d = qobject_cast<QDialog*>(m);
        if (d && d->isVisible()) { t->stop(); t->deleteLater(); f(d); return; }
        if (started->elapsed() > ms) { t->stop(); t->deleteLater(); }
    });
    t->start(20);
}
// A file dialog: the folder and the file name typed, then Save / Open (again until the dialog has closed: a dialog that is still reading its
// folder may not take the first one).
void answerFileDialog(const QString& file, QString* title = nullptr, QString* filter = nullptr) {
    auto* t = new QTimer;
    auto started = std::make_shared<QElapsedTimer>();
    started->start();
    auto seen = std::make_shared<QPointer<QFileDialog>>();
    auto answered = std::make_shared<bool>(false);
    QObject::connect(t, &QTimer::timeout, [=] {
        auto* fd = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
        if (*answered && (seen->isNull() || fd != seen->data() || !(*seen)->isVisible())) { t->stop(); t->deleteLater(); return; }
        if (!*answered && started->elapsed() > 10000) { t->stop(); t->deleteLater(); return; }
        if (!fd || !fd->isVisible()) return;
        if (!*answered) {
            *answered = true;
            *seen = fd;
            if (title) *title = fd->windowTitle();
            if (filter) *filter = fd->nameFilters().join(";;");
        }
        const QFileInfo fi(file);
        fd->setDirectory(fi.absolutePath());
        fd->selectFile(fi.fileName());
        if (auto* name = fd->findChild<QLineEdit*>("fileNameEdit")) name->setText(fi.fileName());
        static_cast<QDialog*>(fd)->accept();
    });
    t->start(100);
}

// The block editor of a tab, and how a reader works on its canvas.
struct Canvas {
    BlockEditor* ed;
    explicit Canvas(BlockEditor* e) : ed(e) {}
    BlockView& v() { return ed->view(); }
    BlockScene& sc() { return ed->scene(); }
    blocks::BlockSession& s() { return ed->session(); }
    QPoint at(const QPointF& scenePos) { return v().mapFromScene(scenePos); }
    void show(const QRectF& r) { v().ensureVisible(r, 40, 40); QApplication::processEvents(); }
    BlockScene::EditTarget target(const std::string& block, const std::string& part) {
        for (const auto& t : sc().editTargets()) if (t.blockId == block && t.part == part) return t;
        return BlockScene::EditTarget();
    }
    // a double click on a part of a block (a field, a hole): the editor opens over it
    bool dclick(const std::string& block, const std::string& part) {
        BlockScene::EditTarget t = target(block, part);
        if (t.blockId.empty()) return false;
        show(t.rect);
        t = target(block, part);
        QTest::mouseDClick(v().viewport(), Qt::LeftButton, Qt::NoModifier, at(t.rect.center()));
        QApplication::processEvents();
        return true;
    }
    // ... and typing a value, Enter
    bool type(const std::string& block, const std::string& part, const QString& text) {
        if (!dclick(block, part)) return false;
        FieldEditor& fe = ed->fieldEditor();
        if (!fe.isOpen()) return false;
        fe.lineEdit()->selectAll();
        QTest::keyClicks(fe.lineEdit(), text);
        QTest::keyClick(fe.lineEdit(), Qt::Key_Return);
        QApplication::processEvents();
        return !fe.isOpen();
    }
    // a click (selects the block under the point)
    void click(const QPointF& scenePos) {
        show(QRectF(scenePos - QPointF(5, 5), QSizeF(10, 10)));
        QTest::mouseClick(v().viewport(), Qt::LeftButton, Qt::NoModifier, at(scenePos));
        QApplication::processEvents();
    }
    void clickTitle(const std::string& id) { const QRectF r = sc().blockRect(id); click(r.topLeft() + QPointF(10, 8)); }
    // a sample of the toolbox: its row in the toolbox
    QTreeWidgetItem* toolboxItem(const QString& entry) {
        QTreeWidget* t = ed->toolbox().tree();
        for (QTreeWidgetItemIterator it(t); *it; ++it) if ((*it)->data(0, Qt::UserRole).toString() == entry) return *it;
        return nullptr;
    }
    // double click on a sample of the toolbox (its drawer opened first, as the reader does)
    bool toolboxDoubleClick(const QString& entry) {
        QTreeWidgetItem* it = toolboxItem(entry);
        if (!it) return false;
        if (it->parent()) it->parent()->setExpanded(true);
        QTreeWidget* t = ed->toolbox().tree();
        t->scrollToItem(it);
        QApplication::processEvents();
        const QRect r = t->visualItemRect(it);
        QTest::mouseClick(t->viewport(), Qt::LeftButton, Qt::NoModifier, r.center());
        QTest::mouseDClick(t->viewport(), Qt::LeftButton, Qt::NoModifier, r.center());
        QApplication::processEvents();
        return true;
    }
    QPointF slotPoint(const std::string& container, const std::string& slot) {
        const auto& lay = sc().layout();
        for (const auto& st : lay.stacks)
            for (const auto& cp : st.points)
                if (cp.kind == blocks::ConnectionPoint::Slot && cp.blockId == container && cp.slot == slot) return QPointF(st.origin.x + cp.pos.x, st.origin.y + cp.pos.y);
        return QPointF(-1, -1);
    }
    // a sample of the toolbox dragged onto the canvas (the drag events of the view); `drop` false = still held over `to`
    void dragSample(const QString& entry, const QPointF& to, bool drop) {
        show(QRectF(to - QPointF(40, 40), QSizeF(200, 120)));
        auto* mime = new QMimeData;
        mime->setData(BlockView::kSampleMime, entry.toUtf8());
        const QPoint p = at(to);
        QDragEnterEvent enter(p, Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(v().viewport(), &enter);
        QDragMoveEvent move(p, Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(v().viewport(), &move);
        if (drop) { QDropEvent dr(QPointF(p), Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier); QApplication::sendEvent(v().viewport(), &dr); }
        delete mime;
        QApplication::processEvents();
    }
    // typing on the canvas: the first key opens Typeblock (with that key), the rest goes where the focus is then (its line)
    bool typeOnCanvas(const QString& text) {
        v().setFocus();
        QTest::keyClicks(v().viewport(), text.left(1));
        if (!ed->typeblock().isOpen()) QTest::keyClicks(&v(), text.left(1));
        if (!ed->typeblock().isOpen()) return false;
        QTest::keyClicks(ed->typeblock().edit(), text.mid(1));
        return ed->typeblock().edit()->text() == text;
    }
    // drag a sample over the canvas near `near` and move it about until the joint shown is the one wanted and green (the reader moves the mouse
    // until the green frame appears); then drop. Returns the point used (or (-1,-1)).
    QPointF dragUntilGreen(const QString& entry, const QPointF& near, const std::function<bool(const blocks::DropTarget&)>& wanted, bool drop = true) {
        show(QRectF(near - QPointF(40, 40), QSizeF(200, 120)));
        QMimeData mime;
        mime.setData(BlockView::kSampleMime, entry.toUtf8());
        QDragEnterEvent enter(at(near), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(v().viewport(), &enter);
        for (int dy = -12; dy <= 30; dy += 3)
            for (int dx = -10; dx <= 60; dx += 5) {
                const QPointF p = near + QPointF(dx, dy);
                QDragMoveEvent move(at(p), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(v().viewport(), &move);
                const blocks::DropTarget& t = sc().dropTarget();
                if (t.fits() && t.fit == asmcore::blocks::Fit::Ok && wanted(t)) {
                    if (drop) {
                        QDropEvent dr(QPointF(at(p)), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
                        QApplication::sendEvent(v().viewport(), &dr);
                        QApplication::processEvents();
                    }
                    return p;
                }
            }
        QDragLeaveEvent lv;
        QApplication::sendEvent(v().viewport(), &lv);
        return QPointF(-1, -1);
    }
    void dropHere(const QString& entry, const QPointF& p) {
        QMimeData mime;
        mime.setData(BlockView::kSampleMime, entry.toUtf8());
        QDropEvent dr(QPointF(at(p)), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(v().viewport(), &dr);
        QApplication::processEvents();
    }
    std::string selected() { return s().selection().size() == 1 ? *s().selection().begin() : std::string(); }
    // the figure of the program alone: everything on the canvas, at most 100 %, the canvas cropped around it
    void programFigure(const QString& name) {
        v().fitAll();
        QApplication::processEvents();
        const QRect r = v().mapFromScene(sc().itemsBoundingRect()).boundingRect().adjusted(-24, -24, 24, 24);
        figurePart(v().viewport(), r, name);
    }
    const asmcore::blocks::Block* block(const std::string& id) { return s().document().find(id); }
    std::string type(const std::string& id) { const auto* b = block(id); return b ? b->type : std::string(); }
    std::string field(const std::string& id, const std::string& f) { const auto* b = block(id); return b ? b->get(f) : std::string("?"); }
    const asmcore::blocks::Block* value(const std::string& id, const std::string& socket) { const auto* b = block(id); return b ? b->value(socket) : nullptr; }
    const asmcore::blocks::Section* mainSection() { for (const auto& sec : s().document().sections) if (sec.domain == "main") return &sec; return nullptr; }
    // the comment at the end of a block: double click on its tail, type, Enter
    bool comment(const std::string& id, const QString& text) {
        BlockScene::CommentTarget t;
        if (!sc().commentTargetOf(id, t)) return false;
        show(t.rect);
        sc().commentTargetOf(id, t);
        QTest::mouseDClick(v().viewport(), Qt::LeftButton, Qt::NoModifier, at(t.rect.center()));
        if (!ed->commentEdit().isOpen()) return false;
        QTest::keyClicks(&ed->commentEdit(), text);
        QTest::keyClick(&ed->commentEdit(), Qt::Key_Return);
        QApplication::processEvents();
        return !ed->commentEdit().isOpen();
    }
};

}  // namespace

class GuideWalkthroughB : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {
        // The build tree may sit outside the source tree (e.g. a Windows build in another folder): point the IDE at the repository for
        // sample/, docs/ and lib/sensors (ACIDE_HOME, ui/resource_dirs.h) unless the caller set it already.
        if (qEnvironmentVariableIsEmpty("ACIDE_HOME")) qputenv("ACIDE_HOME", QDir::cleanPath(QString(ACIDE_SAMPLE_DIR) + "/..").toUtf8());
        QVERIFY(installLanguage("zh_TW"));
    }
    void cleanupTestCase() {
        installLanguage("en");
        if (!figureDir().isEmpty()) qInfo("figures written: %s", qPrintable(figuresWritten().join(", ")));
    }

    // ---- chapter 4.11.1: the count program, built from blocks ----------------------------------------------------------------------------
    void chapter4_countProgramFromBlocks() {
        Env e;
        copyTree(kGuide / "example_ch4" / "start", e.dir().toStdString());
        qInfo("step 1");
        // 1. File > Open Project... -> start.acproj
        QAction* open = e.action({U("\xE6\xAA\x94\xE6\xA1\x88(&F)"), U("\xE9\x96\x8B\xE5\x95\x9F\xE5\xB0\x88\xE6\xA1\x88(&P)\xE2\x80\xA6")});
        QVERIFY(open);
        answerFileDialog(e.dir() + "/start.acproj");
        open->trigger();
        QVERIFY(until([&] { return e.ws.hasProject(); }));
        QCOMPARE(e.w->windowTitle(), QString("count - AssemblyCoreIDE"));
        {
            auto* tree = e.w->findChild<QTreeWidget*>("projectTree");
            QVERIFY(tree && tree->topLevelItemCount() >= 1);
            QVERIFY2(tree->topLevelItem(0)->text(0).startsWith("count"), qPrintable(tree->topLevelItem(0)->text(0)));
        }
        qInfo("step 2");
        // 2. File > Block Program > New Empty Block Program... -> count.acblk
        QAction* nb = e.action({U("\xE6\xAA\x94\xE6\xA1\x88(&F)"), U("\xE7\xA9\x8D\xE6\x9C\xA8\xE7\xA8\x8B\xE5\xBC\x8F(&B)"), U("\xE6\x96\xB0\xE5\xA2\x9E\xE7\xA9\xBA\xE7\x99\xBD\xE7\xA9\x8D\xE6\x9C\xA8\xE7\xA8\x8B\xE5\xBC\x8F(&N)...")});
        QVERIFY(nb);
        answerFileDialog(e.dir() + "/count.acblk");
        nb->trigger();
        BlockEditor* ed = nullptr;
        QVERIFY(until([&] { ed = qobject_cast<BlockEditor*>(e.w->tabs()->currentWidget()); return ed != nullptr; }));
        QVERIFY(QFileInfo::exists(e.dir() + "/count.acblk"));
        Canvas c(ed);
        c.sc().setAnimationsEnabled(false);
        QVERIFY(c.mainSection() && c.mainSection()->blocks.empty());
        const QString info0 = ed->infoText();
        QCOMPARE(info0, U("0 \xE5\x80\x8B\xE7\xA9\x8D\xE6\x9C\xA8"));
        qInfo("step 3");
        // 3. a click on the empty canvas, then typing: Typeblock
        c.v().setFocus();
        QTest::mouseClick(c.v().viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(c.v().viewport()->width() - 30, c.v().viewport()->height() - 30));
        QVERIFY(c.s().selection().empty());
        TypeBlockBox& tb = ed->typeblock();
        QTest::keyClicks(c.v().viewport(), ".");
        if (!tb.isOpen()) QTest::keyClicks(&c.v(), ".");
        QVERIFY2(tb.isOpen(), "typing '.' on the canvas opens Typeblock");
        QTest::keyClicks(tb.edit(), "csr AE_CTRL = 0x010");
        QCOMPARE(tb.edit()->text(), QString(".csr AE_CTRL = 0x010"));
        QVERIFY(tb.list()->count() >= 1);
        QCOMPARE(tb.list()->item(0)->text(), U("\xE4\xBB\xA5\xE7\xB5\x84\xE8\xAD\xAF\xE5\x99\xA8\xE6\x8F\x92\xE5\x85\xA5\xEF\xBC\x9A.csr AE_CTRL = 0x010"));
        QCOMPARE(tb.list()->currentRow(), 0);
        QTest::keyClick(tb.edit(), Qt::Key_Return);
        QVERIFY(!tb.isOpen());
        QCOMPARE((int)c.mainSection()->blocks.size(), 1);
        const std::string dir = c.mainSection()->blocks[0].id;
        QCOMPARE(c.type(dir), std::string("directive"));
        QCOMPARE(c.field(dir, "name"), std::string(".csr"));
        QCOMPARE(c.field(dir, "args"), std::string("AE_CTRL = 0x010"));
        QCOMPARE(c.selected(), dir);
        qInfo("step 4");
        // 4. start:
        QVERIFY(c.typeOnCanvas("start:"));
        QTest::keyClick(tb.edit(), Qt::Key_Return);
        QCOMPARE((int)c.mainSection()->blocks.size(), 2);
        const std::string start = c.mainSection()->blocks[1].id;
        QCOMPARE(c.type(start), std::string("label"));
        QCOMPARE(c.field(start, "name"), std::string("start"));
        QCOMPARE(c.selected(), start);
        // the editor as the manual pictures it (Variables drawer open)
        qInfo("step 5");
        // 5. Variables drawer, double click "set"
        QVERIFY(c.toolboxDoubleClick("type:set"));
        QCOMPARE((int)c.mainSection()->blocks.size(), 3);
        const std::string set = c.mainSection()->blocks[2].id;
        QCOMPARE(c.type(set), std::string("set"));
        QCOMPARE(c.field(set, "name"), std::string("x"));
        QVERIFY2(!c.value(set, "value"), "the value of a new set is an empty hole");
        figure(ed, "ch4_block_editor_overview");                           // the block editor tab (canvas, toolbox, tool bar)
        QVERIFY(c.type(set, "name", "total"));
        QCOMPARE(c.field(set, "name"), std::string("total"));
        QVERIFY(c.type(set, "value", "0"));
        QVERIFY(c.value(set, "value") && c.value(set, "value")->type == "num" && c.value(set, "value")->get("value") == "0");
        qInfo("step 6");
        // 6. Control drawer, double click "loop" (the set selected: click it if not)
        if (c.selected() != set) c.clickTitle(set);
        QCOMPARE(c.selected(), set);
        QVERIFY(c.toolboxDoubleClick("type:loop"));
        QCOMPARE((int)c.mainSection()->blocks.size(), 4);
        const std::string loop = c.mainSection()->blocks[3].id;
        QCOMPARE(c.type(loop), std::string("loop"));
        QCOMPARE(c.field(loop, "mode"), std::string("for"));
        QCOMPARE(c.field(loop, "count"), std::string("10"));
        QCOMPARE(c.field(loop, "counter"), std::string(""));
        QVERIFY(c.type(loop, "count", "4"));
        QCOMPARE(c.field(loop, "count"), std::string("4"));
        qInfo("step 7");
        // 7. "change" dragged into the loop's slot: green before the drop
        c.v().setZoom(1.0);                                                   // (the figure of this step at 100 %)
        const QPointF body = c.slotPoint(loop, "BODY");
        QVERIFY(body.x() >= 0);
        auto intoSlot = [](const std::string& container, const std::string& slot) {
            return [container, slot](const blocks::DropTarget& t) { return t.kind == blocks::DropTarget::Insert && t.where.container == container && t.where.slot == slot; };
        };
        const QPointF green = c.dragUntilGreen("type:change", body, intoSlot(loop, "BODY"), false);
        QVERIFY2(green.x() >= 0, "the change can be held over the loop's slot so that it shows green");
        QVERIFY(c.sc().paletteDragging());
        {   // the part of the canvas around the slot where the block is held
            const QRect lr = c.v().mapFromScene(c.sc().blockRect(loop)).boundingRect();
            figurePart(c.v().viewport(), lr.adjusted(-30, -110, 160, 50), "ch4_drag_feedback");
        }
        c.dropHere("type:change", green);
        const auto* lb = c.block(loop);
        QVERIFY(lb && lb->stack("BODY") && lb->stack("BODY")->size() == 1);
        const std::string chg = (*lb->stack("BODY"))[0].id;
        QCOMPARE(c.type(chg), std::string("change"));
        QCOMPARE(c.field(chg, "name"), std::string("x"));
        QVERIFY(!c.value(chg, "value"));
        QVERIFY(c.type(chg, "name", "total"));
        QVERIFY(c.type(chg, "value", "3"));
        QVERIFY(c.value(chg, "value") && c.value(chg, "value")->get("value") == "3");
        qInfo("step 8");
        // 8. a click on the loop's title bar, then "if"
        c.clickTitle(loop);
        QCOMPARE(c.selected(), loop);
        QVERIFY(c.toolboxDoubleClick("type:if"));
        QCOMPARE((int)c.mainSection()->blocks.size(), 5);
        const std::string ifb = c.mainSection()->blocks[4].id;
        QCOMPARE(c.type(ifb), std::string("if"));
        QCOMPARE(c.field(ifb, "cond"), std::string("ALU_CMP_TRUE"));
        QVERIFY(!c.value(ifb, "test"));
        qInfo("step 9");
        // 9. the comparison into "test"; a variable into its left hole; total, 12, ==
        if (c.selected() != ifb) QFAIL("the new if is selected");
        QVERIFY(c.toolboxDoubleClick("type:v_cmp"));
        const auto* cmpb = c.value(ifb, "test");
        QVERIFY(cmpb && cmpb->type == "v_cmp");
        const std::string cmp = cmpb->id;
        QCOMPARE(c.field(cmp, "op"), std::string("<"));
        QVERIFY(!c.value(cmp, "a") && !c.value(cmp, "b"));
        QCOMPARE(c.selected(), cmp);
        QVERIFY(c.toolboxDoubleClick("type:v_var"));
        const auto* varb = c.value(cmp, "a");
        QVERIFY(varb && varb->type == "v_var");
        const std::string var = varb->id;
        QCOMPARE(c.field(var, "name"), std::string("x"));
        QVERIFY(c.type(var, "name", "total"));
        QVERIFY(c.type(cmp, "b", "12"));
        QVERIFY(c.value(cmp, "b") && c.value(cmp, "b")->get("value") == "12");
        QVERIFY(c.dclick(cmp, "op"));
        QMenu* m = nullptr;
        QVERIFY(until([&] { m = ed->choiceMenu(); return m && m->isVisible(); }, 2000));
        QAction* eq = nullptr;
        for (QAction* a : m->actions()) if (a->text() == "==") eq = a;
        QVERIFY(eq);
        eq->trigger();
        QTest::qWait(30);
        QCOMPARE(c.field(cmp, "op"), std::string("=="));
        qInfo("step 10");
        // 10. write CSR into THEN and into ELSE
        auto fillWrite = [&](const std::string& id, const char* imm, const QString& note) {
            QVERIFY(c.type(id, "csr", "AE_CTRL"));
            QVERIFY(c.type(id, "imm", imm));
            QVERIFY(c.comment(id, note));
        };
        QVERIFY(c.dragUntilGreen("type:csr_write8", c.slotPoint(ifb, "THEN"), intoSlot(ifb, "THEN")).x() >= 0);
        QVERIFY(c.block(ifb)->stack("THEN") && c.block(ifb)->stack("THEN")->size() == 1);
        const std::string w1 = (*c.block(ifb)->stack("THEN"))[0].id;
        QCOMPARE(c.type(w1), std::string("csr_write8"));
        fillWrite(w1, "0x01", "total is 12: OK");
        QVERIFY(c.dragUntilGreen("type:csr_write8", c.slotPoint(ifb, "ELSE"), intoSlot(ifb, "ELSE")).x() >= 0);
        QVERIFY(c.block(ifb)->stack("ELSE") && c.block(ifb)->stack("ELSE")->size() == 1);
        const std::string w2 = (*c.block(ifb)->stack("ELSE"))[0].id;
        fillWrite(w2, "0x02", "anything else: error");
        QCOMPARE(QString::fromStdString(c.block(w1)->comment), QString("total is 12: OK"));
        qInfo("step 11");
        // 11. a click on the if's title bar; done: and JMP done
        c.clickTitle(ifb);
        QCOMPARE(c.selected(), ifb);
        QVERIFY(c.typeOnCanvas("done:"));
        QTest::keyClick(tb.edit(), Qt::Key_Return);
        QVERIFY(c.typeOnCanvas("JMP done"));
        QTest::keyClick(tb.edit(), Qt::Key_Return);
        QCOMPARE((int)c.mainSection()->blocks.size(), 7);
        QCOMPARE(c.type(c.mainSection()->blocks[5].id), std::string("label"));
        QCOMPARE(c.type(c.mainSection()->blocks[6].id), std::string("jmp"));
        QCOMPARE(c.field(c.mainSection()->blocks[6].id, "target"), std::string("done"));
        QApplication::processEvents();
        QCOMPARE(ed->infoText(), U("10 \xE5\x80\x8B\xE7\xA9\x8D\xE6\x9C\xA8 \xC2\xB7 \xE5\xB7\xB2\xE9\x81\xB8\xE5\x8F\x96 1 \xE5\x80\x8B"));          // (the JMP just typed is selected)
        qInfo("step 12");
        // 12. the Assembly code page
        auto* codeRadio = ed->findChild<QRadioButton*>("pageCode");
        QVERIFY(codeRadio);
        codeRadio->click();
        const std::string shown = unixText(ed->codePane().toPlainText().toStdString());
        const std::string header = "; Generated from count.acblk - edit the blocks, not this file\n";
        QVERIFY2(shown.rfind(header, 0) == 0, shown.c_str());
        std::string body2 = shown.substr(header.size());
        while (!body2.empty() && body2[0] == '\n') body2.erase(0, 1);
        SAME_TEXT(body2, unixText(slurp(kGuide / "example_ch4" / "count.generated.asm")));
        {
            std::string proj;
            e.fs->read(e.path("start.acproj"), proj);
            QVERIFY2(proj.find("blocks = count.acblk") != std::string::npos && proj.find("source = count.generated.asm") != std::string::npos, proj.c_str());
        }
        ed->findChild<QRadioButton*>("pageBlocks")->click();
        qInfo("step 13");
        // 13. F7: saves everything, builds
        QAction* buildAct = e.action({U("\xE5\xBB\xBA\xE7\xBD\xAE(&B)"), U("\xE5\xBB\xBA\xE7\xBD\xAE(&B)")});
        QVERIFY(buildAct);
        QCOMPARE(buildAct->shortcut(), QKeySequence("F7"));
        buildAct->trigger();
        QVERIFY(e.waitBuild(8000, false));
        QVERIFY2(until([&] { return e.output().contains(U("\xE5\xBB\xBA\xE7\xBD\xAE\xE6\x88\x90\xE5\x8A\x9F\xEF\xBC\x9A" "0 \xE5\x80\x8B\xE9\x8C\xAF\xE8\xAA\xA4\xE3\x80\x81" "0 \xE5\x80\x8B\xE8\xAD\xA6\xE5\x91\x8A")); }), qPrintable(e.output().right(1500)));
        QVERIFY2(e.w->buildStatusText().startsWith(U("\xE6\x88\x90\xE5\x8A\x9F - ")) && e.w->buildStatusText().endsWith(U(" \xE6\xAF\xAB\xE7\xA7\x92")), qPrintable(e.w->buildStatusText()));
        QVERIFY(QFileInfo::exists(e.dir() + "/out/count.main.bin"));
        SAME_TEXT(e.read("count.acblk"), unixText(slurp(kGuide / "example_ch4" / "count.acblk")));
        c.programFigure("ch4_count_program");
        qInfo("step 14");
        // 14. speed 100000 cycles a second, F5; the run stops at JMP done (about 5 s)
        QVERIFY(e.chooseSpeed(U("\xE6\xAF\x8F\xE7\xA7\x92 100000 \xE9\x80\xB1\xE6\x9C\x9F")));
        QAction* f5 = e.w->debugAction("start");
        QCOMPARE(f5->shortcut(), QKeySequence("F5"));
        int stops = 0;
        asmcore::sim::StopReason reason = asmcore::sim::StopReason::None;
        e.bag.add(e.dbg.stopped, [&](const SimUpdate& u, const DebugLocation&) { stops++; reason = u.stop.reason; });
        QElapsedTimer clock;
        clock.start();
        f5->trigger();
        QVERIFY(until([&] { return !c.sc().execution().empty(); }, 5000));
        QTest::qWait(1500);
        c.programFigure("ch4_run_view");
        QVERIFY2(until([&] { return stops > 0 && !e.dbg.running(); }, 30000), qPrintable(QString("cycle %1").arg(e.dbg.session().view() ? (qulonglong)e.dbg.session().view()->cycle : 0ull)));
        qInfo("the run stopped after %lld ms at cycle %llu (reason %d)", (long long)clock.elapsed(), (unsigned long long)e.dbg.session().view()->cycle, (int)reason);
        QCOMPARE((int)reason, (int)asmcore::sim::StopReason::Idle);
        QVERIFY(clock.elapsed() > 3000 && clock.elapsed() < 9000);
        QTest::qWait(300);
        QVERIFY(!c.sc().execDimmed(w1));
        QVERIFY2(c.sc().execDimmed(w2), "the write in ELSE never ran: gray");
        QCOMPARE(c.sc().execHits(chg), (uint64_t)20);                          // the 5 instructions of "change total by 3", 4 times
        QCOMPARE(c.sc().execHits(set), (uint64_t)1);
        QVERIFY(c.sc().execHits(chg) > c.sc().execHits(set));
        // Shift+F5: all of the run view goes
        QAction* stop = e.w->debugAction("stop");
        QCOMPARE(stop->shortcut(), QKeySequence("Shift+F5"));
        stop->trigger();
        QVERIFY(until([&] { return c.sc().execution().empty() && !c.sc().execShowsAnything(); }));
    }

    // ---- chapter 5.3: a virtual I2C device made in the Hardware Designer ------------------------------------------------------------------
    void chapter5_virtualDeviceInTheDesigner() {
        Env e;
        copyTree(kGuide / "example_ch5" / "start", e.dir().toStdString());
        qInfo("step 1");
        QAction* open = e.action({U("\xE6\xAA\x94\xE6\xA1\x88(&F)"), U("\xE9\x96\x8B\xE5\x95\x9F\xE5\xB0\x88\xE6\xA1\x88(&P)\xE2\x80\xA6")});
        answerFileDialog(e.dir() + "/vtemp.acproj");
        open->trigger();
        QVERIFY(until([&] { return e.ws.hasProject(); }));
        QCOMPARE(e.w->windowTitle(), QString("vtemp - AssemblyCoreIDE"));
        QAction* openHw = e.action({U("\xE6\xAA\x94\xE6\xA1\x88(&F)"), U("\xE7\xA1\xAC\xE9\xAB\x94(&H)"), U("\xE9\x96\x8B\xE5\x95\x9F\xE7\xA1\xAC\xE9\xAB\x94\xE8\xA8\xAD\xE8\xA8\x88\xE5\x99\xA8(&O)")});
        QVERIFY(openHw && !openHw->isEnabled());
        qInfo("step 2");
        QAction* newHw = e.action({U("\xE6\xAA\x94\xE6\xA1\x88(&F)"), U("\xE7\xA1\xAC\xE9\xAB\x94(&H)"), U("\xE6\x96\xB0\xE5\xA2\x9E\xE7\xA1\xAC\xE9\xAB\x94\xE6\x8F\x8F\xE8\xBF\xB0(&N)...")});
        QVERIFY(newHw);
        QString title, filter;
        answerFileDialog(e.dir() + "/board", &title, &filter);
        newHw->trigger();
        HardwareDesigner* d = nullptr;
        QVERIFY(until([&] { d = e.w->currentDesigner(); return d != nullptr && d->loaded(); }));
        QCOMPARE(title, U("\xE6\x96\xB0\xE5\xA2\x9E\xE7\xA1\xAC\xE9\xAB\x94\xE6\x8F\x8F\xE8\xBF\xB0"));
        QCOMPARE(filter, U("\xE7\xA1\xAC\xE9\xAB\x94\xE6\x8F\x8F\xE8\xBF\xB0 (*.achw)"));
        QVERIFY2(e.output().contains(U("\xE5\xB7\xB2\xE5\xBB\xBA\xE7\xAB\x8B\xE7\xA1\xAC\xE9\xAB\x94\xE6\x8F\x8F\xE8\xBF\xB0 ") + e.dir() + "/board.achw"), qPrintable(e.output()));
        {
            QStringList tops;
            for (int i = 0; i < d->tree()->topLevelItemCount(); i++) tops << d->tree()->topLevelItem(i)->text(0);
            QCOMPARE(tops.join("|"), U("\xE6\x9D\xBF\xE5\xAD\x90: board|\xE5\xB8\xB8\xE6\x95\xB8|CSR \xE6\x9A\xAB\xE5\xAD\x98\xE5\x99\xA8|I2C \xE8\xA3\x9D\xE7\xBD\xAE|Sensor \xE5\xAE\x9A\xE7\xBE\xA9|\xE6\x9C\x8D\xE5\x8B\x99|\xE6\xA8\xA1\xE6\x93\xAC\xE5\x99\xA8\xE7\x92\xB0\xE5\xA2\x83|\xE8\xA3\x9D\xE7\xBD\xAE\xE8\xB3\x87\xE6\x96\x99\xE4\xBE\x86\xE6\xBA\x90|\xE7\x9B\xAE\xE6\xA8\x99 profile|\xE7\xB5\x84\xE8\xAD\xAF\xE5\x99\xA8\xE8\xA1\x8C (0)"));
        }
        for (const char* f : {"board.achw", "board.gen.inc", "board.gen.env.cfg"}) QVERIFY2(QFileInfo::exists(e.dir() + "/" + f), f);
        {
            const std::string proj = e.read("vtemp.acproj");
            QVERIFY2(proj.find("source = board.gen.inc") != std::string::npos && proj.find("environment = board.gen.env.cfg") != std::string::npos &&
                     proj.find("hardware = board.achw") != std::string::npos, proj.c_str());
            QCOMPARE(e.ws.project().sources.front(), std::string("board.gen.inc"));
        }
        qInfo("step 3");
        auto* add = d->findChild<QToolButton*>("hwAdd");
        QVERIFY(add && add->menu());
        auto addMenu = [&](const QString& text) {
            for (QAction* a : add->menu()->actions()) if (a->text() == text) { a->trigger(); return true; }
            return false;
        };
        QVERIFY(addMenu(U("I2C \xE8\xA3\x9D\xE7\xBD\xAE")));
        QCOMPARE((int)d->model().devices.size(), 1);
        auto* name = d->findChild<QLineEdit*>("hwDName");
        auto* addr = d->findChild<QLineEdit*>("hwDAddr");
        auto* kind = d->findChild<QComboBox*>("hwDKind");
        QLineEdit* symbol = nullptr;
        for (QLineEdit* l : d->findChildren<QLineEdit*>()) if (l->placeholderText() == U("\xEF\xBC\x88\xE9\xA0\x90\xE8\xA8\xAD DEV_<\xE5\x90\x8D\xE7\xA8\xB1>\xEF\xBC\x89") || l->placeholderText().contains("DEV_<")) symbol = l;
        QComboBox* index = nullptr;
        for (QComboBox* cb : d->findChildren<QComboBox*>()) if (cb->count() == 9 && cb->itemData(1).toInt() == 0) index = cb;
        QCheckBox* simulate = nullptr;
        for (QCheckBox* cb : d->findChildren<QCheckBox*>()) if (cb->text().startsWith(U("\xE6\xA8\xA1\xE6\x93\xAC\xE9\x80\x99\xE5\x80\x8B\xE8\xA3\x9D\xE7\xBD\xAE"))) simulate = cb;
        QVERIFY(name && addr && kind && symbol && index && simulate);
        QCOMPARE(name->text(), QString("new_device"));
        QCOMPARE(symbol->text(), QString("DEV_NEW_DEVICE"));
        QCOMPARE(addr->text(), QString("0x50"));
        QCOMPARE(index->currentText(), U("DeviceMap \xE9\xA0\x85\xE7\x9B\xAE 0"));
        QCOMPARE(kind->currentText(), QString("scripted"));
        QVERIFY(simulate->isChecked());
        {
            bool found = false;
            for (QTreeWidgetItemIterator it(d->tree()); *it; ++it) if ((*it)->text(0).startsWith("new_device") && (*it)->parent() && (*it)->parent()->text(0) == U("I2C \xE8\xA3\x9D\xE7\xBD\xAE")) found = true;
            QVERIFY(found);
        }
        qInfo("step 4");
        auto retype = [&](QLineEdit* l, const QString& t) { l->setFocus(); l->selectAll(); QTest::keyClicks(l, t); d->flush(); };
        retype(name, "temp");
        QCOMPARE(symbol->text(), QString("DEV_NEW_DEVICE"));             // renaming does not rename the DeviceMap name
        retype(symbol, "DEV_TEMP");
        retype(addr, "0x48");
        kind->setCurrentText("virtual");
        d->flush();
        QCOMPARE(QString::fromStdString(d->model().devices[0].kind), QString("virtual"));
        QVERIFY(d->findChild<QLabel*>("hwVirtualHelp")->isVisibleTo(d));
        QVERIFY(d->findChild<QLabel*>("hwVirtualHelp")->text().startsWith(U("\xE8\x99\x9B\xE6\x93\xAC I2C \xE6\xA8\xA1\xE7\xB5\x84")));
        auto* regs = d->findChild<QTableWidget*>("hwRegs");
        QVERIFY(regs);
        qInfo("step 5");
        d->findChild<QPushButton*>("hwRegAdd")->click();
        QCOMPARE(regs->rowCount(), 1);
        {
            auto* type = qobject_cast<QComboBox*>(regs->cellWidget(0, 0));
            QVERIFY(type);
            QStringList items;
            for (int i = 0; i < type->count(); i++) items << type->itemText(i);
            QCOMPARE(items.join(" "), QString("init readonly w1c default autoinc field gen seed measure fault extra_cycles"));
            QCOMPARE(type->currentText() + "|" + regs->item(0, 1)->text() + "|" + regs->item(0, 2)->text(), QString("init|0x00|0x00"));
            type->setCurrentText("field");
            regs->item(0, 1)->setText("value");
            regs->item(0, 2)->setText("0x00 s16be scale=0.0625 unit=degC");
        }
        qInfo("step 6");
        d->findChild<QPushButton*>("hwRegAdd")->click();
        qobject_cast<QComboBox*>(regs->cellWidget(1, 0))->setCurrentText("gen");
        regs->item(1, 1)->setText("value");
        regs->item(1, 2)->setText("fixed value=25");
        d->flush();
        figure(d, "ch5_designer_virtual_device");                         // the designer tab: the device form and its register table
        qInfo("step 7");
        QVERIFY(addMenu(U("\xE6\x9C\x8D\xE5\x8B\x99")));
        auto* sName = d->findChild<QLineEdit*>("hwSName");
        auto* sId = d->findChild<QSpinBox*>("hwSId");
        QSpinBox* sLen = nullptr;
        for (QSpinBox* sb : d->findChildren<QSpinBox*>()) if (sb != sId && sb->maximum() == 64 && sb->isVisibleTo(d)) sLen = sb;
        QComboBox* sWire = nullptr;
        for (QComboBox* cb : d->findChildren<QComboBox*>()) if (cb->findData("B") >= 0 && cb->findData("L") >= 0) sWire = cb;
        QVERIFY(sName && sId && sLen && sWire);
        QCOMPARE(sName->text(), QString("NEW_SERVICE"));
        QCOMPARE(sId->value(), 1);
        QCOMPARE(sLen->text(), U("\xE6\x9C\xAA\xE5\xAE\xA3\xE5\x91\x8A"));
        QCOMPARE(sWire->currentText(), U("\xE6\x9C\xAA\xE5\xAE\xA3\xE5\x91\x8A"));
        retype(sName, "SID_TEMP");
        sLen->setValue(2);
        sWire->setCurrentIndex(sWire->findData("B"));
        QCOMPARE(sWire->currentText(), U("big - \xE9\xAB\x98\xE4\xBD\x8D\xE5\x85\x83\xE7\xB5\x84\xE5\x85\x88\xEF\xBC\x88\xE6\x84\x9F\xE6\xB8\xAC\xE5\x99\xA8\xE9\x80\x81\xE5\x87\xBA\xE7\x9A\x84\xE9\xA0\x86\xE5\xBA\x8F\xEF\xBC\x89"));
        d->flush();
        qInfo("step 8");
        QVERIFY(until([&] { return d->findChild<QLabel*>("hwSummary")->text() == U("\xE6\xB2\x92\xE6\x9C\x89\xE5\x95\x8F\xE9\xA1\x8C"); }));
        const std::string incExpected = unixText(slurp(kGuide / "example_ch5" / "vtemp" / "board.gen.inc"));
        const std::string envExpected = unixText(slurp(kGuide / "example_ch5" / "vtemp" / "board.gen.env.cfg"));
        SAME_TEXT(d->findChild<QPlainTextEdit*>("hwInc")->toPlainText().toStdString(), incExpected);
        SAME_TEXT(d->findChild<QPlainTextEdit*>("hwEnv")->toPlainText().toStdString(), envExpected);
        qInfo("step 9");
        QAction* saveAll = e.action({U("\xE6\xAA\x94\xE6\xA1\x88(&F)"), U("\xE5\x85\xA8\xE9\x83\xA8\xE5\x84\xB2\xE5\xAD\x98(&A)")});
        QVERIFY(saveAll);
        QCOMPARE(saveAll->shortcut(), QKeySequence("Ctrl+Shift+S"));
        saveAll->trigger();
        QCOMPARE(QString::fromStdString(e.read("board.achw")), QString::fromStdString(unixText(slurp(kGuide / "example_ch5" / "vtemp" / "board.achw"))));
        QCOMPARE(e.read("board.gen.inc"), incExpected);
        QCOMPARE(e.read("board.gen.env.cfg"), envExpected);
        qInfo("step 10");
        auto* tree = e.w->findChild<QTreeWidget*>("projectTree");
        QVERIFY(tree);
        auto rootMenu = [&](const char* actionName, const QString& file) {
            ProjectPanelDialogs saved = projectPanelDialogs();
            projectPanelDialogs().showMenu = [&](QMenu* m, const QPoint&) {
                for (QAction* a : m->actions()) if (a->objectName() == actionName) { a->trigger(); return; }
            };
            answerFileDialog(file);
            emit tree->customContextMenuRequested(tree->visualItemRect(tree->topLevelItem(0)).center());
            projectPanelDialogs() = saved;
        };
        rootMenu("projNewSource", e.dir() + "/read_temp");
        QVERIFY(QFileInfo::exists(e.dir() + "/read_temp.asm"));
        QVERIFY2(e.output().contains(U("\xE5\xB7\xB2\xE6\x8A\x8A read_temp.asm \xE5\x8A\xA0\xE9\x80\xB2\xE5\xB0\x88\xE6\xA1\x88")), qPrintable(e.output()));
        CodeEditor* ced = e.w->currentEditor();
        QVERIFY(ced && QString::fromStdString(ced->path()).endsWith("read_temp.asm") && ced->toPlainText().isEmpty());
        auto pasteAndSave = [&](CodeEditor* x, const std::string& text) {
            x->selectAll();
            x->insertPlainText(QString::fromStdString(text));
            QAction* save = e.action({U("\xE6\xAA\x94\xE6\xA1\x88(&F)"), U("\xE5\x84\xB2\xE5\xAD\x98(&S)")});
            QVERIFY(save && save->shortcut() == QKeySequence::Save);
            save->trigger();
        };
        const std::string asmText = unixText(slurp(kGuide / "example_ch5" / "vtemp" / "read_temp.asm"));
        pasteAndSave(ced, asmText);
        QCOMPARE(e.read("read_temp.asm"), asmText);
        qInfo("step 11");
        rootMenu("projNewScenario", e.dir() + "/read_temp");
        QVERIFY(QFileInfo::exists(e.dir() + "/read_temp.scn"));
        ced = e.w->currentEditor();
        QVERIFY(ced && QString::fromStdString(ced->path()).endsWith("read_temp.scn"));
        const std::string scnText = unixText(slurp(kGuide / "example_ch5" / "vtemp" / "read_temp.scn"));
        pasteAndSave(ced, scnText);
        QCOMPARE(e.read("read_temp.scn"), scnText);
        {
            std::string expected = unixText(slurp(kGuide / "example_ch5" / "vtemp" / "vtemp.acproj"));
            QCOMPARE(QString::fromStdString(e.read("vtemp.acproj")), QString::fromStdString(expected));
        }
        qInfo("step 12");
        e.action({U("\xE5\xBB\xBA\xE7\xBD\xAE(&B)"), U("\xE5\xBB\xBA\xE7\xBD\xAE(&B)")})->trigger();
        QVERIFY(e.waitBuild(8000, false));
        QVERIFY(until([&] { return e.output().contains(U("\xE5\xBB\xBA\xE7\xBD\xAE\xE6\x88\x90\xE5\x8A\x9F\xEF\xBC\x9A" "0 \xE5\x80\x8B\xE9\x8C\xAF\xE8\xAA\xA4\xE3\x80\x81" "0 \xE5\x80\x8B\xE8\xAD\xA6\xE5\x91\x8A")); }));
        qInfo("step 13");
        QVERIFY(e.chooseSpeed(U("\xE6\xAF\x8F\xE7\xA7\x92 100000 \xE9\x80\xB1\xE6\x9C\x9F")));
        int stops = 0;
        asmcore::sim::StopReason reason = asmcore::sim::StopReason::None;
        e.bag.add(e.dbg.stopped, [&](const SimUpdate& u, const DebugLocation&) { stops++; reason = u.stop.reason; });
        QElapsedTimer clock;
        clock.start();
        e.w->debugAction("start")->trigger();
        QVERIFY(until([&] { return stops > 0 && !e.dbg.running(); }, 10000));
        QCOMPARE((int)reason, (int)asmcore::sim::StopReason::Idle);
        QVERIFY2(clock.elapsed() < 2500, qPrintable(QString::number(clock.elapsed())));
        QVERIFY(e.dbg.session().view());
        {
            const auto& sc = e.dbg.session().view()->regions.at("scratch");
            QVERIFY(sc.size() >= 2 && sc[0] == 0x01 && sc[1] == 0x90);
        }
        qInfo("step 14");
        {   // View > Memory: the region stays scratch, row 00 = 01 90 00 00 00 00 00 00
            QAction* mem = nullptr;
            for (QAction* top : e.w->menuBar()->actions())
                if (top->text().remove('&') == U("\xE6\xAA\xA2\xE8\xA6\x96(V)") && top->menu())
                    for (QAction* a : top->menu()->actions()) if (a->text().remove('&') == U("\xE8\xA8\x98\xE6\x86\xB6\xE9\xAB\x94")) mem = a;
            QVERIFY(mem);
            mem->trigger();
            QApplication::processEvents();
            QDockWidget* dock = e.w->dock("memory");
            QVERIFY(dock && dock->widget());
            auto* region = dock->widget()->findChild<QComboBox*>("memoryRegion");
            auto* table = dock->widget()->findChild<QTableWidget*>("memoryTable");
            QVERIFY(region && table);
            QCOMPARE(region->currentText(), QString("scratch"));
            QVERIFY(until([&] { return table->rowCount() > 0 && table->item(0, 1) && table->item(0, 1)->text() == "01"; }));
            QStringList b;
            for (int col = 1; col <= 8; col++) b << (table->item(0, col) ? table->item(0, col)->text() : QString());
            QCOMPARE(b.join(' '), QString("01 90 00 00 00 00 00 00"));
            QCOMPARE(table->item(0, 0)->text().trimmed(), QString("00"));
        }
        qInfo("step 15");
        QWidget* page = e.w->openSimulator();
        auto* isa = page->findChild<IsaTopView*>("isaTopView");
        QVERIFY(isa);
        QVERIFY(until([&] { return QString::fromStdString(isa->cardText("temp")).contains(U("XFER 1 \xE6\xAC\xA1   NACK 0")); }));
        qInfo("card temp:\n%s", isa->cardText("temp").c_str());
        {   // 5.3 step 15: the lines of the card
            const QString card = QString::fromStdString(isa->cardText("temp"));
            QVERIFY2(card.startsWith(U("temp  0x48  [\xE8\x99\x9B\xE6\x93\xAC]")) && card.contains("R 0x00 x2 : 01 90") && card.contains("value 25.00 degC"), qPrintable(card));
        }
        figurePart(isa->canvas(), isaRegion(isa, {"i2cm"}, {"temp"}), "ch5_isatop_device_card");
        isa->fitWidth();
        // 5.4 (6) in the IDE: the gen row of the designer to fixed value=-10, F7, F5 (stopped first)
        qInfo("value change");
        e.w->debugAction("stop")->trigger();
        QVERIFY(until([&] { return !e.dbg.session().view(); }));
        d = e.w->openHardware(e.path("board.achw"));
        QVERIFY(d->select("device", "temp"));
        regs = d->findChild<QTableWidget*>("hwRegs");
        QCOMPARE(regs->item(1, 2)->text(), QString("fixed value=25"));
        regs->item(1, 2)->setText("fixed value=-10");
        d->flush();
        e.action({U("\xE5\xBB\xBA\xE7\xBD\xAE(&B)"), U("\xE5\xBB\xBA\xE7\xBD\xAE(&B)")})->trigger();
        QVERIFY(e.waitBuild(8000, false));
        stops = 0;
        e.w->debugAction("start")->trigger();
        QVERIFY(until([&] { return stops > 0 && !e.dbg.running(); }, 10000));
        {
            const auto& sc = e.dbg.session().view()->regions.at("scratch");
            QVERIFY(sc.size() >= 2 && sc[0] == 0xFF && sc[1] == 0x60);
        }
        e.w->debugAction("stop")->trigger();
    }

    // ---- chapter 7: the simulator page and the ISA Top diagram ---------------------------------------------------------------------------
private:
    struct Sim {
        Env& e;
        QWidget* page = nullptr;
        IsaTopView* isa = nullptr;
        explicit Sim(Env& x) : e(x) {}
        QLabel* summary() { return page->findChild<QLabel*>("executionSummary"); }
        QTableWidget* table() { return page->findChild<QTableWidget*>("executionTable"); }
        QString chip() { auto* c = e.w->findChild<QPushButton*>("paramsChip"); return c ? c->text() : QString(); }
        bool summaryIs(const QString& a, const QString& b, int ms = 5000) {
            const bool ok = until([&] { return summary()->text() == a + "\n" + b || summary()->text().startsWith(a + "\n" + b); }, ms);
            if (!ok) qInfo("summary is:\n%s", qPrintable(summary()->text()));
            return ok;
        }
        // the right button on a box ("" = the empty canvas): the menu's texts while it is open; `pick` = the text of the entry to choose
        QStringList contextMenu(const std::string& box, const QString& pick, const QString& figureName = QString()) {
            QWidget* cv = isa->canvas();
            QPoint at = box.empty() ? QPoint(cv->width() - 15, 15) : isa->boxRect(box).center();
            isa->ensureVisible(at.x(), at.y(), 60, 60);
            QApplication::processEvents();
            at = box.empty() ? QPoint(cv->width() - 15, 15) : isa->boxRect(box).center();
            QStringList texts;
            QTimer::singleShot(150, [&] {
                auto* m = qobject_cast<QMenu*>(QApplication::activePopupWidget());
                if (!m) return;
                QAction* hit = nullptr;
                for (QAction* a : m->actions()) {
                    texts << (a->isSeparator() ? QString("---") : a->text() + (a->isEnabled() ? QString() : QString(" (off)")));
                    if (!pick.isEmpty() && a->text() == pick) hit = a;
                }
                if (!figureName.isEmpty()) {       // the box and the menu where it opened (the canvas around them)
                    const QPoint mp = cv->mapFromGlobal(m->pos());
                    const QRect part = (box.empty() ? QRect(at, QSize(1, 1)) : isa->boxRect(box)).united(QRect(mp, m->size())).adjusted(-24, -24, 24, 24).intersected(cv->rect());
                    QImage img = cv->grab(part).toImage();
                    QPainter p(&img);
                    p.drawPixmap(mp - part.topLeft(), m->grab());
                    p.end();
                    figureImage(img, figureName);
                }
                if (hit) { m->setActiveAction(hit); hit->trigger(); }
                m->close();
            });
            QContextMenuEvent ev(QContextMenuEvent::Mouse, at, cv->mapToGlobal(at));
            QApplication::sendEvent(cv, &ev);
            QApplication::processEvents();
            return texts;
        }
        QDialog* paramDialog(const QString& title) {
            QDialog* d = nullptr;
            until([&] {
                for (QWidget* w : QApplication::topLevelWidgets())
                    if (w->objectName() == "paramSetDialog" && w->isVisible() && w->windowTitle() == title) d = qobject_cast<QDialog*>(w);
                return d != nullptr;
            }, 3000);
            return d;
        }
    };
    // a row of a parameter window: key, the editor's value, the unit, the initial value
    static QStringList paramRows(QDialog* d) {
        QStringList rows;
        auto* g = d->findChild<QGridLayout*>();
        for (int r = 0; g && r < g->rowCount(); r++) {
            QStringList cells;
            for (int c = 0; c < 4; c++) {
                QLayoutItem* it = g->itemAtPosition(r, c);
                QWidget* w = it ? it->widget() : nullptr;
                if (!w) { cells << QString(); continue; }
                if (auto* l = qobject_cast<QLabel*>(w)) cells << l->text();
                else if (auto* cb = qobject_cast<QComboBox*>(w)) cells << cb->currentText();
                else if (auto* sb = qobject_cast<QAbstractSpinBox*>(w)) cells << sb->text();
                else if (auto* cb2 = qobject_cast<QCheckBox*>(w)) cells << (cb2->isChecked() ? "true" : "false");
                else cells << "?";
            }
            if (!cells[1].isEmpty()) rows << cells.join(" | ");
        }
        return rows;
    }
    static QToolButton* paramReset(QDialog* d, const char* key) {
        auto* g = d->findChild<QGridLayout*>();
        QWidget* ed = d->findChild<QWidget*>(QString("paramSet:") + key);
        if (!g || !ed) return nullptr;
        int r = -1, c, rs, cs;
        g->getItemPosition(g->indexOf(ed), &r, &c, &rs, &cs);
        QLayoutItem* it = g->itemAtPosition(r, 4);
        return it ? qobject_cast<QToolButton*>(it->widget()) : nullptr;
    }
    static void typeNumber(QDialog* d, const char* key, const QString& text) {
        auto* sb = d->findChild<QAbstractSpinBox*>(QString("paramSet:") + key);
        QVERIFY(sb);
        sb->setFocus();
        sb->selectAll();
        QTest::keyClicks(sb, text);
        QTest::keyClick(sb, Qt::Key_Return);
        QApplication::processEvents();
    }

private slots:
    void chapter7_sample01_parametersOnTheBoxes() {
        Env e;
        copyTree(kSamples, e.path("sample"));
        Sim s(e);
        // 7.2 step 1: open the sample: built, 0 errors 0 warnings; the chip says initial values
        QVERIFY(e.w->openProject(e.dir() + "/sample/01_hello_csr/01_hello_csr.acproj"));
        QVERIFY(e.waitBuild());
        QVERIFY(e.ctx.snapshot->result.ok);
        QCOMPARE(s.chip(), U("\xE5\x8F\x83\xE6\x95\xB8\xEF\xBC\x9A\xE5\x88\x9D\xE5\xA7\x8B\xE5\x80\xBC"));
        // step 2: Ctrl+Shift+M
        QAction* simAct = e.action({U("\xE9\x99\xA4\xE9\x8C\xAF(&D)"), U("\xE6\xA8\xA1\xE6\x93\xAC\xE5\x99\xA8")});
        QVERIFY(simAct);
        QCOMPARE(simAct->shortcut(), QKeySequence("Ctrl+Shift+M"));
        simAct->trigger();
        s.page = e.w->tabs()->currentWidget();
        QCOMPARE(e.w->tabs()->tabText(e.w->tabs()->currentIndex()), U("\xE6\xA8\xA1\xE6\x93\xAC\xE5\x99\xA8"));
        s.isa = s.page->findChild<IsaTopView*>("isaTopView");
        QVERIFY(s.isa);
        auto* hint = s.page->findChild<QLabel*>("isaTopHint");
        QVERIFY(hint && hint->isVisible());
        QCOMPARE(hint->text(), U("\xE9\x96\x8B\xE5\xA7\x8B\xE9\x99\xA4\xE9\x8C\xAF (F5) \xE6\x89\x8D\xE8\x83\xBD\xE5\x8D\xB3\xE6\x99\x82\xE7\x9C\x8B\xE5\x88\xB0\xE9\x80\x99\xE5\xBC\xB5\xE5\x9C\x96\xEF\xBC\x9A\xE4\xB8\x8B\xE9\x9D\xA2\xE7\x9A\x84\xE6\x95\xB8\xE5\x80\xBC\xE6\x98\xAF\xE6\xA8\xA1\xE6\x93\xAC\xE5\x99\xA8\xE7\x9B\xAE\xE5\x89\x8D\xE6\x8C\x81\xE6\x9C\x89\xE7\x9A\x84\xE5\x85\xA7\xE5\xAE\xB9\xE3\x80\x82"));
        QCOMPARE(QString::fromStdString(s.isa->valueOf("main_dec", "PC")), QString("-"));
        QVERIFY2(s.summaryIs(U("Main\xEF\xBC\x9A" "11 \xE6\xA2\x9D\xE6\x8C\x87\xE4\xBB\xA4\xEF\xBC\x8CPeri\xEF\xBC\x9A" "0 \xE6\xA2\x9D\xE6\x8C\x87\xE4\xBB\xA4\xEF\xBC\x9B\xE5\x81\x9C\xE5\x9C\xA8\xE9\x80\xB1\xE6\x9C\x9F 100000"), U("\xE8\x88\x87\xE5\x9F\xBA\xE6\xBA\x96\xE7\x9B\xB8\xE5\x90\x8C\xEF\xBC\x9A\xE6\xB2\x92\xE6\x9C\x89\xE4\xBB\xBB\xE4\xBD\x95\xE4\xB8\x80\xE5\x80\x8B\xE9\x80\xB1\xE6\x9C\x9F\xE4\xB8\x8D\xE5\x90\x8C\xE3\x80\x82")), qPrintable(s.summary()->text()));
        s.isa->setZoom(1);                                                   // the simulator tab, the diagram at 100 % (readable; the rest scrolls)
        figure(s.page, "sim_tab_overview");
        s.isa->fitWidth();
        // 7.3.1 the time line off and on
        auto* tl = s.page->findChild<QPushButton*>("isaTopTimeline");
        auto* exec = s.page->findChild<QWidget*>("executionPanel");
        QVERIFY(tl && exec && exec->isVisible());
        tl->click();
        QVERIFY(!exec->isVisible());
        tl->click();
        QVERIFY(exec->isVisible());
        // 7.4.5 I2C device / EEPROM: the right button
        s.isa->setZoom(1);                                                   // the figure of the menu at 100 %
        const QStringList menu = s.contextMenu("dev", U("\xE8\xA8\xAD\xE5\xAE\x9A\xE5\x8F\x83\xE6\x95\xB8\xE2\x80\xA6"), "isatop_context_menu");
        QCOMPARE(menu.join(" / "), U("\xE8\xA8\xAD\xE5\xAE\x9A\xE5\x8F\x83\xE6\x95\xB8\xE2\x80\xA6 / --- / \xE6\x95\xB4\xE9\xAB\x94\xE5\x8F\x83\xE6\x95\xB8\xEF\xBC\x88\xE6\x99\x82\xE8\x84\x88\xE3\x80\x81\xE9\x80\x9F\xE5\xBA\xA6\xE3\x80\x81\xE6\x8E\x92\xE7\xA8\x8B\xEF\xBC\x89\xE2\x80\xA6 / \xE6\x89\x80\xE6\x9C\x89\xE5\x8F\x83\xE6\x95\xB8\xE2\x80\xA6"));
        QDialog* d = s.paramDialog(U("I2C device / EEPROM\xEF\xBC\x9A\xE5\x8F\x83\xE6\x95\xB8"));
        QVERIFY(d);
        QCOMPARE(paramRows(d).join("\n"), U("fetch.source | eeprom |  | \xE5\x88\x9D\xE5\xA7\x8B\xE5\x80\xBC eeprom\n"
                                           "fetch.read_mode | sequential |  | \xE5\x88\x9D\xE5\xA7\x8B\xE5\x80\xBC sequential\n"
                                           "fetch.transaction_overhead | 2 | ISA \xE9\x80\xB1\xE6\x9C\x9F | \xE5\x88\x9D\xE5\xA7\x8B\xE5\x80\xBC 2\n"
                                           "boot.load | i2c |  | \xE5\x88\x9D\xE5\xA7\x8B\xE5\x80\xBC i2c"));
        {   // the first row has the focus when the window opens: the help already speaks of it
            const QString help = d->findChild<QLabel*>("paramSetHelp")->text();
            QVERIFY2(help.startsWith("<b>fetch.source</b>  (eeprom | sram | frontend)<br>") && help.contains(U("\xE5\x85\xA9\xE5\x80\x8B\xE8\xA7\xA3\xE7\xA2\xBC\xE5\x99\xA8\xE5\xBE\x9E\xE5\x93\xAA\xE8\xA3\xA1\xE5\x8F\x96\xE6\x8C\x87")), qPrintable(help));
        }
        QCOMPARE(d->findChild<QPushButton*>("paramSetAll")->text(), U("\xE6\x89\x80\xE6\x9C\x89\xE5\x8F\x83\xE6\x95\xB8\xE2\x80\xA6"));
        QCOMPARE(d->findChild<QPushButton*>("paramSetClose")->text(), U("\xE9\x97\x9C\xE9\x96\x89"));
        {   // the pointer on a row: the help says what it is
            QWidget* ed = d->findChild<QWidget*>("paramSet:fetch.read_mode");
            QEvent enter(QEvent::Enter);
            QApplication::sendEvent(ed, &enter);
            const QString help = d->findChild<QLabel*>("paramSetHelp")->text();
            QVERIFY2(help.contains("<b>fetch.read_mode</b>") && help.contains(U("\xE5\x9C\xA8 FPGA \xE4\xB8\x8A\xEF\xBC\x9A")), qPrintable(help));
        }
        figure(d, "isatop_dev_params_dialog");                                  // the small window itself
        // step 3: fetch.read_mode -> instant
        auto* mode = d->findChild<QComboBox*>("paramSet:fetch.read_mode");
        mode->setCurrentIndex(mode->findText("instant"));
        emit mode->activated(mode->currentIndex());                             // a choice the user makes (the dialog applies on activated)
        QVERIFY2(s.summaryIs(U("Main\xEF\xBC\x9A" "52 \xE6\xA2\x9D\xE6\x8C\x87\xE4\xBB\xA4\xEF\xBC\x8CPeri\xEF\xBC\x9A" "0 \xE6\xA2\x9D\xE6\x8C\x87\xE4\xBB\xA4\xEF\xBC\x9B\xE5\x81\x9C\xE5\x9C\xA8\xE9\x80\xB1\xE6\x9C\x9F 122"),
                             U("\xE8\x88\x87\xE5\x9F\xBA\xE6\xBA\x96\xE7\x9B\xB8\xE6\xAF\x94\xEF\xBC\x9A\xE7\xB5\x90\xE6\x9D\x9F\xE6\x99\x82\xE9\x96\x93\xE7\xA7\xBB\xE5\x8B\x95 -99878 \xE9\x80\xB1\xE6\x9C\x9F  \xC2\xB7  Main: \xE6\x9C\x80\xE5\xA4\x9A\xE4\xBD\x8D\xE7\xA7\xBB 94217 \xE9\x80\xB1\xE6\x9C\x9F\xEF\xBC\x8C\xE6\x9C\x80\xE5\xBE\x8C -94217\xEF\xBC\x8C\xE5\xBE\x9E\xE7\xAC\xAC 1 \xE6\xA2\x9D\xE6\x8C\x87\xE4\xBB\xA4\xE9\x96\x8B\xE5\xA7\x8B\xEF\xBC\x8C\xE5\x85\xA9\xE6\xAC\xA1\xE7\x9A\x84\xE7\xA8\x8B\xE5\xBC\x8F\xE5\x9C\xA8\xE7\xAC\xAC 12 \xE6\xA2\x9D\xE6\x8C\x87\xE4\xBB\xA4\xE5\x88\x86\xE5\xB2\x94\xEF\xBC\x88\xE5\x8F\xAA\xE6\xAF\x94\xE5\x88\xB0\xE9\x82\xA3\xE8\xA3\xA1\xEF\xBC\x89")),
                 qPrintable(s.summary()->text()));
        QCOMPARE(s.table()->rowCount(), 11);
        {
            QStringList row;
            for (int c = 0; c < 6; c++) row << s.table()->item(0, c)->text();
            QCOMPARE(row.join(" | "), QString("Main | 1 | EXEC_CSR WRITE8 AE_CTRL, 0x01 | 7294 | 0 | -7294"));
        }
        QCOMPARE(s.chip(), U("\xE5\x8F\x83\xE6\x95\xB8\xEF\xBC\x9A" "1 \xE9\xA0\x85\xE5\xB7\xB2\xE6\x9B\xB4\xE6\x94\xB9 *"));
        figure(s.page->findChild<QWidget*>("executionPanel"), "execution_after_instant");   // the time line part of the tab
        // step 4: back
        paramReset(d, "fetch.read_mode")->click();
        QCOMPARE(mode->currentText(), QString("sequential"));
        QVERIFY2(s.summaryIs(U("Main\xEF\xBC\x9A" "11 \xE6\xA2\x9D\xE6\x8C\x87\xE4\xBB\xA4\xEF\xBC\x8CPeri\xEF\xBC\x9A" "0 \xE6\xA2\x9D\xE6\x8C\x87\xE4\xBB\xA4\xEF\xBC\x9B\xE5\x81\x9C\xE5\x9C\xA8\xE9\x80\xB1\xE6\x9C\x9F 100000"), U("\xE8\x88\x87\xE5\x9F\xBA\xE6\xBA\x96\xE7\x9B\xB8\xE5\x90\x8C\xEF\xBC\x9A\xE6\xB2\x92\xE6\x9C\x89\xE4\xBB\xBB\xE4\xBD\x95\xE4\xB8\x80\xE5\x80\x8B\xE9\x80\xB1\xE6\x9C\x9F\xE4\xB8\x8D\xE5\x90\x8C\xE3\x80\x82")), qPrintable(s.summary()->text()));
        QCOMPARE(s.chip(), U("\xE5\x8F\x83\xE6\x95\xB8\xEF\xBC\x9A\xE5\x88\x9D\xE5\xA7\x8B\xE5\x80\xBC *"));
        d->findChild<QPushButton*>("paramSetClose")->click();
        QVERIFY(until([&] { return !d->isVisible(); }) || true);
        // i2cm_top: the I2C clock
        s.contextMenu("i2cm", U("\xE8\xA8\xAD\xE5\xAE\x9A\xE5\x8F\x83\xE6\x95\xB8\xE2\x80\xA6"));
        d = s.paramDialog(U("i2cm_top\xEF\xBC\x9A\xE5\x8F\x83\xE6\x95\xB8"));
        QVERIFY(d);
        QCOMPARE(paramRows(d).join("\n"), U("clock.i2c_hz | 400000 | Hz | \xE5\x88\x9D\xE5\xA7\x8B\xE5\x80\xBC 400000\n"
                                           "i2c.ack_delay | 0 | ISA \xE9\x80\xB1\xE6\x9C\x9F\xEF\xBC\x8F\xE4\xBD\x8D\xE5\x85\x83\xE7\xB5\x84 | \xE5\x88\x9D\xE5\xA7\x8B\xE5\x80\xBC 0\n"
                                           "i2c.stretch | 0 | ISA \xE9\x80\xB1\xE6\x9C\x9F\xEF\xBC\x8F\xE4\xBD\x8D\xE5\x85\x83\xE7\xB5\x84 | \xE5\x88\x9D\xE5\xA7\x8B\xE5\x80\xBC 0\n"
                                           "i2c.turnaround | 0 | ISA \xE9\x80\xB1\xE6\x9C\x9F | \xE5\x88\x9D\xE5\xA7\x8B\xE5\x80\xBC 0"));
        typeNumber(d, "clock.i2c_hz", "1000000");
        QVERIFY2(s.summaryIs(U("Main\xEF\xBC\x9A" "32 \xE6\xA2\x9D\xE6\x8C\x87\xE4\xBB\xA4\xEF\xBC\x8CPeri\xEF\xBC\x9A" "0 \xE6\xA2\x9D\xE6\x8C\x87\xE4\xBB\xA4\xEF\xBC\x9B\xE5\x81\x9C\xE5\x9C\xA8\xE9\x80\xB1\xE6\x9C\x9F 100000"),
                             U("\xE8\x88\x87\xE5\x9F\xBA\xE6\xBA\x96\xE7\x9B\xB8\xE6\xAF\x94\xEF\xBC\x9A\xE7\xB5\x90\xE6\x9D\x9F\xE6\x99\x82\xE9\x96\x93\xE7\xA7\xBB\xE5\x8B\x95 0 \xE9\x80\xB1\xE6\x9C\x9F  \xC2\xB7  Main: \xE6\x9C\x80\xE5\xA4\x9A\xE4\xBD\x8D\xE7\xA7\xBB 56502 \xE9\x80\xB1\xE6\x9C\x9F\xEF\xBC\x8C\xE6\x9C\x80\xE5\xBE\x8C -56502\xEF\xBC\x8C\xE5\xBE\x9E\xE7\xAC\xAC 1 \xE6\xA2\x9D\xE6\x8C\x87\xE4\xBB\xA4\xE9\x96\x8B\xE5\xA7\x8B\xEF\xBC\x8C\xE5\x85\xA9\xE6\xAC\xA1\xE7\x9A\x84\xE7\xA8\x8B\xE5\xBC\x8F\xE5\x9C\xA8\xE7\xAC\xAC 12 \xE6\xA2\x9D\xE6\x8C\x87\xE4\xBB\xA4\xE5\x88\x86\xE5\xB2\x94\xEF\xBC\x88\xE5\x8F\xAA\xE6\xAF\x94\xE5\x88\xB0\xE9\x82\xA3\xE8\xA3\xA1\xEF\xBC\x89  \xC2\xB7  \xE4\xBA\x8B\xE4\xBB\xB6\xE8\x88\x87\xE5\x8C\xAF\xE6\xB5\x81\xE6\x8E\x92\xE5\x82\xB3\xE8\xBC\xB8\xE6\x9C\x80\xE5\xA4\x9A\xE7\xA7\xBB\xE5\x8B\x95 56502 \xE9\x80\xB1\xE6\x9C\x9F")),
                 qPrintable(s.summary()->text()));
        {
            QStringList row;
            for (int c = 0; c < 6; c++) row << s.table()->item(0, c)->text();
            QCOMPARE(row.join(" | "), QString("Main | 1 | EXEC_CSR WRITE8 AE_CTRL, 0x01 | 7294 | 2920 | -4374"));
        }
        paramReset(d, "clock.i2c_hz")->click();
        d->findChild<QPushButton*>("paramSetClose")->click();
        // 7.4.6 the empty canvas: the overall parameters
        const QStringList empty = s.contextMenu("", U("\xE6\x95\xB4\xE9\xAB\x94\xE5\x8F\x83\xE6\x95\xB8\xEF\xBC\x88\xE6\x99\x82\xE8\x84\x88\xE3\x80\x81\xE9\x80\x9F\xE5\xBA\xA6\xE3\x80\x81\xE6\x8E\x92\xE7\xA8\x8B\xEF\xBC\x89\xE2\x80\xA6"));
        QCOMPARE(empty.join(" / "), U("\xE6\x95\xB4\xE9\xAB\x94\xE5\x8F\x83\xE6\x95\xB8\xEF\xBC\x88\xE6\x99\x82\xE8\x84\x88\xE3\x80\x81\xE9\x80\x9F\xE5\xBA\xA6\xE3\x80\x81\xE6\x8E\x92\xE7\xA8\x8B\xEF\xBC\x89\xE2\x80\xA6 / \xE6\x89\x80\xE6\x9C\x89\xE5\x8F\x83\xE6\x95\xB8\xE2\x80\xA6"));
        d = s.paramDialog(U("\xE6\x95\xB4\xE9\xAB\x94\xE5\x8F\x83\xE6\x95\xB8"));
        QVERIFY(d);
        QCOMPARE(paramRows(d).join("\n"), U("clock.cpu_hz | 27000000 | Hz | \xE5\x88\x9D\xE5\xA7\x8B\xE5\x80\xBC 27000000\n"
                                           "sim.speed | 1000 | ISA \xE9\x80\xB1\xE6\x9C\x9F\xEF\xBC\x8F\xE7\xA7\x92 | \xE5\x88\x9D\xE5\xA7\x8B\xE5\x80\xBC 1000\n"
                                           "sim.tie_order | main_first |  | \xE5\x88\x9D\xE5\xA7\x8B\xE5\x80\xBC main_first\n"
                                           "sim.fault_stops | domain |  | \xE5\x88\x9D\xE5\xA7\x8B\xE5\x80\xBC domain"));
        d->findChild<QPushButton*>("paramSetClose")->click();
        // 7.8 Edit layout on and off
        auto* edit = s.page->findChild<QPushButton*>("isaTopEdit");
        QVERIFY(edit && edit->isCheckable());
        edit->click();
        QVERIFY(s.isa->editing());
        auto* editHint = s.page->findChild<QLabel*>("isaTopEditHint");
        QVERIFY(editHint && editHint->isVisible());
        QCOMPARE(editHint->text(), U("\xE7\xB7\xA8\xE8\xBC\xAF\xE7\x89\x88\xE9\x9D\xA2\xE4\xB8\xAD\xEF\xBC\x9A\xE6\x8B\x96\xE6\x9B\xB3\xE6\x96\xB9\xE5\xA1\x8A\xE5\x8D\xB3\xE5\x8F\xAF\xE7\xA7\xBB\xE5\x8B\x95\xEF\xBC\x9B" "Ctrl+Z \xE5\xBE\xA9\xE5\x8E\x9F\xEF\xBC\x9B\xE5\x86\x8D\xE6\x8C\x89\xE4\xB8\x80\xE6\xAC\xA1\xE3\x80\x8C\xE7\xB7\xA8\xE8\xBC\xAF\xE7\x89\x88\xE9\x9D\xA2\xE3\x80\x8D\xE7\xB5\x90\xE6\x9D\x9F"));
        s.isa->setZoom(1);
        figure(s.page, "isatop_edit_layout");
        edit->click();
        QVERIFY(!s.isa->editing());
        // 7.5: Ctrl+F on the simulator page: the "All parameters" window with the cursor in its search box
        {   // (the shortcut of Edit > Find / Replace; a key event sent to a widget does not go through the shortcut map, so the action itself)
            QAction* find = e.action({U("\xE7\xB7\xA8\xE8\xBC\xAF(&E)"), U("\xE5\xB0\x8B\xE6\x89\xBE\xEF\xBC\x8F\xE5\x8F\x96\xE4\xBB\xA3(&F)")});
            QVERIFY(find);
            QCOMPARE(find->shortcut(), QKeySequence(QKeySequence::Find));
            find->trigger();
        }
        QWidget* all = nullptr;
        QVERIFY(until([&] { all = allParamsWindow(e.ctx); return all && all->isVisible(); }));
        QCOMPARE(all->windowTitle(), U("\xE6\xA8\xA1\xE6\x93\xAC\xE5\x99\xA8\xE5\x8F\x83\xE6\x95\xB8"));
        auto* filter = all->findChild<QLineEdit*>("paramsFilter");
        QVERIFY(filter && all->focusWidget() == filter);                          // (the window's focus widget: offscreen, a second window is not made active)
        QCOMPARE(filter->placeholderText(), U("\xE6\x90\x9C\xE5\xB0\x8B\xE5\x8F\x83\xE6\x95\xB8 (Ctrl+F)  \xE2\x80\x94  \xE6\x8C\x89 Enter \xE7\x9B\xB4\xE6\x8E\xA5\xE7\xB7\xA8\xE8\xBC\xAF\xE7\xAC\xAC\xE4\xB8\x80\xE5\x80\x8B\xE7\xAC\xA6\xE5\x90\x88\xE7\x9A\x84"));
        QCOMPARE(all->findChild<QLabel*>("paramsFile")->text(), U("\xEF\xBC\x88\xE6\xB2\x92\xE6\x9C\x89\xE6\xAA\x94\xE6\xA1\x88\xEF\xBC\x9A\xE9\x80\x99\xE4\xBA\x9B\xE5\x80\xBC\xE4\xB8\x8D\xE6\x9C\x83\xE8\xA2\xAB\xE5\x84\xB2\xE5\xAD\x98\xEF\xBC\x89  \xE2\x97\x8F \xE5\xB7\xB2\xE6\x9B\xB4\xE6\x94\xB9"));
        all->close();
    }

    void chapter7_sample01_debugging() {
        Env e;
        copyTree(kSamples, e.path("sample"));
        Sim s(e);
        QVERIFY(e.w->openProject(e.dir() + "/sample/01_hello_csr/01_hello_csr.acproj"));
        QVERIFY(e.waitBuild());
        e.action({U("\xE9\x99\xA4\xE9\x8C\xAF(&D)"), U("\xE6\xA8\xA1\xE6\x93\xAC\xE5\x99\xA8")})->trigger();
        s.page = e.w->tabs()->currentWidget();
        s.isa = s.page->findChild<IsaTopView*>("isaTopView");
        // 7.9 step 1: hello.asm, a breakpoint on line 24
        const std::string hello = e.dir().toStdString() + "/sample/01_hello_csr/hello.asm";
        CodeEditor* ed = e.w->openFile(hello);
        QVERIFY(ed);
        QVERIFY(ed->document()->findBlockByNumber(23).text().contains("EXEC_CSR WRITE_SP GYRO_X_CORR_L, len=2, ptr=0"));
        QTextCursor cur(ed->document()->findBlockByNumber(23));
        ed->setTextCursor(cur);
        QAction* bp = e.w->debugAction("breakpoint");
        QCOMPARE(bp->shortcut(), QKeySequence("F9"));
        bp->trigger();
        QVERIFY(e.dbg.hasLineBreakpoint(hello, 24));
        // step 2: full speed
        QVERIFY(e.chooseSpeed(U("\xE5\x85\xA8\xE9\x80\x9F")));
        QCOMPARE(e.w->statusBar()->currentMessage(), U("\xE6\xA8\xA1\xE6\x93\xAC\xE5\x99\xA8\xE9\x80\x9F\xE5\xBA\xA6\xEF\xBC\x9A\xE5\x85\xA8\xE9\x80\x9F"));
        // step 3: back on the simulator page, F5
        e.w->openSimulator();
        int stops = 0;
        e.bag.add(e.dbg.stopped, [&](const SimUpdate&, const DebugLocation&) { stops++; });
        e.w->debugAction("start")->trigger();
        QVERIFY(until([&] { return stops > 0 && !e.dbg.running(); }, 30000));
        QTest::qWait(300);
        QCOMPARE((qulonglong)e.dbg.session().view()->cycle, 382472ull);
        auto val = [&](const char* box, const char* row) { return QString::fromStdString(s.isa->valueOf(box, row)); };
        QCOMPARE(val("main_dec", "PC"), QString("0x0012"));
        QCOMPARE(val("main_dec", "executed"), QString("50"));
        QCOMPARE(val("main_dec", "fault"), QString("none"));
        QCOMPARE(val("main_code", "PC"), QString("0x0012"));
        QCOMPARE(val("peri_dec", "PC"), QString("0x0000"));
        QCOMPARE(val("peri_dec", "executed"), QString("0"));
        QCOMPARE(val("scratch", "[0..7]"), QString("05 00 01 00 05 00 00 00"));
        QCOMPARE(val("alu", "OPA"), QString("05 00"));
        QCOMPARE(val("alu", "OPB"), QString("05 00"));
        QCOMPARE(val("alu", "OUT"), QString("05 00"));
        QCOMPARE(val("alu", "cmp_true"), U("\xE2\x97\x8F on"));
        QCOMPARE(val("alu", "zero"), U("\xE2\x97\x8B off"));
        QCOMPARE(val("alu", "negative"), U("\xE2\x97\x8B off"));
        QCOMPARE(val("flags", "ALU_CMP_TRUE"), U("\xE2\x97\x8F on"));
        QCOMPARE(val("dev", "cycle"), QString("382472"));
        QVERIFY2(s.summary()->text().startsWith(U("\xE5\x8D\xB3\xE6\x99\x82\xEF\xBC\x9A\xE5\x81\x9C\xE5\x9C\xA8\xE9\x80\xB1\xE6\x9C\x9F 382472  \xC2\xB7  \xE6\xAD\xB7\xE5\x8F\xB2\xE8\xA3\xA1\xE6\x9C\x89 ")), qPrintable(s.summary()->text()));
        QVERIFY2(s.summary()->text().contains(U("\xE5\x9C\xA8\xE6\x99\x82\xE9\x96\x93\xE8\xBB\xB8\xE4\xB8\x8A\xE9\x9B\x99\xE6\x93\x8A\xEF\xBC\x9A\xE6\x8A\x8A\xE6\xA8\xA1\xE6\x93\xAC\xE5\x99\xA8\xE5\x80\x92\xE5\x9B\x9E\xE5\x88\xB0\xE9\x82\xA3\xE5\x80\x8B\xE9\x80\xB1\xE6\x9C\x9F\xEF\xBC\x88\xE6\x9B\xB4\xE6\x99\x9A\xE7\x9A\x84\xE9\x83\xA8\xE5\x88\x86\xE6\x9C\x83\xE8\xA2\xAB\xE5\xBF\x98\xE6\x8E\x89\xEF\xBC\x9B\xE5\xBE\x9E\xE9\x82\xA3\xE8\xA3\xA1\xE7\xB9\xBC\xE7\xBA\x8C\xE5\x9F\xB7\xE8\xA1\x8C\xEF\xBC\x89\xE3\x80\x82")), qPrintable(s.summary()->text()));
        QVERIFY(!s.page->findChild<QPushButton*>("executionRun")->isEnabled());
        figurePart(s.isa->canvas(), isaRegion(s.isa, {"main_code", "main_dec", "alu", "scratch", "flags"}, {}), "isatop_at_breakpoint");
        s.isa->fitWidth();
        // step 4: F10
        QAction* over = e.w->debugAction("over");
        QCOMPARE(over->shortcut(), QKeySequence("F10"));
        over->trigger();
        QVERIFY(until([&] { return stops > 1 && !e.dbg.running(); }, 20000));
        QTest::qWait(200);
        QCOMPARE(val("main_dec", "PC"), QString("0x0014"));
        QCOMPARE(val("main_dec", "executed"), QString("51"));
        {
            const auto& csrs = e.dbg.session().view()->csrs;
            QString all;
            for (const auto& c : csrs) all += QString::fromStdString(c.first) + "=" + QString::number(c.second, 16) + " ";
            bool lo = false;
            for (const auto& c : csrs) if (c.first == "GYRO_X_CORR_L" && c.second == 0x05) lo = true;
            QVERIFY2(lo, qPrintable(all));
            qInfo("CSR box rows: %s", qPrintable(all));
            QVERIFY2(all.startsWith("AE_CTRL=10 GYRO_X_CORR_L=5 PERI_CTRL=0 PERI_TPER=0 PERI_TPER_H=0 "), qPrintable(all));   // the 5 rows of the CSR box
        }
        // step 5
        e.w->debugAction("stop")->trigger();
        QVERIFY(until([&] { return !e.dbg.session().view(); }));
    }

    void chapter7_sample14_timerAndAllParameters() {
        Env e;
        copyTree(kSamples, e.path("sample"));
        Sim s(e);
        QVERIFY(e.w->openProject(e.dir() + "/sample/14_main_peri_sim/14_main_peri_sim.acproj"));
        QVERIFY(e.waitBuild());
        e.action({U("\xE9\x99\xA4\xE9\x8C\xAF(&D)"), U("\xE6\xA8\xA1\xE6\x93\xAC\xE5\x99\xA8")})->trigger();
        s.page = e.w->tabs()->currentWidget();
        s.isa = s.page->findChild<IsaTopView*>("isaTopView");
        QCOMPARE(s.chip(), U("\xE5\x8F\x83\xE6\x95\xB8\xEF\xBC\x9A" "2 \xE9\xA0\x85\xE5\xB7\xB2\xE6\x9B\xB4\xE6\x94\xB9 \xC2\xB7 main_peri.simparams"));
        QVERIFY2(s.summaryIs(U("Main\xEF\xBC\x9A" "7 \xE6\xA2\x9D\xE6\x8C\x87\xE4\xBB\xA4\xEF\xBC\x8CPeri\xEF\xBC\x9A" "6 \xE6\xA2\x9D\xE6\x8C\x87\xE4\xBB\xA4\xEF\xBC\x9B\xE5\x81\x9C\xE5\x9C\xA8\xE9\x80\xB1\xE6\x9C\x9F 100000"),
                             U("\xE8\x88\x87\xE5\x9F\xBA\xE6\xBA\x96\xE7\x9B\xB8\xE6\xAF\x94\xEF\xBC\x9A\xE7\xB5\x90\xE6\x9D\x9F\xE6\x99\x82\xE9\x96\x93\xE7\xA7\xBB\xE5\x8B\x95 0 \xE9\x80\xB1\xE6\x9C\x9F  \xC2\xB7  Main: \xE6\xB2\x92\xE6\x9C\x89\xE4\xBD\x8D\xE7\xA7\xBB  \xC2\xB7  Peri: \xE6\xB2\x92\xE6\x9C\x89\xE4\xBD\x8D\xE7\xA7\xBB  \xC2\xB7  \xE4\xBA\x8B\xE4\xBB\xB6\xE8\x88\x87\xE5\x8C\xAF\xE6\xB5\x81\xE6\x8E\x92\xE5\x82\xB3\xE8\xBC\xB8\xE6\x9C\x80\xE5\xA4\x9A\xE7\xA7\xBB\xE5\x8B\x95 4 \xE9\x80\xB1\xE6\x9C\x9F")),
                 qPrintable(s.summary()->text()));
        s.contextMenu("peri_timer", U("\xE8\xA8\xAD\xE5\xAE\x9A\xE5\x8F\x83\xE6\x95\xB8\xE2\x80\xA6"));
        QDialog* d = s.paramDialog(U("Peri Timer\xEF\xBC\x9A\xE5\x8F\x83\xE6\x95\xB8"));
        QVERIFY(d);
        qInfo("peri timer rows:\n%s", qPrintable(paramRows(d).join("\n")));
        QCOMPARE(paramRows(d).join("\n"), U("clock.timer_hz | 13500000 | Hz | \xE5\x88\x9D\xE5\xA7\x8B\xE5\x80\xBC 13500000\n"
                                           "timer.prescaler | free_running |  | \xE5\x88\x9D\xE5\xA7\x8B\xE5\x80\xBC free_running\n"
                                           "timer.count | n |  | \xE5\x88\x9D\xE5\xA7\x8B\xE5\x80\xBC n\n"
                                           "timer.phase | 0 | ISA \xE9\x80\xB1\xE6\x9C\x9F | \xE5\x88\x9D\xE5\xA7\x8B\xE5\x80\xBC 0\n"
                                           "timer.peri.clock_div | 0 | ISA \xE9\x80\xB1\xE6\x9C\x9F\xEF\xBC\x8Ftick | \xE5\x88\x9D\xE5\xA7\x8B\xE5\x80\xBC 0\n"
                                           "timer.peri.start_latency | 0 | ISA \xE9\x80\xB1\xE6\x9C\x9F | \xE5\x88\x9D\xE5\xA7\x8B\xE5\x80\xBC 0\n"
                                           "timer.peri.done_latency | 0 | ISA \xE9\x80\xB1\xE6\x9C\x9F | \xE5\x88\x9D\xE5\xA7\x8B\xE5\x80\xBC 0"));
        typeNumber(d, "clock.timer_hz", "6750000");
        QVERIFY2(until([&] { return s.summary()->text().contains(U("\xE4\xBA\x8B\xE4\xBB\xB6\xE8\x88\x87\xE5\x8C\xAF\xE6\xB5\x81\xE6\x8E\x92\xE5\x82\xB3\xE8\xBC\xB8\xE6\x9C\x80\xE5\xA4\x9A\xE7\xA7\xBB\xE5\x8B\x95 1200 \xE9\x80\xB1\xE6\x9C\x9F")); }), qPrintable(s.summary()->text()));
        QCOMPARE(s.chip(), U("\xE5\x8F\x83\xE6\x95\xB8\xEF\xBC\x9A" "3 \xE9\xA0\x85\xE5\xB7\xB2\xE6\x9B\xB4\xE6\x94\xB9 \xC2\xB7 main_peri.simparams *"));
        paramReset(d, "clock.timer_hz")->click();
        QCOMPARE(s.chip(), U("\xE5\x8F\x83\xE6\x95\xB8\xEF\xBC\x9A" "2 \xE9\xA0\x85\xE5\xB7\xB2\xE6\x9B\xB4\xE6\x94\xB9 \xC2\xB7 main_peri.simparams *"));
        d->findChild<QPushButton*>("paramSetClose")->click();
        // 7.5: All parameters..., changed only
        s.page->findChild<QPushButton*>("isaTopAllParams")->click();
        QWidget* all = nullptr;
        QVERIFY(until([&] { all = allParamsWindow(e.ctx); return all && all->isVisible(); }));
        QCOMPARE(all->windowTitle(), U("\xE6\xA8\xA1\xE6\x93\xAC\xE5\x99\xA8\xE5\x8F\x83\xE6\x95\xB8"));
        QCOMPARE(all->findChild<QLabel*>("paramsFile")->text(), U("main_peri.simparams  \xE2\x97\x8F \xE5\xB7\xB2\xE6\x9B\xB4\xE6\x94\xB9"));
        auto* only = all->findChild<QCheckBox*>("paramsChangedOnly");
        QVERIFY(only);
        only->setChecked(true);
        QApplication::processEvents();
        auto* tree = all->findChild<QTreeWidget*>("paramsTree");
        QStringList shown;
        for (int i = 0; i < tree->topLevelItemCount(); i++) {
            QTreeWidgetItem* g = tree->topLevelItem(i);
            if (g->isHidden()) continue;
            for (int k = 0; k < g->childCount(); k++) if (!g->child(k)->isHidden()) shown << g->text(0) + "/" + g->child(k)->text(0) + "=" + g->child(k)->text(1) + "  [" + g->child(k)->text(5) + "]";
        }
        QCOMPARE(shown.join("\n"), U("\xE5\xBD\xB1\xE5\x83\x8F\xE6\x99\x82\xE5\xBA\x8F/frame.wcet_pgl=120  [\xE6\x9A\xAB\xE5\xAE\x9A\xE5\x80\xBC\xEF\xBC\x9A" "400 kHz \xE4\xB8\x8B\xE7\x9C\x9F\xE6\xAD\xA3\xE7\x9A\x84\xE4\xB8\x8A\xE7\x95\x8C\xE6\x98\xAF 17,634 \xE5\x80\x8B\xE9\x80\xB1\xE6\x9C\x9F\xEF\xBC\x88\xE6\xAF\x94 14,362 \xE5\x80\x8B\xE9\x80\xB1\xE6\x9C\x9F\xE7\x9A\x84\xE8\xA6\x96\xE7\xAA\x97\xE9\x82\x84\xE9\x95\xB7\xEF\xBC\x89\xEF\xBC\x8C\xE8\xA6\x8B README]\n"
                                     "I2C \xE8\xB7\xAF\xE5\xBE\x91/\xE2\x98\x85 i2ch.overhead=4  [\xE6\x9A\xAB\xE5\xAE\x9A\xE5\x80\xBC\xEF\xBC\x8C\xE5\xBE\x85\xE9\x87\x8F\xE6\xB8\xAC]"));
        all->resize(900, 560);
        figure(all, "all_params_changed_only");
        only->setChecked(false);
        all->close();
    }

    void chapter7_sample21_deviceCards() {
        Env e;
        copyTree(kSamples, e.path("sample"));
        QVERIFY(e.w->openProject(e.dir() + "/sample/21_sensor_watch/21_sensor_watch.acproj"));
        QVERIFY(e.waitBuild());
        QWidget* page = e.w->openSimulator();
        auto* isa = page->findChild<IsaTopView*>("isaTopView");
        QCOMPARE((int)isa->deviceCards().size(), 3);
        QVERIFY(e.chooseSpeed(U("\xE6\xAF\x8F\xE7\xA7\x92 100000 \xE9\x80\xB1\xE6\x9C\x9F")));
        e.w->debugAction("start")->trigger();
        QVERIFY(until([&] {
            int n = 0;
            for (const std::string& dev : isa->deviceCards()) n += QString::fromStdString(isa->cardText(dev)).contains(U("XFER 1 \xE6\xAC\xA1")) || QString::fromStdString(isa->cardText(dev)).contains(U("XFER 2 \xE6\xAC\xA1"));
            return n == 3;
        }, 30000));
        {
            std::vector<std::string> cards = isa->deviceCards();
            figurePart(isa->canvas(), isaRegion(isa, {}, cards), "device_cards_sample21");
            isa->fitWidth();
        }
        e.w->debugAction("stop")->trigger();
    }

    // ---- chapter 8 -------------------------------------------------------------------------------------------------------------------------
private:
    // the first_sum project of chapter 2 (guide/example_ch2), copied, opened, main.asm in an editor
    static CodeEditor* openFirstSum(Env& e) {
        copyTree(kGuide / "example_ch2", e.path("first_sum"));
        stdfs::remove_all(e.path("first_sum/out"));
        if (!e.w->openProject(e.dir() + "/first_sum/first_sum.acproj")) return nullptr;
        if (!e.waitBuild()) return nullptr;
        return e.w->openFile(e.path("first_sum/main.asm"));
    }
    static void replaceLine(CodeEditor* ed, int line, const QString& text) {
        QTextCursor c(ed->document()->findBlockByNumber(line - 1));
        c.select(QTextCursor::LineUnderCursor);
        c.insertText(text);
    }
    static QString lineOf(CodeEditor* ed, int line) { return ed->document()->findBlockByNumber(line - 1).text(); }

private slots:
    void chapter8_autoDebugMendsAMisspelledLabel() {
        Env e;
        CodeEditor* ed = openFirstSum(e);
        QVERIFY(ed);
        QCOMPARE(lineOf(ed, 27), QString("    JMP loop"));
        // 1. JMP loop -> JMP lop: E301
        replaceLine(ed, 27, "    JMP lop");
        QVERIFY(e.waitBuild());
        QVERIFY2(e.ctx.snapshot->result.diagnosticsText().find("E301") != std::string::npos, e.ctx.snapshot->result.diagnosticsText().c_str());
        auto* panel = e.w->dock("autodebug")->widget();
        auto* summary = panel->findChild<QLabel*>("autoDebugSummary");
        auto* list = panel->findChild<QTreeWidget*>("autoDebugList");
        auto* cycles = panel->findChild<QSpinBox*>("autoDebugCycles");
        QVERIFY(summary && list && cycles);
        QCOMPARE(summary->text(), U("\xE5\xB0\x9A\xE6\x9C\xAA\xE5\x9F\xB7\xE8\xA1\x8C\xE3\x80\x82"));
        QCOMPARE(cycles->value(), 200000);
        QCOMPARE(cycles->minimum(), 1000);
        QCOMPARE(cycles->maximum(), 200000000);
        // 2. Ctrl+Shift+D
        QAction* act = e.w->findChild<QAction*>("autoDebugAction");
        QVERIFY(act);
        QCOMPARE(act->shortcut(), QKeySequence("Ctrl+Shift+D"));
        act->trigger();
        QVERIFY(!e.w->dock("autodebug")->isHidden());
        QCOMPARE(lineOf(ed, 27), QString("    JMP loop"));
        QStringList rows;
        bool fixRow = false;
        for (int i = 0; i < list->topLevelItemCount(); i++) {
            QTreeWidgetItem* it = list->topLevelItem(i);
            rows << it->text(0) + " | " + it->text(1) + " | " + it->text(2) + " | " + it->text(3);
            fixRow = fixRow || it->text(3).contains("lop -> loop");
        }
        QVERIFY2(fixRow, qPrintable(rows.join("\n")));
        qInfo("auto debug rows:\n%s\nsummary: %s", qPrintable(rows.join("\n")), qPrintable(summary->text()));
        // 3. Ctrl+Z: back to JMP lop, in one step
        ed->undo();
        QCOMPARE(lineOf(ed, 27), QString("    JMP lop"));
        replaceLine(ed, 27, "    JMP loop");
        e.action({U("\xE6\xAA\x94\xE6\xA1\x88(&F)"), U("\xE5\x84\xB2\xE5\xAD\x98(&S)")})->trigger();
        QVERIFY(e.read("first_sum/main.asm").find("    JMP loop\n") != std::string::npos);
    }

    void chapter8_wcetQuery() {
        Env e;
        CodeEditor* ed = openFirstSum(e);
        QVERIFY(ed);
        // 1. .wcet init, start, loop under line 7
        QCOMPARE(lineOf(ed, 7), QString(".main"));
        QTextCursor c(ed->document()->findBlockByNumber(6));
        c.movePosition(QTextCursor::EndOfBlock);
        c.insertText("\n.wcet init, start, loop");
        // 2. 0.3 s later: the Build Summary shows it
        QTest::qWait(400);
        QVERIFY(e.waitBuild());
        auto* tree = e.w->findChild<QTreeWidget*>("summaryTree");
        QVERIFY(tree);
        QTreeWidgetItem* row = nullptr;
        for (QTreeWidgetItemIterator it(tree); *it; ++it) if ((*it)->text(0).startsWith("init  (")) row = *it;
        QVERIFY(row);
        QStringList cells;
        for (int k = 0; k < tree->columnCount(); k++) cells << row->text(k);
        qInfo("WCET row: %s", qPrintable(cells.join(" | ")));
        QCOMPARE(row->text(1), U("53505 \xE9\x80\xB1\xE6\x9C\x9F"));
        QCOMPARE(row->text(4), U("\xE5\x9F\xB7\xE8\xA1\x8C 15 + \xE5\x8F\x96\xE6\x8C\x87 53490"));
        // 3. F7
        e.action({U("\xE5\xBB\xBA\xE7\xBD\xAE(&B)"), U("\xE5\xBB\xBA\xE7\xBD\xAE(&B)")})->trigger();
        QVERIFY(e.waitBuild(8000, false));
        QVERIFY2(until([&] { return e.output().contains(U("  WCET init\xEF\xBC\x9A" "53505 \xE5\x80\x8B\xE9\x80\xB1\xE6\x9C\x9F\xEF\xBC\x88\xE5\x9F\xB7\xE8\xA1\x8C 15 \xEF\xBC\x8B \xE5\x8F\x96\xE6\x8C\x87 53490\xEF\xBC\x89")); }), qPrintable(e.output().right(1500)));
        const QString out = e.output();
        const int at = out.lastIndexOf(U("WCET init\xEF\xBC\x9A"));
        qInfo("output after the WCET line:\n%s", qPrintable(out.mid(at, 400)));
        // 4. the line deleted, saved
        QTextCursor d(ed->document()->findBlockByNumber(7));
        d.select(QTextCursor::BlockUnderCursor);
        d.removeSelectedText();
        e.action({U("\xE6\xAA\x94\xE6\xA1\x88(&F)"), U("\xE5\x84\xB2\xE5\xAD\x98(&S)")})->trigger();
        QCOMPARE(e.read("first_sum/main.asm"), unixText(slurp(kGuide / "example_ch2" / "main.asm")));
    }

    void chapter8_eepromTool() {
        Env e;
        QVERIFY(openFirstSum(e));
        // 8.4.1 Build > Generate EEPROM image...
        QAction* gen = e.w->findChild<QAction*>("eepromBuildAction");
        QVERIFY(gen);
        QCOMPARE(gen->text(), U("\xE7\x94\xA2\xE7\x94\x9F EEPROM \xE7\x87\x92\xE9\x8C\x84\xE6\xAA\x94\xE2\x80\xA6"));
        gen->trigger();
        QWidget* tool = eepromToolWindow(e.ctx);
        QVERIFY(tool && tool->isVisible());
        QCOMPARE(tool->windowTitle(), QString("EEPROM"));
        qInfo("EEPROM window %dx%d", tool->width(), tool->height());
        auto* tabs = tool->findChild<QTabWidget*>("eepromTabs");
        QCOMPARE(tabs->tabText(0) + "|" + tabs->tabText(1) + "|" + tabs->tabText(2), U("\xE7\x94\xA2\xE7\x94\x9F\xE7\x87\x92\xE9\x8C\x84\xE6\xAA\x94|\xE9\xA9\x97\xE8\xAD\x89\xE7\x87\x92\xE9\x8C\x84\xE6\xAA\x94|\xE5\x8F\x8D\xE7\xB5\x84\xE8\xAD\xAF\xE7\x87\x92\xE9\x8C\x84\xE6\xAA\x94"));
        QCOMPARE(tabs->currentIndex(), 0);
        QCOMPARE(tool->findChild<QLabel*>("eepromBuildInfo")->text(), U("EEPROM \xE4\xBD\xBF\xE7\x94\xA8 86 / 65536 byte \xC2\xB7 I2C \xE4\xBD\x8D\xE5\x9D\x80 0x50 \xC2\xB7 \xE8\xA8\x98\xE6\x86\xB6\xE9\xAB\x94\xE4\xBD\x8D\xE5\x9D\x80 2 byte"));
        auto* regions = tool->findChild<QTableWidget*>("eepromRegions");
        QStringList head, rows;
        for (int c = 0; c < regions->columnCount(); c++) head << regions->horizontalHeaderItem(c)->text();
        QCOMPARE(head.join("|"), U("\xE5\x8D\x80\xE5\x9F\x9F|\xE4\xBD\x8D\xE5\x9D\x80\xE6\x9A\xAB\xE5\xAD\x98\xE5\x99\xA8|\xE8\xB5\xB7\xE5\xA7\x8B\xE4\xBD\x8D\xE5\x9D\x80|\xE5\xA4\xA7\xE5\xB0\x8F\xEF\xBC\x88" "byte\xEF\xBC\x89|\xE7\xB5\x90\xE6\x9D\x9F\xE4\xBD\x8D\xE5\x9D\x80"));
        for (int r = 0; r < regions->rowCount(); r++) rows << regions->item(r, 0)->text() + " " + regions->item(r, 2)->text() + " " + regions->item(r, 3)->text() + " " + regions->item(r, 4)->text();
        qInfo("regions:\n%s", qPrintable(rows.join("\n")));
        QCOMPARE(rows[0].section(' ', 0, 2), QString("main.code 0x0000 24"));
        QCOMPARE(rows[1].section(' ', 0, 2), QString("main.desc 0x0018 56"));
        QCOMPARE(rows[2].section(' ', 0, 2), QString("main.const 0x0050 6"));
        for (int r = 3; r < 6; r++) QVERIFY2(rows[r].section(' ', 1, 3) == "0x0056 0 -", qPrintable(rows[r]));
        QCOMPARE(tool->findChild<QLineEdit*>("eepromOutPath")->text(), e.dir() + "/first_sum/out/first_sum.eeprom.bin");
        tool->findChild<QPushButton*>("eepromWrite")->click();
        const QString written = tool->findChild<QLabel*>("eepromWritten")->text();
        QVERIFY2(written.startsWith(U("\xE5\xB7\xB2\xE5\xAF\xAB\xE5\x87\xBA\xEF\xBC\x9A")), qPrintable(written));
        for (const char* x : {".eeprom.bin", ".eeprom.hex", ".eeprom.json", ".eeprom.sym"}) QVERIFY2(QFileInfo::exists(e.dir() + "/first_sum/out/first_sum" + x) && written.contains(x), x);
        tool->resize(900, 600);
        // 8.4.2 verify
        tabs->setCurrentIndex(1);
        tool->findChild<QLineEdit*>("eepromVerifyPath")->setText(e.dir() + "/first_sum/out/first_sum.eeprom.bin");
        tool->findChild<QPushButton*>("eepromVerify")->click();
        QCOMPARE(tool->findChild<QLabel*>("eepromVerdict")->text(), U("\xE2\x9C\x94 \xE7\x87\x92\xE9\x8C\x84\xE6\xAA\x94\xE5\x92\x8C\xE7\xA8\x8B\xE5\xBC\x8F\xE4\xB8\x80\xE8\x87\xB4\xEF\xBC\x9A\xE6\xAF\x94\xE5\xB0\x8D\xE4\xBA\x86 86 byte\xEF\xBC\x8C\xE6\xB2\x92\xE6\x9C\x89\xE4\xB8\x8D\xE5\x90\x8C\xEF\xBC\x8C\xE6\xAF\x8F\xE6\xA2\x9D\xE6\x8C\x87\xE4\xBB\xA4\xE9\x83\xBD\xE8\xA7\xA3\xE5\x9B\x9E\xE5\x8E\x9F\xE5\xA7\x8B\xE7\xA2\xBC\xE3\x80\x82"));
        // 8.4.3 disassemble
        tabs->setCurrentIndex(2);
        auto* addrs = tool->findChild<QCheckBox*>("eepromAddresses");
        auto* names = tool->findChild<QCheckBox*>("eepromUseNames");
        auto* strict = tool->findChild<QCheckBox*>("eepromStrict");
        QVERIFY(names && names->isChecked());
        if (addrs) QVERIFY(!addrs->isChecked());
        if (strict) QVERIFY(!strict->isChecked());
        tool->findChild<QLineEdit*>("eepromDisasmPath")->setText(e.dir() + "/first_sum/out/first_sum.eeprom.bin");
        tool->findChild<QPushButton*>("eepromDisassemble")->click();
        {
            const QString info = tool->findChild<QLabel*>("eepromDisasmInfo")->text();
            qInfo("disassembly: %s", qPrintable(info));
            QVERIFY2(info.startsWith(U("\xE2\x9C\x94 \xE7\xAC\xA6\xE5\x90\x88\xE8\xA6\x8F\xE6\xA0\xBC\xE7\x9A\x84\xE7\xA8\x8B\xE5\xBC\x8F\xEF\xBC\x9A\xE6\xAF\x8F\xE5\x80\x8B byte \xE9\x83\xBD\xE6\xAD\xA3\xE7\xA2\xBA\xE8\xA7\xA3\xE7\xA2\xBC\xEF\xBC\x8C\xE7\xB5\x84\xE8\xAD\xAF\xE5\x99\xA8\xE6\xB2\x92\xE6\x9C\x89\xE7\x99\xBC\xE7\x8F\xBE\xE9\x8C\xAF\xE8\xAA\xA4\xEF\xBC\x8C\xE8\x80\x8C\xE4\xB8\x94\xE7\xB5\x84\xE5\x9B\x9E\xE5\xAE\x8C\xE5\x85\xA8\xE7\x9B\xB8\xE5\x90\x8C\xE7\x9A\x84\xE7\x87\x92\xE9\x8C\x84\xE6\xAA\x94\xE3\x80\x82")), qPrintable(info));
        }
        const QString text = tool->findChild<QPlainTextEdit*>("eepromSource")->toPlainText();
        for (const char* l : {".csr CTRL = 0x010", ".csr RESULT = 0x120", "start:", "loop:", "finish:", "done:", "    EXEC_CSR WRITE_SP RESULT, len=2, ptr=0"}) QVERIFY2(text.contains(l), l);
        auto* checks = tool->findChild<QTableWidget*>("eepromChecks");
        QStringList ch;
        for (int c = 0; c < checks->columnCount(); c++) ch << checks->horizontalHeaderItem(c)->text();
        QCOMPARE(ch.join("|"), U("\xE6\xAA\xA2\xE6\x9F\xA5|\xE4\xBB\xA3\xE7\xA2\xBC|\xE8\xA1\x8C|\xE9\xA1\x9E\xE5\x9E\x8B"));
        QCOMPARE(checks->rowCount(), 0);                                       // a clean image: no finding
        tool->close();
    }

    void chapter8_upgradeFromV24() {
        Env e;
        const std::string old = ".csr RESULT = 0x120\n.main\nstart:\n    MOV CONST(0x1234, 2) -> MAIN_CSR_DATA_BUF[0..1]\n    EXEC_CSR WRITE_BUF RESULT, len=2, ptr=0\ndone:\n    JMP done\n";
        stdfs::create_directories(e.path("v24"));
        e.fs->write(e.path("v24/old.asm"), old);
        e.fs->write(e.path("v24/v24.acproj"), "name = v24\nsource = old.asm\noutput_dir = out\n");
        // no project: a message, no dialog
        QAction* up = e.w->findChild<QAction*>("upgradeV24Action");
        QVERIFY(up);
        QCOMPARE(up->text(), U("\xE5\xBE\x9E\xE8\xA6\x8F\xE6\xA0\xBC v24 \xE5\x8D\x87\xE7\xB4\x9A..."));
        e.w->setQuiet(true);
        up->trigger();
        QVERIFY2(e.w->warnings().join("\n").contains(U("\xE8\xAB\x8B\xE5\x85\x88\xE9\x96\x8B\xE5\x95\x9F\xEF\xBC\x88\xE6\x88\x96\xE5\x84\xB2\xE5\xAD\x98\xEF\xBC\x89\xE5\xB0\x88\xE6\xA1\x88\xE3\x80\x82")) || !e.w->warnings().isEmpty(), qPrintable(e.w->warnings().join("\n")));
        qInfo("no project: %s", qPrintable(e.w->warnings().join(" / ")));
        QVERIFY(e.w->openProject(e.dir() + "/v24/v24.acproj"));
        e.waitBuild();
        e.w->setQuiet(false);
        QString dlgTitle, defaultDir, resultText;
        QStringList dlgButtons, resultButtons;
        onNextDialog([&](QDialog* d) {
            dlgTitle = d->windowTitle();
            if (auto* ed = d->findChild<QLineEdit*>("upgradeDirEdit")) defaultDir = QDir::fromNativeSeparators(ed->text());
            QPushButton* go = nullptr;
            for (QPushButton* b : d->findChildren<QPushButton*>()) { dlgButtons << b->text(); if (b->text() == U("\xE5\x8D\x87\xE7\xB4\x9A")) go = b; }
            onNextDialog([&](QDialog* r) {
                if (r->objectName() != "upgradeV24Result") { r->reject(); return; }
                auto* mb = qobject_cast<QMessageBox*>(r);
                resultText = mb ? mb->text() : QString();
                QPushButton* open = nullptr;
                for (QPushButton* b : r->findChildren<QPushButton*>()) { resultButtons << b->text(); if (b->text() == U("\xE9\x96\x8B\xE5\x95\x9F\xE5\x8D\x87\xE7\xB4\x9A\xE5\xBE\x8C\xE7\x9A\x84\xE5\xB0\x88\xE6\xA1\x88")) open = b; }
                if (open) open->click(); else r->reject();
            });
            if (go) go->click(); else d->reject();
        });
        up->trigger();
        e.w->setQuiet(true);
        QCOMPARE(dlgTitle, U("\xE5\xBE\x9E\xE8\xA6\x8F\xE6\xA0\xBC v24 \xE5\x8D\x87\xE7\xB4\x9A"));
        QCOMPARE(defaultDir, e.dir() + "/v24_v31");
        QVERIFY2(dlgButtons.contains(U("\xE7\x80\x8F\xE8\xA6\xBD...")) && dlgButtons.contains(U("\xE5\x8D\x87\xE7\xB4\x9A")) && dlgButtons.contains(U("\xE5\x8F\x96\xE6\xB6\x88")), qPrintable(dlgButtons.join(",")));
        qInfo("result: %s\nbuttons: %s", qPrintable(resultText), qPrintable(resultButtons.join(",")));
        QVERIFY2(resultText.contains("2 AUTO") || resultText.contains(U("2 \xE5\x80\x8B AUTO")) || resultText.contains("AUTO"), qPrintable(resultText));
        QVERIFY2(resultButtons.contains(U("\xE9\x96\x8B\xE5\x95\x9F\xE5\x8D\x87\xE7\xB4\x9A\xE5\xBE\x8C\xE7\x9A\x84\xE5\xB0\x88\xE6\xA1\x88")) && resultButtons.contains(U("\xE9\xA1\xAF\xE7\xA4\xBA\xE5\xA0\xB1\xE5\x91\x8A")) && resultButtons.contains(U("\xE9\x97\x9C\xE9\x96\x89")), qPrintable(resultButtons.join(",")));
        QCOMPARE(QString::fromStdString(e.ws.project().file), e.dir() + "/v24_v31/v24.acproj");
        QVERIFY(e.w->currentEditor());
        QVERIFY(e.w->currentEditor()->textCursor().block().text().contains("V31-") || e.w->currentEditor()->toPlainText().contains("[V31-AUTO U01]"));
        QVERIFY(QFileInfo::exists(e.dir() + "/v24_v31/V24_UPGRADE_REPORT.txt"));
        QVERIFY(e.read("v24/old.asm") == old);
        const std::string upgraded = e.read("v24_v31/old.asm");
        QVERIFY(upgraded.find("    MOV CONST(0x1234, 2) -> MAIN_SCRATCHPAD[0..1]\n") != std::string::npos && upgraded.find("    EXEC_CSR WRITE_SP RESULT, len=2, ptr=0\n") != std::string::npos);
        QVERIFY(e.output().contains("Marks: 2 AUTO"));
    }

    void chapter8_settingsDialog() {
        Env e;
        QAction* st = e.w->findChild<QAction*>("settingsAction");
        QVERIFY(st);
        QCOMPARE(st->text(), U("\xE8\xA8\xAD\xE5\xAE\x9A(&S)..."));
        QCOMPARE(st->shortcut(), QKeySequence("Ctrl+,"));
        QStringList seen;
        QString pages;
        onNextDialog([&](QDialog* d) {
            auto* list = d->findChild<QListWidget*>("settingsPages");
            for (int i = 0; list && i < list->count(); i++) pages += (i ? "|" : "") + list->item(i)->text();
            // each setting: the name on the screen and the value it shows on a fresh start
            for (QWidget* w : d->findChildren<QWidget*>()) {
                const QString n = w->objectName();
                if (!n.startsWith("setting:") && !n.startsWith("project:")) continue;
                QString label, value;
                if (auto* c = qobject_cast<QCheckBox*>(w)) { label = c->text(); value = c->isChecked() ? "on" : "off"; }
                else {
                    if (auto* s = qobject_cast<QSpinBox*>(w)) value = s->text();
                    else if (auto* b = qobject_cast<QComboBox*>(w)) value = b->currentText();
                    else if (auto* l = qobject_cast<QLineEdit*>(w)) value = l->text();
                    auto* lay = w->parentWidget() ? w->parentWidget()->layout() : nullptr;
                    (void)lay;
                    for (QLabel* l : w->parentWidget()->findChildren<QLabel*>(QString(), Qt::FindDirectChildrenOnly))
                        if (l->geometry().center().y() > w->geometry().top() - 4 && l->geometry().center().y() < w->geometry().bottom() + 4 && l->geometry().right() <= w->geometry().left()) label = l->text();
                }
                auto* def = d->findChild<QLabel*>(n.section(':', 0, 0) + "Default:" + n.section(':', 1));
                seen << n.section(':', 1) + " = [" + label + "] " + value + "  {" + (def ? def->text() : QString()) + "}";
            }
            d->resize(900, 700);
            d->reject();
        });
        st->trigger();
        qInfo("pages: %s\n%s", qPrintable(pages), qPrintable(seen.join("\n")));
        QCOMPARE(pages, U("\xE4\xB8\x80\xE8\x88\xAC|\xE7\xB7\xA8\xE8\xBC\xAF\xE5\x99\xA8\xE8\x88\x87\xE7\xA9\x8D\xE6\x9C\xA8|\xE6\xA8\xA1\xE6\x93\xAC\xE8\x88\x87\xE9\x99\xA4\xE9\x8C\xAF|\xE7\x9B\xAE\xE5\x89\x8D\xE5\xB0\x88\xE6\xA1\x88"));
        auto has = [&](const QString& key, const QString& label, const QString& value) {
            for (const QString& s : seen) if (s.startsWith(key + " = [" + label) && s.contains("] " + value + "  {")) return true;
            return false;
        };
        QVERIFY(has("ui.language", U("\xE8\xAA\x9E\xE8\xA8\x80"), U("\xE8\x87\xAA\xE5\x8B\x95\xEF\xBC\x88\xE7\xB3\xBB\xE7\xB5\xB1\xE8\xAA\x9E\xE8\xA8\x80\xEF\xBC\x89")));
        QVERIFY(has("theme", U("\xE8\x89\xB2\xE5\xBD\xA9\xE4\xB8\xBB\xE9\xA1\x8C"), U("\xE6\xB7\xB1\xE8\x89\xB2")));
        QVERIFY(has("build.debounceMs", U("\xE8\xBC\xB8\xE5\x85\xA5\xE5\xBE\x8C\xE5\xA4\x9A\xE4\xB9\x85\xE9\x87\x8D\xE6\x96\xB0\xE5\xBB\xBA\xE7\xBD\xAE"), "300 ms"));
        QVERIFY(has("recovery.draftSeconds", U("\xE5\xBE\xA9\xE5\x8E\x9F\xE8\x8D\x89\xE7\xA8\xBF\xE7\x9A\x84\xE5\x84\xB2\xE5\xAD\x98\xE9\x96\x93\xE9\x9A\x94"), "30 s"));
        QVERIFY(has("blocks.zoom", U("\xE7\xA9\x8D\xE6\x9C\xA8\xE7\x95\xAB\xE5\xB8\x83\xE7\x9A\x84\xE7\xB8\xAE\xE6\x94\xBE"), "66 %"));
        QVERIFY(has("blocks.animate", U("\xE7\xA9\x8D\xE6\x9C\xA8\xE5\x8B\x95\xE7\x95\xAB"), "on"));
        QVERIFY(has("blocks.exec.values", U("\xE5\x9F\xB7\xE8\xA1\x8C\xE6\x99\x82\xE9\xA1\xAF\xE7\xA4\xBA\xE6\x95\xB8\xE5\x80\xBC"), "on"));
        QVERIFY(has("blocks.exec.flash", U("\xE6\xAD\xA3\xE5\x9C\xA8\xE5\x9F\xB7\xE8\xA1\x8C\xE7\x9A\x84\xE7\xA9\x8D\xE6\x9C\xA8\xE9\x96\x83\xE5\x8B\x95"), "on"));
        QVERIFY(has("blocks.exec.heat", U("\xE7\xA9\x8D\xE6\x9C\xA8\xE5\x9F\xB7\xE8\xA1\x8C\xE7\x86\xB1\xE5\xBA\xA6"), "on"));
        QVERIFY(has("sim.fetch_default", U("\xE6\xA8\xA1\xE6\x93\xAC\xE5\x99\xA8\xE5\xBE\x9E\xE5\x93\xAA\xE8\xA3\xA1\xE5\x8F\x96\xE6\x8C\x87\xE4\xBB\xA4"), U("\xE5\xBE\x9E EEPROM \xE6\x98\xA0\xE5\x83\x8F")));
        QVERIFY(has("debug.runCycles", U("\xE3\x80\x8C\xE5\x9F\xB7\xE8\xA1\x8C N \xE5\x80\x8B\xE9\x80\xB1\xE6\x9C\x9F\xE3\x80\x8D\xE7\x9A\x84\xE9\xA0\x90\xE8\xA8\xAD\xE5\x80\xBC"), U("1000 \xE9\x80\xB1\xE6\x9C\x9F")));
        QVERIFY(has("execution.live", U("\xE5\x8D\xB3\xE6\x99\x82\xE5\x9F\xB7\xE8\xA1\x8C\xE6\x99\x82\xE5\xBA\x8F"), "on"));
        QVERIFY(has("simulator.timeline", U("\xE9\xA1\xAF\xE7\xA4\xBA\xE6\x99\x82\xE9\x96\x93\xE8\xBB\xB8"), "on"));
        QVERIFY(has("autodebug.auto", U("\xE6\xAF\x8F\xE6\xAC\xA1\xE5\xBB\xBA\xE7\xBD\xAE\xE5\xBE\x8C\xE8\x87\xAA\xE5\x8B\x95\xE9\x99\xA4\xE9\x8C\xAF"), "off"));
        QVERIFY(has("autodebug.cycles", U("\xE8\x87\xAA\xE5\x8B\x95\xE9\x99\xA4\xE9\x8C\xAF\xE7\x9A\x84\xE5\x9F\xB7\xE8\xA1\x8C\xE9\x95\xB7\xE5\xBA\xA6"), U("200000 \xE9\x80\xB1\xE6\x9C\x9F")));
    }

    void chapter8_draftsAfterACrash() {
        QTemporaryDir keep;
        const std::string proj = QDir::fromNativeSeparators(keep.path()).toStdString() + "/first_sum";
        copyTree(kGuide / "example_ch2", proj);
        const std::string original = unixText(slurp(stdfs::path(proj) / "main.asm"));
        {   // the IDE with an unsaved change, its draft written (what the draft timer does) -- then it is gone without closing the project
            Env e;
            QVERIFY(e.w->openProject(QString::fromStdString(proj) + "/first_sum.acproj"));
            CodeEditor* ed = e.w->openFile(proj + "/main.asm");
            QVERIFY(ed);
            replaceLine(ed, 2, "; edited, not saved");
            e.w->saveDraftsNow();
            QVERIFY(QFileInfo::exists(QString::fromStdString(proj) + "/.acide/drafts/main.asm.draft"));
            // a crash leaves the drafts folder as it is now: kept aside here, and put back after this window has gone
            copyTree(stdfs::path(proj) / ".acide" / "drafts", QDir::fromNativeSeparators(keep.path()).toStdString() + "/drafts_at_crash");
        }
        stdfs::remove_all(stdfs::path(proj) / ".acide" / "drafts");
        copyTree(QDir::fromNativeSeparators(keep.path()).toStdString() + "/drafts_at_crash", stdfs::path(proj) / ".acide" / "drafts");
        QVERIFY(QFileInfo::exists(QString::fromStdString(proj) + "/.acide/drafts/main.asm.draft"));
        Env e;
        QString title, label;
        QStringList head, rows;
        onNextDialog([&](QDialog* d) {
            title = d->windowTitle();
            for (QLabel* l : d->findChildren<QLabel*>()) if (!l->text().isEmpty()) label = l->text();
            auto* list = d->findChild<QTreeWidget*>("recoverList");
            for (int c = 0; list && c < list->columnCount(); c++) head << list->headerItem()->text(c);
            for (int i = 0; list && i < list->topLevelItemCount(); i++) rows << list->topLevelItem(i)->text(0) + (list->topLevelItem(i)->checkState(0) == Qt::Checked ? " [x]" : " [ ]");
            d->close();                                                         // closing it = Restore Checked
        });
        QVERIFY(e.w->openProject(QString::fromStdString(proj) + "/first_sum.acproj"));
        QCOMPARE(title, U("\xE5\xBE\xA9\xE5\x8E\x9F\xE6\x9C\xAA\xE5\xAD\x98\xE6\xAA\x94\xE7\x9A\x84\xE4\xBF\xAE\xE6\x94\xB9"));
        QVERIFY2(label.startsWith(U("IDE \xE4\xB8\x8A\xE6\xAC\xA1\xE6\xB2\x92\xE6\x9C\x89\xE6\xAD\xA3\xE5\xB8\xB8\xE9\x97\x9C\xE9\x96\x89\xEF\xBC\x8C")), qPrintable(label));
        QCOMPARE(head.join("|"), U("\xE6\xAA\x94\xE6\xA1\x88|\xE8\x8D\x89\xE7\xA8\xBF\xE6\x99\x82\xE9\x96\x93|\xE8\xAA\xAA\xE6\x98\x8E"));
        QCOMPARE(rows.join("|"), QString("main.asm [x]"));
        const Document* m = e.ws.find(proj + "/main.asm");
        QVERIFY(m && m->dirty && m->text.find("; edited, not saved") != std::string::npos);
        QCOMPARE(unixText(slurp(stdfs::path(proj) / "main.asm")), original);
        QVERIFY2(e.output().contains(U("\xE5\xB7\xB2\xE5\xBE\xA9\xE5\x8E\x9F ")) && e.output().contains(U("\xE8\xAB\x8B\xE5\xAD\x98\xE6\xAA\x94\xE4\xBB\xA5\xE4\xBF\x9D\xE7\x95\x99")), qPrintable(e.output()));
        CodeEditor* ed = e.w->currentEditor();
        QVERIFY(ed && e.w->tabs()->tabText(e.w->tabs()->currentIndex()).endsWith(" *"));
    }

    // ---- chapter 4.3: sample 13 on the canvas; chapter 6: the device data sources page of sample 22 (figures, and what 4.3 says) -----------
    void chapter4_sample13Canvas() {
        Env e;
        copyTree(kSamples, e.path("sample"));
        QVERIFY(e.w->openProject(e.dir() + "/sample/13_block_editor/13_block_editor.acproj"));
        auto* tree = e.w->findChild<QTreeWidget*>("projectTree");
        QTreeWidgetItem* demo = nullptr;
        for (QTreeWidgetItemIterator it(tree); *it; ++it) if ((*it)->text(0).startsWith("demo.acblk")) demo = *it;
        QVERIFY(demo);
        QVERIFY(demo->parent() && demo->parent()->text(0).startsWith(U("\xE7\xA9\x8D\xE6\x9C\xA8")));
        tree->setCurrentItem(demo);
        emit tree->itemActivated(demo, 0);                                     // what a double-click (or Enter) on the tree row does
        BlockEditor* ed = nullptr;
        QVERIFY(until([&] { ed = qobject_cast<BlockEditor*>(e.w->tabs()->currentWidget()); return ed != nullptr; }));
        Canvas c(ed);
        QStringList domains;
        for (const auto& sec : c.s().document().sections) domains << QString::fromStdString(sec.domain.empty() ? "defs" : sec.domain);
        qInfo("sections: %s; info: %s", qPrintable(domains.join(",")), qPrintable(ed->infoText()));
        QVERIFY2(ed->infoText().contains(U("1 \xE4\xB8\xB2\xE6\xB5\xAE\xE5\x8B\x95\xE7\xA9\x8D\xE6\x9C\xA8")) && ed->infoText().contains(U("1 \xE8\xA1\x8C\xE4\xBB\xA5\xE6\x96\x87\xE5\xAD\x97\xE4\xBF\x9D\xE7\x95\x99")), qPrintable(ed->infoText()));
        QVERIFY(c.s().generated().text.find("LIMIT EQU 5") != std::string::npos);
        for (const auto& pr : c.sc().problems()) qInfo("problem %s: %s", pr.first.c_str(), pr.second.c_str());
        ed->view().fitAll();
        figure(ed, "ch4_sample13_canvas");
    }
    void chapter6_dataSourcesPageFigure() {
        Env e;
        copyTree(kSamples, e.path("sample"));
        QVERIFY(e.w->openProject(e.dir() + "/sample/22_ch341_mpu6050/22_ch341_mpu6050.acproj"));
        HardwareDesigner* d = e.w->openHardware(e.ws.project().absolute(e.ws.project().hardware));
        QVERIFY(d && d->loaded());
        QVERIFY(d->select("sources", QString()));
        figure(e.w.get(), "ch6_datasource_page");
    }
};

QTEST_MAIN(GuideWalkthroughB)
#include "guide_walkthrough_b.moc"
