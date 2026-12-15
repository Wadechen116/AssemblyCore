// guide_walkthrough_a: replays the IDE steps of the user manual (guide/chapters 00_install.md, 01_tour.md, 02_first_project.md,
// 03_full_project.md) offscreen, in the manual's order, on the real MainWindow (through AppShell, as main.cpp builds it), and checks after
// every step what the manual says the reader sees. Run with QT_QPA_PLATFORM=offscreen.
//
//   ACIDE_GUIDE_FIGURES=<folder>   also saves the screenshots the four chapters reference (figures/NAME.png) into <folder>
//   ACIDE_GUIDE_KEEP=1              keeps the temporary folder (projects, settings.ini) and prints where it is
//
// The source is ASCII only: the Chinese texts of the manual are \u escapes (see Z() below). A comment "(manual X.Y.Z)" names the step checked.
// Where the test has to take another road than the reader (a native file dialog, a mouse drag), the comment says "EQUIVALENT:".
#include <QtTest>

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QDialog>
#include <QDialogButtonBox>
#include <QClipboard>
#include <QDir>
#include <QFormLayout>
#include <QScrollArea>
#include <QToolButton>
#include <QElapsedTimer>
#include <QPainter>
#include <QPointer>
#include <QDirIterator>
#include <QDockWidget>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QToolBar>
#include <QToolTip>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QWizard>

#include <functional>
#include <memory>

#include "app_shell.h"
#include "code_editor.h"
#include "eeprom_tool.h"
#include "hardware_designer.h"
#include "i18n.h"
#include "isa_top_view.h"
#include "main_window.h"
#include "new_project_wizard.h"
#include "panel_registry.h"
#include "qt_dispatcher.h"
#include "settings_catalog.h"
#include "text_util.h"

using namespace acide;

#define Z(s) QStringLiteral(s)

namespace {

QString rd(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return QString("<cannot read %1>").arg(path);
    return QString::fromUtf8(f.readAll());
}
QString noAmp(QString t) {
    const int tab = t.indexOf('\t');
    if (tab >= 0) t = t.left(tab);
    t.remove('&');
    t.replace(QChar(0x2026), "...");      // the menus write the ellipsis as one character or as three dots: compared alike
    return t;
}

}  // namespace

class GuideA : public QObject {
    Q_OBJECT

    // ---- the application, built the way main.cpp builds it --------------------------------------------------------------------------
    std::unique_ptr<QTemporaryDir> tmp_;
    QString root_;                  // the temporary folder: settings.ini, acwork/ (chapter 2), work/ (chapter 3)
    QString settingsPath_;
    std::shared_ptr<RealFileSystem> fs_;
    std::unique_ptr<Settings> settings_;
    std::shared_ptr<QtDispatcher> disp_;
    std::shared_ptr<const asmcore::lang::Language> lang_;
    std::unique_ptr<Workspace> ws_;
    std::unique_ptr<BuildService> build_;
    std::unique_ptr<SimSession> sim_;
    std::unique_ptr<Debugger> dbg_;
    std::unique_ptr<AppContext> ctx_;
    AppContext* ctxPtr_ = nullptr;
    std::unique_ptr<PanelRegistry> panels_;
    std::unique_ptr<AppShell> shell_;
    int stops_ = 0;
    std::unique_ptr<ConnectionBag> conns_;
    QStringList soft_;              // the differences found in a step (all are listed, then the step fails)
    QString figDir_;
    QString guide_;

    // Starts the IDE: the services, the settings from settings.ini (when there is one), the shell; the Welcome page when there is no project
    // and welcome.show is on -- exactly what main.cpp does.
    void launch() {
        quit();                                                  // a step that failed before its own quit
        fs_ = std::make_shared<RealFileSystem>();
        settings_ = std::make_unique<Settings>();
        settings_->load(*fs_, toStd(settingsPath_));
        disp_ = std::make_shared<QtDispatcher>();
        lang_ = std::make_shared<const asmcore::lang::Language>(asmcore::lang::Language::defaults());
        ws_ = std::make_unique<Workspace>(fs_);
        build_ = std::make_unique<BuildService>(disp_, lang_);
        sim_ = std::make_unique<SimSession>(disp_);
        ctxPtr_ = nullptr;
        dbg_ = std::make_unique<Debugger>(*sim_, *ws_, settings_.get(), [this]() -> SnapshotPtr { return ctxPtr_ ? ctxPtr_->snapshot : nullptr; });
        ctx_ = std::make_unique<AppContext>(*ws_, *build_, *settings_, *dbg_, lang_);
        ctxPtr_ = ctx_.get();
        panels_ = std::make_unique<PanelRegistry>();
        registerBuiltinPanels(*panels_);
        installLanguage(resolveLanguage(settingValue(*settings_, "ui.language")));
        shell_ = std::make_unique<AppShell>(*ctx_, *panels_);
        shell_->show();
        if (W() && !ws_->hasProject() && settingBool(*settings_, "welcome.show")) W()->showWelcomePage();
        stops_ = 0;
        conns_ = std::make_unique<ConnectionBag>();
        conns_->add(dbg_->stopped, [this](const SimUpdate&, const DebugLocation&) { stops_++; });
        QTest::qWait(50);
    }
    // Ends the IDE the way the user does (the window is closed: session, breakpoints, layout saved) and writes settings.ini as main.cpp does.
    void quit() {
        if (!shell_) return;
        if (W()) W()->close();
        shell_.reset();
        settings_->save(*fs_, toStd(settingsPath_));
        conns_.reset();
        ctxPtr_ = nullptr;
        ctx_.reset();
        dbg_.reset();
        sim_.reset();
        build_.reset();
        ws_.reset();
        panels_.reset();
        settings_.reset();
        QTest::qWait(20);
    }
    MainWindow* W() const { return shell_ ? shell_->window() : nullptr; }

    // ---- small tools ------------------------------------------------------------------------------------------------------------------
    void check(const QString& what, const QString& a, const QString& e) {
        if (a != e) soft_ << QString("%1\n      actual:   [%2]\n      expected: [%3]").arg(what, a, e);
    }
    void check(const QString& what, long long a, long long e) { check(what, QString::number(a), QString::number(e)); }
    void checkTrue(const QString& what, bool ok, const QString& detail = QString()) {
        if (!ok) soft_ << what + (detail.isEmpty() ? QString() : "\n      " + detail);
    }
    bool flushSoft() {
        if (soft_.isEmpty()) return true;
        const QString all = soft_.join("\n  - ");
        soft_.clear();
        qWarning().noquote() << "  - " + all;
        return false;
    }
#define STEP_DONE() QVERIFY2(flushSoft(), "the step differs from the manual (listed above)")

    bool until(const std::function<bool()>& c, int ms = 8000) {
        for (int i = 0; i < ms / 10 && !c(); i++) QTest::qWait(10);
        return c();
    }
    bool waitBuild() {
        W()->flushBuildTimer();
        return until([&] { return ctx_->snapshot && !build_->busy() && ctx_->snapshot->revision == ws_->revision(); }, 20000);
    }
    bool waitStops(int n, int ms = 60000) { return until([&] { return stops_ >= n && !dbg_->running(); }, ms); }
    // The modal dialog the next action opens is handled by `fn` (called from inside its event loop).
    // Type `path` into a file dialog and press Save / Open; again while the dialog is still loading its folder and does not take it yet.
    static void acceptFile(QFileDialog* d, const QString& path) {
        // The Qt dialog loads its folder in the background; once loaded, a row it selected in its file list wins over the typed name
        // (a folder there makes Open just enter that folder). So: the folder, no row selected, the name typed, Open / Save.
        const QFileInfo fi(path);
        for (int i = 0; i < 40 && d->isVisible(); i++) {
            if (QDir(d->directory().absolutePath()) != QDir(fi.absolutePath())) d->setDirectory(fi.absolutePath());
            for (QAbstractItemView* v : d->findChildren<QAbstractItemView*>())
                if (v->selectionModel()) v->selectionModel()->clear();
            if (auto* le = d->findChild<QLineEdit*>("fileNameEdit")) le->setText(fi.fileName());
            else d->selectFile(path);
            static_cast<QDialog*>(d)->accept();
            if (d->isVisible()) QTest::qWait(50);
        }
    }
    // Answer the next modal dialog of class `cls` with `fn` (polled every 20 ms).
    void onModal(std::function<void(QWidget*)> fn, const char* cls = "QDialog") {
        auto done = std::make_shared<bool>(false);
        auto* t = new QTimer(this);
        t->setInterval(20);
        connect(t, &QTimer::timeout, this, [t, fn, done, cls] {
            QWidget* m = QApplication::activeModalWidget();
            if (!m || !m->inherits(cls) || !m->isVisible() || *done) return;
            *done = true;
            t->stop();
            t->deleteLater();
            fn(m);
        });
        t->start();
    }
    // A save / open file dialog: the file typed into it, then Save / Open (EQUIVALENT: the Qt file dialog, the offscreen platform has no native one)
    void answerFileDialog(const QString& path) {
        onModal([path](QWidget* w) {
            auto* d = qobject_cast<QFileDialog*>(w);
            if (!d) return;
            d->setDirectory(QFileInfo(path).absolutePath());
            acceptFile(d, path);
        }, "QFileDialog");
    }
    QAction* action(const QString& text, QWidget* in = nullptr) {
        for (QAction* a : (in ? in : (QWidget*)W())->findChildren<QAction*>()) if (noAmp(a->text()) == text) return a;
        return nullptr;
    }
    QMenu* topMenu(const QString& title) {
        for (QAction* a : W()->menuBar()->actions()) if (a->menu() && noAmp(a->text()) == title) return a->menu();
        return nullptr;
    }
    QStringList menuItems(QMenu* m) {
        QStringList l;
        if (!m) return l;
        for (QAction* a : m->actions()) if (!a->isSeparator()) l << noAmp(a->text());
        return l;
    }
    QAction* menuAction(QMenu* m, const QString& text) {
        if (!m) return nullptr;
        for (QAction* a : m->actions()) if (noAmp(a->text()) == text) return a;
        return nullptr;
    }
    QWidget* dockWidget(const char* id) { QDockWidget* d = W()->dock(id); return d ? d->widget() : nullptr; }
    template <class T> T* inDock(const char* id, const char* name) { QWidget* w = dockWidget(id); return w ? w->findChild<T*>(name) : nullptr; }
    QString output() { auto* o = W()->findChild<QPlainTextEdit*>("outputText"); return o ? o->toPlainText() : QString(); }
    QString statusMessage() { return W()->statusBar()->currentMessage(); }
    QString problemsSummary() {
        QWidget* p = dockWidget("problems");
        if (!p) return QString();
        for (QLabel* l : p->findChildren<QLabel*>()) if (!l->text().isEmpty()) return l->text();
        return QString();
    }
    QTableWidget* problems() { return inDock<QTableWidget>("problems", "problemsTable"); }
    QString stateValue(int group, const QString& key) {
        auto* t = inDock<QTreeWidget>("state", "stateTree");
        if (!t || group >= t->topLevelItemCount()) return QString();
        QTreeWidgetItem* g = t->topLevelItem(group);
        for (int i = 0; i < g->childCount(); i++) if (g->child(i)->text(0) == key) return g->child(i)->text(1);
        return QString("<no %1>").arg(key);
    }
    QString csrValue(const QString& name) {
        auto* t = inDock<QTableWidget>("csrs", "csrTable");
        if (!t) return "<no CSR panel>";
        for (int r = 0; r < t->rowCount(); r++) if (t->item(r, 0) && t->item(r, 0)->text() == name) return t->item(r, 2)->text();
        return QString("<no CSR %1>").arg(name);
    }
    QString memoryRow(const QString& region, int row) {
        auto* box = inDock<QComboBox>("memory", "memoryRegion");
        auto* t = inDock<QTableWidget>("memory", "memoryTable");
        if (!box || !t) return "<no memory panel>";
        box->setCurrentText(region);
        if (row >= t->rowCount()) return QString("<%1 has %2 rows>").arg(region).arg(t->rowCount());
        QStringList b;
        for (int c = 1; c <= 8; c++) b << (t->item(row, c) ? t->item(row, c)->text() : QString());
        return b.join(' ');
    }
    QString cursorText(const char* dom) {
        auto* b = W()->findChild<QPushButton*>(QString("cursorGo%1").arg(dom));
        return b ? b->text() : QString();
    }
    void showDock(const char* id) { if (QDockWidget* d = W()->dock(id)) { d->show(); d->raise(); } }
    void figure(const QString& name, QWidget* w = nullptr, const QRect& part = QRect()) {
        if (figDir_.isEmpty()) return;
        QTest::qWait(150);
        QWidget* g = w ? w : (QWidget*)W();
        g->grab(part.isValid() ? part : QRect(QPoint(0, 0), QSize(-1, -1))).save(figDir_ + "/" + name + ".png");
    }
    // A figure made of parts of the window (the panels a step is about), so that it stays readable at A4 width: `rows` top to bottom,
    // the parts of a row side by side. A dock is floated for the picture at `size` (default 440 x 380, whatever the layout gives it) and put
    // back; another widget is grabbed as it is, cut to `size` when one is given.
    struct Part { QWidget* w; QSize size = QSize(); };
    QPixmap shotOf(const Part& p) {
        if (auto* d = qobject_cast<QDockWidget*>(p.w)) {
            const bool wasFloating = d->isFloating();
            d->show();
            d->setFloating(true);
            d->resize(p.size.isValid() ? p.size : QSize(440, 380));
            QTest::qWait(120);
            const QPixmap px = d->grab();
            d->setFloating(wasFloating);
            QTest::qWait(30);
            return px;
        }
        return p.size.isValid() ? p.w->grab(QRect(QPoint(0, 0), p.size.boundedTo(p.w->size()))) : p.w->grab();
    }
    void figureParts(const QString& name, const QList<QList<Part>>& rows) {
        if (figDir_.isEmpty()) return;
        QTest::qWait(150);
        const int gap = 6;
        QList<QList<QPixmap>> shots;
        int width = 0, height = 0;
        for (const QList<Part>& row : rows) {
            QList<QPixmap> r;
            int w = 0, h = 0;
            for (const Part& x : row) {
                if (!x.w) continue;
                const QPixmap px = shotOf(x);
                w += (r.isEmpty() ? 0 : gap) + px.width();
                h = qMax(h, px.height());
                r << px;
            }
            if (r.isEmpty()) continue;
            width = qMax(width, w);
            height += (shots.isEmpty() ? 0 : gap) + h;
            shots << r;
        }
        QPixmap out(width, height);
        out.fill(QColor(160, 160, 160));
        QPainter p(&out);
        int y = 0;
        for (const QList<QPixmap>& r : shots) {
            int x = 0, h = 0;
            for (const QPixmap& px : r) { p.drawPixmap(x, y, px); x += px.width() + gap; h = qMax(h, px.height()); }
            y += h + gap;
        }
        p.end();
        out.save(figDir_ + "/" + name + ".png");
    }
    // The text in the editor (as the workspace keeps it) and its line n (1-based).
    CodeEditor* ed() { return W()->currentEditor(); }
    QString line(int n) { QTextBlock b = ed()->document()->findBlockByNumber(n - 1); return b.isValid() ? b.text() : QString("<no line %1>").arg(n); }
    void caretTo(int lineNo, const QString& word = QString(), int extra = 0) {
        QTextBlock b = ed()->document()->findBlockByNumber(lineNo - 1);
        QTextCursor c(b);
        if (!word.isEmpty()) c.setPosition(b.position() + b.text().indexOf(word) + extra);
        ed()->setTextCursor(c);
    }
    QPoint pointOf(int lineNo, const QString& word) {               // in the viewport, the middle of a word
        QTextBlock b = ed()->document()->findBlockByNumber(lineNo - 1);
        QTextCursor c(b);
        c.setPosition(b.position() + b.text().indexOf(word) + 1);
        return ed()->cursorRect(c).center();
    }
    QString hover(int lineNo, const QString& word) {
        ed()->ensureCursorVisible();
        caretTo(lineNo, word);
        ed()->centerCursor();
        QTest::qWait(20);
        const QPoint vp = pointOf(lineNo, word);
        const QPoint p = ed()->viewport()->mapTo(ed(), vp);
        QHelpEvent he(QEvent::ToolTip, p, ed()->mapToGlobal(p));
        QToolTip::hideText();
        QApplication::sendEvent(ed(), &he);
        QTest::qWait(30);
        const QString t = QToolTip::text();
        QToolTip::hideText();
        return t;
    }
    // Typing, key by key, as the reader does (the completion list that pops up is closed with Esc before Enter, as the manual says).
    QAbstractItemView* popup() { auto* c = ed()->findChild<QCompleter*>(); return c ? c->popup() : nullptr; }
    void escPopup() { if (popup() && popup()->isVisible()) QTest::keyClick(popup(), Qt::Key_Escape); }
    void typeText(const QString& s) {
        for (QChar ch : s) {
            if (ch == '\n') { escPopup(); QTest::keyClick(ed(), Qt::Key_Return); continue; }
            if (ch.unicode() < 128) QTest::keyClick(ed(), ch.toLatin1());
            else QTest::sendKeyEvent(QTest::Click, ed(), Qt::Key_unknown, QString(ch), Qt::NoModifier);
        }
        escPopup();
    }
    // The lines of a file typed in as they are written: the indentation the editor puts in by itself after Enter is replaced by the line's own
    // (the manual: "the indentation does not matter to the assembler"; the test keeps the file identical to guide/example_ch2).
    void typeLines(const QString& text) {
        const QStringList lines = text.split('\n');
        for (int i = 0; i < lines.size(); i++) {
            if (i > 0) {
                escPopup();
                QTest::keyClick(ed(), Qt::Key_Return);
                if (ed()->textCursor().positionInBlock() > 0) { QTest::keyClick(ed(), Qt::Key_Home, Qt::ShiftModifier); QTest::keyClick(ed(), Qt::Key_Backspace); }
            }
            typeText(lines[i]);
        }
    }
    void selectLine(int n, bool withNewline) {
        QTextBlock b = ed()->document()->findBlockByNumber(n - 1);
        QTextCursor c(b);
        c.setPosition(b.position() + (withNewline ? b.length() : b.length() - 1), QTextCursor::KeepAnchor);
        ed()->setTextCursor(c);
    }
    void retypeLine(int n, const QString& text) {
        selectLine(n, false);
        QTest::keyClick(ed(), Qt::Key_Delete);
        typeText(text);
    }
    // The right-button menu of the editor at a word: its items, and the one named `pick` chosen (none: Esc).
    QStringList contextMenu(int lineNo, const QString& word, const QString& pick = QString()) {
        caretTo(lineNo, word);
        ed()->centerCursor();
        QTest::qWait(20);
        const QPoint vp = pointOf(lineNo, word);
        QStringList items;
        auto* t = new QTimer(this);
        t->setInterval(20);
        connect(t, &QTimer::timeout, this, [t, &items, pick] {
            auto* m = qobject_cast<QMenu*>(QApplication::activePopupWidget());
            if (!m) return;
            t->stop();
            t->deleteLater();
            QAction* chosen = nullptr;
            for (QAction* a : m->actions()) {
                items << (a->isSeparator() ? QString("---") : noAmp(a->text()) + (a->isEnabled() ? QString() : QString(" (disabled)")));
                if (!pick.isEmpty() && noAmp(a->text()) == pick) chosen = a;
            }
            if (chosen) { m->setActiveAction(chosen); QTest::keyClick(m, Qt::Key_Return); }
            else QTest::keyClick(m, Qt::Key_Escape);
        });
        t->start();
        QContextMenuEvent ce(QContextMenuEvent::Mouse, vp, ed()->viewport()->mapToGlobal(vp));
        QApplication::sendEvent(ed()->viewport(), &ce);
        QTest::qWait(30);
        return items;
    }
    QString chapter(const char* file) { return rd(guide_ + "/chapters/" + file); }
    // The first fenced block of a chapter that starts with `firstLine` (``` lines excluded).
    // A fenced block of a chapter whose first line is `firstLine` (a block inside a list item is indented: the fence's indent is cut off).
    QString codeBlock(const QString& md, const QString& firstLine) {
        const QStringList ls = md.split('\n');
        for (int i = 0; i + 1 < ls.size(); i++) {
            const QString t = ls[i].trimmed();
            if (!t.startsWith("```")) continue;
            const int indent = ls[i].indexOf("```");
            auto cut = [indent](const QString& l) { return l.left(indent).trimmed().isEmpty() ? l.mid(indent) : l; };
            if (cut(ls[i + 1]) != firstLine) continue;
            QStringList out;
            for (int j = i + 1; j < ls.size() && !ls[j].trimmed().startsWith("```"); j++) out << cut(ls[j]);
            return out.join('\n') + '\n';
        }
        return QString();
    }
    QTreeWidgetItem* treeItem(QTreeWidget* t, const QString& text) {
        for (QTreeWidgetItemIterator it(t); *it; ++it) if ((*it)->text(0) == text) return *it;
        return nullptr;
    }
    QStringList treeTexts(QTreeWidget* t) {
        QStringList l;
        for (QTreeWidgetItemIterator it(t); *it; ++it) l << (*it)->text(0);
        return l;
    }
    QStringList tabTexts() { QStringList l; for (int i = 0; i < W()->tabs()->count(); i++) l << W()->tabs()->tabText(i); return l; }
    QStringList dirFiles(const QString& dir) {
        QStringList l;
        QDirIterator it(dir, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
        while (it.hasNext()) l << QDir(dir).relativeFilePath(it.next());
        l.sort();
        return l;
    }

private slots:
    // what an aborted step (a failed QVERIFY) left unsaid belongs to that step, not to the next one
    void init() {
        if (!soft_.isEmpty()) qInfo().noquote() << "left over from the step before:\n  - " + soft_.join("\n  - ");
        soft_.clear();
    }
    void initTestCase() {
        // The build tree may sit outside the source tree (e.g. a Windows build in another folder): point the IDE at the repository for
        // sample/, docs/ and lib/sensors (ACIDE_HOME, ui/resource_dirs.h) unless the caller set it already.
        if (qEnvironmentVariableIsEmpty("ACIDE_HOME")) qputenv("ACIDE_HOME", QDir::cleanPath(QString(ACIDE_SAMPLE_DIR) + "/..").toUtf8());
        QApplication::setApplicationName("AssemblyCoreIDE");
        QApplication::setOrganizationName("AssemblyCore");
        tmp_ = std::make_unique<QTemporaryDir>();
        QVERIFY(tmp_->isValid());
        if (qEnvironmentVariableIsSet("ACIDE_GUIDE_KEEP")) { tmp_->setAutoRemove(false); qInfo() << "temporary folder:" << tmp_->path(); }
        root_ = QDir::cleanPath(QDir(tmp_->path()).canonicalPath());
        settingsPath_ = root_ + "/settings/settings.ini";
        QDir().mkpath(root_ + "/settings");
        guide_ = QDir::cleanPath(QString(ACIDE_GUIDE_DIR));
        figDir_ = qEnvironmentVariable("ACIDE_GUIDE_FIGURES");
        {   // a dialog nobody answers (a step that went wrong) must not hang the test: after 20 s it is closed and said
            auto* dog = new QTimer(this);
            dog->setInterval(500);
            auto seen = std::make_shared<QPointer<QWidget>>();
            auto since = std::make_shared<QElapsedTimer>();
            connect(dog, &QTimer::timeout, this, [this, seen, since] {
                QWidget* m = QApplication::activeModalWidget();
                if (!m) m = QApplication::activePopupWidget();
                if (!m) { *seen = nullptr; return; }
                if (seen->data() != m) { *seen = m; since->start(); return; }
                if (since->elapsed() < 20000) return;
                soft_ << QString("a dialog was left open: %1 '%2'").arg(m->metaObject()->className(), m->windowTitle());
                if (auto* d = qobject_cast<QDialog*>(m)) d->reject(); else m->close();
                *seen = nullptr;
            });
            dog->start();
        }
        if (!figDir_.isEmpty()) QDir().mkpath(figDir_);
    }
    void cleanupTestCase() { quit(); }

    // ==== Chapter 0 ====================================================================================================================
    // 0.3 / 0.5: the first start ever (no settings.ini): a 1280 x 800 window titled AssemblyCoreIDE with the Welcome page; quitting without
    // changing anything still writes settings.ini.
    void ch0_firstStartAndSettingsFile() {
        QVERIFY(!QFile::exists(settingsPath_));
        launch();
        QVERIFY(W());
        check("0.3 window title", W()->windowTitle(), Z("AssemblyCoreIDE"));
        check("0.3 window size", QString("%1x%2").arg(W()->width()).arg(W()->height()), Z("1280x800"));
        checkTrue("0.3 the first tab is the Welcome page", W()->tabs()->count() >= 1 && W()->tabs()->widget(0) == W()->welcomePage());
        quit();
        checkTrue("0.5 settings.ini is written when the IDE is closed, also when nothing was changed", QFile::exists(settingsPath_));
        checkTrue("0.5 ... and it holds the window position (window.*)", rd(settingsPath_).contains("window."), rd(settingsPath_).left(300));
        STEP_DONE();
    }
    // 0.4: View > Language > \u7e41\u9ad4\u4e2d\u6587 rebuilds the window in Chinese.
    void ch0_language() {
        launch();
        QMenu* lang = W()->findChild<QMenu*>("languageMenu");
        QVERIFY(lang);
        const bool english = resolveLanguage("auto") == "en";
        if (english) {      // the system is not Chinese: the reader sees the English menu first (manual 0.4 step 1)
            QVERIFY(topMenu("View"));
            check("0.4 the Language items", menuItems(lang).join(" | "), Z("Automatic (system language) | English | \u7e41\u9ad4\u4e2d\u6587"));
            checkTrue("0.4 Automatic is ticked", W()->checkedLanguage("auto"));
        }
        QAction* zh = menuAction(lang, Z("\u7e41\u9ad4\u4e2d\u6587"));
        QVERIFY(zh);
        MainWindow* before = W();
        zh->trigger();                                                       // (manual 0.4 step 2)
        QVERIFY(until([&] { return W() && W() != before; }));
        QTest::qWait(50);
        check("0.4 the setting", QString::fromStdString(settings_->get("ui.language")), Z("zh_TW"));
        QStringList titles;
        for (QAction* a : W()->menuBar()->actions()) titles << noAmp(a->text());
        check("0.4 / 1.1 the menus, in Chinese", titles.join(" "), Z("\u6a94\u6848(F) \u7de8\u8f2f(E) \u5efa\u7f6e(B) \u9664\u932f(D) \u5de5\u5177(T) \u6aa2\u8996(V) \u8aaa\u660e(H)"));
        checkTrue("0.4 the Chinese item is ticked now", W()->checkedLanguage("zh_TW"));
        // Manual 0.4: with no project open, the rebuilt window still shows the Welcome page (welcome.show is on).
        QVERIFY2(W()->welcomePage() != nullptr, "0.4 the Welcome page after the language switch");
        quit();
        STEP_DONE();
    }
    // 0.3 again, now in Chinese (the manual's screens are the Chinese ones): what the Welcome page and the status bar show.
    void ch0_welcomePage() {
        launch();
        QWidget* page = W()->welcomePage();
        QVERIFY(page);
        QStringList labels;
        for (QLabel* l : page->findChildren<QLabel*>()) labels << l->text();
        checkTrue("0.3 big title AssemblyCoreIDE", labels.contains("AssemblyCoreIDE"), labels.join(" | "));
        checkTrue("0.3 the sentence under it", labels.contains(Z("\u64b0\u5beb\u3001\u7d44\u8b6f\u3001\u6a21\u64ec\u8207\u9664\u932f Main \u548c Peri sequencer \u7684\u7a0b\u5f0f\uff0c\u4e26\u5efa\u7f6e EEPROM \u6620\u50cf\u3002")), labels.join(" | "));
        auto* show = page->findChild<QCheckBox*>("welcomeShowAtStart");
        checkTrue("0.3 checkbox Show this page at startup, ticked", show && show->isChecked() && show->text() == Z("\u555f\u52d5\u6642\u986f\u793a\u9019\u4e00\u9801"), show ? show->text() : QString());
        // where the check box is: the manual says under the sentence; it is the last thing of the page
        {
            int yShow = show ? show->mapTo(page, QPoint(0, 0)).y() : 0, yDocs = page->findChild<QWidget*>("welcomeDocs")->mapTo(page, QPoint(0, 0)).y();
            checkTrue("0.3 the check box is at the bottom of the page (below Documents)", yShow > yDocs);
        }
        check("0.3 New Project...", page->findChild<QPushButton*>("welcomeNew")->text(), Z("\u65b0\u589e\u5c08\u6848..."));
        check("0.3 Open Project...", page->findChild<QPushButton*>("welcomeOpen")->text(), Z("\u958b\u555f\u5c08\u6848..."));
        for (const QString& h : {Z("\u958b\u59cb"), Z("\u6700\u8fd1\u7684\u5c08\u6848"), Z("\u7bc4\u4f8b\u5c08\u6848"), Z("\u6587\u4ef6")})
            checkTrue("0.3 heading " + h, labels.contains(h), labels.join(" | "));
        checkTrue("0.3 no recent projects yet", labels.contains(Z("\u9084\u6c92\u6709\u6700\u8fd1\u7684\u5c08\u6848")), labels.join(" | "));
        auto* samples = page->findChild<QListWidget*>("welcomeSamples");
        QVERIFY(samples);
        checkTrue("0.3 the samples, 01 hello csr first", samples->count() >= 2 && samples->item(0)->text() == "01 hello csr" && samples->item(1)->text() == "02 imu gyro",
                  samples->count() ? samples->item(0)->text() : QString());
        checkTrue("0.3 the grey line under the samples", labels.contains(Z("\u6309\u5169\u4e0b\u7bc4\u4f8b\uff0c\u6703\u8907\u88fd\u4e00\u4efd\u6210\u70ba\u65b0\u5c08\u6848\uff08\u7bc4\u4f8b\u672c\u8eab\u4e0d\u6703\u88ab\u4fee\u6539\uff09\u3002")), labels.join(" | "));
        QStringList docs;
        for (QPushButton* b : page->findChild<QWidget*>("welcomeDocs")->findChildren<QPushButton*>()) docs << b->text();
        check("0.3 the documents", docs.join(" | "), Z("\u5feb\u901f\u4e0a\u624b | \u7d44\u5408\u8a9e\u8a00\u8a9e\u6cd5 | \u5f9e\u898f\u683c v24 \u5347\u7d1a | \u5e38\u898b\u932f\u8aa4\u8207\u4fee\u6cd5 | \u898f\u683c v24 \u8207 v31 \u7684\u5dee\u7570"));
        // the status bar (manual 0.3 step 3)
        check("0.3 readiness chip", W()->readinessChipText(), Z("\u5c31\u7dd2\u7b49\u7d1a\uff1aL0"));
        check("0.3 parameters chip", W()->findChild<QPushButton*>("paramsChip")->text(), Z("\u53c3\u6578\uff1a\u521d\u59cb\u503c"));
        check("0.3 debug field", W()->debugStatusText(), Z("\u9664\u932f\uff1a\u672a\u555f\u52d5"));
        check("0.3 build field", W()->buildStatusText(), Z("\u5c1a\u672a\u5efa\u7f6e"));
        {   // the order of the permanent fields, left to right
            QList<QWidget*> f = {W()->findChild<QPushButton*>("readinessChip"), W()->findChild<QPushButton*>("paramsChip"), W()->findChild<QLabel*>("debugStatus"), W()->findChild<QLabel*>("buildStatus")};
            bool ordered = true;
            for (int i = 1; i < f.size(); i++) ordered = ordered && f[i - 1]->mapTo(W(), QPoint(0, 0)).x() < f[i]->mapTo(W(), QPoint(0, 0)).x();
            checkTrue("0.3 the status bar fields in the manual's order", ordered);
        }
        W()->resize(1024, 720);
        figure("first_start_welcome");
        STEP_DONE();
    }

    // ==== Chapter 1 ====================================================================================================================
    // The tour: a sample project is opened (File > Open Project..., a copy of sample/18_tmp102_temperature), then the menus, tool bars,
    // panels and status bar are compared with the tables of chapter 1.
    void ch1_tour() {
        const QString sample = root_ + "/tour/18_tmp102_temperature";
        {   // a copy of the sample (the reader would open the sample itself; the test keeps the source tree as it is)
            const QString src = QString(ACIDE_SAMPLE_DIR) + "/18_tmp102_temperature";
            QDirIterator it(src, QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                const QString f = it.next(), rel = QDir(src).relativeFilePath(f);
                if (rel.startsWith("out")) continue;
                QDir().mkpath(QFileInfo(sample + "/" + rel).absolutePath());
                QFile::copy(f, sample + "/" + rel);
            }
            QDir().mkpath(root_ + "/tour/common");
            QDirIterator c(QString(ACIDE_SAMPLE_DIR) + "/common", QDir::Files, QDirIterator::Subdirectories);
            while (c.hasNext()) { const QString f = c.next(); const QString to = root_ + "/tour/common/" + QDir(QString(ACIDE_SAMPLE_DIR) + "/common").relativeFilePath(f); QDir().mkpath(QFileInfo(to).absolutePath()); QFile::copy(f, to); }
        }
        QString acproj;
        for (const QString& f : QDir(sample).entryList({"*.acproj"})) acproj = sample + "/" + f;
        QVERIFY(!acproj.isEmpty());
        // 1.1 / 1.2: the menus and their items
        const QString kN = Z("\u6a94\u6848(F)");
        check("1.2.1 File", menuItems(topMenu(kN)).join(" | "),
              Z("\u65b0\u589e\u5c08\u6848(N)... | \u958b\u555f\u5c08\u6848(P)... | \u6700\u8fd1\u7684\u5c08\u6848 | \u95dc\u9589\u5c08\u6848(P) | \u7a4d\u6728\u7a0b\u5f0f(B) | \u786c\u9ad4(H) | "
                "\u958b\u555f\u6a94\u6848(O)... | \u65b0\u589e\u6a94\u6848(F)... | \u5132\u5b58(S) | \u5168\u90e8\u5132\u5b58(A) | \u95dc\u9589\u5206\u9801(C) | \u7d50\u675f(X)"));
        check("1.2.2 Edit", menuItems(topMenu(Z("\u7de8\u8f2f(E)"))).join(" | "),
              Z("\u5fa9\u539f(U) | \u91cd\u505a(R) | \u526a\u4e0b(T) | \u8907\u88fd(C) | \u8cbc\u4e0a(P) | \u5c0b\u627e\uff0f\u53d6\u4ee3(F) | \u627e\u4e0b\u4e00\u500b(N) | "
                "\u5728\u5c08\u6848\u4e2d\u5c0b\u627e(J)... | \u8df3\u5230\u884c(G)... | \u5207\u63db\u8a3b\u89e3(C) | \u8907\u88fd\u6b64\u884c(D) | \u4e0a\u79fb\u6b64\u884c(U) | \u4e0b\u79fb\u6b64\u884c(N) | "
                "\u8df3\u5230\u5b9a\u7fa9(D) | \u5c0b\u627e\u6240\u6709\u53c3\u7167(R) | \u91cd\u65b0\u547d\u540d\u7b26\u865f(R)..."));
        check("1.2.3 Build", menuItems(topMenu(Z("\u5efa\u7f6e(B)"))).join(" | "),
              Z("\u5efa\u7f6e(B) | \u7522\u751f EEPROM \u71d2\u9304\u6a94... | \u9a57\u8b49 EEPROM \u71d2\u9304\u6a94... | \u53cd\u7d44\u8b6f EEPROM \u71d2\u9304\u6a94... | \u547c\u53eb\u6a21\u578b | \u8cc7\u6599\u6d41\u6aa2\u67e5"));
        check("1.2.4 Debug", menuItems(topMenu(Z("\u9664\u932f(D)"))).join(" | "),
              Z("\u958b\u59cb\u9664\u932f | \u66ab\u505c | \u505c\u6b62 | \u91cd\u65b0\u958b\u59cb | \u55ae\u6b65\u9032\u5165 | \u55ae\u6b65\u8df3\u904e | \u55ae\u6b65\u8df3\u51fa | \u55ae\u6b65 Main | \u55ae\u6b65 Peri | "
                "\u57f7\u884c\u5230\u6e38\u6a19\u8655 | \u5207\u63db\u4e2d\u65b7\u9ede | \u79fb\u9664\u6240\u6709\u4e2d\u65b7\u9ede | \u6a21\u64ec\u5668 | \u9810\u8a2d\u53d6\u6307\u65b9\u5f0f | \u5feb\u901f\u53c3\u6578... | \u81ea\u52d5\u9664\u932f | "
                "\u5f9e EEPROM \u6620\u50cf\u9664\u932f... | \u4f7f\u7528\u5efa\u7f6e\u7522\u751f\u7684 EEPROM \u9664\u932f | \u52a0\u5feb | \u6e1b\u6162 | \u57f7\u884c N \u500b\u9031\u671f... | \u57f7\u884c\u5230\u904b\u7b97\u5f0f\u6210\u7acb... | "
                "\u55ae\u6b65\u7126\u9ede | \u7de8\u8f2f\u74b0\u5883\u6a94..."));
        check("1.2.5 Tools", menuItems(topMenu(Z("\u5de5\u5177(T)"))).join(" | "), Z("\u5f9e\u898f\u683c v24 \u5347\u7d1a... | \u8a2d\u5b9a(S)..."));
        check("1.2.6 View", menuItems(topMenu(Z("\u6aa2\u8996(V)"))).join(" | "),
              Z("\u5c08\u6848 | \u5927\u7db1 | \u554f\u984c | \u8f38\u51fa | \u5efa\u7f6e\u6458\u8981 | \u53c3\u7167 | \u7d44\u8b6f\u6e05\u55ae | \u72c0\u614b | \u8a18\u61b6\u9ad4 | \u8a0a\u865f | CSR | \u76e3\u770b | "
                "Decoder \u89e3\u78bc | \u7a0b\u5f0f SRAM | \u547c\u53eb\u5806\u758a | \u4e2d\u65b7\u9ede | \u4e8b\u4ef6 | \u81ea\u52d5\u9664\u932f | \u8a9e\u8a00(L)"));
        check("1.2.7 Help", menuItems(topMenu(Z("\u8aaa\u660e(H)"))).join(" | "),
              Z("\u6b61\u8fce\u9801(W) | \u6307\u4ee4\u901f\u67e5(I) | \u5feb\u6377\u9375(K) | \u5feb\u901f\u4e0a\u624b(Q) | \u5e38\u898b\u932f\u8aa4\u8207\u4fee\u6cd5 | \u898f\u683c v24 \u8207 v31 \u7684\u5dee\u7570 | \u5f9e\u898f\u683c v24 \u5347\u7d1a | v24 \u5347\u7d1a\u898f\u5247\uff08U01\uff5eU06\uff09 | \u6587\u4ef6\u8cc7\u6599\u593e | \u8f49\u63a5\u5668\u8a3a\u65b7(D)... | \u95dc\u65bc(A)"));
        // the shortcuts of the tables
        const struct { const char16_t* menu; const char16_t* item; const char* key; } keys[] = {
            {u"\u6a94\u6848(F)", u"\u65b0\u589e\u5c08\u6848(N)...", "Ctrl+Shift+N"}, {u"\u6a94\u6848(F)", u"\u95dc\u9589\u5c08\u6848(P)", "Ctrl+Shift+W"},
            {u"\u6a94\u6848(F)", u"\u958b\u555f\u6a94\u6848(O)...", "Ctrl+O"}, {u"\u6a94\u6848(F)", u"\u65b0\u589e\u6a94\u6848(F)...", "Ctrl+N"},
            {u"\u6a94\u6848(F)", u"\u5132\u5b58(S)", "Ctrl+S"}, {u"\u6a94\u6848(F)", u"\u5168\u90e8\u5132\u5b58(A)", "Ctrl+Shift+S"}, {u"\u6a94\u6848(F)", u"\u95dc\u9589\u5206\u9801(C)", "Ctrl+W"},
            {u"\u6a94\u6848(F)", u"\u7d50\u675f(X)", "Ctrl+Q"}, {u"\u7de8\u8f2f(E)", u"\u8df3\u5230\u5b9a\u7fa9(D)", "F12"}, {u"\u7de8\u8f2f(E)", u"\u5c0b\u627e\u6240\u6709\u53c3\u7167(R)", "Shift+F12"},
            {u"\u7de8\u8f2f(E)", u"\u91cd\u65b0\u547d\u540d\u7b26\u865f(R)...", "F2"}, {u"\u7de8\u8f2f(E)", u"\u8df3\u5230\u884c(G)...", "Ctrl+G"}, {u"\u7de8\u8f2f(E)", u"\u5728\u5c08\u6848\u4e2d\u5c0b\u627e(J)...", "Ctrl+Shift+F"},
            {u"\u5efa\u7f6e(B)", u"\u5efa\u7f6e(B)", "F7"}, {u"\u9664\u932f(D)", u"\u958b\u59cb\u9664\u932f", "F5"}, {u"\u9664\u932f(D)", u"\u66ab\u505c", "F6"}, {u"\u9664\u932f(D)", u"\u505c\u6b62", "Shift+F5"},
            {u"\u9664\u932f(D)", u"\u91cd\u65b0\u958b\u59cb", "Ctrl+Shift+F5"}, {u"\u9664\u932f(D)", u"\u55ae\u6b65\u9032\u5165", "F11"}, {u"\u9664\u932f(D)", u"\u55ae\u6b65\u8df3\u904e", "F10"},
            {u"\u9664\u932f(D)", u"\u55ae\u6b65\u8df3\u51fa", "Shift+F11"}, {u"\u9664\u932f(D)", u"\u55ae\u6b65 Main", "Ctrl+F11"}, {u"\u9664\u932f(D)", u"\u55ae\u6b65 Peri", "Ctrl+Shift+F11"},
            {u"\u9664\u932f(D)", u"\u57f7\u884c\u5230\u6e38\u6a19\u8655", "Ctrl+F10"}, {u"\u9664\u932f(D)", u"\u5207\u63db\u4e2d\u65b7\u9ede", "F9"}, {u"\u9664\u932f(D)", u"\u6a21\u64ec\u5668", "Ctrl+Shift+M"},
            {u"\u9664\u932f(D)", u"\u5feb\u901f\u53c3\u6578...", "Ctrl+Shift+P"}, {u"\u9664\u932f(D)", u"\u81ea\u52d5\u9664\u932f", "Ctrl+Shift+D"}, {u"\u9664\u932f(D)", u"\u52a0\u5feb", "Ctrl+Alt+Up"},
            {u"\u9664\u932f(D)", u"\u6e1b\u6162", "Ctrl+Alt+Down"}, {u"\u5de5\u5177(T)", u"\u8a2d\u5b9a(S)...", "Ctrl+,"}, {u"\u8aaa\u660e(H)", u"\u6307\u4ee4\u901f\u67e5(I)", "F1"},
        };
        for (const auto& k : keys) {
            QAction* a = menuAction(topMenu(QString::fromUtf16(k.menu)), QString::fromUtf16(k.item));
            check(QString("1.2 shortcut of %1").arg(QString::fromUtf16(k.item)), a ? a->shortcut().toString() : QString("<no item>"), QString(k.key));
        }
        // 1.2.1 File > Open Project...: the filter of the file dialog
        QString filter;
        onModal([&](QWidget* w) {
            auto* d = qobject_cast<QFileDialog*>(w);
            filter = d->nameFilters().join(";");
            acceptFile(d, acproj);
        }, "QFileDialog");
        QAction* open = topMenu(Z("\u6a94\u6848(F)"))->actions().value(1);
        QVERIFY(open);
        check("1.2.1 Open Project shortcut", open->shortcut().toString(), Z("Ctrl+Shift+O"));
        open->trigger();
        QVERIFY(until([&] { return ws_->hasProject(); }));
        check("1.2.1 the filter of Open Project", filter, Z("AssemblyCore \u5c08\u6848 (*.acproj)"));
        QVERIFY(waitBuild());

        // 1.3 the tool bars
        auto* blocks = W()->findChild<QToolBar*>("blocksToolbar");
        check("1.3 the Blocks tool bar has one button", blocks ? (int)blocks->actions().size() : -1, 1);
        auto* speed = W()->findChild<QComboBox*>("speedBox");
        QVERIFY(speed);
        QStringList speeds;
        for (int i = 0; i < speed->count(); i++) speeds << speed->itemText(i);
        check("1.3 the speed presets", speeds.join(" | "),
              Z("\u5168\u901f | \u6bcf\u79d2 100000 \u9031\u671f | \u6bcf\u79d2 10000 \u9031\u671f | \u6bcf\u79d2 1000 \u9031\u671f | \u6bcf\u79d2 100 \u9031\u671f | \u6bcf\u79d2 10 \u9031\u671f | \u6bcf\u79d2 1 \u9031\u671f"));
        check("1.3 the default speed", speed->currentText(), Z("\u6bcf\u79d2 1000 \u9031\u671f"));
        checkTrue("1.3 the cursor bar exists and is hidden while not debugging", W()->findChild<QToolBar*>("cursorBar") != nullptr);
        // 1.4 the panels shown at the first start: Project, Outline (left), Problems / Output / Build Summary (bottom), Listing (right)
        QStringList shown;
        for (const char* id : {"project", "outline", "problems", "output", "summary", "references", "listing", "state", "memory", "signals", "csrs", "watch",
                               "decoder", "sram", "callstack", "breakpoints", "events", "autodebug"})
            if (W()->dock(id) && W()->dock(id)->isVisible()) shown << id;
        check("1.4 the panels shown at first", shown.join(" "), Z("project outline problems output summary listing"));
        // 1.4.2 the Problems panel
        {
            auto* t = problems();
            QStringList h;
            for (int c = 0; c < t->columnCount(); c++) h << t->horizontalHeaderItem(c)->text();
            check("1.4.2 the columns of Problems", h.join(" "), Z("\u985e\u5225 \u4ee3\u78bc \u8a0a\u606f \u6a94\u6848 \u884c"));
        }
        // 1.6 the status bar after a build of the sample
        checkTrue("1.6 build field 'OK - N ms'", W()->buildStatusText().startsWith(Z("\u6210\u529f")), W()->buildStatusText());
        W()->resize(1100, 760);
        figure("tour_main_window");

        // 1.7 the Settings dialog: Tools > Settings... (Ctrl+,)
        QStringList pages;
        QString title;
        QSize size;
        bool restoreButton = false;
        onModal([&](QWidget* w) {
            title = w->windowTitle();
            size = w->size();
            if (auto* l = w->findChild<QListWidget*>("settingsPages")) for (int i = 0; i < l->count(); i++) pages << l->item(i)->text();
            for (QPushButton* b : w->findChildren<QPushButton*>()) if (b->text() == Z("\u9084\u539f\u9810\u8a2d\u503c")) restoreButton = true;
            w->resize(760, 560);
            figure("settings_dialog_general", w);
            qobject_cast<QDialog*>(w)->reject();
        });
        QAction* st = W()->findChild<QAction*>("settingsAction");
        QVERIFY(st);
        check("1.7 Settings shortcut", st->shortcut().toString(), Z("Ctrl+,"));
        st->trigger();
        check("1.7 dialog title", title, Z("\u8a2d\u5b9a"));
        check("1.7 dialog size", QString("%1x%2").arg(size.width()).arg(size.height()), Z("760x560"));
        check("1.7 the pages", pages.join(" | "), Z("\u4e00\u822c | \u7de8\u8f2f\u5668\u8207\u7a4d\u6728 | \u6a21\u64ec\u8207\u9664\u932f | \u76ee\u524d\u5c08\u6848"));
        checkTrue("1.7 a Restore defaults button", restoreButton);
        quit();
        STEP_DONE();
    }

private:
    // ==== Chapter 2 ====================================================================================================================
    QString acwork() const { return root_ + "/acwork"; }
    QString firstSum() const { return root_ + "/acwork/first_sum"; }
    QString okStatus() { return W()->buildStatusText(); }
    bool isOk(const QString& s) { return QRegularExpression(Z("^\u6210\u529f - \\d+ \u6beb\u79d2$")).match(s).hasMatch(); }
    int problemRow(const QString& code, int lineNo = -1) {
        auto* t = problems();
        for (int r = 0; r < t->rowCount(); r++)
            if (t->item(r, 1) && t->item(r, 1)->text() == code && (lineNo < 0 || t->item(r, 4)->text() == QString::number(lineNo))) return r;
        return -1;
    }
    long long acprojCount() {
        long long n = 0;
        QDirIterator it(QString(ACIDE_SAMPLE_DIR), {"*.acproj"}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) { it.next(); n++; }
        return n;
    }
    QString problemCell(int r, int c) { auto* t = problems(); return r >= 0 && t->item(r, c) ? t->item(r, c)->text() : QString("<no row>"); }

private slots:
    // 2.2: the New Project wizard, from the Welcome page, template "Minimal program".
    void ch2_wizard() {
        {   // the chapter's starting state: no settings.ini except the interface language (chapter 0)
            QFile f(settingsPath_);
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write("ui.language = zh_TW\n");
        }
        launch();
        QWidget* page = W()->welcomePage();
        QVERIFY(page);                                                        // (2.2 step 1)
        QStringList labels;
        for (QLabel* l : page->findChildren<QLabel*>()) labels << l->text();
        checkTrue("2.2.1 no recent projects", labels.contains(Z("\u9084\u6c92\u6709\u6700\u8fd1\u7684\u5c08\u6848")));
        QAction* newAct = topMenu(Z("\u6a94\u6848(F)"))->actions().value(0);
        check("2.2.2 File > New Project", newAct ? noAmp(newAct->text()) : QString(), Z("\u65b0\u589e\u5c08\u6848(N)..."));
        check("2.2.2 its shortcut", newAct ? newAct->shortcut().toString() : QString(), Z("Ctrl+Shift+N"));
        onModal([&](QWidget* m) {
            auto* w = qobject_cast<QWizard*>(m);
            if (!w) return;
            check("2.2.2 wizard title", w->windowTitle(), Z("\u65b0\u589e\u5c08\u6848"));
            check("2.2.2 page 1 title", w->currentPage()->title(), Z("\u8d77\u9ede"));
            check("2.2.2 page 1 subtitle", w->currentPage()->subTitle(), Z("\u9078\u64c7\u4e00\u500b\u7bc4\u672c\uff0c\u6216\u8907\u88fd\u4e00\u500b\u7bc4\u4f8b\u5c08\u6848\u3002"));
            auto* list = w->findChild<QTreeWidget*>("starterList");
            if (!list) return;
            check("2.2.2 the two groups", list->topLevelItemCount() == 2 ? list->topLevelItem(0)->text(0) + " | " + list->topLevelItem(1)->text(0) : QString(), Z("\u7bc4\u672c | \u7bc4\u4f8b\u5c08\u6848"));
            checkTrue("2.2.2 the group titles cannot be chosen", !(list->topLevelItem(0)->flags() & Qt::ItemIsSelectable));
            QTreeWidgetItem* tpl = list->topLevelItem(0);
            QStringList t;
            for (int i = 0; i < tpl->childCount(); i++) t << tpl->child(i)->text(0);
            check("2.2.2 the templates", t.join(" | "), Z("\u6700\u5c0f\u7a0b\u5f0f | Peri \u8b80\u53d6\u3001Main \u4f7f\u7528 | \u786c\u9ad4\u4e8b\u4ef6\u8207 handler"));
            QTreeWidgetItem* smp = list->topLevelItem(1);
            check("2.2.2 the first samples", smp->childCount() >= 2 ? smp->child(0)->text(0) + " | " + smp->child(1)->text(0) : QString(), Z("01 hello csr | 02 imu gyro"));
            check("2.2.2 the number of samples (one per .acproj in sample/)", smp->childCount(), acprojCount());
            auto* desc = w->findChild<QLabel*>("starterDescription");
            check("2.2.2 Minimal program chosen", list->currentItem() ? list->currentItem()->text(0) : QString(), Z("\u6700\u5c0f\u7a0b\u5f0f"));
            check("2.2.2 its description", desc->text(), Z("\u53ea\u6709 Main\uff1a\u5e7e\u500b CSR \u5beb\u5165\u3001\u4e00\u500b ALU \u8ff4\u5708\u3001\u505c\u6a5f\u3002\u80fd\u5efa\u7f6e\u7684\u6700\u5c0f\u5c08\u6848\u3002"));
            // 2.2.3: the description follows the choice
            list->setCurrentItem(tpl->child(1));
            check("2.2.3 Peri reads, Main uses", desc->text(), Z("Peri \u8b80\u611f\u6e2c\u5668\u4e26\u767c\u4f48\u6578\u503c\uff1bMain \u53d6\u7528\u5f8c\u8655\u7406\u3002"));
            list->setCurrentItem(tpl->child(2));
            check("2.2.3 Events and handlers", desc->text(), Z(".vector \u8868\u3001safe \u5206\u652f\u3001\u4e8b\u4ef6 handler\uff0c\u4ee5\u53ca\u7528 BR.ERET \u56de\u5230\u7a0b\u5f0f\u3002"));
            list->setCurrentItem(tpl->child(0));
            w->resize(760, 560);
            figure("ch2_wizard_start_from", w);
            check("2.2.4 the Next button", noAmp(w->button(QWizard::NextButton)->text()), Z("\u4e0b\u4e00\u500b(N) \uff1e"));
            w->button(QWizard::NextButton)->click();                       // (2.2.4)
            check("2.2.4 page 2 title", w->currentPage()->title(), Z("\u540d\u7a31\u8207\u4f4d\u7f6e"));
            check("2.2.4 page 2 subtitle", w->currentPage()->subTitle(), Z("\u5c08\u6848\u6703\u5728\u4f4d\u7f6e\u5e95\u4e0b\u5efa\u7acb\u4e00\u500b\u4ee5\u9019\u500b\u540d\u7a31\u547d\u540d\u7684\u65b0\u8cc7\u6599\u593e\u3002"));
            auto* name = w->findChild<QLineEdit*>("projectName");
            auto* loc = w->findChild<QLineEdit*>("projectLocation");
            auto* hint = w->findChild<QLabel*>("locationHint");
            auto* preview = w->findChild<QLabel*>("projectFolderPreview");
            auto* err = w->findChild<QLabel*>("planError");
            check("2.2.4 the name", name->text(), Z("minimal"));
            check("2.2.4 the location is empty", loc->text(), QString());
            checkTrue("2.2.4 the hint", hint && hint->isVisible() && hint->text() == Z("\u8acb\u9078\u64c7\u5c08\u6848\u8981\u653e\u7684\u8cc7\u6599\u593e"), hint ? hint->text() : QString());
            // 2.2.5: a name against the rules stops the wizard on this page
            name->setText(".bad");
            loc->setText(acwork());
            w->button(QWizard::NextButton)->click();
            check("2.2.5 a bad name: still page 2", w->currentPage()->objectName(), Z("namePage"));
            check("2.2.5 the red text", err && err->isVisible() ? err->text() : QString("<hidden>"), Z("A project name may use only letters, digits, '_', '-' and '.', and must not start with '.'."));
            name->clear();
            QTest::keyClicks(name, "first_sum");                           // (2.2.5)
            loc->clear();
            QTest::keyClicks(loc, acwork());                                // (2.2.6) the folder does not exist yet
            checkTrue("2.2.6 the hint is gone", !hint->isVisible());
            check("2.2.6 the preview", preview->text(), Z("\u5c08\u6848\u8cc7\u6599\u593e\u6703\u662f\uff1a") + firstSum());
            {   // the figure of page 3 shows the manual's folder D:/acwork, not the test's temporary one: typed in, Next, grabbed, Back
                const QString real = loc->text();
                loc->setText("D:/acwork");
                w->button(QWizard::NextButton)->click();
                checkTrue("2.2.7 (figure) the summary for D:/acwork", w->findChild<QLabel*>("summaryHead")->text().startsWith(Z("\u8cc7\u6599\u593e\uff1aD:/acwork/first_sum\n")), w->findChild<QLabel*>("summaryHead")->text());
                w->resize(760, 560);
                figure("ch2_wizard_summary", w);
                w->button(QWizard::BackButton)->click();
                loc->setText(real);
            }
            w->button(QWizard::NextButton)->click();                       // (2.2.7)
            check("2.2.7 page 3 title", w->currentPage()->title(), Z("\u6458\u8981"));
            check("2.2.7 page 3 subtitle", w->currentPage()->subTitle(), Z("\u6309\u300c\u5efa\u7acb\u300d\u624d\u6703\u5beb\u5165\u9019\u4e9b\u6a94\u6848\uff0c\u5728\u90a3\u4e4b\u524d\u4ec0\u9ebc\u90fd\u4e0d\u6703\u5beb\u3002"));
            auto* head = w->findChild<QLabel*>("summaryHead");
            check("2.2.7 the summary", head ? head->text() : QString(), Z("\u8cc7\u6599\u593e\uff1a") + firstSum() + Z("\n\u5c08\u6848\u6a94\uff1a") + firstSum() + Z("/first_sum.acproj\n\u6a94\u6848\uff082 \u500b\uff09\uff1a"));
            check("2.2.7 the files", w->findChild<QPlainTextEdit*>("summaryFiles")->toPlainText(), firstSum() + "/first_sum.acproj\n" + firstSum() + "/main.asm");
            checkTrue("2.2.7 nothing written yet", !QFileInfo::exists(firstSum()));
            check("2.2.8 the button", w->button(QWizard::FinishButton)->text(), Z("\u5efa\u7acb"));
            w->button(QWizard::FinishButton)->click();                     // (2.2.8)
        }, "QWizard");
        page->findChild<QPushButton*>("welcomeNew")->click();
        QVERIFY(ws_->hasProject());
        checkTrue("2.2.8 the two files and .acide/drafts", QFile::exists(firstSum() + "/first_sum.acproj") && QFile::exists(firstSum() + "/main.asm") && QFileInfo(firstSum() + "/.acide/drafts").isDir(),
                  dirFiles(firstSum()).join(" "));
        check("2.2.8 window title", W()->windowTitle(), Z("first_sum - AssemblyCoreIDE"));
        checkTrue("2.2.8 the Welcome page is closed", W()->welcomePage() == nullptr);
        check("2.2.8 the tabs", tabTexts().join(" | "), Z("main.asm"));
        check("2.2.8 the template's first line", line(1), Z("; first_sum - a minimal AssemblyCore program (Main only)"));
        {
            auto* tree = inDock<QTreeWidget>("project", "projectTree");
            checkTrue("2.2.8 the Project panel shows main.asm", tree && treeItem(tree, "main.asm"), tree ? treeTexts(tree).join(" | ") : QString());
        }
        checkTrue("2.2.8 Output: opened", output().contains(Z("\u5df2\u958b\u555f\u5c08\u6848 ") + firstSum() + "/first_sum.acproj"), output());
        QVERIFY(waitBuild());
        checkTrue("2.2.8 status OK - N ms", isOk(okStatus()), okStatus());
        check("2.2.8 Problems: 0 errors", problemsSummary(), Z("0 \u500b\u932f\u8aa4\u30010 \u500b\u8b66\u544a"));
        // 2.3 the project file
        check("2.3 first_sum.acproj", rd(firstSum() + "/first_sum.acproj"), codeBlock(chapter("02_first_project.md"), "# AssemblyCoreIDE project"));
        check("2.3 ... and guide/example_ch2", rd(firstSum() + "/first_sum.acproj"), rd(guide_ + "/example_ch2/first_sum.acproj"));
        STEP_DONE();
    }

    // 2.4: the program typed in, key by key.
    void ch2_typeProgram() {
        const QString target = rd(guide_ + "/example_ch2/main.asm");
        check("2.1 the program of the chapter is guide/example_ch2/main.asm", codeBlock(chapter("02_first_project.md"), Z("; first_sum - \u7b2c 2 \u7ae0\u7684\u624b\u6572\u7bc4\u4f8b\uff08\u53ea\u6709 Main\uff09")), target);
        check("2.1 31 lines", (long long)target.count('\n'), 31);
        QVERIFY(ed());
        ed()->setFocus();
        QTest::keyClick(ed(), Qt::Key_A, Qt::ControlModifier);            // (2.4.1) Ctrl+A, Delete
        QTest::keyClick(ed(), Qt::Key_Delete);
        check("2.4.1 the editor is empty", ed()->toPlainText(), QString());
        check("2.4.1 tab title", tabTexts().join(" | "), Z("main.asm *"));
        check("2.4.1 window title", W()->windowTitle(), Z("first_sum - AssemblyCoreIDE *"));
        // (2.4.2) after "start:" Enter indents by 4; elsewhere the indentation of the line above is kept
        typeText("start:\n");
        check("2.4.2 after a label, 4 spaces", ed()->textCursor().block().text(), Z("    "));
        typeText("MOV X\n");
        check("2.4.2 else the indentation above", ed()->textCursor().block().text(), Z("    "));
        QTest::keyClick(ed(), Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(ed(), Qt::Key_Delete);
        typeLines(target.left(target.size() - 1));
        typeLines("\n");
        check("2.4.2 what was typed", ed()->toPlainText(), target);
        QVERIFY(waitBuild());
        checkTrue("2.4.3 status OK", isOk(okStatus()), okStatus());
        check("2.4.3 Problems", problemsSummary(), Z("0 \u500b\u932f\u8aa4\u30010 \u500b\u8b66\u544a"));
        check("2.4.3 no wavy line", ed()->diagnosticSelectionCount(), 0);
        topMenu(Z("\u6a94\u6848(F)"));
        action(Z("\u5132\u5b58(S)"))->trigger();                                   // (2.4.4) Ctrl+S
        check("2.4.4 tab title", tabTexts().join(" | "), Z("main.asm"));
        check("2.4.4 window title", W()->windowTitle(), Z("first_sum - AssemblyCoreIDE"));
        check("2.4.4 main.asm on disk = guide/example_ch2/main.asm", rd(firstSum() + "/main.asm"), target);
        STEP_DONE();
    }

    // 2.5: F7 writes the 19 files.
    void ch2_build() {
        QAction* f7 = menuAction(topMenu(Z("\u5efa\u7f6e(B)")), Z("\u5efa\u7f6e(B)"));
        QVERIFY(f7);
        check("2.5 F7", f7->shortcut().toString(), Z("F7"));
        f7->trigger();
        QVERIFY(until([&] { return output().contains(Z("\u5efa\u7f6e\u6210\u529f")); }));
        QTest::qWait(100);
        checkTrue("2.5.1 status OK", isOk(okStatus()), okStatus());
        const QString out = output();
        const QString from = out.mid(out.lastIndexOf(Z("\u5efa\u7f6e\u6210\u529f")));
        QStringList got = from.split('\n');
        while (!got.isEmpty() && got.last().trimmed().isEmpty()) got.removeLast();
        QStringList want = codeBlock(chapter("02_first_project.md"), Z("\u5efa\u7f6e\u6210\u529f\uff1a0 \u500b\u932f\u8aa4\u30010 \u500b\u8b66\u544a")).replace("D:/acwork", acwork()).split('\n');
        while (!want.isEmpty() && want.last().trimmed().isEmpty()) want.removeLast();
        check("2.5.1 the Output panel after F7", got.join("\n"), want.join("\n"));
        // the 19 files, and their bytes against guide/example_ch2/out (made with asmc)
        const QStringList files = QDir(firstSum() + "/out").entryList(QDir::Files, QDir::Name);
        check("2.5.1 19 files", (long long)files.size(), 19);
        QStringList differ;
        for (const QString& f : files) {
            QFile a(firstSum() + "/out/" + f), b(guide_ + "/example_ch2/out/" + f);
            if (!a.open(QIODevice::ReadOnly) || !b.open(QIODevice::ReadOnly) || a.readAll() != b.readAll()) differ << f;
        }
        check("2.5.1 the files that differ from asmc's (source paths, simulator fetch parameters)", differ.join(" "),
              Z("first_sum.dbg.json first_sum.descriptors.json first_sum.manifest.json first_sum.validation.json"));
        {   // apart from the full path of main.asm, descriptors and manifest are the same
            for (const char* f : {"first_sum.descriptors.json", "first_sum.manifest.json"}) {
                QString a = rd(firstSum() + "/out/" + f);
                a.replace(firstSum() + "/", QString());
                check(QString("2.5.1 %1 with the path made relative").arg(f), a, rd(guide_ + "/example_ch2/out/" + f));
            }
        }
        // (2.5.3) the Listing panel
        showDock("listing");
        auto* lt = inDock<QTableWidget>("listing", "listingTable");
        QVERIFY(lt);
        auto row = [&](const QString& pc) -> QStringList {
            for (int r = 0; r < lt->rowCount(); r++)
                if (lt->item(r, 2) && lt->item(r, 2)->text() == pc) { QStringList l; for (int c = 1; c < lt->columnCount(); c++) l << (lt->item(r, c) ? lt->item(r, c)->text() : QString()); return l; }
            return {};
        };
        QStringList head;
        for (int c = 0; c < lt->columnCount(); c++) head << lt->horizontalHeaderItem(c)->text();
        check("1.4.3 the Listing columns", head.join(" | "), Z(" | \u57df | PC | \u4f4d\u5143\u7d44 | \u9031\u671f | \u6b21\u6578 | \u6307\u4ee4 | \u884c"));
        const QStringList r0 = row("000"), r11 = row("011");
        check("2.5.3 PC 000", r0.value(2) + " | " + r0.value(3) + " | " + r0.value(5) + " | " + r0.value(6), Z("00 01 | 3 | EXEC_CSR WRITE8 CTRL, 0x01 | 9"));
        check("2.5.3 PC 011", r11.value(2) + " | " + r11.value(6), Z("40 | 26"));
        STEP_DONE();
    }

    // 2.6: a misspelt label and its quick fix, an E202, a W502.
    void ch2_errors() {
        const QString good = rd(firstSum() + "/main.asm");
        retypeLine(27, "    JMP lop");                                       // (2.6.1 step 1)
        QVERIFY(waitBuild());
        check("2.6.1 status", okStatus(), Z("1 \u500b\u932f\u8aa4\u30010 \u500b\u8b66\u544a"));
        check("2.6.1 Problems summary", problemsSummary(), Z("1 \u500b\u932f\u8aa4\u30010 \u500b\u8b66\u544a"));
        const int r = problemRow("E301");
        check("2.6.1 the row", problemCell(r, 0) + " | " + problemCell(r, 1) + " | " + problemCell(r, 2) + " | " + problemCell(r, 3) + " | " + problemCell(r, 4),
              Z("\u5efa\u7f6e | E301 | undefined label 'lop' | main.asm | 27"));
        checkTrue("2.6.1 a wavy line", ed()->diagnosticSelectionCount() >= 1);
        const QString tip = hover(27, "lop");                               // (2.6.1 step 2)
        checkTrue("2.6.1 the tooltip shows the error", tip.contains("E301") && tip.contains("undefined label 'lop'"), tip);
        const QString fix = Z("\u4fee\u6b63 E301\uff1alop -> loop (undefined branch target)");
        const QStringList items = contextMenu(27, "lop", fix);            // (2.6.1 steps 3, 4)
        check("2.6.1 the first two items", items.mid(0, 3).join(" | "), fix + Z(" | \u4fee\u6b63\u6240\u6709\u53ef\u78ba\u5b9a\u4fee\u6b63\u7684\u554f\u984c | ---"));
        check("2.6.1 the last three items", items.mid(items.size() - 3).join(" | "), Z("\u8df3\u5230\u5b9a\u7fa9 | \u5c0b\u627e\u6240\u6709\u53c3\u7167 | \u91cd\u65b0\u547d\u540d\u7b26\u865f"));
        QTest::qWait(100);
        check("2.6.1 line 27 fixed", line(27), Z("    JMP loop"));
        check("2.6.1 the green notice", ed()->noticeText(), Z("\u5df2\u4fee\u6b63 1 \u500b\u554f\u984c\u3002\u5df2\u6c92\u6709\u4efb\u4f55\u554f\u984c\uff1a\u7a0b\u5f0f\u53ef\u4ee5\u57f7\u884c\u6216\u958b\u59cb\u9664\u932f\u3002"));
        checkTrue("2.6.1 it is a 'good' (green) notice", ed()->noticeKind() == CodeEditor::Notice::Good);
        checkTrue("2.6.1 Output: what was fixed", output().contains(Z("\u5df2\u4fee\u6b63 E301\uff0c\u7b2c 27 \u884c\uff1alop -> loop (undefined branch target)")), output().right(400));
        checkTrue("2.6.1 Output: nothing left", output().contains(Z("\u5df2\u6c92\u6709\u4efb\u4f55\u554f\u984c\uff1a\u7a0b\u5f0f\u53ef\u4ee5\u57f7\u884c\u6216\u958b\u59cb\u9664\u932f\u3002")));
        QVERIFY(waitBuild());
        check("2.6.1 no wavy line", ed()->diagnosticSelectionCount(), 0);
        action(Z("\u5fa9\u539f(U)"))->trigger();                                    // one undo step
        check("2.6.1 Ctrl+Z takes it back", line(27), Z("    JMP lop"));
        action(Z("\u91cd\u505a(R)"))->trigger();
        check("2.6.1 ... and Ctrl+Y redoes it", line(27), Z("    JMP loop"));
        action(Z("\u5132\u5b58(S)"))->trigger();                                    // (2.6.1 step 5)
        check("2.6.1 saved", rd(firstSum() + "/main.asm"), good);
        // 2.6.2 E202
        retypeLine(24, "    MOV CONST(5, 2) -> ALU_OPB");
        QVERIFY(waitBuild());
        const int r2 = problemRow("E202", 24);
        check("2.6.2 E202 on line 24", problemCell(r2, 2),
              Z("MAIN_CONST_POOL can only be moved to MAIN_SCRATCHPAD (spec v31 5.1): load the constant into the scratchpad first, then MOV it on to ALU_OPA / ALU_OPB"));
        // F7 with an error: no file is written, the Output says so
        const QDateTime before = QFileInfo(firstSum() + "/out/first_sum.main.bin").lastModified();
        menuAction(topMenu(Z("\u5efa\u7f6e(B)")), Z("\u5efa\u7f6e(B)"))->trigger();
        QVERIFY(until([&] { return output().contains(Z("\u5efa\u7f6e\u5931\u6557\uff1a1 \u500b\u932f\u8aa4\u30010 \u500b\u8b66\u544a")); }));
        checkTrue("2.6.2 F7 with an error writes nothing", QFileInfo(firstSum() + "/out/first_sum.main.bin").lastModified() == before);
        retypeLine(24, "    MOV MAIN_SCRATCHPAD[6..7] -> ALU_OPB");           // (2.6.2 step 3)
        action(Z("\u5132\u5b58(S)"))->trigger();
        QVERIFY(waitBuild());
        check("2.6.2 back to 0 errors", problemsSummary(), Z("0 \u500b\u932f\u8aa4\u30010 \u500b\u8b66\u544a"));
        check("2.6.2 the file", rd(firstSum() + "/main.asm"), good);
        // 2.6.3 W502
        selectLine(12, true);
        QTest::keyClick(ed(), Qt::Key_Delete);
        QVERIFY(waitBuild());
        const int r3 = problemRow("W502", 19);
        check("2.6.3 W502 on line 19", problemCell(r3, 2),
              Z("MAIN_SCRATCHPAD[4..5] is read here, but 2 of its bytes are not written on every path (write it first, or declare it with .assume / a profile reset value)"));
        checkTrue("2.6.3 status 'OK, 1 warning - N ms'", QRegularExpression(Z("^\u6210\u529f\uff0c1 \u500b\u8b66\u544a - \\d+ \u6beb\u79d2$")).match(okStatus()).hasMatch(), okStatus());
        action(Z("\u5fa9\u539f(U)"))->trigger();
        action(Z("\u5132\u5b58(S)"))->trigger();
        QVERIFY(waitBuild());
        check("2.6.3 Ctrl+Z brings the line back", rd(firstSum() + "/main.asm"), good);
        STEP_DONE();
    }

    // 2.7: hover, F12, Shift+F12, F2, completion.
    void ch2_navigation() {
        const QString good = rd(firstSum() + "/main.asm");
        check("2.7.1 hover WRITE_SP", hover(29, "WRITE_SP"), Z("WRITE_SP csr, len=N, ptr=P\nWrite MAIN_SCRATCHPAD[ptr..] to consecutive CSR bytes (Main).\n(spec 4.3)"));
        const QString h = hover(29, "RESULT");
        checkTrue("2.7.2 hover RESULT", h.contains(Z("csr RESULT = 288 (0x120)")) && h.contains(Z("1 use(s); defined at line 5")), h);
        caretTo(27, "loop", 1);                                                // (2.7.3) F12
        QTest::keyClick(ed(), Qt::Key_F12);
        check("2.7.3 F12 goes to line 14", ed()->textCursor().blockNumber() + 1, 14);
        caretTo(27, "loop", 1);                                                // (2.7.4) Shift+F12
        QTest::keyClick(ed(), Qt::Key_F12, Qt::ShiftModifier);
        QTest::qWait(50);
        {
            auto* refs = inDock<QListWidget>("references", "referencesList");
            QStringList l;
            if (refs) for (int i = 0; i < refs->count(); i++) l << refs->item(i)->text();
            checkTrue("2.7.4 the References panel lists line 27", W()->dock("references")->isVisible() && l.join("\n").contains("27"), l.join(" | "));
        }
        QString title, label, preset;
        onModal([&](QWidget* m) {                                             // (2.7.5, 2.7.6)
            auto* d = qobject_cast<QInputDialog*>(m);
            title = d->windowTitle();
            label = d->labelText();
            preset = d->textValue();
            d->setTextValue("RESULT_CSR");
            d->accept();
        }, "QInputDialog");
        caretTo(29, "RESULT", 1);
        QTest::keyClick(ed(), Qt::Key_F2);
        check("2.7.5 rename dialog title", title, Z("\u91cd\u65b0\u547d\u540d"));
        check("2.7.5 its text", label, Z("RESULT \u7684\u65b0\u540d\u7a31\uff08\u5171 1 \u8655\u4f7f\u7528\uff09\uff1a"));
        check("2.7.5 its preset", preset, Z("RESULT"));
        check("2.7.6 line 5", line(5), Z(".csr RESULT_CSR = 0x120"));
        checkTrue("2.7.6 line 29", line(29).startsWith(Z("    EXEC_CSR WRITE_SP RESULT_CSR, len=2, ptr=0")), line(29));
        check("2.7.6 status", statusMessage(), Z("\u5df2\u5728 1 \u500b\u6a94\u6848\u4e2d\u91cd\u65b0\u547d\u540d"));
        QVERIFY(waitBuild());
        onModal([&](QWidget* m) { auto* d = qobject_cast<QInputDialog*>(m); d->setTextValue("RESULT"); d->accept(); }, "QInputDialog");
        caretTo(29, "RESULT_CSR", 1);                                         // (2.7.7)
        QTest::keyClick(ed(), Qt::Key_F2);
        action(Z("\u5132\u5b58(S)"))->trigger();
        check("2.7.7 renamed back", rd(firstSum() + "/main.asm"), good);
        QVERIFY(waitBuild());
        // (2.7.8) completion on a new line after line 31
        caretTo(31);
        QTest::keyClick(ed(), Qt::Key_End);
        QTest::keyClick(ed(), Qt::Key_Return);
        check("2.7.8 the new line starts indented by 4 (the line above is)", ed()->textCursor().block().text(), Z("    "));
        QTest::keyClicks(ed(), "EXEC_CSR W");
        escPopup();
        QTest::keyClick(ed(), Qt::Key_Space, Qt::ControlModifier);
        const QStringList c = ed()->completionLabels();
        checkTrue("2.7.8 Ctrl+Space lists WRITE8 and WRITE_SP", c.contains("WRITE8") && c.contains("WRITE_SP") && popup()->isVisible(), c.join(" "));
        escPopup();
        selectLine(32, false);                                                // (2.7.9) the line deleted again
        {
            QTextCursor tc = ed()->textCursor();
            tc.setPosition(ed()->document()->findBlockByNumber(30).position() + ed()->document()->findBlockByNumber(30).length() - 1);
            tc.setPosition(ed()->document()->findBlockByNumber(31).position() + ed()->document()->findBlockByNumber(31).length() - 1, QTextCursor::KeepAnchor);
            ed()->setTextCursor(tc);
        }
        QTest::keyClick(ed(), Qt::Key_Delete);
        action(Z("\u5132\u5b58(S)"))->trigger();
        QVERIFY(waitBuild());
        check("2.7.9 Problems", problemsSummary(), Z("0 \u500b\u932f\u8aa4\u30010 \u500b\u8b66\u544a"));
        check("2.7.9 the file", rd(firstSum() + "/main.asm"), good);
        STEP_DONE();
    }

    // 2.8: debugging.
    void ch2_debug() {
        QAction* f11 = W()->debugAction("into");
        check("2.8.1 F11", f11->shortcut().toString(), Z("F11"));
        f11->trigger();                                                        // (2.8.1 step 1)
        QVERIFY2(until([&] { return dbg_->active() && !dbg_->running() && W()->debugStatusText() == Z("\u9664\u932f\uff1a\u5df2\u66ab\u505c\u65bc\u9031\u671f 0"); }, 60000), "no session after F11");
        const int b0 = stops_;
        check("2.8.1 debug field", W()->debugStatusText(), Z("\u9664\u932f\uff1a\u5df2\u66ab\u505c\u65bc\u9031\u671f 0"));
        checkTrue("2.8.1 Output: started", output().contains(Z("\u9664\u932f\u5de5\u4f5c\u968e\u6bb5\u5df2\u958b\u59cb")));
        for (const char* id : {"callstack", "breakpoints", "watch", "state"}) checkTrue(QString("2.8.1 panel %1 shown").arg(id), W()->dock(id)->isVisible());
        checkTrue("2.8.1 the cursor bar is shown", W()->findChild<QToolBar*>("cursorBar")->isVisible());
        checkTrue("2.8.1 MAIN cursor: main.asm:9", cursorText("Main").contains("main.asm:9"), cursorText("Main"));
        {
            auto marks = ed()->cursorMarks();
            checkTrue("2.8.1 the MAIN STEP mark on line 9", marks.size() >= 1 && marks[0].domain == 0 && marks[0].line == 9 && marks[0].focus);
        }
        check("2.8.1 State: cycle", stateValue(0, Z("\u9031\u671f")), Z("0"));
        check("2.8.1 State: PC", stateValue(1, Z("PC")), Z("0x00   main.asm:9"));
        check("2.8.1 State: state", stateValue(1, Z("\u72c0\u614b")), Z("\u57f7\u884c\u4e2d"));
        check("2.8.1 State: instructions", stateValue(1, Z("\u6307\u4ee4")), Z("0"));
        QAction* csrView = menuAction(topMenu(Z("\u6aa2\u8996(V)")), Z("CSR"));       // (2.8.1 step 2)
        QVERIFY(csrView);
        csrView->trigger();
        checkTrue("2.8.1 the CSR panel", W()->dock("csrs")->isVisible());
        {
            auto* t = inDock<QTableWidget>("csrs", "csrTable");
            QStringList rows;
            for (int r = 0; r < t->rowCount(); r++) rows << t->item(r, 0)->text() + " " + t->item(r, 1)->text() + " " + t->item(r, 2)->text();
            check("2.8.1 CSR rows", rows.join(" | "), Z("CTRL 0x010 0x00 | RESULT 0x120 0x00"));
        }
        f11->trigger();                                                        // (2.8.1 step 3)
        QVERIFY(waitStops(b0 + 1));
        check("2.8.1 PC after one step", stateValue(1, Z("PC")), Z("0x02   main.asm:10"));
        check("2.8.1 instructions", stateValue(1, Z("\u6307\u4ee4")), Z("1"));
        const long long c1 = stateValue(0, Z("\u9031\u671f")).toLongLong();
        checkTrue("2.8.1 the cycle is about 7,300", c1 >= 7294 && c1 < 7400, QString::number(c1));
        qInfo() << "2.8.1 cycle after the first F11 step:" << c1;
        check("2.8.1 CTRL", csrValue("CTRL"), Z("0x01"));
        {
            auto* t = inDock<QTableWidget>("csrs", "csrTable");
            checkTrue("2.8.1 CTRL marked red", t->item(0, 2)->background().color() == QColor("#c0392b"));
            auto marks = ed()->cursorMarks();
            checkTrue("2.8.1 the mark moved to line 10", !marks.empty() && marks[0].line == 10);
        }
        // 2.8.2 a breakpoint, full speed
        caretTo(29);
        W()->debugAction("breakpoint")->trigger();                            // (step 4) F9
        checkTrue("2.8.2 breakpoint on line 29", dbg_->hasLineBreakpoint(toStd(firstSum() + "/main.asm"), 29));
        check("2.8.2 the Breakpoints panel", inDock<QTableWidget>("breakpoints", "breakpointsTable")->rowCount(), 1);
        caretTo(28);                                                           // the alternative: line 28 has no code
        W()->debugAction("breakpoint")->trigger();
        check("2.8.2 F9 on line 28", statusMessage(), Z("\u8a72\u884c\u6c92\u6709\u7a0b\u5f0f\u78bc\uff1a\u4e2d\u65b7\u9ede\u5df2\u79fb\u5230\u7b2c 29 \u884c"));
        checkTrue("2.8.2 ... it acts on line 29 (here: removes the breakpoint there)", !dbg_->hasLineBreakpoint(toStd(firstSum() + "/main.asm"), 29));
        caretTo(29);
        W()->debugAction("breakpoint")->trigger();
        auto* speed = W()->findChild<QComboBox*>("speedBox");                 // (step 5)
        speed->setCurrentIndex(0);
        emit speed->activated(0);
        check("2.8.2 status: speed", statusMessage(), Z("\u6a21\u64ec\u5668\u901f\u5ea6\uff1a\u5168\u901f"));
        check("2.8.2 parameters chip", W()->findChild<QPushButton*>("paramsChip")->text(), Z("\u53c3\u6578\uff1a1 \u9805\u5df2\u66f4\u6539 *"));
        W()->debugAction("start")->trigger();                                 // (step 6) F5
        QVERIFY2(waitStops(b0 + 2), "no stop at the breakpoint");
        const long long c2 = stateValue(0, Z("\u9031\u671f")).toLongLong();
        qInfo() << "2.8.2 cycle at the breakpoint:" << c2;
        check("2.8.2 debug field", W()->debugStatusText(), Z("\u9664\u932f\uff1a\u5df2\u66ab\u505c\u65bc\u9031\u671f ") + QString::number(c2));
        check("2.8.2 the cycle (asmsim --trace: PC 0x13 at 433547)", c2, 433547LL);
        check("2.8.2 PC", stateValue(1, Z("PC")), Z("0x13   main.asm:29"));
        check("2.8.2 instructions", stateValue(1, Z("\u6307\u4ee4")), Z("56"));
        {
            auto marks = ed()->cursorMarks();
            checkTrue("2.8.2 the mark on line 29", !marks.empty() && marks[0].line == 29);
        }
        menuAction(topMenu(Z("\u6aa2\u8996(V)")), Z("\u8a18\u61b6\u9ad4"))->trigger();
        check("2.8.2 Memory: the region", inDock<QComboBox>("memory", "memoryRegion")->currentText(), Z("scratch"));
        check("2.8.2 Memory: scratch row 00", memoryRow("scratch", 0), Z("0A 00 05 00 01 00 05 00"));
        check("2.8.2 RESULT still 0", csrValue("RESULT"), Z("0x00"));
        W()->resize(1400, 900);
        if (QWidget* n = ed() ? ed()->findChild<QWidget*>("editorNotice") : nullptr) n->hide();   // the green note of 2.6.1 is gone after a few seconds for the reader
        figureParts("debug_breakpoint_first_sum", {{{W()->tabs(), QSize(900, 560)}}, {{W()->dock("state"), QSize(440, 420)}, {W()->dock("csrs"), QSize(440, 420)}}});
        showDock("csrs");
        W()->debugAction("over")->trigger();                                  // (step 7) F10
        QVERIFY(waitStops(b0 + 3));
        check("2.8.2 PC after F10", stateValue(1, Z("PC")), Z("0x15   main.asm:31"));
        check("2.8.2 instructions", stateValue(1, Z("\u6307\u4ee4")), Z("57"));
        check("2.8.2 RESULT", csrValue("RESULT"), Z("0x0A"));
        // 2.8.3 a watch expression
        {
            auto* wt = inDock<QTableWidget>("watch", "watchTable");
            QVERIFY(wt && wt->rowCount() == 1);
            wt->item(0, 0)->setText("scratch[0..1]");
            QTest::qWait(50);
            check("2.8.3 the value", wt->item(0, 1) ? wt->item(0, 1)->text() : QString(), Z("10"));
            check("2.8.3 hex", wt->item(0, 2) ? wt->item(0, 2)->text() : QString(), Z("0xa"));
            check("2.8.3 an empty row again", wt->rowCount(), 2);
            QStringList l;
            for (QLabel* lb : dockWidget("watch")->findChildren<QLabel*>()) l << lb->text();
            checkTrue("2.8.3 the hint", l.contains(Z("\u4f8b\u5982  scratch[0..1]   csr[0x120]   pc(main)   slot.valid   \uff08\u6e05\u7a7a\u6587\u5b57\u5373\u522a\u9664\u8a72\u5217\uff09")), l.join(" | "));
        }
        // 2.8.4
        W()->debugAction("stop")->trigger();                                  // (step 9)
        QTest::qWait(50);
        check("2.8.4 debug field", W()->debugStatusText(), Z("\u9664\u932f\uff1a\u672a\u555f\u52d5"));
        checkTrue("2.8.4 the cursor bar is gone", !W()->findChild<QToolBar*>("cursorBar")->isVisible());
        menuAction(topMenu(Z("\u9664\u932f(D)")), Z("\u79fb\u9664\u6240\u6709\u4e2d\u65b7\u9ede"))->trigger();   // (step 10)
        checkTrue("2.8.4 no breakpoint", !dbg_->hasLineBreakpoint(toStd(firstSum() + "/main.asm"), 29));
        f11->trigger();                                                        // (step 11)
        QVERIFY(until([&] { return dbg_->active() && !dbg_->running() && W()->debugStatusText() == Z("\u9664\u932f\uff1a\u5df2\u66ab\u505c\u65bc\u9031\u671f 0"); }, 60000));
        const int b1 = stops_;
        check("2.8.4 paused at 0", W()->debugStatusText(), Z("\u9664\u932f\uff1a\u5df2\u66ab\u505c\u65bc\u9031\u671f 0"));
        QString title, label;
        onModal([&](QWidget* m) {                                             // (steps 12, 13)
            auto* d = qobject_cast<QInputDialog*>(m);
            title = d->windowTitle();
            label = d->labelText();
            d->setTextValue("csr[0x120] == 10");
            d->accept();
        }, "QInputDialog");
        menuAction(topMenu(Z("\u9664\u932f(D)")), Z("\u57f7\u884c\u5230\u904b\u7b97\u5f0f\u6210\u7acb..."))->trigger();
        check("2.8.4 dialog title", title, Z("\u57f7\u884c\u5230"));
        check("2.8.4 dialog text", label, Z("\u7576\u4e0b\u5217\u904b\u7b97\u5f0f\u6210\u7acb\u6642\u505c\u6b62\uff08\u4f8b\u5982  csr[0x120] == 5\uff09\uff1a"));
        QVERIFY2(waitStops(b1 + 1), "Run Until did not stop");
        const long long c3 = stateValue(0, Z("\u9031\u671f")).toLongLong();
        qInfo() << "2.8.4 cycle at csr[0x120] == 10:" << c3;
        check("2.8.4 the cycle (asmsim: 433547)", c3, 433547);
        check("2.8.4 debug field", W()->debugStatusText(), Z("\u9664\u932f\uff1a\u5df2\u66ab\u505c\u65bc\u9031\u671f ") + QString::number(c3));
        check("2.8.4 PC", stateValue(1, Z("PC")), Z("0x15   main.asm:31"));
        check("2.8.4 instructions", stateValue(1, Z("\u6307\u4ee4")), Z("57"));
        check("2.8.4 RESULT", csrValue("RESULT"), Z("0x0A"));
        check("2.8.4 the expression is remembered", QString::fromStdString(settings_->get("debug.untilExpr")), Z("csr[0x120] == 10"));
        W()->debugAction("start")->trigger();                                 // (step 14)
        QTest::qWait(300);
        if (dbg_->running()) W()->debugAction("pause")->trigger();
        QVERIFY(until([&] { return !dbg_->running(); }));
        QTest::qWait(50);
        check("2.8.4 Main spins on JMP done", stateValue(1, Z("\u72c0\u614b")), Z("\u5df2\u505c\u6b62\uff08\u5728\u8df3\u5230\u81ea\u5df1\u7684\u6307\u4ee4\u4e0a\u7a7a\u8f49\uff09"));
        W()->debugAction("stop")->trigger();                                  // (step 15)
        // 2.8.5
        speed->setCurrentIndex(3);                                             // (step 16)
        emit speed->activated(3);
        check("2.8.5 speed back", speed->currentText(), Z("\u6bcf\u79d2 1000 \u9031\u671f"));
        QAction* close = topMenu(Z("\u6a94\u6848(F)"))->actions().value(3);           // (step 17)
        check("2.8.5 Close Project", close ? noAmp(close->text()) : QString(), Z("\u95dc\u9589\u5c08\u6848(P)"));
        close->trigger();
        QTest::qWait(50);
        checkTrue("2.8.5 Output: closed", output().contains(Z("\u5df2\u95dc\u9589\u5c08\u6848 first_sum")), output().right(200));
        QVERIFY(W()->welcomePage());
        auto* recent = W()->welcomePage()->findChild<QListWidget*>("welcomeRecent");
        check("2.8.5 recent projects", recent && recent->count() ? recent->item(0)->text() : QString(), Z("first_sum.acproj"));
        quit();
        const QString ini = rd(settingsPath_);
        checkTrue("2.8.5 the watch expression is kept in settings.ini", ini.contains("watchexprs.") && ini.contains("scratch[0..1]"), ini.left(400));
        STEP_DONE();
    }

private:
    // ==== Chapter 3 ====================================================================================================================
    QString tA() const { return root_ + "/work/temp_alarm"; }
    QString ex3(const QString& f) { return rd(guide_ + "/example/temp_alarm/" + f); }
    // The block of chapter 3 marked with a line "<!-- file: NAME -->" above it (other comment lines may stand between) -- the block
    // check_example.py compares with guide/example/temp_alarm/NAME.
    QString tagged(const QString& name) {
        const QStringList ls = chapter("03_full_project.md").split('\n');
        for (int i = 0; i < ls.size(); i++) {
            if (ls[i].trimmed() != "<!-- file: " + name + " -->") continue;
            int j = i + 1;
            while (j < ls.size() && ls[j].trimmed().startsWith("<!--")) j++;
            if (j >= ls.size() || !ls[j].startsWith("```")) return QString();
            QStringList out;
            for (int k = j + 1; k < ls.size() && !ls[k].startsWith("```"); k++) out << ls[k];
            return out.join('\n') + '\n';
        }
        return QString();
    }
    // The n-th (0-based) fenced block of chapter 3 that starts with `firstLine`.
    QString blockN(const QString& firstLine, int n) {
        const QStringList ls = chapter("03_full_project.md").split('\n');
        int seen = 0;
        for (int i = 0; i + 1 < ls.size(); i++) {
            if (!ls[i].startsWith("```") || ls[i + 1] != firstLine) continue;
            if (seen++ < n) continue;
            QStringList out;
            for (int j = i + 1; j < ls.size() && !ls[j].startsWith("```"); j++) out << ls[j];
            return out.join('\n') + '\n';
        }
        return QString();
    }
    void paste(const QString& text) {
        QApplication::clipboard()->setText(text);
        action(Z("\u8cbc\u4e0a(P)"))->trigger();
    }
    HardwareDesigner* hd() { return W()->currentDesigner(); }
    // A field of the form now shown in the designer, by the label in front of it.
    QWidget* formField(const QString& label) {
        auto* pages = hd()->findChild<QLineEdit*>("hwCName")->parentWidget()->parentWidget();
        auto* stack = qobject_cast<QStackedWidget*>(pages);
        QWidget* page = stack ? stack->currentWidget() : nullptr;
        if (!page) return nullptr;
        for (QFormLayout* f : page->findChildren<QFormLayout*>())
            for (int r = 0; r < f->rowCount(); r++) {
                QLayoutItem* l = f->itemAt(r, QFormLayout::LabelRole);
                QLayoutItem* v = f->itemAt(r, QFormLayout::FieldRole);
                auto* lab = l ? qobject_cast<QLabel*>(l->widget()) : nullptr;
                if (lab && v && noAmp(lab->text()) == label) return v->widget();
            }
        return nullptr;
    }
    void typeInto(QWidget* w, const QString& text) {
        auto* e = qobject_cast<QLineEdit*>(w);
        if (!e) { soft_ << "no line edit to type " + text + " into"; return; }
        e->setFocus();
        e->selectAll();
        QTest::keyClick(e, Qt::Key_Backspace);
        QTest::keyClicks(e, text);
        QTest::qWait(10);
    }
    void chooseData(QWidget* w, const QString& data) {
        auto* c = qobject_cast<QComboBox*>(w);
        if (!c) { soft_ << "no combo box for " + data; return; }
        int i = c->findData(data);
        if (i < 0) i = c->findText(data);
        if (i < 0) { soft_ << "combo box has no " + data; return; }
        c->setCurrentIndex(i);
    }
    void addComponentFromMenu(const QString& item) {
        auto* b = hd()->findChild<QToolButton*>("hwAdd");
        QAction* a = b && b->menu() ? menuAction(b->menu(), item) : nullptr;
        if (!a) { soft_ << "no Add > " + item + "  (items: " + menuItems(b ? b->menu() : nullptr).join(" | ") + ")"; return; }
        a->trigger();
        QTest::qWait(20);
    }
    QString currentTreeText() { return hd()->tree()->currentItem() ? hd()->tree()->currentItem()->text(0) : QString(); }
    void settle() { if (hd()) hd()->flush(); QTest::qWait(250); }
    QString designerText(const char* name) { auto* e = hd()->findChild<QPlainTextEdit*>(name); return e ? e->toPlainText() : QString("<no %1>").arg(name); }
    QString designerSummary() { auto* l = hd()->findChild<QLabel*>("hwSummary"); return l ? l->text() : QString(); }
    // The right-button menu of the Project panel on an item: its items, and `pick` chosen.
    QStringList projectMenu(const QString& itemText, const QString& pick) {
        auto* tree = inDock<QTreeWidget>("project", "projectTree");
        QTreeWidgetItem* it = tree ? treeItem(tree, itemText) : nullptr;
        if (!it) { soft_ << "no project item " + itemText; return {}; }
        QStringList items;
        auto* t = new QTimer(this);
        t->setInterval(20);
        connect(t, &QTimer::timeout, this, [t, &items, pick] {
            auto* m = qobject_cast<QMenu*>(QApplication::activePopupWidget());
            if (!m) return;
            t->stop();
            t->deleteLater();
            QAction* chosen = nullptr;
            for (QAction* a : m->actions()) { if (!a->isSeparator()) items << noAmp(a->text()); if (noAmp(a->text()) == pick) chosen = a; }
            if (chosen) { m->setActiveAction(chosen); QTest::keyClick(m, Qt::Key_Return); } else QTest::keyClick(m, Qt::Key_Escape);
        });
        t->start();
        emit tree->customContextMenuRequested(tree->visualItemRect(it).center());
        QTest::qWait(30);
        return items;
    }
    void gotoLine(int n) {
        onModal([n](QWidget* m) { auto* d = qobject_cast<QInputDialog*>(m); d->setIntValue(n); d->accept(); }, "QInputDialog");
        action(Z("\u8df3\u5230\u884c(G)..."))->trigger();
    }
    IsaTopView* isaTop() {
        QWidget* sim = W()->openSimulator();
        for (QScrollArea* a : sim->findChildren<QScrollArea*>()) if (auto* v = dynamic_cast<IsaTopView*>(a)) return v;
        return nullptr;
    }

private slots:
    // 3.0 / 3.1: a new project from the template "Peri reads, Main uses".
    void ch3_wizard() {
        {
            QFile f(settingsPath_);
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write("ui.language = zh_TW\n");
        }
        launch();
        checkTrue("3.0.1 the Welcome page at the first start", W()->welcomePage() != nullptr);
        onModal([&](QWidget* m) {
            auto* w = qobject_cast<QWizard*>(m);
            if (!w) return;
            check("3.1.1 title", w->windowTitle(), Z("\u65b0\u589e\u5c08\u6848"));
            check("3.1.1 page 1", w->currentPage()->title() + " / " + w->currentPage()->subTitle(), Z("\u8d77\u9ede / \u9078\u64c7\u4e00\u500b\u7bc4\u672c\uff0c\u6216\u8907\u88fd\u4e00\u500b\u7bc4\u4f8b\u5c08\u6848\u3002"));
            auto* list = w->findChild<QTreeWidget*>("starterList");
            check("3.1.2 27 sample projects", list->topLevelItem(1)->childCount(), 27LL);
            check("3.1.2 the first item is chosen", list->currentItem()->text(0), Z("\u6700\u5c0f\u7a0b\u5f0f"));
            list->setCurrentItem(list->topLevelItem(0)->child(1));            // (3.1.3)
            check("3.1.3 the description", w->findChild<QLabel*>("starterDescription")->text(), Z("Peri \u8b80\u611f\u6e2c\u5668\u4e26\u767c\u4f48\u6578\u503c\uff1bMain \u53d6\u7528\u5f8c\u8655\u7406\u3002"));
            w->resize(760, 560);
            figure("wizard_start_from", w);
            w->button(QWizard::NextButton)->click();
            check("3.1.4 page 2", w->currentPage()->title(), Z("\u540d\u7a31\u8207\u4f4d\u7f6e"));
            auto* name = w->findChild<QLineEdit*>("projectName");
            auto* loc = w->findChild<QLineEdit*>("projectLocation");
            check("3.1.4 the name", name->text(), Z("peri_main"));
            check("3.1.4 the location", loc->text(), QString());
            check("3.1.4 the hint", w->findChild<QLabel*>("locationHint")->text(), Z("\u8acb\u9078\u64c7\u5c08\u6848\u8981\u653e\u7684\u8cc7\u6599\u593e"));
            name->clear();
            QTest::keyClicks(name, "temp_alarm");
            QTest::keyClicks(loc, root_ + "/work");
            check("3.1.4 the preview", w->findChild<QLabel*>("projectFolderPreview")->text(), Z("\u5c08\u6848\u8cc7\u6599\u593e\u6703\u662f\uff1a") + tA());
            {   // the figure shows the manual's D:/work, not the test's temporary folder
                const QString real = loc->text();
                loc->setText("D:/work");
                figure("wizard_name_location", w);
                loc->setText(real);
            }
            w->button(QWizard::NextButton)->click();
            check("3.1.5 page 3", w->currentPage()->title() + " / " + w->currentPage()->subTitle(), Z("\u6458\u8981 / \u6309\u300c\u5efa\u7acb\u300d\u624d\u6703\u5beb\u5165\u9019\u4e9b\u6a94\u6848\uff0c\u5728\u90a3\u4e4b\u524d\u4ec0\u9ebc\u90fd\u4e0d\u6703\u5beb\u3002"));
            check("3.1.5 the files", w->findChild<QPlainTextEdit*>("summaryFiles")->toPlainText(), tA() + "/temp_alarm.acproj\n" + tA() + "/main.asm");
            checkTrue("3.1.5 the head says 2 files", w->findChild<QLabel*>("summaryHead")->text().endsWith(Z("\u6a94\u6848\uff082 \u500b\uff09\uff1a")));
            w->button(QWizard::FinishButton)->click();
        }, "QWizard");
        QAction* np = topMenu(Z("\u6a94\u6848(F)"))->actions().value(0);
        np->trigger();                                                          // (3.1.1) File > New Project...
        QVERIFY(ws_->hasProject());
        checkTrue("3.1.6 .acide/drafts", QFileInfo(tA() + "/.acide/drafts").isDir());
        checkTrue("3.1.6 Output: opened", output().contains(Z("\u5df2\u958b\u555f\u5c08\u6848 ") + tA() + "/temp_alarm.acproj"));
        checkTrue("3.1.6 the Welcome page closed", !W()->welcomePage());
        check("3.1.6 main.asm open", tabTexts().join(" | "), Z("main.asm"));
        {
            auto* tree = inDock<QTreeWidget>("project", "projectTree");
            check("3.1.6 the Project panel", treeTexts(tree).join(" > "), Z("temp_alarm > \u539f\u59cb\u78bc > main.asm"));
        }
        check("3.1.6 the project file", rd(tA() + "/temp_alarm.acproj"), blockN("# AssemblyCoreIDE project", 0));
        check("3.1.6 the template's main.asm", rd(tA() + "/main.asm"), codeBlock(chapter("03_full_project.md"), "; temp_alarm - AssemblyCore project"));
        menuAction(topMenu(Z("\u5efa\u7f6e(B)")), Z("\u5efa\u7f6e(B)"))->trigger();             // (3.1.7) F7
        QVERIFY(until([&] { return output().contains(Z("\u5efa\u7f6e\u6210\u529f\uff1a0 \u500b\u932f\u8aa4\u30010 \u500b\u8b66\u544a")); }));
        checkTrue("3.1.7 Output: wrote ...main.bin", output().contains(Z("  \u5df2\u5beb\u51fa ") + tA() + "/out/temp_alarm.main.bin"));
        QVERIFY(waitBuild());
        checkTrue("3.1.7 status", isOk(okStatus()), okStatus());
        STEP_DONE();
    }

    // 3.2: the Hardware Designer.
    void ch3_hardware() {
        QString title, dir, filter;
        onModal([&](QWidget* m) {
            auto* d = qobject_cast<QFileDialog*>(m);
            title = d->windowTitle();
            dir = QDir::cleanPath(d->directory().absolutePath());
            filter = d->nameFilters().join(";");
            acceptFile(d, tA() + "/board");                                    // no extension: the IDE adds .achw
        }, "QFileDialog");
        QMenu* hwMenu = menuAction(topMenu(Z("\u6a94\u6848(F)")), Z("\u786c\u9ad4(H)"))->menu();
        menuAction(hwMenu, Z("\u65b0\u589e\u786c\u9ad4\u63cf\u8ff0(N)..."))->trigger();             // (3.2.1 step 1)
        check("3.2.1 the dialog title", title, Z("\u65b0\u589e\u786c\u9ad4\u63cf\u8ff0"));
        check("3.2.1 it opens in the project folder", dir, tA());
        check("3.2.1 the type", filter, Z("\u786c\u9ad4\u63cf\u8ff0 (*.achw)"));
        for (const char* f : {"board.achw", "board.gen.inc", "board.gen.env.cfg"}) checkTrue(QString("3.2.1 wrote %1").arg(f), QFile::exists(tA() + "/" + f));
        checkTrue("3.2.1 Output", output().contains(Z("\u5df2\u5efa\u7acb\u786c\u9ad4\u63cf\u8ff0 ") + tA() + "/board.achw"));
        QVERIFY(hd());
        check("3.2.1 the tab", W()->tabs()->tabText(W()->tabs()->currentIndex()), Z("\u786c\u9ad4: board.achw"));
        {
            QStringList top;
            for (int i = 0; i < hd()->tree()->topLevelItemCount(); i++) top << hd()->tree()->topLevelItem(i)->text(0);
            check("3.2.1 the component tree", top.join(" | "), Z("\u677f\u5b50: board | \u5e38\u6578 | CSR \u66ab\u5b58\u5668 | I2C \u88dd\u7f6e | Sensor \u5b9a\u7fa9 | \u670d\u52d9 | \u6a21\u64ec\u5668\u74b0\u5883 | \u88dd\u7f6e\u8cc7\u6599\u4f86\u6e90 | \u76ee\u6a19 profile | \u7d44\u8b6f\u5668\u884c (0)"));
            auto* bottom = hd()->findChild<QTabWidget*>("hwBottom");
            QStringList t;
            for (int i = 0; bottom && i < bottom->count(); i++) t << bottom->tabText(i);
            check("3.2.1 the bottom tabs", t.join(" | "), Z("\u554f\u984c | \u7522\u751f\u7684\u5b9a\u7fa9\u6a94\uff08.inc\uff09 | \u7522\u751f\u7684\u74b0\u5883\u6a94"));
            auto* tree = inDock<QTreeWidget>("project", "projectTree");
            check("3.2.1 the Project panel", treeTexts(tree).join(" > "), Z("temp_alarm > \u539f\u59cb\u78bc > board.gen.inc > main.asm > \u786c\u9ad4 > board.achw > \u74b0\u5883 > board.gen.env.cfg"));
        }
        check("3.2.1 temp_alarm.acproj", rd(tA() + "/temp_alarm.acproj"), blockN("# AssemblyCoreIDE project", 1));

        // (a) three named values
        const char* equs[][2] = {{"PERI_DONE", "0x01"}, {"PERI_RESET", "0x04"}, {"PERI_TIMER_START", "0x08"}};
        for (auto& e : equs) {
            addComponentFromMenu(Z("\u5177\u540d\u6578\u503c\uff08.equ\uff09"));
            check("3.2.2a a new value", currentTreeText(), Z("NEW_VALUE  =  0"));
            typeInto(formField(Z("\u540d\u7a31")), e[0]);
            typeInto(formField(Z("\u6578\u503c\uff08\u904b\u7b97\u5f0f\uff09")), e[1]);
            settle();
            check(QString("3.2.2a tree %1").arg(e[0]), currentTreeText(), QString("%1  =  %2").arg(e[0], e[1]));
        }
        // (b) six CSRs
        struct Csr { const char* name; const char* addr; const char* kind; const char* desc; int reset; };
        const Csr csrs[] = {{"PERI_CTRL", "0x302", "action", "", -1}, {"PERI_TPER", "0x310", "value", "", -1}, {"PERI_TPER_H", "0x311", "ram", "", -1},
                            {"TEMP_Q4_L", "0x130", "ram", "temperature in 0.0625 degC steps, low byte", -1},
                            {"TEMP_Q4_H", "0x131", "ram", "temperature in 0.0625 degC steps, high byte", -1},
                            {"TEMP_ALARM", "0x132", "ram", "0xFF until the first reading, then 1 at or above the limit, else 0", 255}};
        for (const Csr& c : csrs) {
            addComponentFromMenu(Z("CSR \u66ab\u5b58\u5668"));
            checkTrue("3.2.2b a new CSR is NEW_CSR ... (ram)", currentTreeText().startsWith("NEW_CSR") && currentTreeText().endsWith("(ram)"), currentTreeText());
            typeInto(formField(Z("\u540d\u7a31")), c.name);
            typeInto(formField(Z("\u4f4d\u5740")), c.addr);
            chooseData(formField(Z("\u7a2e\u985e")), c.kind);
            if (*c.desc) typeInto(formField(Z("\u8aaa\u660e")), QString::fromLatin1(c.desc));
            if (c.reset >= 0) qobject_cast<QSpinBox*>(formField(Z("\u91cd\u7f6e\u503c")))->setValue(c.reset);
            if (QString(c.name) == "PERI_CTRL") {
                auto* bits = hd()->findChild<QTableWidget*>("hwBits");
                QStringList head;
                for (int col = 0; col < bits->columnCount(); col++) head << bits->horizontalHeaderItem(col)->text();
                check("3.2.2b the bit table", head.join(" | "), Z("\u4f4d\u5143 | \u6a21\u64ec\u5668\uff1a\u52d5\u4f5c\uff0f\u904b\u7b97\u5f0f | \u7d44\u8b6f\u5668\u89d2\u8272\uff08.csrbit\uff09"));
                qobject_cast<QComboBox*>(bits->cellWidget(0, 1))->setCurrentText("done_set");
                qobject_cast<QComboBox*>(bits->cellWidget(2, 1))->setCurrentText("service_reset");
                qobject_cast<QComboBox*>(bits->cellWidget(3, 1))->setCurrentText("timer_start");
                chooseData(bits->cellWidget(3, 2), "timer_start");
            }
            if (QString(c.name) == "PERI_TPER") {
                auto* bind = qobject_cast<QComboBox*>(formField(Z("\u8a0a\u865f\uff08bind\uff09")));
                if (bind) bind->setCurrentText("timer_period"); else soft_ << "no Signal (bind) field";
                if (auto* b = qobject_cast<QSpinBox*>(formField(Z("\u8a0a\u865f\u7684\u4f4d\u5143\u7d44\u6578")))) b->setValue(2); else soft_ << "no Bytes of the signal field";
            }
            if (QString(c.name) == "PERI_TPER_H") {
                QCheckBox* sim = nullptr;
                for (QCheckBox* cb : hd()->findChildren<QCheckBox*>()) if (cb->isVisible() && cb->text().startsWith(Z("\u6a21\u64ec\u5668\u6709\u9019\u500b\u66ab\u5b58\u5668"))) sim = cb;
                checkTrue("3.2.2b the check box 'The simulator has this register'", sim && sim->isChecked());
                if (sim) sim->setChecked(false);
            }
            settle();
            check(QString("3.2.2b tree %1").arg(c.name), currentTreeText(), QString("%1  %2  (%3)").arg(c.name, c.addr, c.kind));
        }
        hd()->select("csr", "PERI_CTRL");
        W()->resize(1000, 720);
        figure("hw_designer_peri_ctrl", hd());
        // (c) the sensor definition from lib/sensors
        QString sTitle, sDir;
        onModal([&](QWidget* m) {
            auto* d = qobject_cast<QFileDialog*>(m);
            sTitle = d->windowTitle();
            sDir = QDir::cleanPath(d->directory().absolutePath());
            acceptFile(d, sDir + "/TMP102.achw");
        }, "QFileDialog");
        addComponentFromMenu(Z("\u5f9e\u6a94\u6848\u532f\u5165 Sensor \u5b9a\u7fa9..."));
        check("3.2.2c the dialog", sTitle, Z("\u532f\u5165 Sensor \u5b9a\u7fa9"));
        checkTrue("3.2.2c it opens in lib/sensors", sDir.endsWith("/lib/sensors"), sDir);
        settle();
        {
            QTreeWidgetItem* s = treeItem(hd()->tree(), Z("TMP102  (\u6eab\u5ea6)"));
            checkTrue("3.2.2c the tree", s != nullptr, treeTexts(hd()->tree()).join(" | "));
            hd()->select("sensor", "TMP102");
            auto* type = qobject_cast<QComboBox*>(hd()->findChild<QWidget*>("hwSnType"));
            check("3.2.2c type", type ? type->currentText() : QString(), Z("\u6eab\u5ea6"));
            check("3.2.2c unit", qobject_cast<QLineEdit*>(hd()->findChild<QWidget*>("hwSnUnit"))->text(), Z("degC"));
            check("3.2.2c default address", qobject_cast<QLineEdit*>(hd()->findChild<QWidget*>("hwSnAddr"))->text(), Z("0x48"));
            auto* fields = hd()->findChild<QTableWidget*>("hwSnFields");
            QStringList cells;
            for (int c = 0; fields && c < fields->columnCount(); c++) {
                QWidget* cw = fields->cellWidget(0, c);
                cells << (cw && qobject_cast<QComboBox*>(cw) ? qobject_cast<QComboBox*>(cw)->currentText() : fields->item(0, c) ? fields->item(0, c)->text() : QString());
            }
            check("3.2.2c the field row", cells.join(" | "), Z("temp | 0x00 | s16be | 0.00390625 |  |  | ramp from=20 to=30 time=27000000 hold + noise amp=0.05"));
            check("3.2.2c other keys", qobject_cast<QPlainTextEdit*>(hd()->findChild<QWidget*>("hwSnKeys"))->toPlainText().trimmed(), Z("measure = continuous period=6750000"));
        }
        // (d) the I2C device
        addComponentFromMenu(Z("I2C \u88dd\u7f6e"));
        check("3.2.2d a new device", currentTreeText(), Z("new_device  0x50  - DeviceMap 0"));
        typeInto(formField(Z("\u540d\u7a31")), "tmp102");
        check("3.2.2d the DeviceMap name follows", qobject_cast<QLineEdit*>(formField(Z("DeviceMap \u540d\u7a31\uff08EXEC_XFER dev=...\uff09")))->text(), Z("DEV_NEW_DEVICE"));
        typeInto(formField(Z("DeviceMap \u540d\u7a31\uff08EXEC_XFER dev=...\uff09")), "DEV_TMP102");
        check("3.2.2d DeviceMap entry 0", qobject_cast<QComboBox*>(formField(Z("DeviceMap")))->currentText(), Z("DeviceMap \u9805\u76ee 0"));
        chooseData(formField(Z("\u7a2e\u985e")), "virtual");
        chooseData(formField(Z("Sensor \u5b9a\u7fa9")), "TMP102");
        check("3.2.2d the address from the definition", qobject_cast<QLineEdit*>(formField(Z("I2C \u4f4d\u5740\uff087 \u4f4d\u5143\uff09")))->text(), Z("0x48"));
        {
            auto* regs = hd()->findChild<QTableWidget*>("hwRegs");
            hd()->findChild<QPushButton*>("hwRegAdd")->click();
            const int r = regs->rowCount() - 1;
            check("3.2.2d the new row", qobject_cast<QComboBox*>(regs->cellWidget(r, 0))->currentText() + " | " + regs->item(r, 1)->text() + " | " + regs->item(r, 2)->text(), Z("init | 0x00 | 0x00"));
            qobject_cast<QComboBox*>(regs->cellWidget(r, 0))->setCurrentText("gen");
            regs->item(r, 1)->setText("temp");
            regs->item(r, 2)->setText("table 0:25, 20000000:35, 40000000:22 step");
        }
        settle();
        check("3.2.2d tree", currentTreeText(), Z("tmp102  0x48  - DeviceMap 0"));
        figure("hw_designer_device_tmp102", hd());
        checkTrue("3.2.2d no problem with tmp102", !designerSummary().contains("tmp102"), designerSummary());
        const QString inc = designerText("hwInc"), env = designerText("hwEnv");
        checkTrue("3.2.2d .inc: .devmap", inc.contains(".devmap 0, I2C, 0x48, DEV_TMP102"), inc);
        checkTrue("3.2.2d .inc: TMP102_TEMP", inc.contains(".equ TMP102_TEMP = 0x00    ; tmp102: TMP102"), inc);
        for (const char* l : {"[device tmp102]", "addr = 0x48", "kind = virtual", "measure = continuous period=6750000", "field temp = 0x00 s16be scale=0.00390625 unit=degC",
                              "gen temp = table 0:25, 20000000:35, 40000000:22 step"})
            checkTrue(QString("3.2.2d environment: %1").arg(l), env.contains(l), env);
        // (e) the service
        addComponentFromMenu(Z("\u670d\u52d9"));
        check("3.2.2e a new service", currentTreeText(), Z("NEW_SERVICE  id 1"));
        typeInto(formField(Z("\u540d\u7a31")), "SID_TEMP_RAW");
        qobject_cast<QSpinBox*>(formField(Z("\u670d\u52d9 id\uff081..15\uff09")))->setValue(1);
        qobject_cast<QSpinBox*>(formField(Z("\u8cc7\u6599\u4f4d\u5143\u7d44\u6578")))->setValue(2);
        chooseData(formField(Z("\u7dda\u4e0a\u4f4d\u5143\u7d44\u5e8f")), "B");
        check("3.2.2e the wire item", qobject_cast<QComboBox*>(formField(Z("\u7dda\u4e0a\u4f4d\u5143\u7d44\u5e8f")))->currentText(), Z("big - \u9ad8\u4f4d\u5143\u7d44\u5148\uff08\u611f\u6e2c\u5668\u9001\u51fa\u7684\u9806\u5e8f\uff09"));
        typeInto(formField(Z("\u8aaa\u660e")), "TMP102 temperature register, hi lo (12-bit value left-justified)");
        // (f) the board
        hd()->tree()->setCurrentItem(hd()->tree()->topLevelItem(0));
        typeInto(formField(Z("\u540d\u7a31")), "temp_alarm_board");
        typeInto(formField(Z("\u8aaa\u660e")), "TMP102 on I2C, Main converts the reading and raises an over-temperature alarm");
        settle();
        check("3.2.2f no problems", designerSummary(), Z("\u6c92\u6709\u554f\u984c"));
        action(Z("\u5132\u5b58(S)"))->trigger();                                    // Ctrl+S
        QVERIFY(waitBuild());
        {
            const int r = problemRow("E104", 5);
            check("3.2.2 E104 in main.asm line 5", problemCell(r, 2) + " | " + problemCell(r, 3), Z("DeviceMap[0] is already defined | main.asm"));
            check("3.2.2 1 error", problemsSummary(), Z("1 \u500b\u932f\u8aa4\u30010 \u500b\u8b66\u544a"));
        }
        // 3.2.3 the three files, as the chapter shows them and as guide/example has them
        for (const char* f : {"board.achw", "board.gen.inc", "board.gen.env.cfg"}) {
            check(QString("3.2.3 %1 = the chapter").arg(f), rd(tA() + "/" + f), tagged(f));
            check(QString("3.2.3 %1 = guide/example").arg(f), rd(tA() + "/" + f), ex3(f));
        }
        hd()->findChild<QTabWidget*>("hwBottom")->setCurrentIndex(1);
        figure("hw_designer_generated_inc", hd());
        STEP_DONE();
    }

    // 3.3: peri.asm (Project panel > New Source File...), app.inc (File > New File...), main.asm replaced.
    void ch3_sources() {
        QString title;
        onModal([&](QWidget* m) {
            auto* d = qobject_cast<QFileDialog*>(m);
            title = d->windowTitle();
            acceptFile(d, tA() + "/peri.asm");
        }, "QFileDialog");
        const QStringList items = projectMenu("temp_alarm", Z("\u65b0\u589e\u539f\u59cb\u78bc\u6a94\u6848..."));
        checkTrue("3.3.1 the root's menu has New Source File... / New Scenario...", items.contains(Z("\u65b0\u589e\u539f\u59cb\u78bc\u6a94\u6848...")) && items.contains(Z("\u65b0\u589e\u60c5\u5883...")), items.join(" | "));
        check("3.3.1 the dialog title", title, Z("\u5728\u5c08\u6848\u4e2d\u65b0\u589e\u6a94\u6848"));
        checkTrue("3.3.1 Output", output().contains(Z("\u5df2\u628a peri.asm \u52a0\u9032\u5c08\u6848")), output().right(300));
        check("3.3.1 peri.asm opened", W()->tabs()->tabText(W()->tabs()->currentIndex()), Z("peri.asm"));
        check("3.3.1 peri.asm is the last source", QString::fromStdString(ws_->project().sources.back()), Z("peri.asm"));
        paste(tagged("peri.asm"));
        action(Z("\u5132\u5b58(S)"))->trigger();
        // app.inc
        onModal([&](QWidget* m) {
            auto* d = qobject_cast<QFileDialog*>(m);
            title = d->windowTitle();
            acceptFile(d, tA() + "/app.inc");
        }, "QFileDialog");
        QAction* nf = action(Z("\u65b0\u589e\u6a94\u6848(F)..."));
        check("3.3.2 New File shortcut", nf->shortcut().toString(), Z("Ctrl+N"));
        nf->trigger();
        check("3.3.2 the dialog title", title, Z("\u65b0\u589e\u6a94\u6848"));
        check("3.3.2 app.inc opened", W()->tabs()->tabText(W()->tabs()->currentIndex()), Z("app.inc"));
        checkTrue("3.3.2 app.inc is not a source", std::find(ws_->project().sources.begin(), ws_->project().sources.end(), std::string("app.inc")) == ws_->project().sources.end());
        paste(tagged("app.inc"));
        action(Z("\u5132\u5b58(S)"))->trigger();
        // main.asm
        W()->openFile(toStd(tA() + "/main.asm"));
        QTest::keyClick(ed(), Qt::Key_A, Qt::ControlModifier);
        paste(tagged("main.asm"));
        action(Z("\u5132\u5b58(S)"))->trigger();
        QVERIFY(waitBuild());
        check("3.3.3 0 errors, 0 warnings", problemsSummary(), Z("0 \u500b\u932f\u8aa4\u30010 \u500b\u8b66\u544a"));
        checkTrue("3.3.3 status", isOk(okStatus()), okStatus());
        for (const char* f : {"peri.asm", "app.inc", "main.asm"}) check(QString("3.3 %1 = guide/example").arg(f), rd(tA() + "/" + f), ex3(f));
        STEP_DONE();
    }

    // 3.4: F7 and the Build Summary.
    void ch3_build() {
        const int before = output().size();
        menuAction(topMenu(Z("\u5efa\u7f6e(B)")), Z("\u5efa\u7f6e(B)"))->trigger();
        QVERIFY(until([&] { return output().mid(before).contains(Z("\u5efa\u7f6e\u6210\u529f\uff1a0 \u500b\u932f\u8aa4\u30010 \u500b\u8b66\u544a")); }));
        QTest::qWait(100);
        const QStringList lines = output().mid(before).split('\n');
        int wrote = 0;
        for (const QString& l : lines) if (l.startsWith(Z("  \u5df2\u5beb\u51fa ") + tA() + "/out/temp_alarm.")) wrote++;
        check("3.4 22 files written", wrote, 22);
        checkTrue("3.4 the WCET line", lines.contains(Z("  WCET convert\uff1a52905 \u500b\u9031\u671f\uff08\u57f7\u884c 21 \uff0b \u53d6\u6307 52884\uff09")), lines.join("\n"));
        checkTrue("3.4 planning only", output().mid(before).contains(Z("  WCET \u50c5\u4f9b\u898f\u5283\uff0c\u4e0d\u662f\u4fdd\u8b49\u503c\uff1a\u5c31\u7dd2\u7b49\u7d1a\u70ba L0")));
        checkTrue("3.4 the fetch model", lines.contains(Z("  \u53d6\u6307\u6642\u9593\u7684\u7b97\u6cd5\uff1aI2C EEPROM, one read per region, 400000 Hz\u3002\u4e0d\u542b\u7b49\u5f85\u53e6\u4e00\u500b sequencer\uff08\u5171\u7528\u532f\u6d41\u6392\u3001\u4ef2\u88c1\u5668\uff09\u7684\u6642\u9593\u3002")), lines.join("\n"));
        checkTrue("3.4 status", isOk(okStatus()), okStatus());
        showDock("summary");
        auto* head = inDock<QLabel>("summary", "summaryHead");
        auto* tree = inDock<QTreeWidget>("summary", "summaryTree");
        auto* verdict = inDock<QLabel>("summary", "summaryVerdict");
        checkTrue("3.4 the head", head && head->text().startsWith(Z("\u5efa\u7f6e\u6210\u529f\u30fb0 \u500b\u932f\u8aa4\u30010 \u500b\u8b66\u544a")), head ? head->text() : QString());
        QStringList groups;
        for (int i = 0; tree && i < tree->topLevelItemCount(); i++) groups << tree->topLevelItem(i)->text(0);
        qInfo().noquote() << "3.4 summary groups:" << groups.join(" | ");
        auto rowText = [&](const QString& id) {
            for (QTreeWidgetItemIterator it(tree); *it; ++it)
                if ((*it)->data(0, Qt::UserRole).toString() == id) { QStringList l; for (int c = 0; c < tree->columnCount(); c++) l << (*it)->text(c); return l.join(" | "); }
            return QString("<no %1>").arg(id);
        };
        for (const char* id : {"main.image", "main.code", "peri.image", "peri.code", "sram.total", "eeprom", "table.MainMoveDesc_32b"}) qInfo().noquote() << "  " << id << rowText(id);
        checkTrue("3.4 Main image 101 / 2048", rowText("main.image").contains("101") && rowText("main.image").contains("2048"), rowText("main.image"));
        checkTrue("3.4 Main code 29 / 256", rowText("main.code").contains("29") && rowText("main.code").contains("256"), rowText("main.code"));
        checkTrue("3.4 Peri image 33", rowText("peri.image").contains("33"), rowText("peri.image"));
        checkTrue("3.4 Peri code 16", rowText("peri.code").contains("16"), rowText("peri.code"));
        checkTrue("3.4 SRAM 35 / 1024", rowText("sram.total").contains("35") && rowText("sram.total").contains("1024"), rowText("sram.total"));
        checkTrue("3.4 EEPROM 134 / 65536", rowText("eeprom").contains("134") && rowText("eeprom").contains("65536"), rowText("eeprom"));
        checkTrue("3.4 the fullest table first: MainMoveDesc_32b 12 / 64", tree->topLevelItemCount() > 1 && tree->topLevelItem(1)->childCount() > 0 &&
                  tree->topLevelItem(1)->child(0)->data(0, Qt::UserRole).toString() == "table.MainMoveDesc_32b" && rowText("table.MainMoveDesc_32b").contains("12"), rowText("table.MainMoveDesc_32b"));
        {
            QString wcet;
            for (QTreeWidgetItemIterator it(tree); *it; ++it) if ((*it)->text(0).contains("convert")) { for (int c = 0; c < tree->columnCount(); c++) wcet += (*it)->text(c) + " | "; }
            checkTrue("3.4 WCET convert 52905", wcet.contains("52905"), wcet);
        }
        check("3.4 the last line", verdict ? verdict->text() : QString(), Z("\u5168\u90e8\u653e\u5f97\u4e0b\u3002"));
        figureParts("build_summary", {{{W()->dock("summary"), QSize(900, 520)}}});
        STEP_DONE();
    }

    // 3.5: the two scenario files.
    void ch3_scenarios() {
        for (const char* n : {"temp_alarm.scn", "breakpoints.scn"}) {
            QString title;
            onModal([&, n](QWidget* m) {
                auto* d = qobject_cast<QFileDialog*>(m);
                title = d->windowTitle();
                acceptFile(d, tA() + "/" + n);
            }, "QFileDialog");
            projectMenu("temp_alarm", Z("\u65b0\u589e\u60c5\u5883..."));
            check("3.5.1 the dialog", title, Z("\u5728\u5c08\u6848\u4e2d\u65b0\u589e\u6a94\u6848"));
            checkTrue(QString("3.5.1 Output: added %1").arg(n), output().contains(Z("\u5df2\u628a ") + n + Z(" \u52a0\u9032\u5c08\u6848")));
            check(QString("3.5.1 %1 opened").arg(n), W()->tabs()->tabText(W()->tabs()->currentIndex()), QString(n));
            paste(tagged(n));
            action(Z("\u5132\u5b58(S)"))->trigger();
            check(QString("3.5 %1 = guide/example").arg(n), rd(tA() + "/" + n), ex3(n));
        }
        auto* tree = inDock<QTreeWidget>("project", "projectTree");
        checkTrue("3.5.1 the Scenarios group", treeTexts(tree).join(" > ").contains(Z("\u60c5\u5883 > temp_alarm.scn > breakpoints.scn")), treeTexts(tree).join(" > "));
        check("3.5 temp_alarm.acproj = the chapter", rd(tA() + "/temp_alarm.acproj"), tagged("temp_alarm.acproj"));
        check("3.5 temp_alarm.acproj = guide/example", rd(tA() + "/temp_alarm.acproj"), ex3("temp_alarm.acproj"));
        STEP_DONE();
    }

    // 3.6: a breakpoint in Peri and one in Main.
    void ch3_debug() {
        auto* speed = W()->findChild<QComboBox*>("speedBox");                   // (3.6.1) full speed
        speed->setCurrentIndex(0);
        emit speed->activated(0);
        auto* tree = inDock<QTreeWidget>("project", "projectTree");
        emit tree->itemActivated(treeItem(tree, "peri.asm"), 0);                // (3.6.2) double-click peri.asm, Ctrl+G 10, F9
        check("3.6.2 peri.asm in front", W()->tabs()->tabText(W()->tabs()->currentIndex()), Z("peri.asm"));
        gotoLine(10);
        check("3.6.2 Ctrl+G 10", ed()->textCursor().blockNumber() + 1, 10);
        W()->debugAction("breakpoint")->trigger();
        checkTrue("3.6.2 breakpoint peri.asm:10", dbg_->hasLineBreakpoint(toStd(tA() + "/peri.asm"), 10));
        emit tree->itemActivated(treeItem(tree, "main.asm"), 0);                // (3.6.3)
        gotoLine(20);                                                            // the line of take: has no code
        W()->debugAction("breakpoint")->trigger();
        check("3.6.3 F9 on take:", statusMessage(), Z("\u8a72\u884c\u6c92\u6709\u7a0b\u5f0f\u78bc\uff1a\u4e2d\u65b7\u9ede\u5df2\u79fb\u5230\u7b2c 21 \u884c"));
        checkTrue("3.6.3 ... the breakpoint is on line 21", dbg_->hasLineBreakpoint(toStd(tA() + "/main.asm"), 21));
        W()->debugAction("breakpoint")->trigger();                              // (F9 again on the same line takes it away; Ctrl+G 21 + F9 as the manual says)
        gotoLine(21);
        W()->debugAction("breakpoint")->trigger();
        checkTrue("3.6.3 breakpoint main.asm:21", dbg_->hasLineBreakpoint(toStd(tA() + "/main.asm"), 21));
        for (const QString& v : {Z("\u72c0\u614b"), Z("\u8a18\u61b6\u9ad4"), Z("CSR")}) menuAction(topMenu(Z("\u6aa2\u8996(V)")), v)->trigger();   // (3.6.4)
        const int s0 = stops_;
        W()->debugAction("start")->trigger();                                   // (3.6.5) F5
        QVERIFY2(waitStops(s0 + 1), "no stop at the Peri breakpoint");
        check("3.6.5 peri.asm in front", W()->tabs()->tabText(W()->tabs()->currentIndex()), Z("peri.asm"));
        {
            auto marks = ed()->cursorMarks();
            bool peri10 = false;
            for (auto& m : marks) peri10 = peri10 || (m.domain == 1 && m.line == 10);
            checkTrue("3.6.5 the Peri mark on line 10", peri10);
        }
        check("3.6.5 cycle", stateValue(0, Z("\u9031\u671f")), Z("67477"));
        check("3.6.5 Peri PC", stateValue(2, Z("PC")), Z("0x05   peri.asm:10"));
        check("3.6.5 slot valid", stateValue(4, Z("\u6709\u6548")), Z("\u5426"));
        checkTrue("3.6.5 Memory rx", memoryRow("rx", 0).startsWith("19 00"), memoryRow("rx", 0));
        W()->resize(1400, 900);
        figureParts("debug_peri_breakpoint", {{{W()->tabs(), QSize(900, 400)}}, {{W()->dock("state"), QSize(440, 460)}, {W()->dock("memory"), QSize(440, 460)}}});
        W()->debugAction("start")->trigger();                                   // (3.6.6) F5 = Continue
        QVERIFY2(waitStops(s0 + 2), "no stop at the Main breakpoint");
        check("3.6.6 main.asm in front", W()->tabs()->tabText(W()->tabs()->currentIndex()), Z("main.asm"));
        check("3.6.6 cycle", stateValue(0, Z("\u9031\u671f")), Z("178110"));
        check("3.6.6 Main PC", stateValue(1, Z("PC")), Z("0x08   main.asm:21"));
        check("3.6.6 slot valid", stateValue(4, Z("\u6709\u6548")), Z("\u662f"));
        check("3.6.6 service id", stateValue(4, Z("\u670d\u52d9\u7de8\u865f")), Z("1"));
        for (int i = 0; i < 7; i++) {                                            // (3.6.7) F10 seven times
            const int s = stops_;
            W()->debugAction("over")->trigger();
            QVERIFY2(waitStops(s + 1), "F10 did not stop");
        }
        check("3.6.7 main.asm line 30", ed() ? ed()->textCursor().blockNumber() + 1 : -1, 30);
        check("3.6.7 Main PC", stateValue(1, Z("PC")), Z("0x10   main.asm:30"));
        check("3.6.7 cycle", stateValue(0, Z("\u9031\u671f")), Z("263214"));
        check("3.6.7 ALU_OUT", stateValue(3, Z("ALU_OUT")), Z("0x00000190  (400)"));
        checkTrue("3.6.7 scratch offset 08", memoryRow("scratch", 1).startsWith("00 19 90 01"), memoryRow("scratch", 1));
        check("3.6.7 TEMP_Q4_L", csrValue("TEMP_Q4_L"), Z("0x90"));
        check("3.6.7 TEMP_Q4_H", csrValue("TEMP_Q4_H"), Z("0x01"));
        check("3.6.7 TEMP_ALARM", csrValue("TEMP_ALARM"), Z("0xFF"));
        check("3.6.7 slot valid", stateValue(4, Z("\u6709\u6548")), Z("\u5426"));
        figureParts("debug_main_stepped", {{{W()->dock("state"), QSize(440, 520)}, {W()->dock("csrs"), QSize(440, 520)}}});
        showDock("state");
        onModal([](QWidget* m) { auto* d = qobject_cast<QInputDialog*>(m); d->setTextValue("csr[0x132] != 0xFF"); d->accept(); }, "QInputDialog");
        const int s1 = stops_;
        menuAction(topMenu(Z("\u9664\u932f(D)")), Z("\u57f7\u884c\u5230\u904b\u7b97\u5f0f\u6210\u7acb..."))->trigger();   // (3.6.8)
        QVERIFY(waitStops(s1 + 1));
        check("3.6.8 TEMP_ALARM", csrValue("TEMP_ALARM"), Z("0x00"));
        W()->debugAction("stop")->trigger();
        checkTrue("3.6.8 the breakpoints stay", dbg_->hasLineBreakpoint(toStd(tA() + "/main.asm"), 21) && dbg_->hasLineBreakpoint(toStd(tA() + "/peri.asm"), 10));
        STEP_DONE();
    }

    // 3.7: the virtual TMP102 on the simulator page; 25 -> 31 degC and back.
    void ch3_virtualSensor() {
        QAction* simAct = W()->findChild<QAction*>("simulatorAction");
        check("3.7.1 Ctrl+Shift+M", simAct->shortcut().toString(), Z("Ctrl+Shift+M"));
        simAct->trigger();                                                       // (3.7.1)
        IsaTopView* isa = isaTop();
        QVERIFY(isa);
        check("3.7.1 one card", QString::fromStdString(isa->deviceCards().empty() ? std::string() : isa->deviceCards()[0]), Z("tmp102"));
        qInfo().noquote() << "3.7.1 card before debugging:\n" << QString::fromStdString(isa->cardText("tmp102"));
        const QString c0 = QString::fromStdString(isa->cardText("tmp102"));
        for (const QString& s : {Z("tmp102  0x48"), Z("\u865b\u64ec"), Z("TMP102 (\u6eab\u5ea6)"), Z("\u958b\u59cb Debug\uff08F5\uff09\u5f8c\u986f\u793a\u6578\u503c")}) checkTrue("3.7.1 card: " + s, c0.contains(s), c0);
        const int s0 = stops_;
        W()->debugAction("start")->trigger();                                   // (3.7.2) F5
        QVERIFY(waitStops(s0 + 1));
        check("3.7.2 cycle", stateValue(0, Z("\u9031\u671f")), Z("67477"));
        W()->openSimulator();
        QTest::qWait(200);
        const QString c1 = QString::fromStdString(isa->cardText("tmp102"));
        qInfo().noquote() << "3.7.2 card at the Peri breakpoint:\n" << c1;
        for (const QString& s : {Z("R 0x00 x2 : 19 00"), Z("temp 25.00 degC"), Z("XFER 1 \u6b21   NACK 0   @40729")}) checkTrue("3.7.2 card: " + s, c1.contains(s), c1);
        checkTrue("3.7.2 Memory rx", memoryRow("rx", 0).startsWith("19 00"), memoryRow("rx", 0));
        {   // the tooltip of the card
            const QRect r = isa->cardRect("tmp102");
            QWidget* cv = isa->canvas();
            const QPoint p = r.center();
            QHelpEvent he(QEvent::ToolTip, p, cv->mapToGlobal(p));
            QToolTip::hideText();
            QApplication::sendEvent(cv, &he);
            QTest::qWait(30);
            checkTrue("3.7.2 the card's tooltip", QToolTip::text().contains(Z("temp = 25.00 degC   (table)")), QToolTip::text());
            QToolTip::hideText();
        }
        W()->resize(1400, 900);
        QTest::qWait(150);
        {   // the card and what is around it (the line from i2cm_top), not the whole page
            QWidget* cv = isa->canvas();
            const QRect r = isa->cardRect("tmp102").adjusted(-160, -140, 160, 30).intersected(cv->rect());
            figure("isatop_tmp102_card", cv, r);
        }
        W()->debugAction("stop")->trigger();                                    // (3.7.3)
        // 31 degC
        isa->activateCard("tmp102");                                            // (3.7 31 degC step 1) click the card
        QVERIFY(hd());
        check("3.7 the device is shown", currentTreeText(), Z("tmp102  0x48  - DeviceMap 0"));
        auto setGen = [&](const QString& v) {
            auto* regs = hd()->findChild<QTableWidget*>("hwRegs");
            for (int r = 0; r < regs->rowCount(); r++)
                if (auto* t = qobject_cast<QComboBox*>(regs->cellWidget(r, 0)); t && t->currentText() == "gen") regs->item(r, 2)->setText(v);
            settle();
        };
        setGen("table 0:31, 20000000:35, 40000000:22 step");                    // (step 2)
        checkTrue("3.7 the environment follows", designerText("hwEnv").contains("gen temp = table 0:31, 20000000:35, 40000000:22 step"), designerText("hwEnv"));
        check("3.7 still no problems", designerSummary(), Z("\u6c92\u6709\u554f\u984c"));
        action(Z("\u5132\u5b58(S)"))->trigger();
        const int s1 = stops_;
        W()->debugAction("start")->trigger();                                   // (step 3)
        QVERIFY(waitStops(s1 + 1));
        W()->openSimulator();
        QTest::qWait(200);
        const QString c2 = QString::fromStdString(isa->cardText("tmp102"));
        for (const QString& s : {Z("R 0x00 x2 : 1F 00"), Z("temp 31.00 degC")}) checkTrue("3.7 31 degC card: " + s, c2.contains(s), c2);
        checkTrue("3.7 31 degC rx", memoryRow("rx", 0).startsWith("1F 00"), memoryRow("rx", 0));
        menuAction(topMenu(Z("\u9664\u932f(D)")), Z("\u79fb\u9664\u6240\u6709\u4e2d\u65b7\u9ede"))->trigger();   // (step 4)
        onModal([](QWidget* m) { auto* d = qobject_cast<QInputDialog*>(m); d->setTextValue("csr[0x132] != 0xFF"); d->accept(); }, "QInputDialog");
        const int s2 = stops_;
        menuAction(topMenu(Z("\u9664\u932f(D)")), Z("\u57f7\u884c\u5230\u904b\u7b97\u5f0f\u6210\u7acb..."))->trigger();
        QVERIFY(waitStops(s2 + 1));
        check("3.7 cycle", stateValue(0, Z("\u9031\u671f")), Z("351357"));
        check("3.7 TEMP_Q4_L", csrValue("TEMP_Q4_L"), Z("0xF0"));
        check("3.7 TEMP_Q4_H", csrValue("TEMP_Q4_H"), Z("0x01"));
        check("3.7 TEMP_ALARM", csrValue("TEMP_ALARM"), Z("0x01"));
        W()->debugAction("stop")->trigger();                                    // (step 5) and back to 25
        W()->openHardware(toStd(tA() + "/board.achw"));
        hd()->select("device", "tmp102");
        setGen("table 0:25, 20000000:35, 40000000:22 step");
        action(Z("\u5132\u5b58(S)"))->trigger();
        check("3.7 board.achw back to the example", rd(tA() + "/board.achw"), ex3("board.achw"));
        check("3.7 board.gen.env.cfg back to the example", rd(tA() + "/board.gen.env.cfg"), ex3("board.gen.env.cfg"));
        STEP_DONE();
    }

    // 3.8: the EEPROM window.
    void ch3_eeprom() {
        QVERIFY(waitBuild());
        W()->findChild<QAction*>("eepromBuildAction")->trigger();               // (3.8.1)
        QWidget* tool = eepromToolWindow(*ctx_);
        QVERIFY(tool);
        auto* tabs = tool->findChild<QTabWidget*>("eepromTabs");
        QStringList tt;
        for (int i = 0; i < tabs->count(); i++) tt << tabs->tabText(i);
        check("3.8 the three pages", tt.join(" | "), Z("\u7522\u751f\u71d2\u9304\u6a94 | \u9a57\u8b49\u71d2\u9304\u6a94 | \u53cd\u7d44\u8b6f\u71d2\u9304\u6a94"));
        check("3.8.1 the Build page", tabs->currentIndex(), 0);
        auto* regions = tool->findChild<QTableWidget*>("eepromRegions");
        QStringList rows;
        for (int r = 0; regions && r < regions->rowCount(); r++) {
            QStringList l;
            for (int c = 0; c < regions->columnCount(); c++) l << (regions->item(r, c) ? regions->item(r, c)->text() : QString());
            rows << l.join(" ");
        }
        qInfo().noquote() << "3.8.1 regions:\n  " + rows.join("\n  ");
        const char* expect[][3] = {{"main.code", "0x0000", "32"}, {"main.desc", "0x0020", "65"}, {"main.const", "0x0061", "4"}, {"peri.code", "0x0065", "16"}, {"peri.desc", "0x0075", "16"}, {"peri.devmap", "0x0085", "1"}};
        for (int i = 0; i < 6; i++) checkTrue(QString("3.8.1 region %1").arg(expect[i][0]), rows.value(i).contains(expect[i][0]) && rows.value(i).contains(expect[i][1]) && rows.value(i).split(' ').contains(expect[i][2]), rows.value(i));
        check("3.8.1 the info line", tool->findChild<QLabel*>("eepromBuildInfo")->text(), Z("EEPROM \u4f7f\u7528 134 / 65536 byte \u00b7 I2C \u4f4d\u5740 0x50 \u00b7 \u8a18\u61b6\u9ad4\u4f4d\u5740 2 byte"));
        check("3.8.1 Write to", tool->findChild<QLineEdit*>("eepromOutPath")->text(), tA() + "/out/temp_alarm.eeprom.bin");
        tool->findChild<QPushButton*>("eepromWrite")->click();
        const QString written = tool->findChild<QLabel*>("eepromWritten")->text();
        checkTrue("3.8.1 Written: and four files", written.startsWith(Z("\u5df2\u5beb\u51fa\uff1a")) && written.count(".eeprom.") == 4, written);
        tool->resize(1000, 700);
        figure("eeprom_build", tool);
        // (3.8.2) disassemble
        tabs->setCurrentIndex(2);
        answerFileDialog(tA() + "/out/temp_alarm.eeprom.bin");
        for (QPushButton* b : tabs->currentWidget()->findChildren<QPushButton*>()) if (noAmp(b->text()) == Z("\u700f\u89bd...")) { b->click(); break; }
        check("3.8.2 the path", tool->findChild<QLineEdit*>("eepromDisasmPath")->text(), tA() + "/out/temp_alarm.eeprom.bin");
        checkTrue("3.8.2 names from the symbol file: ticked", tool->findChild<QCheckBox*>("eepromUseNames")->isChecked());
        tool->findChild<QPushButton*>("eepromDisassemble")->click();
        const QString dv = tool->findChild<QLabel*>("eepromDisasmInfo")->text();
        check("3.8.2 the verdict", dv, Z("\u2714 \u7b26\u5408\u898f\u683c\u7684\u7a0b\u5f0f\uff1a\u6bcf\u500b byte \u90fd\u6b63\u78ba\u89e3\u78bc\uff0c\u7d44\u8b6f\u5668\u6c92\u6709\u767c\u73fe\u932f\u8aa4\uff0c\u800c\u4e14\u7d44\u56de\u5b8c\u5168\u76f8\u540c\u7684\u71d2\u9304\u6a94\u3002\nMain\uff1a\u7a0b\u5f0f\u78bc 29 byte\uff0c\u4f4d\u65bc 0x0000 \u00b7 Peri\uff1a\u7a0b\u5f0f\u78bc 16 byte\uff0c\u4f4d\u65bc 0x0065 \u00b7 \u540d\u7a31\u4f86\u81ea temp_alarm.eeprom.sym\u3002"));
        const QString src = tool->findChild<QPlainTextEdit*>("eepromSource")->toPlainText();
        checkTrue("3.8.2 the source has the names back", src.contains("EXEC_CSR WRITE_SP TEMP_Q4_L, len=2, ptr=10") && src.contains("EXEC_XFER READ dev=DEV_TMP102"), src.left(600));
        // (3.8.3) verify
        tabs->setCurrentIndex(1);
        answerFileDialog(tA() + "/out/temp_alarm.eeprom.bin");
        for (QPushButton* b : tabs->currentWidget()->findChildren<QPushButton*>()) if (noAmp(b->text()) == Z("\u700f\u89bd...")) { b->click(); break; }
        tool->findChild<QPushButton*>("eepromVerify")->click();
        check("3.8.3 the verdict", tool->findChild<QLabel*>("eepromVerdict")->text(), Z("\u2714 \u71d2\u9304\u6a94\u548c\u7a0b\u5f0f\u4e00\u81f4\uff1a\u6bd4\u5c0d\u4e86 134 byte\uff0c\u6c92\u6709\u4e0d\u540c\uff0c\u6bcf\u689d\u6307\u4ee4\u90fd\u89e3\u56de\u539f\u59cb\u78bc\u3002"));
        // (3.8.4) a broken copy (made outside the IDE, as the manual does with python)
        {
            QFile in(tA() + "/out/temp_alarm.eeprom.bin");
            QVERIFY(in.open(QIODevice::ReadOnly));
            QByteArray d = in.readAll();
            QVERIFY(d.size() > 0x63);
            check("3.8.4 0x63 holds E0", QString::number((unsigned char)d[0x63], 16).toUpper(), Z("E0"));
            d[0x63] = 0x40;
            QFile out(tA() + "/out/broken.eeprom.bin");
            QVERIFY(out.open(QIODevice::WriteOnly));
            out.write(d);
            out.close();
            QFile::remove(tA() + "/out/broken.eeprom.json");
            QFile::copy(tA() + "/out/temp_alarm.eeprom.json", tA() + "/out/broken.eeprom.json");
        }
        answerFileDialog(tA() + "/out/broken.eeprom.bin");
        for (QPushButton* b : tabs->currentWidget()->findChildren<QPushButton*>()) if (noAmp(b->text()) == Z("\u700f\u89bd...")) { b->click(); break; }
        tool->findChild<QPushButton*>("eepromVerify")->click();
        check("3.8.4 the verdict", tool->findChild<QLabel*>("eepromVerdict")->text(), Z("\u2718 \u71d2\u9304\u6a94\u548c\u7a0b\u5f0f\u4e0d\u4e00\u81f4\uff1a134 byte \u4e2d\u6709 1 byte \u4e0d\u540c\uff0c1 \u689d\u6307\u4ee4\u89e3\u51fa\u7684\u5167\u5bb9\u4e0d\u4e00\u6a23\u3002"));
        auto* diffs = tool->findChild<QTableWidget*>("eepromDiffs");
        QStringList dr;
        for (int r = 0; diffs && r < diffs->rowCount(); r++) {
            QStringList l;
            for (int c = 0; c < diffs->columnCount(); c++) l << (diffs->item(r, c) ? diffs->item(r, c)->text() : QString());
            dr << l.join(" | ");
        }
        qInfo().noquote() << "3.8.4 differences:\n  " + dr.join("\n  ");
        checkTrue("3.8.4 first row: the instruction Main 011, const 40 01 against E0 01", dr.value(0).contains("011") && dr.value(0).contains("const 40 01") && dr.value(0).contains("const E0 01"), dr.value(0));
        checkTrue("3.8.4 second row: the byte main.const 0x0063 E0 40", dr.value(1).contains("main.const") && dr.value(1).contains("0063") && dr.value(1).contains("E0") && dr.value(1).contains("40"), dr.value(1));
        figure("eeprom_verify_broken", tool);
        emit diffs->cellDoubleClicked(0, 0);
        QTest::qWait(50);
        checkTrue("3.8.4 a double click goes to main.asm line 31", ed() && QString::fromStdString(ed()->path()).endsWith("/main.asm") && ed()->textCursor().blockNumber() + 1 == 31,
                  ed() ? QString("%1:%2").arg(QString::fromStdString(ed()->path())).arg(ed()->textCursor().blockNumber() + 1) : QString("no editor"));
        tool->close();
        STEP_DONE();
    }

    // The finished project is guide/example/temp_alarm, file for file.
    void ch3_finalFiles() {
        QStringList mine;
        for (const QString& f : dirFiles(tA())) if (!f.startsWith("out/") && !f.startsWith(".acide/")) mine << f;
        check("3 the project's files", mine.join(" "), dirFiles(guide_ + "/example/temp_alarm").join(" "));
        for (const QString& f : dirFiles(guide_ + "/example/temp_alarm")) check("3 " + f + " = guide/example", rd(tA() + "/" + f), ex3(f));
        quit();
        STEP_DONE();
    }
};

QTEST_MAIN(GuideA)
#include "guide_walkthrough_a.moc"
