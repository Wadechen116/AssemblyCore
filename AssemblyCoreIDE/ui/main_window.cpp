#include "main_window.h"

#include <algorithm>
#include <QHBoxLayout>
#include <QUrl>
#include <QDesktopServices>
#include <QDate>
#include <sstream>
#include <ctime>
#include <set>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QLabel>

#include "adapter_texts.h"
#include <QTreeWidget>

#include <QTabBar>
#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QComboBox>
#include <QLineEdit>
#include <QSignalBlocker>
#include <QDockWidget>
#include <QScrollArea>
#include <QFileDialog>
#include <QPushButton>
#include <QFileInfo>
#include <QInputDialog>
#include <QMenuBar>
#include <QMessageBox>
#include <QStatusBar>
#include <QTextBrowser>
#include <QDialog>
#include <QVBoxLayout>
#include <QFrame>
#include <QHeaderView>
#include <QTableWidget>

#include "fs.h"
#include "artifacts.h"
#include "asmcore/readiness.h"
#include "readiness_texts.h"
#include "param_texts.h"
#include "asmcore/blocks.h"
#include "block_editor.h"
#include "cursor_bar.h"
#include "document_tab.h"
#include "block_link.h"
#include "v24_upgrade.h"
#include "help_windows.h"
#include "hw_diagnostics.h"
#include "adapters/link_registry.h"
#include <QSysInfo>
#include "new_project_wizard.h"
#include "resource_dirs.h"
#include "settings_catalog.h"
#include "settings_dialog.h"
#include "welcome_page.h"
#include "hardware_designer.h"
#include "sim_panels.h"
#include "eeprom_tool.h"
#include "hardware_link.h"
#include "qt_dispatcher.h"
#include "i18n.h"
#include "templates.h"
#include "text_util.h"

namespace acide {

namespace {
// '/'-separated absolute path. A path that is already absolute is left alone (on Windows absoluteFilePath() would prepend a drive letter
// to "/w/x", which breaks virtual file systems and tests).
std::string norm(const QString& p) {
    QString n = QDir::fromNativeSeparators(p);
    return toStd(QDir::isAbsolutePath(n) ? QDir::cleanPath(n) : QDir::fromNativeSeparators(QFileInfo(p).absoluteFilePath()));
}
}  // namespace

MainWindow::MainWindow(AppContext& ctx, PanelRegistry& panels, QWidget* parent) : QMainWindow(parent), ctx_(ctx) {
    registerBuiltinTabs();
    setObjectName("MainWindow");
    resize(1280, 800);
    auto* central = new QWidget;
    auto* lay = new QVBoxLayout(central);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);
    tabs_ = new QTabWidget;
    tabs_->setObjectName("editorTabs");
    tabs_->setTabsClosable(true);
    tabs_->setMovable(true);
    tabs_->setDocumentMode(true);
    find_ = new FindBar;
    {   // Edge auto-detection (docs/EDGE_SENSORS.md 10.19): a bar above the editors when an adapter is plugged in
        edgeBar_ = new QFrame;
        edgeBar_->setObjectName("edgeBar");
        edgeBar_->setFrameShape(QFrame::StyledPanel);
        auto* h = new QHBoxLayout(edgeBar_);
        h->setContentsMargins(8, 4, 8, 4);
        edgeText_ = new QLabel;
        edgeText_->setObjectName("edgeText");
        edgeText_->setWordWrap(true);
        edgeGo_ = new QPushButton;
        edgeGo_->setObjectName("edgeGo");
        edgeNo_ = new QPushButton;
        edgeNo_->setObjectName("edgeNo");
        h->addWidget(edgeText_, 1);
        h->addWidget(edgeGo_);
        h->addWidget(edgeNo_);
        edgeBar_->hide();
        lay->addWidget(edgeBar_);
        edgeScan_.reset(new EdgeScan(std::make_shared<QtDispatcher>()));              // the scan's results come back on the UI thread
        connect(edgeGo_, &QPushButton::clicked, this, [this] { startEdgeScan(edgeAdapter_); });
        connect(edgeNo_, &QPushButton::clicked, this, [this] {
            if (edgeScan_ && edgeScan_->running()) edgeScan_->cancel();                // [Stop]: what was found so far is still planned
            else edgeBar_->hide();
        });
    }
    lay->addWidget(tabs_, 1);
    lay->addWidget(find_);
    setCentralWidget(central);
    connect(tabs_, &QTabWidget::tabCloseRequested, this, [this](int i) { closeEditor(i); });
    connect(tabs_, &QTabWidget::currentChanged, this, [this](int) { find_->setEditor(currentEditor()); updateTitle(); if (detachBlocksAct_) detachBlocksAct_->setEnabled(qobject_cast<BlockEditor*>(tabs_->currentWidget()) != nullptr); });

    buildLabel_ = new QLabel(tr("No build yet"));
    buildLabel_->setObjectName("buildStatus");
    caretLabel_ = new QLabel;
    debugLabel_ = new QLabel(tr("Debug: off"));
    debugLabel_->setObjectName("debugStatus");
    setSimParamsFileWords(simParamsFileWordsForUi);                      // .simparams files say what each parameter is for, in the language in use
    readinessChip_ = new QPushButton;
    readinessChip_->setObjectName("readinessChip");
    readinessChip_->setFlat(true);
    readinessChip_->setToolTip(tr("How far the outputs of the build may be trusted (L0 structural, L1 binary-approved, L2 timing-approved): click to see what is missing"));
    connect(readinessChip_, &QPushButton::clicked, this, [this] { showReadiness(); });
    statusBar()->addPermanentWidget(readinessChip_);
    refreshReadiness(nullptr);
    paramsChip_ = new QPushButton;
    paramsChip_->setObjectName("paramsChip");
    paramsChip_->setFlat(true);
    paramsChip_->setToolTip(tr("The hardware parameters the simulator runs with: click to open the Simulator page"));
    connect(paramsChip_, &QPushButton::clicked, this, [this] { openSimulator(); });
    statusBar()->addPermanentWidget(paramsChip_);
    conns_.add(ctx.debugger.simParams().changed, [this] { paramsChip_->setText(simParamsSummary(ctx_)); });
    paramsChip_->setText(simParamsSummary(ctx_));
    conns_.add(ctx.busScanned, [this](const HwReport::Scan& s) {         // for Help > Adapter Diagnostics
        busScans_.push_back(s);
        if (busScans_.size() > 5) busScans_.erase(busScans_.begin());
    });
    if (ctx.adapters) {                                                  // the USB-I2C adapters (docs/EDGE_SENSORS.md 10.18)
        adaptersChip_ = new QPushButton;
        adaptersChip_->setObjectName("adaptersChip");
        adaptersChip_->setFlat(true);
        connect(adaptersChip_, &QPushButton::clicked, this, [this] { if (ctx_.adapters) ctx_.adapters->rescan(); });
        statusBar()->addPermanentWidget(adaptersChip_);
        conns_.add(ctx.adapters->changed, [this] { refreshAdaptersChip(); });
        conns_.add(ctx.adapters->arrived, [this](const adapters::AdapterInfo& a) {
            QString line = tr("[adapters] %1 plugged in").arg(adapterName(a));
            std::shared_ptr<LiveRelay> r = ctx_.debugger.liveRelay();
            if (r)
                for (const auto& c : r->connections())
                    if (c->unplugged && adapters::sameAdapter(c->adapter(), a.id))
                        line += tr(" -- connection %1 uses it again from the next debug session").arg(QString::fromStdString(c->name));
            ctx_.log.fire(line);
            offerEdge(a);
        });
        conns_.add(ctx.debugger.updated, [this](const SimUpdate&) {
            if (!edgePending_.empty() && !ctx_.debugger.active()) QTimer::singleShot(0, this, [this] { offerPendingEdge(); });
        });
        conns_.add(ctx.adapters->removed, [this](const adapters::AdapterInfo& a) { ctx_.log.fire(tr("[adapters] %1 pulled out").arg(adapterName(a))); });
        conns_.add(ctx.debugger.liveUnplugged, [this](const std::string& conn, const std::string& label) {
            ctx_.log.fire(tr("[live] connection %1: %2 was pulled out while the simulation uses it. Its devices' cards say so and its next "
                             "transaction fails (docs/EDGE_SENSORS.md 10.6.1); plugging it back in does not take it back before the next debug session.")
                              .arg(QString::fromStdString(conn), QString::fromStdString(label)));
        });
        refreshAdaptersChip();
    }
    statusBar()->addPermanentWidget(debugLabel_);
    statusBar()->addPermanentWidget(buildLabel_);
    statusBar()->addPermanentWidget(caretLabel_);

    buildTimer_.setSingleShot(true);
    buildTimer_.setInterval(settingInt(ctx.settings, "build.debounceMs"));
    connect(&buildTimer_, &QTimer::timeout, this, [this] { flushTabs(); ctx_.build.request(ctx_.workspace.snapshot()); buildLabel_->setText(tr("Building...")); });
    if (const int s = settingInt(ctx.settings, "recovery.draftSeconds"); s > 0) {
        draftTimer_.setInterval(s * 1000);
        connect(&draftTimer_, &QTimer::timeout, this, [this] { saveDraftsNow(); });
        draftTimer_.start();
    }
    conns_.add(ctx.workspace.documentChanged, [this](const std::string& path) {          // saved (or changed back): its draft is not needed
        const Document* d = ctx_.workspace.find(path);
        if (d && !d->dirty) removeDraft(ctx_.workspace, path);
    });

    createActions();
    createPanels(panels);

    ctx.autoFix = [this](bool apply) { return runAutoFix(apply); };
    ctx.autoFixAt = [this](bool apply, const std::string& file, int line, const std::string& code) { return runAutoFixAt(apply, file, line, code); };
    conns_.add(ctx.showPanel, [this](const QString& id) {
        if (QDockWidget* d = dock(id)) { d->show(); d->raise(); }
        else statusBar()->showMessage(tr("No panel named %1").arg(id), 4000);
    });
    conns_.add(ctx.showExecution, [this](const Location& l) {
        for (int i = 0; i < tabs_->count(); i++)                    // a program made of blocks: stay on the blocks (they are coloured), do not open the generated text
            if (auto* be = qobject_cast<BlockEditor*>(tabs_->widget(i)))
                if (be->generatedPath() == l.file && be->revealGeneratedLine(l.line)) { tabs_->setCurrentIndex(i); return; }
        ctx_.goTo.fire(l);
    });
    conns_.add(ctx.showDevice, [this](const std::string& name) {          // a device card of ISA Top: the device in the Hardware Designer
        if (!ctx_.workspace.hasProject() || ctx_.workspace.project().hardware.empty()) { statusBar()->showMessage(tr("The project has no hardware description"), 4000); return; }
        HardwareDesigner* d = openHardware(ctx_.workspace.project().absolute(ctx_.workspace.project().hardware));
        if (d && !d->select("device", QString::fromStdString(name))) statusBar()->showMessage(tr("No device %1 in the hardware description").arg(QString::fromStdString(name)), 4000);
    });
    conns_.add(ctx.goTo, [this](const Location& l) { if (CodeEditor* e = openFile(l.file)) e->goTo(l.line, l.col, l.endCol); });
    conns_.add(ctx.status, [this](const QString& m) { statusBar()->showMessage(m, 5000); });
    conns_.add(ctx.requestBuild, [this] { buildNow(false); });
    conns_.add(ctx.workspace.documentChanged, [this](const std::string&) { scheduleBuild(); updateTitle(); });
    conns_.add(ctx.workspace.projectChanged, [this] { scheduleBuild(); updateTitle(); syncBuildMenu(); refreshGeneratedMarks(); });
    conns_.add(ctx.workspace.buildParamsChanged, [this] { scheduleBuild(); });           // a hardware parameter of the cycle model: WCET and cycle counts follow
    conns_.add(ctx.build.finished, [this](SnapshotPtr s) { onSnapshot(s); });
    conns_.add(ctx.debugger.updated, [this](const SimUpdate&) { updateDebugActions(); });
    conns_.add(ctx.debugger.stopped, [this](const SimUpdate& u, const DebugLocation& w) { onStopped(u, w); });
    // live relay (docs/EDGE_SENSORS.md 10.6.1): a connection that does not open at the start -> the person decides, one question per connection (F-2)
    std::shared_ptr<bool> alive = hooksAlive_;
    ctx.debugger.onLiveFailed = [this, alive](LiveRelay& relay, const std::vector<std::pair<std::string, std::string>>& failed, std::string& why) {
        if (!*alive) { why = "no window"; return false; }
        for (const auto& f : failed)
            if (!askLiveFallback(relay, f.first, f.second, false)) { why = "connection " + f.first + ": " + f.second; return false; }
        return true;
    };
    ctx.confirmRedo = [this, alive] {
        if (!*alive) return true;
        std::shared_ptr<LiveRelay> r = ctx_.debugger.liveRelay();
        if (!r || !r->anyLive() || !ctx_.debugger.active()) return true;
        // what the sensors already answered comes from this session's recording (W-9f): nothing is sent to them again until the run goes past it
        ctx_.log.fire(tr("Going back: the real sensors' transactions up to now are answered from this session's recording (%1 recorded); "
                         "the sensors are read again only past its end").arg((qulonglong)r->recordedCount()));
        return true;
    };
    // the Project panel's Rename (A4): a text editor follows the file (its buffer, unsaved changes included, moves with it); another kind of tab
    // (Hardware Designer ...) is closed first -- it asks about unsaved changes -- and opened again under the new name
    ctx.renameFile = [this, alive](const std::string& from, const std::string& to, std::string& error) {
        if (!*alive) return ctx_.workspace.renameFile(from, to, error);
        bool reopenTab = false;
        for (int i = tabs_->count() - 1; i >= 0; i--) {
            auto* t = dynamic_cast<DocumentTab*>(tabs_->widget(i));
            if (!t) continue;
            const std::vector<std::string> ps = t->workspacePaths();
            if (t->tabPath() != from && std::find(ps.begin(), ps.end(), from) == ps.end()) continue;
            if (!closeDocTab(i)) { error = "the tab of " + baseName(from) + " was not closed"; return false; }
            reopenTab = true;
        }
        int at = -1;
        auto ed = editors_.find(from);
        if (ed != editors_.end()) at = tabs_->indexOf(ed->second);
        if (!ctx_.workspace.renameFile(from, to, error)) return false;
        if (ed != editors_.end()) {
            CodeEditor* old = ed->second;
            editors_.erase(ed);
            tabs_->removeTab(tabs_->indexOf(old));
            old->deleteLater();
            if (CodeEditor* e = openFile(to)) if (at >= 0) tabs_->tabBar()->moveTab(tabs_->indexOf(e), std::min(at, tabs_->count() - 1));
        }
        if (reopenTab) openFile(to);
        updateTitle();
        return true;
    };
    conns_.add(ctx.openBlockProgram, [this](const std::string& f) { openBlocks(f); });
    conns_.add(ctx.newBlockProgram, [this](const std::string& f) { newBlocks(fromStd(f)); });
    // problems in the bytes the decoders fetch are known as soon as debugging starts: say so once, and show them in Problems
    conns_.add(ctx.debugger.runtimeProblemsChanged, [this] {
        int a = 0, b = 0;
        for (const RuntimeProblem& p : ctx_.debugger.runtimeProblems()) if (!p.fault) (p.cls == 'A' ? a : b)++;
        if (a + b && (a != decoderA_ || b != decoderB_)) {
            ctx_.log.fire(tr("The decoder finds problems in the bytes of the program before it runs: A (not a legal encoding) %1, B (breaks a rule of the spec) %2 -- see Problems").arg(a).arg(b));
            ctx_.showPanel.fire("problems");
        }
        decoderA_ = a;
        decoderB_ = b;
    });
    conns_.add(ctx.debugger.session().loaded, [this](bool ok, const std::vector<std::string>& errs) {
        if (!ok) {
            QString m;
            for (auto& e : errs) m += fromStd(e) + "\n";
            ctx_.log.fire(tr("Cannot start the simulator:\n%1").arg(m));
            warn(tr("Debug"), tr("Cannot start the simulator:\n%1").arg(m));
            runAfterLoad_ = false;
        } else {
            ctx_.log.fire(tr("Debug session started"));
            for (const char* id : {"callstack", "breakpoints", "watch", "state"}) if (docks_.contains(id)) { docks_[id]->show(); docks_[id]->raise(); }
            if (runAfterLoad_) { runAfterLoad_ = false; ctx_.debugger.runLive(); }
        }
        updateDebugActions();
    });
    conns_.add(ctx.workspace.documentChanged, [this](const std::string&) { updateDebugActions(); });
    conns_.add(ctx.cursorMoved, [this](const std::string&, int line) {
        if (CodeEditor* e = currentEditor()) caretLabel_->setText(tr("Ln %1, Col %2").arg(line).arg(e->textCursor().positionInBlock() + 1));
    });
    updateTitle();
    updateRecentMenu();
    restoreGeometry(QByteArray::fromBase64(QByteArray::fromStdString(ctx.settings.get("window.geometry"))));
    restoreState(QByteArray::fromBase64(QByteArray::fromStdString(ctx.settings.get("window.state"))));
}

MainWindow::~MainWindow() { *hooksAlive_ = false; }        // (a rebuilt window has set its own hooks already: these only stop calling into this one)

void MainWindow::createActions() {
    auto act = [this](QMenu* m, const QString& text, const QKeySequence& key, auto fn) {
        QAction* a = m->addAction(text);
        if (!key.isEmpty()) a->setShortcut(key);
        connect(a, &QAction::triggered, this, fn);
        return a;
    };
    QMenu* file = menuBar()->addMenu(tr("&File"));
    act(file, tr("&New Project..."), QKeySequence("Ctrl+Shift+N"), [this] { showNewProjectWizard(); });
    act(file, tr("&Open Project..."), QKeySequence("Ctrl+Shift+O"), [this] {
        QString f = QFileDialog::getOpenFileName(this, tr("Open project"), QString(), tr("AssemblyCore project (*.acproj)"));
        if (!f.isEmpty()) openProject(f);
    });
    recentMenu_ = file->addMenu(tr("Recent Projects"));
    closeProjectAct_ = act(file, tr("Close &Project"), QKeySequence("Ctrl+Shift+W"), [this] { endProject(); });
    closeProjectAct_->setEnabled(ctx_.workspace.hasProject());
    QMenu* blk = file->addMenu(tr("&Block Program"));
    blockFromAsmAct_ = act(blk, tr("Show Current File as &Blocks"), QKeySequence("Ctrl+Alt+B"), [this] { openAsBlocks(); });
    detachBlocksAct_ = act(blk, tr("Convert to &Text (Detach)"), QKeySequence(), [this] { detachBlocks(); });
    act(blk, tr("&Open Block Program..."), QKeySequence(), [this] {
        QString f = QFileDialog::getOpenFileName(this, tr("Open block program"), fromStd(ctx_.workspace.hasProject() ? ctx_.workspace.project().baseDir() : std::string()), tr("Block programs (*.acblk)"));
        if (!f.isEmpty()) openBlocks(norm(f));
    });
    act(blk, tr("&New Empty Block Program..."), QKeySequence(), [this] {
        QString f = QFileDialog::getSaveFileName(this, tr("New block program"), fromStd(ctx_.workspace.hasProject() ? ctx_.workspace.project().baseDir() : std::string()), tr("Block programs (*.acblk)"));
        if (f.isEmpty()) return;
        if (!f.endsWith(".acblk")) f += ".acblk";
        newBlocks(f);
    });
    {
        QToolBar* bt = addToolBar(tr("Blocks"));                          // always visible: this is how a program is shown as blocks
        bt->setObjectName("blocksToolbar");
        bt->addAction(blockFromAsmAct_);
    }
    QMenu* hw = file->addMenu(tr("&Hardware"));
    act(hw, tr("&New Hardware Description..."), QKeySequence(), [this] {
        if (!ctx_.workspace.hasProject()) { warn(tr("Hardware"), tr("Open or create a project first.")); return; }
        QString f = QFileDialog::getSaveFileName(this, tr("New hardware description"), fromStd(ctx_.workspace.project().baseDir()), tr("Hardware description (*.achw)"));
        if (f.isEmpty()) return;
        if (!f.endsWith(".achw")) f += ".achw";
        newHardware(f);
    });
    openHardwareAct_ = act(hw, tr("&Open Hardware Designer"), QKeySequence(), [this] {
        if (ctx_.workspace.hasProject() && !ctx_.workspace.project().hardware.empty()) openHardware(ctx_.workspace.project().absolute(ctx_.workspace.project().hardware));
    });
    openHardwareAct_->setEnabled(ctx_.workspace.hasProject() && !ctx_.workspace.project().hardware.empty());
    act(hw, tr("&Adopt Existing Definitions..."), QKeySequence(), [this] {
        if (!ctx_.workspace.hasProject()) { warn(tr("Hardware"), tr("Open or create a project first.")); return; }
        const QString dir = fromStd(ctx_.workspace.project().baseDir());
        QString inc = QFileDialog::getOpenFileName(this, tr("Assembler definitions to adopt (.inc)"), dir, tr("Assembler include (*.inc *.asm);;All files (*)"));
        if (inc.isEmpty()) return;
        QString env = QFileDialog::getOpenFileName(this, tr("Simulator environment to adopt (Cancel for none)"), dir, tr("Environment (*.cfg *.env *.ini);;All files (*)"));
        QString achw = QFileDialog::getSaveFileName(this, tr("Save the hardware description as"), dir + "/" + QFileInfo(inc).completeBaseName() + ".achw", tr("Hardware description (*.achw)"));
        if (achw.isEmpty()) return;
        if (!achw.endsWith(".achw")) achw += ".achw";
        adoptHardware(inc, env, achw);
    });
    file->addSeparator();
    act(file, tr("&Open File..."), QKeySequence::Open, [this] {
        QString f = QFileDialog::getOpenFileName(this, tr("Open file"), QString(), tr("Assembly (*.asm *.inc *.s);;Block programs (*.acblk);;All files (*)"));
        if (!f.isEmpty()) openFile(norm(f));
    });
    act(file, tr("New &File..."), QKeySequence::New, [this] {
        QString f = QFileDialog::getSaveFileName(this, tr("New file"), QString::fromStdString(ctx_.workspace.project().baseDir()), tr("Assembly (*.asm *.inc)"));
        if (f.isEmpty()) return;
        std::string p = norm(f);
        ctx_.workspace.setText(p, "");
        std::string err;
        ctx_.workspace.save(p, err);
        if (ctx_.workspace.hasProject()) {
            Project& pr = ctx_.workspace.project();
            std::string rel = relativeTo(pr.baseDir(), p);
            if (std::find(pr.sources.begin(), pr.sources.end(), rel) == pr.sources.end() && QFileInfo(f).suffix() == "asm") { pr.sources.push_back(rel); ctx_.workspace.projectEdited(); ctx_.workspace.saveProject(err); }
        }
        openFile(p);
    });
    file->addSeparator();
    act(file, tr("&Save"), QKeySequence::Save, [this] {
        CodeEditor* e = currentEditor();
        std::string err;
        flushTabs();
        if (e && !ctx_.workspace.save(e->path(), err)) warn(tr("Save"), fromStd(err));
        if (!e)                                                                              // a block program / a hardware description: every file the tab edits
            if (auto* tab = dynamic_cast<DocumentTab*>(tabs_->currentWidget()))
                for (const std::string& p : tab->workspacePaths())
                    if (Document* d = ctx_.workspace.find(p)) if (d->dirty && !ctx_.workspace.save(p, err)) warn(tr("Save"), fromStd(err));
        updateTitle();
    });
    act(file, tr("Save &All"), QKeySequence("Ctrl+Shift+S"), [this] {
        std::string err;
        flushTabs();
        if (!ctx_.workspace.saveAll(err)) warn(tr("Save"), fromStd(err));
        updateTitle();
    });
    act(file, tr("&Close Tab"), QKeySequence("Ctrl+W"), [this] { if (tabs_->currentIndex() >= 0) closeEditor(tabs_->currentIndex()); });
    file->addSeparator();
    act(file, tr("E&xit"), QKeySequence("Ctrl+Q"), [this] { close(); });

    QMenu* edit = menuBar()->addMenu(tr("&Edit"));
    auto ed = [this](auto fn) { return [this, fn] { if (CodeEditor* e = currentEditor()) fn(e); }; };
    // undo / redo go to the tab in front: the block editor has its own history
    act(edit, tr("&Undo"), QKeySequence::Undo, [this] {
        if (auto* b = qobject_cast<BlockEditor*>(tabs_->currentWidget())) b->undo();
        else if (CodeEditor* e = currentEditor()) e->undo();
    });
    act(edit, tr("&Redo"), QKeySequence::Redo, [this] {
        if (auto* b = qobject_cast<BlockEditor*>(tabs_->currentWidget())) b->redo();
        else if (CodeEditor* e = currentEditor()) e->redo();
    });
    edit->addSeparator();
    auto blocksOrText = [this](void (BlockEditor::*onBlocks)(), void (CodeEditor::*onText)()) {
        return [this, onBlocks, onText] {
            if (auto* b = qobject_cast<BlockEditor*>(tabs_->currentWidget())) (b->*onBlocks)();
            else if (CodeEditor* e = currentEditor()) (e->*onText)();
        };
    };
    act(edit, tr("Cu&t"), QKeySequence::Cut, blocksOrText(&BlockEditor::cut, &CodeEditor::cut));
    act(edit, tr("&Copy"), QKeySequence::Copy, blocksOrText(&BlockEditor::copy, &CodeEditor::copy));
    act(edit, tr("&Paste"), QKeySequence::Paste, blocksOrText(&BlockEditor::paste, &CodeEditor::paste));
    edit->addSeparator();
    act(edit, tr("&Find / Replace"), QKeySequence::Find, [this] {
        auto sim = docTabs_.find("simulator:");
        if (sim != docTabs_.end() && sim->second == tabs_->currentWidget()) { focusParameterSearch(sim->second); return; }          // on the simulator page it searches the parameters
        CodeEditor* e = currentEditor();
        find_->setEditor(e);
        find_->open(e ? e->textCursor().selectedText() : QString());
    });
    act(edit, tr("Find &Next"), QKeySequence::FindNext, [this] { find_->setEditor(currentEditor()); find_->findNext(false); });
    act(edit, tr("Find in Pro&ject..."), QKeySequence("Ctrl+Shift+F"), [this] { findInProject(); });
    act(edit, tr("&Go to Line..."), QKeySequence("Ctrl+G"), ed([](CodeEditor* e) { e->gotoLineDialog(); }));
    edit->addSeparator();
    act(edit, tr("Toggle &Comment"), QKeySequence("Ctrl+/"), blocksOrText(&BlockEditor::toggleDisabled, &CodeEditor::toggleComment));              // (a block is "commented out" by disabling it)
    act(edit, tr("&Duplicate Line"), QKeySequence("Ctrl+D"), blocksOrText(&BlockEditor::duplicateSelection, &CodeEditor::duplicateLine));
    act(edit, tr("Move Line &Up"), QKeySequence("Alt+Up"), ed([](CodeEditor* e) { e->moveLines(-1); }));
    act(edit, tr("Move Line Dow&n"), QKeySequence("Alt+Down"), ed([](CodeEditor* e) { e->moveLines(1); }));
    edit->addSeparator();
    act(edit, tr("Go to &Definition"), QKeySequence("F12"), ed([](CodeEditor* e) { e->goToDefinition(); }));
    act(edit, tr("Find All &References"), QKeySequence("Shift+F12"), ed([](CodeEditor* e) { e->findReferences(); }));
    act(edit, tr("&Rename Symbol..."), QKeySequence("F2"), ed([](CodeEditor* e) { e->renameSymbol(); }));

    QMenu* build = menuBar()->addMenu(tr("&Build"));
    act(build, tr("&Build"), QKeySequence("F7"), [this] { buildNow(true); });
    build->addSeparator();
    {   // the EEPROM the decoders fetch from: write its image, verify a burned one, disassemble one
        QAction* a1 = build->addAction(tr("Build the EEPROM Image..."));
        a1->setObjectName("eepromBuildAction");
        connect(a1, &QAction::triggered, this, [this] { showEepromTool(ctx_, this, EepromPage::Build); });
        QAction* a2 = build->addAction(tr("Verify an EEPROM Image..."));
        a2->setObjectName("eepromVerifyAction");
        connect(a2, &QAction::triggered, this, [this] { showEepromTool(ctx_, this, EepromPage::Verify); });
        QAction* a3 = build->addAction(tr("Disassemble an EEPROM Image..."));
        a3->setObjectName("eepromDisassembleAction");
        connect(a3, &QAction::triggered, this, [this] { showEepromTool(ctx_, this, EepromPage::Disassemble); });
        build->addSeparator();
    }
    auto* cm = build->addMenu(tr("Call model"));
    auto* grpC = new QActionGroup(this);
    grpC->setObjectName("callModelGroup");
    for (auto kv : {std::pair<const char*, asmcore::CallModel>{"inline", asmcore::CallModel::Inline}, {"softret", asmcore::CallModel::SoftRet}}) {
        QAction* a = cm->addAction(kv.first);
        a->setCheckable(true);
        a->setActionGroup(grpC);
        a->setChecked(ctx_.workspace.project().callModel == kv.second);
        connect(a, &QAction::triggered, this, [this, kv] { ctx_.workspace.project().callModel = kv.second; ctx_.workspace.projectEdited(); });
    }
    auto* dm = build->addMenu(tr("Data-flow check"));
    auto* grpD = new QActionGroup(this);
    grpD->setObjectName("dataflowGroup");
    for (auto kv : {std::pair<const char*, asmcore::DataflowMode>{"off", asmcore::DataflowMode::Off}, {"warn", asmcore::DataflowMode::Warn}, {"error", asmcore::DataflowMode::Error}}) {
        QAction* a = dm->addAction(kv.first);
        a->setCheckable(true);
        a->setActionGroup(grpD);
        a->setChecked(ctx_.workspace.project().dataflow == kv.second);
        connect(a, &QAction::triggered, this, [this, kv] {
            if (kv.second == asmcore::DataflowMode::Off && ctx_.workspace.project().dataflow != kv.second) {   // a risky choice: say what it costs (A7)
                QString warning;
                for (const ProjectOption& o : projectOptions())
                    if (o.key == "dataflow") warning = QCoreApplication::translate("SettingsCatalog", o.warning.c_str());
                if (ask(tr("Data-flow check off"), warning + "\n\n" + tr("Switch the data-flow check off?"), QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes) != QMessageBox::Yes) {
                    syncBuildMenu();
                    return;
                }
            }
            ctx_.workspace.project().dataflow = kv.second;
            ctx_.workspace.projectEdited();
        });
    }

    createDebugActions();
    QMenu* tools = menuBar()->addMenu(tr("&Tools"));
    tools->setObjectName("toolsMenu");
    {
        QAction* a = tools->addAction(tr("Upgrade from Spec v24..."));
        a->setObjectName("upgradeV24Action");
        a->setToolTip(tr("Convert a program written for spec v24 (MOV into MAIN_CSR_DATA_BUF, EXEC_CSR WRITE_BUF) to v31, into a copy of the project"));
        connect(a, &QAction::triggered, this, [this] { upgradeFromV24(); });
        tools->addSeparator();
        QAction* st = tools->addAction(tr("&Settings..."));
        st->setObjectName("settingsAction");
        st->setShortcut(QKeySequence("Ctrl+,"));
        st->setToolTip(tr("Every setting of the IDE and the options of the open project, each with what it does"));
        connect(st, &QAction::triggered, this, [this] { showSettings(); });
    }
    menuBar()->addMenu(tr("&View"))->setObjectName("viewMenu");
    QMenu* help = menuBar()->addMenu(tr("&Help"));
    help->setObjectName("helpMenu");
    act(help, tr("&Welcome Page"), QKeySequence(), [this] { showWelcomePage(); })->setObjectName("welcomeAction");
    act(help, tr("&Instruction Quick Reference"), QKeySequence("F1"), [this] {
        if (auto* w = findChild<QWidget*>("instructionReference")) { w->raise(); w->activateWindow(); return; }
        makeInstructionReference(ctx_, this)->show();
    })->setObjectName("instructionReferenceAction");
    act(help, tr("&Keyboard Shortcuts"), QKeySequence(), [this] {
        if (auto* w = findChild<QWidget*>("shortcutTable")) { w->raise(); w->activateWindow(); return; }
        makeShortcutTable(this, this)->show();
    })->setObjectName("shortcutTableAction");
    help->addSeparator();
    // the user-oriented documents (U11 / A15): short, task-oriented, linking to the manual
    act(help, tr("&Quick Start"), QKeySequence(), [this] { openHelpDocument("QUICK_START.md"); })->setObjectName("quickStartAction");
    act(help, tr("Common Errors and Fixes"), QKeySequence(), [this] { openHelpDocument("COMMON_ERRORS.md"); })->setObjectName("commonErrorsAction");
    act(help, tr("Spec v24 and v31: the Differences"), QKeySequence(), [this] { openHelpDocument("SPEC_V24_VS_V31.md"); })->setObjectName("specDiffAction");
    act(help, tr("Upgrading from Spec v24"), QKeySequence(), [this] { openHelpDocument("UPGRADE_FROM_V24.md"); })->setObjectName("upgradeDocAction");
    act(help, tr("v24 Upgrade Rules (U01..U06)"), QKeySequence(), [this] { openHelpDocument("V24_UPGRADE.md"); })->setObjectName("upgradeRulesAction");
    act(help, tr("Documents Folder"), QKeySequence(), [this] { openHelpDocument(QString()); })->setObjectName("docsFolderAction");
    help->addSeparator();
    QAction* diag = act(help, tr("A&dapter Diagnostics..."), QKeySequence(), [this] { showAdapterDiagnostics(); });
    diag->setObjectName("adapterDiagnosticsAction");
    diag->setToolTip(tr("What this PC sees of its USB-I2C adapters, as a report to copy or save"));
    help->addSeparator();
    act(help, tr("&About"), QKeySequence(), [this] {
        QMessageBox::about(this, tr("About AssemblyCoreIDE"), tr("AssemblyCoreIDE\nAn IDE for the Sensor Micro-Sequencer ISA, built on the AssemblyCore assembler."));
    });
}

// The radio items of the Build menu follow the project (opening another project changes them).
void MainWindow::syncBuildMenu() {
    const Project& p = ctx_.workspace.project();
    if (auto* g = findChild<QActionGroup*>("callModelGroup"))
        for (QAction* a : g->actions()) a->setChecked(a->text() == (p.callModel == asmcore::CallModel::SoftRet ? "softret" : "inline"));
    if (auto* g = findChild<QActionGroup*>("dataflowGroup"))
        for (QAction* a : g->actions()) a->setChecked(a->text() == (p.dataflow == asmcore::DataflowMode::Off ? "off" : p.dataflow == asmcore::DataflowMode::Error ? "error" : "warn"));
}

// ---- language ------------------------------------------------------------------------------------------------------------------------
void MainWindow::createLanguageMenu(QMenu* view) {
    view->addSeparator();
    QMenu* lang = view->addMenu(tr("&Language"));
    lang->setObjectName("languageMenu");
    auto* grp = new QActionGroup(this);
    grp->setObjectName("languageGroup");
    auto add = [&](const QString& text, const std::string& code) {
        QAction* a = lang->addAction(text);
        a->setCheckable(true);
        a->setActionGroup(grp);
        a->setData(QString::fromStdString(code));
        connect(a, &QAction::triggered, this, [this, code] { ctx_.languageRequested.fire(code); });
    };
    add(tr("Automatic (system language)"), "auto");
    for (const LanguageInfo& l : availableLanguages()) add(l.nativeName, l.code);
    refreshLanguageMenu();
}

void MainWindow::refreshLanguageMenu() {
    auto* g = findChild<QActionGroup*>("languageGroup");
    if (!g) return;
    const QString cur = QString::fromStdString(settingValue(ctx_.settings, "ui.language"));
    for (QAction* a : g->actions()) a->setChecked(a->data().toString() == cur);
}

void MainWindow::saveWindowState() {
    ctx_.settings.set("window.geometry", saveGeometry().toBase64().toStdString());
    ctx_.settings.set("window.state", saveState().toBase64().toStdString());
}

bool MainWindow::prepareForRebuild() {
    saveSession();
    return closeProject();
}

void MainWindow::createPanels(PanelRegistry& panels) {
    QMenu* view = menuBar()->findChild<QMenu*>("viewMenu");
    for (const PanelSpec& spec : panels.specs()) {
        QWidget* w = spec.create(ctx_);
        // Docks that are tabbed together are as tall as the tallest of them at least: a panel at the bottom that wants more room than this would stop the whole area
        // from being pushed down. In a scroll area it keeps its natural size when there is room and scrolls when there is not.
        if (spec.area == Qt::BottomDockWidgetArea && w->minimumSizeHint().height() > 110) {
            auto* s = new QScrollArea;
            s->setObjectName(w->objectName() + "Scroll");
            s->setFrameShape(QFrame::NoFrame);
            s->setWidgetResizable(true);
            s->setWidget(w);
            w = s;
        }
        auto* d = new QDockWidget(QCoreApplication::translate("QObject", spec.title), this);
        d->setObjectName("dock_" + spec.id);
        d->setWidget(w);
        addDockWidget(spec.area, d);
        d->setVisible(spec.visible);
        docks_[spec.id] = d;
        if (view) view->addAction(d->toggleViewAction());
    }
    if (view) createLanguageMenu(view);
    // tab the bottom docks together
    QDockWidget* prev = nullptr;
    for (const PanelSpec& spec : panels.specs()) {
        if (spec.area != Qt::BottomDockWidgetArea) continue;
        QDockWidget* d = docks_[spec.id];
        if (prev) tabifyDockWidget(prev, d);
        prev = d;
    }
    // the debugging panels on the right share one tab area under the listing
    QDockWidget* prevRight = nullptr;
    for (const PanelSpec& spec : panels.specs()) {
        if (spec.area != Qt::RightDockWidgetArea || spec.id == "listing") continue;
        QDockWidget* d = docks_[spec.id];
        if (prevRight) tabifyDockWidget(prevRight, d);
        prevRight = d;
    }
    if (docks_.contains("problems")) docks_["problems"]->raise();
    // sensible first-start widths (a saved window state overrides them)
    QList<QDockWidget*> left, right;
    for (const PanelSpec& spec : panels.specs()) {
        if (spec.area == Qt::LeftDockWidgetArea) left << docks_[spec.id];
        if (spec.area == Qt::RightDockWidgetArea) right << docks_[spec.id];
    }
    if (!left.isEmpty()) resizeDocks(left, QList<int>(left.size(), 240), Qt::Horizontal);
    if (!right.isEmpty()) resizeDocks(right, QList<int>(right.size(), 420), Qt::Horizontal);
    if (docks_.contains("listing") && docks_.contains("state")) resizeDocks({docks_["listing"], docks_["state"]}, {260, 340}, Qt::Vertical);
    if (docks_.contains("problems")) resizeDocks({docks_["problems"]}, {170}, Qt::Vertical);                  // the bottom area starts low and can be pulled up or pushed down
}

// ---- files and projects ------------------------------------------------------------------------------------------------------------
CodeEditor* MainWindow::currentEditor() const { return qobject_cast<CodeEditor*>(tabs_->currentWidget()); }

HardwareDesigner* MainWindow::currentDesigner() const { return qobject_cast<HardwareDesigner*>(tabs_->currentWidget()); }

QWidget* MainWindow::openTab(const std::string& path) {
    auto it = docTabs_.find(path);
    if (it != docTabs_.end()) { tabs_->setCurrentWidget(it->second); return it->second; }
    const TabKind* kind = TabRegistry::instance().find(path);
    if (!kind) return nullptr;
    if (!ctx_.workspace.open(path)) {
        warn(tr("Open"), tr("Cannot read %1").arg(fromStd(path)));
        return nullptr;
    }
    QWidget* w = kind->create(ctx_, path);
    auto* tab = dynamic_cast<DocumentTab*>(w);
    docTabs_[path] = w;
    int idx = tabs_->addTab(w, tab ? tab->tabTitle() : QFileInfo(fromStd(path)).fileName());
    tabs_->setTabToolTip(idx, fromStd(path));
    tabs_->setCurrentIndex(idx);
    return w;
}

HardwareDesigner* MainWindow::openHardware(const std::string& path) { return qobject_cast<HardwareDesigner*>(openTab(path)); }

BlockEditor* MainWindow::openBlocks(const std::string& path) { return qobject_cast<BlockEditor*>(openTab(path)); }

// Turns the assembler text of an editor into a block program (importAsm never fails: lines it does not know become text blocks) saved next to it
// as NAME.acblk, and shows it. If NAME.acblk already exists it is opened as it is -- the blocks are never overwritten by the text.
BlockEditor* MainWindow::openAsBlocks() {
    CodeEditor* e = currentEditor();
    if (!e) {
        warn(tr("Blocks"), tr("Open an assembler file first (or use File > Block Program > Open Block Program)."));
        return nullptr;
    }
    const std::string asmPath = e->path();
    const size_t dot = asmPath.find_last_of('.');
    const size_t slash = asmPath.find_last_of('/');
    const std::string base = dot != std::string::npos && (slash == std::string::npos || dot > slash) ? asmPath.substr(0, dot) : asmPath;
    const std::string blkPath = base + ".acblk";
    if (!ctx_.workspace.fileSystem()->exists(blkPath) && !ctx_.workspace.find(blkPath)) {
        asmcore::blocks::ImportStats st;
        asmcore::blocks::Document d = asmcore::blocks::importAsm(e->toPlainText().toStdString(), QFileInfo(fromStd(base)).fileName().toStdString(), &st);
        d.output = QFileInfo(fromStd(asmPath)).fileName().toStdString();      // the file the blocks generate is the one they came from: the project and every .include stay as they are
        const std::string backup = asmPath + ".bak";                           // (the original text is kept once, the first time blocks replace it)
        if (!ctx_.workspace.fileSystem()->exists(backup)) ctx_.workspace.fileSystem()->write(backup, e->toPlainText().toStdString());
        ctx_.workspace.setText(blkPath, asmcore::blocks::serializeDocument(d));
        std::string err;
        if (!ctx_.workspace.save(blkPath, err)) { warn(tr("Blocks"), fromStd(err)); return nullptr; }
        ctx_.log.fire(tr("Created %1 from %2: %3 blocks, %4 lines kept as text").arg(fromStd(blkPath)).arg(QFileInfo(fromStd(asmPath)).fileName()).arg(st.blocks).arg(st.raw));
    }
    return openBlocks(blkPath);
}

// Releases the block program of the current tab: the generated file becomes an ordinary assembler file again (without the "generated" header), the
// program stays on disk but leaves the project. The text editor of the file opens.
bool MainWindow::detachBlocks() {
    auto* be = qobject_cast<BlockEditor*>(tabs_->currentWidget());
    if (!be) { warn(tr("Blocks"), tr("Open a block program first.")); return false; }
    const std::string blk = be->tabPath(), gen = be->generatedPath();
    if (ask(tr("Convert to text"), tr("%1 becomes an ordinary assembler file again and %2 leaves the project (the file stays on disk). Continue?").arg(QFileInfo(fromStd(gen)).fileName()).arg(QFileInfo(fromStd(blk)).fileName()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes) != QMessageBox::Yes) return false;
    std::string text = be->session().generated().text;
    const std::string head = "; " + generatedHeader(blk) + "\n";
    if (text.compare(0, head.size(), head) == 0) { text.erase(0, head.size()); if (!text.empty() && text[0] == '\n') text.erase(0, 1); }
    std::string err;
    be->prepareToClose();
    if (!ctx_.workspace.save(blk, err)) { warn(tr("Blocks"), fromStd(err)); return false; }
    ctx_.workspace.setText(gen, text);
    if (!ctx_.workspace.save(gen, err)) { warn(tr("Blocks"), fromStd(err)); return false; }
    if (!acide::detachBlocks(ctx_.workspace, blk, err)) { warn(tr("Blocks"), fromStd(err)); return false; }
    closeDocTab(tabs_->indexOf(be));
    ctx_.log.fire(tr("%1 is plain assembler text again; %2 is no longer part of the project").arg(fromStd(gen)).arg(fromStd(blk)));
    openFile(gen);
    refreshGeneratedMarks();
    return true;
}

bool MainWindow::newBlocks(const QString& file) {
    const std::string path = norm(file);
    asmcore::blocks::Document d = asmcore::blocks::importAsm(".main\n", QFileInfo(file).completeBaseName().toStdString());
    ctx_.workspace.setText(path, asmcore::blocks::serializeDocument(d));
    std::string err;
    if (!ctx_.workspace.save(path, err)) { warn(tr("Blocks"), fromStd(err)); return false; }
    updateTitle();
    return openBlocks(path) != nullptr;
}

bool MainWindow::newHardware(const QString& file) {
    std::string err;
    const std::string path = norm(file);
    if (!createHardware(ctx_.workspace, path, err)) { warn(tr("Hardware"), fromStd(err)); return false; }
    ctx_.log.fire(tr("Created hardware description %1").arg(fromStd(path)));
    updateTitle();
    openHardware(path);
    return true;
}

bool MainWindow::adoptHardware(const QString& incFile, const QString& envFile, const QString& achwFile) {
    std::string err;
    std::vector<std::string> msgs;
    const std::string path = norm(achwFile);
    if (!acide::adoptHardware(ctx_.workspace, path, norm(incFile), envFile.isEmpty() ? std::string() : norm(envFile), msgs, err)) { warn(tr("Hardware"), fromStd(err)); return false; }
    for (auto& m : msgs) ctx_.log.fire(tr("Adopt: %1").arg(fromStd(m)));
    ctx_.log.fire(tr("Adopted %1: the definitions and the environment are now generated from the description; save to replace the originals.").arg(QFileInfo(incFile).fileName()));
    updateTitle();
    openHardware(path);
    return true;
}

QWidget* MainWindow::openSimulator() {
    auto it = docTabs_.find("simulator:");
    if (it != docTabs_.end()) { tabs_->setCurrentWidget(it->second); return it->second; }
    QWidget* w = createSimulatorTab(ctx_);
    auto* tab = dynamic_cast<DocumentTab*>(w);
    docTabs_["simulator:"] = w;
    const int idx = tabs_->addTab(w, tab ? tab->tabTitle() : tr("Simulator"));
    tabs_->setTabToolTip(idx, tr("The simulator: parameters, execution"));
    tabs_->setCurrentIndex(idx);
    return w;
}

CodeEditor* MainWindow::openFile(const std::string& path) {
    if (path == "simulator:") { openSimulator(); return nullptr; }
    if (path.size() > 10 && path.compare(path.size() - 10, 10, ".simparams") == 0) {          // a parameter file: its values are the simulator's, shown on the simulator page
        SimParamsStore& store = ctx_.debugger.simParams();
        if (store.path() != path) {
            std::vector<std::string> errs;
            if (!ctx_.workspace.open(path)) { warn(tr("Open"), tr("Cannot read %1").arg(fromStd(path))); return nullptr; }
            store.load(path, errs);
            for (const std::string& e : errs) ctx_.log.fire(fromStd(path) + ": " + fromStd(e));
        }
        openSimulator();
        return nullptr;
    }
    if (TabRegistry::instance().find(path)) { openTab(path); return nullptr; }
    auto it = editors_.find(path);
    if (it != editors_.end()) { tabs_->setCurrentWidget(it->second); return it->second; }
    if (!ctx_.workspace.open(path)) {
        warn(tr("Open"), tr("Cannot read %1").arg(fromStd(path)));
        return nullptr;
    }
    auto* e = new CodeEditor(ctx_, path);
    editors_[path] = e;
    connect(e, &CodeEditor::openBlocksRequested, this, [this](const QString& acblk) { openBlocks(toStd(acblk)); });
    {
        const auto gen = generatedFiles(ctx_.workspace);
        auto g = gen.find(path);
        if (g != gen.end()) e->setGeneratedFrom(g->second);
    }
    int idx = tabs_->addTab(e, QFileInfo(fromStd(path)).fileName());
    tabs_->setTabToolTip(idx, fromStd(path));
    tabs_->setCurrentIndex(idx);
    e->setSnapshot(ctx_.snapshot);
    connect(e, &CodeEditor::caretLineChanged, this, [this, e](int line) {
        if (e == currentEditor()) caretLabel_->setText(tr("Ln %1, Col %2").arg(line).arg(e->textCursor().positionInBlock() + 1));
    });
    find_->setEditor(e);
    e->setFocus();
    return e;
}

// Text editors of files generated from blocks are read-only (and say where the file comes from); the others are ordinary again.
void MainWindow::refreshGeneratedMarks() {
    const auto gen = generatedFiles(ctx_.workspace);
    for (auto& kv : editors_) {
        auto g = gen.find(kv.first);
        kv.second->setGeneratedFrom(g == gen.end() ? std::string() : g->second);
    }
}

// Block programs that are big write to the workspace a moment after the last edit: whatever reads or saves the files asks them to do it now.
void MainWindow::flushTabs() {
    for (int i = 0; i < tabs_->count(); i++)
        if (auto* tab = dynamic_cast<DocumentTab*>(tabs_->widget(i))) tab->prepareToClose();
    for (int i = 0; i < tabs_->count(); i++)                                       // what is built is what the blocks generate, also for a program that was not edited yet
        if (auto* be = qobject_cast<BlockEditor*>(tabs_->widget(i))) be->syncGeneratedNow();
}

bool MainWindow::closeDocTab(int index) {
    QWidget* w = tabs_->widget(index);
    auto* tab = dynamic_cast<DocumentTab*>(w);
    if (!tab) return true;
    tab->prepareToClose();
    const std::string path = tab->tabPath();
    const std::vector<std::string> paths = tab->workspacePaths();
    bool dirty = false;
    for (const std::string& p : paths) if (Document* doc = ctx_.workspace.find(p)) dirty |= doc->dirty;
    if (dirty) {
        auto r = ask(tr("Unsaved changes"), tr("Save changes to %1?").arg(QFileInfo(fromStd(path)).fileName()),
                     QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Discard);
        if (r == QMessageBox::Cancel) return false;
        std::string err;
        if (r == QMessageBox::Save) {
            for (const std::string& p : paths) if (ctx_.workspace.find(p) && !ctx_.workspace.save(p, err)) { warn(tr("Save"), fromStd(err)); return false; }
        } else {
            for (const std::string& p : paths) {                  // throw the edits away: the files on disk are the truth again
                if (!ctx_.workspace.find(p)) continue;
                if (ctx_.workspace.fileSystem()->exists(p)) ctx_.workspace.reload(p); else ctx_.workspace.close(p);
            }
        }
    }
    tabs_->removeTab(index);
    docTabs_.erase(path);
    delete w;
    ctx_.workspace.close(path);
    return true;
}

bool MainWindow::closeEditor(int index) {
    if (dynamic_cast<DocumentTab*>(tabs_->widget(index))) return closeDocTab(index);
    auto* e = qobject_cast<CodeEditor*>(tabs_->widget(index));
    if (!e) {                                                               // the Welcome page: nothing to save
        QWidget* w = tabs_->widget(index);
        tabs_->removeTab(index);
        if (w) w->deleteLater();
        return true;
    }
    Document* d = ctx_.workspace.find(e->path());
    if (d && d->dirty) {
        auto r = ask(tr("Unsaved changes"), tr("Save changes to %1?").arg(QFileInfo(fromStd(e->path())).fileName()),
                     QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Discard);
        if (r == QMessageBox::Cancel) return false;
        std::string err;
        if (r == QMessageBox::Save && !ctx_.workspace.save(e->path(), err)) { warn(tr("Save"), fromStd(err)); return false; }
    }
    std::string path = e->path();
    tabs_->removeTab(index);
    editors_.erase(path);
    delete e;
    ctx_.workspace.close(path);
    return true;
}

bool MainWindow::maybeSaveAll() {
    if (!ctx_.workspace.anyDirty()) return true;
    auto r = ask(tr("Unsaved changes"), tr("Save all changes?"), QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Discard);
    if (r == QMessageBox::Cancel) return false;
    if (r == QMessageBox::Save) {
        std::string err;
        flushTabs();
        if (!ctx_.workspace.saveAll(err)) { warn(tr("Save"), fromStd(err)); return false; }
    }
    return true;
}

void MainWindow::showSettings(const QString& page) {
    QString language;
    {
        SettingsDialog dlg(ctx_, this, page);
        dlg.exec();
        language = dlg.requestedLanguage();                                  // set by a successful OK or Apply
    }
    if (!language.isEmpty()) {
        const std::string code = toStd(language);
        AppContext& ctx = ctx_;
        QTimer::singleShot(0, [&ctx, code] { ctx.languageRequested.fire(code); });   // the shell rebuilds this window: not from inside it
    }
}

bool MainWindow::showNewProjectWizard(const QString& preselect) {
    NewProjectWizard wiz(ctx_, this, preselect);
    if (wiz.exec() != QDialog::Accepted || wiz.createdProject().isEmpty()) return false;
    return openProject(wiz.createdProject());
}

QWidget* MainWindow::welcomePage() const {
    for (int i = 0; i < tabs_->count(); i++) if (tabs_->widget(i)->objectName() == "welcomePage") return tabs_->widget(i);
    return nullptr;
}

void MainWindow::showWelcomePage() {
    if (QWidget* w = welcomePage()) { tabs_->setCurrentWidget(w); return; }
    WelcomeActions a;
    a.newProject = [this] { showNewProjectWizard(); };
    a.openProject = [this] {
        const QString f = QFileDialog::getOpenFileName(this, tr("Open project"), QString(), tr("AssemblyCore project (*.acproj)"));
        if (!f.isEmpty()) openProject(f);
    };
    a.openRecent = [this](const QString& f) { openProject(f); };
    a.fromSample = [this](const QString& id) { showNewProjectWizard(id); };
    a.openDocument = [this](const QString& path) { QDesktopServices::openUrl(QUrl::fromLocalFile(path)); };
    QWidget* page = makeWelcomePage(ctx_, a, tabs_);
    tabs_->setCurrentIndex(tabs_->insertTab(0, page, tr("Welcome")));
}

void MainWindow::openHelpDocument(const QString& name) {
    QString dir = fromStd(ctx_.settings.get("paths.docs"));
    if (dir.isEmpty()) dir = docsDir();
    if (dir.isEmpty()) { warn(tr("Help"), tr("The documents folder (docs) was not found next to the IDE.")); return; }
    const QString path = name.isEmpty() ? dir : dir + "/" + name;
    if (!QFileInfo::exists(path)) { warn(tr("Help"), tr("%1 was not found.").arg(QDir::toNativeSeparators(path))); return; }
    if (quiet_) { ctx_.log.fire(tr("Open %1").arg(path)); return; }
    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

bool MainWindow::upgradeFromV24(const QString& dirArg, bool openAfter) {
    if (!ctx_.workspace.hasProject() || ctx_.workspace.project().file.empty()) { warn(tr("Upgrade from Spec v24"), tr("Open (or save) a project first.")); return false; }
    QString dir = dirArg;
    if (dir.isEmpty()) {
        if (quiet_) return false;
        QDialog dlg(this);
        dlg.setObjectName("upgradeV24Dialog");
        dlg.setWindowTitle(tr("Upgrade from Spec v24"));
        auto* lay = new QVBoxLayout(&dlg);
        auto* text = new QLabel(tr("Converts this project's sources from spec v24 to v31 and writes them, with the project file and the files it names, "
                                   "to the folder below. The project itself is not changed (unsaved changes are included in the copy).\n\n"
                                   "Every changed line gets a mark in a comment above it:\n"
                                   "  [V31-AUTO]   converted mechanically - a glance is enough\n"
                                   "  [V31-CHECK]  converted, but the tool made a choice - confirm it, then delete the mark\n"
                                   "  [V31-TODO]   not converted - change it by hand (the file does not assemble until then)\n"
                                   "Search for \"V31-\" to find them. The rules (U01..U06) are explained in docs/V24_UPGRADE.md."));
        text->setWordWrap(true);
        lay->addWidget(text);
        auto* row = new QHBoxLayout;
        auto* edit = new QLineEdit(QDir::toNativeSeparators(fromStd(defaultUpgradeDir(ctx_.workspace))));
        edit->setObjectName("upgradeDirEdit");
        auto* browse = new QPushButton(tr("Browse..."));
        connect(browse, &QPushButton::clicked, &dlg, [&] {
            const QString d = QFileDialog::getExistingDirectory(&dlg, tr("Folder for the upgraded copy"), edit->text());
            if (!d.isEmpty()) edit->setText(QDir::toNativeSeparators(d));
        });
        row->addWidget(new QLabel(tr("Write the copy to:")));
        row->addWidget(edit, 1);
        row->addWidget(browse);
        lay->addLayout(row);
        auto* box = new QDialogButtonBox(QDialogButtonBox::Cancel);
        QPushButton* go = box->addButton(tr("Upgrade"), QDialogButtonBox::AcceptRole);
        go->setDefault(true);
        connect(box, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
        connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        lay->addWidget(box);
        dlg.resize(720, 0);
        if (dlg.exec() != QDialog::Accepted || edit->text().trimmed().isEmpty()) return false;
        dir = edit->text().trimmed();
    }
    flushTabs();
    ProjectUpgrade u;
    std::string err;
    const std::string stamp = toStd(QDate::currentDate().toString("yyyy-MM-dd"));
    if (!upgradeProjectFromV24(ctx_.workspace, norm(dir), stamp, u, err)) { warn(tr("Upgrade from Spec v24"), fromStd(err)); return false; }
    {
        std::istringstream lines(u.report);
        for (std::string l; std::getline(lines, l);) ctx_.log.fire(fromStd(l));
    }
    const asmcore::UpgradeResult& r = u.result;
    QString summary;
    if (!r.anythingToDo()) summary = tr("Nothing to upgrade: no MOV writes MAIN_CSR_DATA_BUF and no EXEC_CSR WRITE_BUF was found. The copy is in %1.").arg(fromStd(u.outDir));
    else summary = tr("Written to %1.\n\n%2 AUTO (a glance is enough), %3 CHECK (confirm), %4 TODO (change by hand).\nThe copy %5.\n\nThe report: %6")
                       .arg(fromStd(u.outDir)).arg(r.count("AUTO")).arg(r.count("CHECK")).arg(r.count("TODO"))
                       .arg(u.assembles ? tr("assembles") : tr("does not assemble yet (%n error(s), listed in the report)", "", u.errors))
                       .arg(fromStd(u.reportFile));
    if (!u.notWritten.empty()) summary += tr("\n\n%n changed file(s) outside the project folder were NOT written: upgrade them on their own (see the report).", "", (int)u.notWritten.size());
    bool open = openAfter;
    if (!quiet_) {
        QMessageBox mb(QMessageBox::Information, tr("Upgrade from Spec v24"), summary, QMessageBox::NoButton, this);
        mb.setObjectName("upgradeV24Result");
        QPushButton* o = mb.addButton(tr("Open the Upgraded Project"), QMessageBox::AcceptRole);
        QPushButton* rep = mb.addButton(tr("Show the Report"), QMessageBox::ActionRole);
        mb.addButton(QMessageBox::Close);
        mb.setDefaultButton(o);
        mb.exec();
        open = mb.clickedButton() == o;
        if (mb.clickedButton() == rep) QDesktopServices::openUrl(QUrl::fromLocalFile(fromStd(u.reportFile)));
    } else {
        ctx_.log.fire(summary);
    }
    const std::string origBase = ctx_.workspace.project().baseDir();
    if (open && openProject(fromStd(u.projectFile)) && !r.marks.empty()) {   // show the first mark
        Location l;
        l.file = joinPath(u.outDir, relativeTo(origBase, r.marks[0].file));
        l.line = r.marks[0].line;
        ctx_.goTo.fire(l);
    }
    return true;
}

void MainWindow::saveDraftsNow() {
    if (!ctx_.workspace.hasProject()) return;
    flushTabs();                                                            // the designers' and block editors' text into the workspace
    std::set<std::string> skip;
    for (const auto& kv : generatedFiles(ctx_.workspace)) skip.insert(kv.first);   // made again from the blocks
    saveDrafts(ctx_.workspace, std::time(nullptr), skip);
}

void MainWindow::offerDrafts() {
    const std::vector<Draft> drafts = pendingDrafts(ctx_.workspace);
    if (drafts.empty()) return;
    std::vector<bool> pick;
    if (draftChooser_) {
        pick = draftChooser_(drafts);
    } else {
        QDialog dlg(this);
        dlg.setObjectName("recoverDialog");
        dlg.setWindowTitle(tr("Recover unsaved changes"));
        auto* lay = new QVBoxLayout(&dlg);
        auto* text = new QLabel(tr("The IDE did not close normally last time. These files had changes that were not saved. "
                                   "Checked files get their unsaved text back (still unsaved: look at it, then save); the others are discarded."));
        text->setWordWrap(true);
        lay->addWidget(text);
        auto* list = new QTreeWidget;
        list->setObjectName("recoverList");
        list->setRootIsDecorated(false);
        list->setHeaderLabels({tr("File"), tr("Draft saved"), tr("Note")});
        for (const Draft& d : drafts) {
            auto* it = new QTreeWidgetItem(list);
            it->setText(0, fromStd(relativeTo(ctx_.workspace.project().baseDir(), d.file)));
            it->setText(1, QDateTime::fromSecsSinceEpoch(d.savedAt).toString("yyyy-MM-dd HH:mm:ss"));
            if (d.fileChanged) it->setText(2, tr("The file changed on disk after this draft: restoring replaces that newer text in the editor"));
            it->setCheckState(0, d.fileChanged ? Qt::Unchecked : Qt::Checked);
        }
        list->resizeColumnToContents(0);
        list->resizeColumnToContents(1);
        lay->addWidget(list);
        auto* box = new QDialogButtonBox;
        QPushButton* restore = box->addButton(tr("Restore Checked"), QDialogButtonBox::AcceptRole);
        QPushButton* discard = box->addButton(tr("Discard All"), QDialogButtonBox::DestructiveRole);
        restore->setDefault(true);
        bool discardAll = false;
        connect(restore, &QPushButton::clicked, &dlg, &QDialog::accept);
        connect(discard, &QPushButton::clicked, &dlg, [&] {
            if (QMessageBox::question(&dlg, tr("Recover unsaved changes"), tr("Discard every draft? Their unsaved changes are lost."),
                                      QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
            discardAll = true;
            dlg.accept();
        });
        lay->addWidget(box);
        dlg.resize(760, 320);
        dlg.exec();                                                         // closing the window = Restore Checked: nothing is lost that way
        for (int i = 0; i < list->topLevelItemCount(); i++) pick.push_back(!discardAll && list->topLevelItem(i)->checkState(0) == Qt::Checked);
    }
    int restored = 0;
    for (size_t i = 0; i < drafts.size(); i++) {
        if (i < pick.size() && pick[i]) {
            restoreDraft(ctx_.workspace, drafts[i]);
            openFile(drafts[i].file);
            restored++;
            ctx_.log.fire(tr("Restored the unsaved changes of %1 (draft of %2); save it to keep them")
                              .arg(fromStd(drafts[i].file), QDateTime::fromSecsSinceEpoch(drafts[i].savedAt).toString("yyyy-MM-dd HH:mm:ss")));
        } else {
            ctx_.workspace.fileSystem()->remove(drafts[i].draftPath);
            ctx_.log.fire(tr("Discarded the draft of %1").arg(fromStd(drafts[i].file)));
        }
    }
    if (restored) updateTitle();
}

bool MainWindow::closeProject() {
    if (!maybeSaveAll()) return false;
    if (ctx_.workspace.hasProject()) clearDrafts(ctx_.workspace);         // closed normally: saved or discarded on purpose
    ctx_.debugger.saveBreakpoints();
    ctx_.debugger.stop();
    while (tabs_->count()) {
        if (auto* tab = dynamic_cast<DocumentTab*>(tabs_->widget(0))) {
            QWidget* w = tabs_->widget(0);
            const std::string tpath = tab->tabPath();
            tabs_->removeTab(0);
            docTabs_.erase(tpath);
            delete w;
            ctx_.workspace.close(tpath);
            continue;
        }
        auto* e = qobject_cast<CodeEditor*>(tabs_->widget(0));
        if (!e) {                                                           // a tab that is no document (the Welcome page)
            QWidget* w = tabs_->widget(0);
            tabs_->removeTab(0);
            w->hide();
            w->deleteLater();                                               // later: this may run from one of its own buttons
            continue;
        }
        std::string path = e->path();
        tabs_->removeTab(0);
        editors_.erase(path);
        delete e;
        ctx_.workspace.close(path);
    }
    return true;
}

void MainWindow::endProject() {
    if (!ctx_.workspace.hasProject()) return;
    const QString name = fromStd(ctx_.workspace.project().name);
    saveSession();                                  // so that opening the project again brings the same files back
    if (!closeProject()) return;                    // asks about unsaved changes; Cancel keeps everything as it was
    ctx_.workspace.closeProject();
    ctx_.snapshot.reset();
    refreshReadiness(nullptr);
    ctx_.log.fire(tr("Closed project %1").arg(name));
    updateTitle();
    if (settingBool(ctx_.settings, "welcome.show")) showWelcomePage();
}

bool MainWindow::openProject(const QString& file) {
    if (!closeProject()) return false;
    std::vector<std::string> errs;
    std::string path = norm(file);
    if (!ctx_.workspace.openProject(path, errs)) {
        QString m;
        for (auto& e : errs) m += fromStd(e) + "\n";
        warn(tr("Open project"), m);
        return false;
    }
    ctx_.settings.pushRecent("recent.projects", path);
    updateRecentMenu();
    ctx_.snapshot.reset();
    refreshReadiness(nullptr);
    ctx_.debugger.loadBreakpoints();
    restoreSession();
    offerDrafts();                                                          // what a crash left behind
    if (tabs_->count() == 0 && !ctx_.workspace.project().sources.empty()) openFile(ctx_.workspace.project().absolute(ctx_.workspace.project().sources[0]));
    ctx_.log.fire(tr("Opened project %1").arg(fromStd(path)));
    // the project may name the burned image its debugging fetches from (debug_eeprom); otherwise the build's
    if (const std::string& img = ctx_.workspace.project().debugEeprom; !img.empty()) {
        std::string why;
        if (ctx_.debugger.useEepromImage(ctx_.workspace.project().absolute(img), why))
            ctx_.log.fire(tr("This project debugs from the burned EEPROM image %1 (debug_eeprom); Debug > Debug from the Build's EEPROM switches back").arg(fromStd(img)));
        else
            ctx_.log.fire(tr("debug_eeprom %1 cannot be used: %2").arg(fromStd(img), fromStd(why)));
    } else {
        ctx_.debugger.useBuildEeprom();
    }
    updateTitle();
    return true;
}

bool MainWindow::newProject(const QString& file) {
    if (!closeProject()) return false;
    std::string path = norm(file);
    std::string name = toStd(QFileInfo(file).completeBaseName());
    ctx_.workspace.newProject(path, name);
    Project& p = ctx_.workspace.project();
    p.sources.push_back("main.asm");
    std::string err;
    std::string main = p.absolute("main.asm");
    if (!ctx_.workspace.fileSystem()->exists(main)) {
        ctx_.workspace.setText(main, newProgramText(name));
        ctx_.workspace.save(main, err);
    }
    ctx_.workspace.projectEdited();
    if (!ctx_.workspace.saveProject(err)) { warn(tr("New project"), fromStd(err)); return false; }
    if (!ensureDraftDir(ctx_.workspace)) ctx_.log.fire(tr("The draft folder %1 could not be made: unsaved changes are not kept for crash recovery until it can").arg(fromStd(draftDir(ctx_.workspace.project()))));
    ctx_.settings.pushRecent("recent.projects", path);
    updateRecentMenu();
    ctx_.snapshot.reset();
    refreshReadiness(nullptr);
    openFile(main);
    updateTitle();
    return true;
}

void MainWindow::updateRecentMenu() {
    if (!recentMenu_) return;
    recentMenu_->clear();
    for (const std::string& p : ctx_.settings.getList("recent.projects")) {
        QAction* a = recentMenu_->addAction(fromStd(p));
        connect(a, &QAction::triggered, this, [this, p] { openProject(fromStd(p)); });
    }
    recentMenu_->setEnabled(!recentMenu_->isEmpty());
}

void MainWindow::restoreSession() {
    for (const std::string& p : ctx_.settings.getList("session." + ctx_.workspace.project().file)) {
        if (p == "simulator:") { openSimulator(); continue; }
        if (ctx_.workspace.fileSystem()->exists(p)) openFile(p);
    }
}

void MainWindow::saveSession() {
    if (!ctx_.workspace.hasProject()) return;
    std::vector<std::string> open;
    for (int i = 0; i < tabs_->count(); i++) {
        if (auto* e = qobject_cast<CodeEditor*>(tabs_->widget(i))) open.push_back(e->path());
        else if (auto* d = dynamic_cast<DocumentTab*>(tabs_->widget(i))) open.push_back(d->tabPath());
    }
    ctx_.settings.setList("session." + ctx_.workspace.project().file, open);
}

// Dialogs go through these two so that a test (setQuiet) never blocks on a modal window: warnings are logged, questions get `quietAnswer`.
void MainWindow::warn(const QString& title, const QString& text) {
    if (quiet_) { ctx_.log.fire(title + ": " + text); warnings_ << text; return; }
    QMessageBox::warning(this, title, text);
}

bool MainWindow::askLiveFallback(LiveRelay& relay, const std::string& connection, const std::string& why, bool midRun) {
    QStringList devs;
    bool noVirtual = false;
    for (const LiveRelay::Device& d : relay.devices()) {
        if (d.connection != connection) continue;
        devs << QString("%1 (0x%2)").arg(fromStd(d.device)).arg(d.addr, 2, 16, QChar('0'));
        if (!d.hasVirtual) noVirtual = true;
    }
    const LiveRelay::Connection* c = relay.connection(connection);
    const QString label = c && c->link ? fromStd(c->link->label()) : (c ? fromStd(c->type) : QString());
    QString text = tr("Connection %1 (%2): %3").arg(fromStd(connection)).arg(label).arg(fromStd(why)) + "\n" +
                   tr("Devices on it: %1").arg(devs.join(", ")) + "\n\n" +
                   tr("Go on with the virtual I2C module for these devices?");
    if (noVirtual) text += "\n" + tr("(A device without a virtual module answers from its plain register table.)");
    if (midRun) text += "\n" + tr("(What was already written to the real sensor does not carry over: the virtual module starts from its own initial state.)");
    bool useVirtual = quietLive_;
    if (quiet_) ctx_.log.fire(tr("Connection failed") + ": " + text);
    else {
        QMessageBox box(QMessageBox::Warning, tr("Connection failed"), text, QMessageBox::NoButton, this);
        QPushButton* v = box.addButton(tr("Use the virtual I2C module"), QMessageBox::AcceptRole);
        QPushButton* stop = box.addButton(tr("Stop the simulation"), QMessageBox::RejectRole);
        box.setDefaultButton(stop);
        box.exec();
        useVirtual = box.clickedButton() == v;
    }
    if (useVirtual) {
        relay.useVirtual(connection, why);
        ctx_.log.fire(tr("[live] %1 now answer from the virtual I2C module (connection %2 failed: %3); this applies to this simulation only")
                          .arg(devs.join(", ")).arg(fromStd(connection)).arg(fromStd(why)));
    }
    return useVirtual;
}

QMessageBox::StandardButton MainWindow::ask(const QString& title, const QString& text, QMessageBox::StandardButtons buttons, QMessageBox::StandardButton quietAnswer) {
    if (quiet_) { ctx_.log.fire(title + ": " + text); return quietAnswer; }
    return QMessageBox::question(this, title, text, buttons);
}

void MainWindow::updateTitle() {
    QString t = "AssemblyCoreIDE";
    if (ctx_.workspace.hasProject()) t = fromStd(ctx_.workspace.project().name) + " - " + t;
    if (closeProjectAct_) closeProjectAct_->setEnabled(ctx_.workspace.hasProject());
    if (openHardwareAct_) openHardwareAct_->setEnabled(ctx_.workspace.hasProject() && !ctx_.workspace.project().hardware.empty());
    if (ctx_.workspace.anyDirty()) t += " *";
    setWindowTitle(t);
    for (int i = 0; i < tabs_->count(); i++) {
        if (auto* tab = dynamic_cast<DocumentTab*>(tabs_->widget(i))) {
            bool dirty = false;
            for (const std::string& p : tab->workspacePaths()) if (Document* doc = ctx_.workspace.find(p)) dirty |= doc->dirty;
            tabs_->setTabText(i, dirty ? tab->tabTitle() + " *" : tab->tabTitle());
            continue;
        }
        auto* e = qobject_cast<CodeEditor*>(tabs_->widget(i));
        if (!e) continue;
        Document* d = ctx_.workspace.find(e->path());
        QString name = QFileInfo(fromStd(e->path())).fileName();
        tabs_->setTabText(i, d && d->dirty ? name + " *" : name);
    }
}

// ---- readiness ---------------------------------------------------------------------------------------------------------------------
QString MainWindow::readinessLevelName(int level) {
    return level <= 0 ? tr("L0 structural") : level == 1 ? tr("L1 binary-approved") : tr("L2 timing-approved");
}

QString MainWindow::readinessChipText() const { return readinessChip_ ? readinessChip_->text() : QString(); }

// The explanation as a page: the level, what it allows, what must not be claimed, and what is missing (the next level's first).
static QString readinessHtml(const asmcore::Readiness& r, bool haveBuild) {
    auto esc = [](const std::string& s) { return fromStd(s).toHtmlEscaped(); };
    const char* colour = r.level <= 0 ? "#b45309" : r.level == 1 ? "#1d4ed8" : "#15803d";
    QString h = QString("<h2 style='color:%1'>%2</h2>").arg(colour, MainWindow::readinessLevelName(r.level).toHtmlEscaped());
    if (!haveBuild) h += "<p><i>" + MainWindow::tr("No build yet: this is the level of the default profile.").toHtmlEscaped() + "</i></p>";
    const QString may = r.level <= 0 ? MainWindow::tr("Check the program (syntax, fields, ranges, data flow), look at the layout, simulate and compare alternatives.")
                      : r.level == 1 ? MainWindow::tr("Burn the images: the encoding, the placement and the load plan are the hardware's.")
                                     : MainWindow::tr("Sign off the timing: the WCET and the event latency are bounded with confirmed numbers.");
    const QString mayNot = r.level <= 0 ? MainWindow::tr("That the image boots or runs correctly on the hardware, or that any cycle count is a guarantee.")
                         : r.level == 1 ? MainWindow::tr("That a WCET or an event latency is a guarantee: the timing is planning-only.")
                                        : MainWindow::tr("Timing behaviour of an architecture nobody has validated in RTL.");
    h += "<p><b>" + MainWindow::tr("You may:").toHtmlEscaped() + "</b> " + may.toHtmlEscaped() + "<br><b>" + MainWindow::tr("Do not claim:").toHtmlEscaped() + "</b> " + mayNot.toHtmlEscaped() + "</p>";
    h += "<p>" + MainWindow::tr("The level is decided by what has been confirmed against the hardware, not by whether the program builds. It changes nothing that is computed.").toHtmlEscaped() + "</p>";
    int shown = -1;
    for (const asmcore::ReadinessItem& it : r.missing) {
        if (it.blocks != shown) {
            if (shown != -1) h += "</ul>";
            h += "<h3>" + MainWindow::tr("Missing for %1").arg(MainWindow::readinessLevelName(it.blocks)).toHtmlEscaped() + "</h3><ul>";
            shown = it.blocks;
        }
        const QString kind = it.kind == "profile" ? MainWindow::tr("profile group") : it.kind == "parameter" ? MainWindow::tr("hardware parameter") : MainWindow::tr("not in the tools yet");
        const ReadinessWords words = readinessWords(it);                 // in the language of the interface
        h += "<li><b>" + words.title.toHtmlEscaped() + "</b> <span style='color:gray'>(" + kind.toHtmlEscaped() + ": <code>" + esc(it.id) + "</code>)</span>";
        if (!words.why.isEmpty()) h += "<br>" + words.why.toHtmlEscaped();
        h += "<br><i>" + words.fix.toHtmlEscaped() + "</i></li>";
    }
    if (shown != -1) h += "</ul>";
    return h;
}

void MainWindow::refreshReadiness(const SnapshotPtr& s) {
    const asmcore::Readiness r = s ? s->readiness : asmcore::readiness(asmcore::Profile(), &ctx_.debugger.simParams().params());
    readinessChip_->setText(tr("Readiness: L%1").arg(r.level));
    readinessChip_->setStyleSheet(r.level <= 0 ? "color:#b45309; font-weight:bold" : r.level == 1 ? "color:#1d4ed8; font-weight:bold" : "color:#15803d; font-weight:bold");
    if (readinessWindow_)
        if (auto* page = readinessWindow_->findChild<QTextBrowser*>("readinessPage")) page->setHtml(readinessHtml(r, s != nullptr));
}

QWidget* MainWindow::showReadiness() {
    if (!readinessWindow_) {
        auto* d = new QDialog(this);
        d->setObjectName("readinessWindow");
        d->setWindowTitle(tr("Readiness of the build"));
        d->resize(720, 560);
        auto* lay = new QVBoxLayout(d);
        auto* page = new QTextBrowser(d);
        page->setObjectName("readinessPage");
        page->setOpenLinks(false);
        lay->addWidget(page);
        readinessWindow_ = d;
    }
    refreshReadiness(ctx_.snapshot);
    readinessWindow_->show();                                        // not modal: it stays beside the work and follows the builds
    readinessWindow_->raise();
    return readinessWindow_;
}

// ---- builds ------------------------------------------------------------------------------------------------------------------------
void MainWindow::scheduleBuild() {
    if (!ctx_.workspace.hasProject()) return;
    buildTimer_.start();
}

bool MainWindow::checkedLanguage(const QString& code) const {
    if (auto* g = findChild<QActionGroup*>("languageGroup"))
        for (QAction* a : g->actions()) if (a->data().toString() == code) return a->isChecked();
    return false;
}

bool MainWindow::checkedAction(const QString& group, const QString& text) const {
    if (auto* g = findChild<QActionGroup*>(group))
        for (QAction* a : g->actions()) if (a->text() == text) return a->isChecked();
    return false;
}

void MainWindow::flushBuildTimer() {
    flushTabs();
    if (buildTimer_.isActive()) { buildTimer_.stop(); ctx_.build.request(ctx_.workspace.snapshot()); }
}

void MainWindow::buildNow(bool writeOutputs) {
    if (!ctx_.workspace.hasProject()) { statusBar()->showMessage(tr("No project is open"), 4000); return; }
    buildTimer_.stop();
    if (writeOutputs) {
        std::string err;
        flushTabs();
        if (!ctx_.workspace.saveAll(err)) warn(tr("Save"), fromStd(err));
    }
    buildLabel_->setText(tr("Building..."));
    flushTabs();
    uint64_t id = ctx_.build.request(ctx_.workspace.snapshot());
    if (writeOutputs) explicitBuild_ = id;
}

void MainWindow::onSnapshot(SnapshotPtr s) {
    ctx_.snapshot = s;
    ctx_.snapshotChanged.fire(s);
    if (pendingStart_) {
        if (s->revision != ctx_.workspace.revision()) buildNow(false);        // edited meanwhile: build again
        else {
            pendingStart_ = false;
            std::string why;
            if (!ctx_.debugger.start(why)) { warn(tr("Debug"), fromStd(why)); runAfterLoad_ = false; }
        }
    }
    for (auto& kv : editors_) kv.second->setSnapshot(s);
    refreshReadiness(s);
    int e = s->result.errorCount(), w = s->result.warningCount();
    buildLabel_->setText(e ? tr("%1 error(s), %2 warning(s)").arg(e).arg(w)
                           : w ? tr("OK, %1 warning(s) - %2 ms").arg(w).arg(s->milliseconds, 0, 'f', 0) : tr("OK - %1 ms").arg(s->milliseconds, 0, 'f', 0));
    if (s->id == explicitBuild_) {
        explicitBuild_ = 0;
        ctx_.log.fire(tr("Build %1: %2 error(s), %3 warning(s)").arg(e ? tr("failed") : tr("succeeded")).arg(e).arg(w));
        for (auto& d : s->result.diags) ctx_.log.fire(fromStd(d.loc.file) + ":" + QString::number(d.loc.line) + ": " + (d.sev == asmcore::Diagnostic::Error ? "error " : "warning ") + fromStd(d.code) + ": " + fromStd(d.msg));
        if (s->result.ok) {
            std::string err;
            ArtifactOptions ao;
            ao.sources = s->sources;
            ao.profile = &s->profile;
            auto files = writeArtifacts(*ctx_.workspace.fileSystem(), s->prefix, s->result, ao, err);
            for (auto& f : files) ctx_.log.fire(tr("  wrote %1").arg(fromStd(f)));
            if (!err.empty()) ctx_.log.fire(tr("  cannot write %1").arg(fromStd(err)));
            for (const asmcore::WcetResult& wc : s->result.wcet) ctx_.log.fire(tr("  WCET %1: %2").arg(fromStd(wc.name), !wc.bounded ? tr("unbounded") : wc.fetchCycles ? tr("%1 cycles (%2 executing + %3 fetching the instructions)").arg(wc.cycles).arg(wc.cycles - wc.fetchCycles).arg(wc.fetchCycles) : tr("%1 cycles").arg(wc.cycles)));
            if (!s->result.wcet.empty() && s->readiness.level < 2)
                ctx_.log.fire(tr("  The WCET is planning-only, not a guarantee: readiness is %1 (click the level in the status bar to see what is missing).").arg(readinessLevelName(s->readiness.level)));
            if (!s->fetchModel.empty() && !s->result.wcet.empty())
                ctx_.log.fire(tr("  Fetch time is counted as: %1. Waiting for the other sequencer (shared bus, arbiters) is not counted.").arg(fromStd(s->fetchModel)));
            if (!s->cycleOverrides.empty()) {
                QStringList l;
                for (auto& o : s->cycleOverrides) l << fromStd(o);
                ctx_.log.fire(tr("  Cycle counts and WCET use the simulator's hardware parameters: %1").arg(l.join(", ")));
            }
        }
        if (docks_.contains("output")) docks_["output"]->show();
    }
}

// ---- search in the project -------------------------------------------------------------------------------------------------------
void MainWindow::findInProject() {
    bool ok = false;
    QString text = QInputDialog::getText(this, tr("Find in project"), tr("Text:"), QLineEdit::Normal, QString(), &ok);
    if (!ok || text.isEmpty()) return;
    std::vector<Location> hits;
    std::string needle = toStd(text);
    auto lower = [](std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; };
    std::string n = lower(needle);
    std::vector<std::string> files;
    for (auto& s : ctx_.workspace.project().sources) files.push_back(ctx_.workspace.project().absolute(s));
    for (auto& p : ctx_.workspace.openPaths()) if (std::find(files.begin(), files.end(), p) == files.end()) files.push_back(p);
    for (const std::string& f : files) {
        std::string t;
        if (Document* d = ctx_.workspace.find(f)) t = d->text;
        else if (!ctx_.workspace.fileSystem()->read(f, t)) continue;
        std::string lt = lower(t);
        int line = 1;
        size_t ls = 0;
        for (size_t at = lt.find(n); at != std::string::npos; at = lt.find(n, at + 1)) {
            for (size_t i = ls; i < at; i++) if (t[i] == '\n') { line++; ls = i + 1; }
            hits.push_back(Location{f, line, (int)(at - ls), (int)(at - ls + n.size())});
        }
    }
    ctx_.showReferences.fire(tr("Find \"%1\" (%2)").arg(text).arg(hits.size()), hits);
}

// ---- window events -------------------------------------------------------------------------------------------------------------------
bool MainWindow::event(QEvent* e) {
    if (e->type() == QEvent::WindowActivate) checkExternalChanges();
    return QMainWindow::event(e);
}

void MainWindow::checkExternalChanges() {
    if (askedExternal_) return;
    askedExternal_ = true;
    for (const std::string& p : ctx_.workspace.externallyChanged()) {
        auto r = ask(tr("File changed"), tr("%1 changed on disk. Reload it?").arg(fromStd(p)), QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (r == QMessageBox::Yes) ctx_.workspace.reload(p);
        else ctx_.workspace.keepBuffer(p);                                    // keep the edits; they now differ from the disk
    }
    askedExternal_ = false;
}

// ---- debugging ---------------------------------------------------------------------------------------------------------------------
QAction* MainWindow::debugAction(const QString& name) const {
    if (name == "start") return actStart_;
    if (name == "pause") return actPause_;
    if (name == "stop") return actStop_;
    if (name == "restart") return actRestart_;
    if (name == "into") return actInto_;
    if (name == "over") return actOver_;
    if (name == "out") return actOut_;
    if (name == "tocursor") return actToCursor_;
    if (name == "breakpoint") return actToggleBp_;
    return nullptr;
}

void MainWindow::createDebugActions() {
    QMenu* dbg = menuBar()->addMenu(tr("&Debug"));
    QToolBar* tb = addToolBar(tr("Debug"));
    tb->setObjectName("debugToolBar");
    auto make = [&](const QString& text, const QKeySequence& key, auto fn, bool toolbar = true) {
        QAction* a = dbg->addAction(text);
        if (!key.isEmpty()) a->setShortcut(key);
        connect(a, &QAction::triggered, this, fn);
        if (toolbar) tb->addAction(a);
        return a;
    };
    actStart_ = make(tr("Start / Continue"), QKeySequence("F5"), [this] {
        if (!ctx_.debugger.active()) startDebug(true);
        else if (!ctx_.debugger.running()) ctx_.debugger.runLive();
    });
    actPause_ = make(tr("Pause"), QKeySequence("F6"), [this] { ctx_.debugger.pause(); });
    actStop_ = make(tr("Stop"), QKeySequence("Shift+F5"), [this] { ctx_.debugger.stop(); updateDebugActions(); });
    actRestart_ = make(tr("Restart"), QKeySequence("Ctrl+Shift+F5"), [this] { restartDebug(); });
    dbg->addSeparator();
    tb->addSeparator();
    actInto_ = make(tr("Step Into"), QKeySequence("F11"), [this] { if (!ctx_.debugger.active()) startDebug(false); else ctx_.debugger.stepInto(); });
    actOver_ = make(tr("Step Over"), QKeySequence("F10"), [this] { if (!ctx_.debugger.active()) startDebug(false); else ctx_.debugger.stepOver(); });
    actOut_ = make(tr("Step Out"), QKeySequence("Shift+F11"), [this] { ctx_.debugger.stepOut(); });
    {   // one instruction of a chosen sequencer, whatever the focus is
        QAction* sm = dbg->addAction(tr("Step Main"));
        sm->setShortcut(QKeySequence("Ctrl+F11"));
        sm->setObjectName("stepMainAction");
        connect(sm, &QAction::triggered, this, [this] { if (ctx_.debugger.active() && !ctx_.debugger.running()) { ctx_.debugger.setFocus(asmcore::Domain::Main); ctx_.debugger.stepInto(); } });
        QAction* sp = dbg->addAction(tr("Step Peri"));
        sp->setShortcut(QKeySequence("Ctrl+Shift+F11"));
        sp->setObjectName("stepPeriAction");
        connect(sp, &QAction::triggered, this, [this] { if (ctx_.debugger.active() && !ctx_.debugger.running()) { ctx_.debugger.setFocus(asmcore::Domain::Peri); ctx_.debugger.stepInto(); } });
    }
    actToCursor_ = make(tr("Run to Cursor"), QKeySequence("Ctrl+F10"), [this] {
        CodeEditor* e = currentEditor();
        if (!e || !ctx_.debugger.active()) { statusBar()->showMessage(tr("Start debugging first"), 4000); return; }
        std::string why;
        if (!ctx_.debugger.runToLine(e->path(), e->textCursor().blockNumber() + 1, why)) statusBar()->showMessage(fromStd(why), 4000);
    });
    dbg->addSeparator();
    tb->addSeparator();
    actToggleBp_ = make(tr("Toggle Breakpoint"), QKeySequence("F9"), [this] {
        CodeEditor* e = currentEditor();
        if (!e) return;
        int line = e->textCursor().blockNumber() + 1;
        int used = ctx_.debugger.toggleLineBreakpoint(e->path(), line);
        if (used == 0) statusBar()->showMessage(tr("No code on or after this line"), 4000);
        else if (used != line) statusBar()->showMessage(tr("That line has no code: breakpoint moved to line %1").arg(used), 4000);
    });
    dbg->addAction(tr("Remove All Breakpoints"), this, [this] { ctx_.debugger.clearLineBreakpoints(); });
    dbg->addSeparator();
    {                                                                    // the simulator page, and the parameters at hand from anywhere
        QAction* sim = dbg->addAction(tr("Simulator"));
        sim->setShortcut(QKeySequence("Ctrl+Shift+M"));
        sim->setObjectName("simulatorAction");
        connect(sim, &QAction::triggered, this, [this] { openSimulator(); });
        {   // where the decoders fetch from when the project does not say: the hardware as it was described, or as the specification has it
            QMenu* fm = dbg->addMenu(tr("Default Fetch Model"));
            fm->setObjectName("fetchDefaultMenu");
            fm->setToolTipsVisible(true);
            auto* grp = new QActionGroup(this);
            grp->setObjectName("fetchDefaultGroup");
            struct Choice { const char* id; QString text, tip; };
            const Choice choices[] = {
                {"eeprom", tr("Every instruction is read from the I2C EEPROM (as the hardware was described)"),
                 tr("fetch.source = eeprom: before it executes an instruction, the decoder reads it from the EEPROM over the I2C bus. Thousands of cycles each; shares the bus with EXEC_XFER.")},
                {"frontend", tr("Boot loads the program into the SRAM (as specification v31 has it)"),
                 tr("fetch.source = frontend: at power-on boot copies the ROM into the program SRAM, then the two Frontends fetch from the SRAM. A few cycles each.")},
            };
            for (const Choice& c : choices) {
                QAction* a = fm->addAction(c.text);
                a->setObjectName(QString("fetchDefault_") + c.id);
                a->setToolTip(c.tip);
                a->setCheckable(true);
                a->setActionGroup(grp);
                a->setChecked(ctx_.debugger.fetchDefault() == c.id);
                const std::string id = c.id;
                connect(a, &QAction::triggered, this, [this, id] {
                    ctx_.debugger.setFetchDefault(id);
                    ctx_.log.fire(ctx_.debugger.projectSetsFetchSource()
                                      ? tr("Default fetch model: %1. This project sets fetch.source itself (%2), which wins.").arg(fromStd(id), fromStd(ctx_.debugger.effectiveFetchSource()))
                                      : tr("Default fetch model: %1. Cycle counts and the WCET are counted again.").arg(fromStd(id)));
                });
            }
            fm->addSeparator();
            QAction* note = fm->addAction(QString());
            note->setObjectName("fetchDefaultNote");
            note->setEnabled(false);
            auto refresh = [this, note] {
                note->setText(ctx_.debugger.projectSetsFetchSource() ? tr("This project sets fetch.source itself: %1").arg(fromStd(ctx_.debugger.effectiveFetchSource()))
                                                                    : tr("In use now: %1").arg(fromStd(ctx_.debugger.effectiveFetchSource())));
            };
            refresh();
            conns_.add(ctx_.debugger.simParams().changed, refresh);
            conns_.add(ctx_.debugger.fetchDefaultChanged, refresh);
        }
        quickParamsAct_ = dbg->addAction(tr("Quick Parameters..."));
        quickParamsAct_->setShortcut(QKeySequence("Ctrl+Shift+P"));
        quickParamsAct_->setObjectName("quickParamsAction");
        connect(quickParamsAct_, &QAction::triggered, this, [this] {
            QWidget* anchor = nullptr;
            for (QToolBar* t : findChildren<QToolBar*>("debugToolBar")) anchor = t->widgetForAction(quickParamsAct_);
            showQuickParams(ctx_, anchor ? anchor : this, [this](const std::string& key) { showParameterInTab(openSimulator(), key); });
        });
        QAction* autoDebug = dbg->addAction(tr("Auto Debug"));
        autoDebug->setShortcut(QKeySequence("Ctrl+Shift+D"));
        autoDebug->setObjectName("autoDebugAction");
        autoDebug->setToolTip(tr("Find what is wrong and mend what has one sure repair, then run the program at full speed and list what is still wrong"));
        connect(autoDebug, &QAction::triggered, this, [this] {
            QDockWidget* d = dock("autodebug");
            if (!d) return;
            d->show();
            d->raise();
            if (auto* run = d->widget() ? d->widget()->findChild<QPushButton*>("autoDebugFix") : nullptr) run->click();
        });
        // what the decoders fetch: the EEPROM the build would burn (the default), or a burned image (e.g. read back from the board)
        QAction* fromImage = dbg->addAction(tr("Debug from an EEPROM Image..."));
        fromImage->setObjectName("debugFromEepromAction");
        fromImage->setToolTip(tr("The decoders fetch every instruction from a burned EEPROM image (PREFIX.eeprom.bin with its .eeprom.json); the Decoder panel compares what they decode with the source"));
        connect(fromImage, &QAction::triggered, this, [this] {
            const std::string base = ctx_.workspace.hasProject() ? ctx_.workspace.project().absolute(ctx_.workspace.project().outputDir) : std::string();
            const QString f = QFileDialog::getOpenFileName(this, tr("Debug from an EEPROM image"), fromStd(base), tr("EEPROM images (*.eeprom.bin);;All files (*)"));
            if (f.isEmpty()) return;
            std::string why;
            if (!ctx_.debugger.useEepromImage(toStd(f), why)) { QMessageBox::warning(this, tr("EEPROM image"), fromStd(why)); return; }
            statusBar()->showMessage(tr("The decoders fetch from %1").arg(QFileInfo(f).fileName()), 6000);
            if (QDockWidget* d = dock("decoder")) { d->show(); d->raise(); }
            if (ctx_.debugger.active()) ctx_.debugger.stop();
            if (QAction* start = debugAction("start")) start->trigger();
        });
        QAction* fromBuild = dbg->addAction(tr("Debug from the Build's EEPROM"));
        fromBuild->setObjectName("debugFromBuildEepromAction");
        connect(fromBuild, &QAction::triggered, this, [this] {
            ctx_.debugger.useBuildEeprom();
            statusBar()->showMessage(tr("The decoders fetch from the EEPROM image of the newest build (from the next start)"), 6000);
        });
        tb->addSeparator();
        tb->addAction(sim);
        tb->addAction(quickParamsAct_);
        tb->addAction(autoDebug);
        dbg->addSeparator();
    }
    {   // the speed of the simulator: a drop-down in the tool bar (a preset or any number), and Faster / Slower
        tb->addSeparator();
        auto* label = new QLabel(tr("Speed:"));
        label->setToolTip(tr("How fast the simulator runs, in ISA cycles per second of real time (the parameter sim.speed). It can be changed while it runs."));
        tb->addWidget(label);
        speedBox_ = new QComboBox;
        speedBox_->setObjectName("speedBox");
        speedBox_->setEditable(true);
        speedBox_->setInsertPolicy(QComboBox::NoInsert);
        speedBox_->setMinimumWidth(130);
        speedBox_->setToolTip(label->toolTip() + "\n" + tr("Pick a speed or type a number (0 or \"full\" = full speed). Ctrl+Alt+Up / Down: faster / slower."));
        speedBox_->addItem(tr("Full speed"), QVariant::fromValue<qlonglong>(0));
        for (qlonglong v : {100000LL, 10000LL, 1000LL, 100LL, 10LL, 1LL}) speedBox_->addItem(tr("%1 cycles/s").arg(v), QVariant::fromValue<qlonglong>(v));
        tb->addWidget(speedBox_);
        connect(speedBox_, QOverload<int>::of(&QComboBox::activated), this, [this](int i) { setSimSpeed(speedBox_->itemData(i).toLongLong()); });
        connect(speedBox_->lineEdit(), &QLineEdit::editingFinished, this, [this] {
            const QString t = speedBox_->lineEdit()->text().trimmed();
            for (int i = 0; i < speedBox_->count(); i++) if (t == speedBox_->itemText(i)) { setSimSpeed(speedBox_->itemData(i).toLongLong()); return; }     // a preset as it is written
            QString digits;
            for (QChar c : t) if (c.isDigit()) digits += c;
            if (t.compare("full", Qt::CaseInsensitive) == 0 || t.compare(tr("Full speed"), Qt::CaseInsensitive) == 0) setSimSpeed(0);
            else if (!digits.isEmpty() && digits.size() <= 10) setSimSpeed(digits.toLongLong());
            else { statusBar()->showMessage(tr("A speed is a number of cycles per second (0 = full speed)"), 4000); syncSpeedBox(); }
        });
        QAction* faster = dbg->addAction(tr("Faster"));
        faster->setShortcut(QKeySequence("Ctrl+Alt+Up"));
        faster->setObjectName("speedFasterAction");
        connect(faster, &QAction::triggered, this, [this] { stepSimSpeed(+1); });
        QAction* slower = dbg->addAction(tr("Slower"));
        slower->setShortcut(QKeySequence("Ctrl+Alt+Down"));
        slower->setObjectName("speedSlowerAction");
        connect(slower, &QAction::triggered, this, [this] { stepSimSpeed(-1); });
        dbg->addSeparator();
        conns_.add(ctx_.debugger.simParams().changed, [this] { syncSpeedBox(); });
        syncSpeedBox();
    }
    dbg->addAction(tr("Run for N Cycles..."), this, [this] {
        if (!ctx_.debugger.active() || ctx_.debugger.running()) { statusBar()->showMessage(tr("Start debugging first (and pause it)"), 4000); return; }
        bool ok = false;
        int n = QInputDialog::getInt(this, tr("Run for N cycles"), tr("Cycles:"), settingInt(ctx_.settings, "debug.runCycles"), 1, 2000000000, 1, &ok);
        if (!ok) return;
        ctx_.settings.setInt("debug.runCycles", n);
        RunSpec spec;
        spec.maxCycles = (asmcore::sim::Cycle)n;
        spec.stopOnIdle = false;
        ctx_.debugger.run(spec);
    });
    dbg->addAction(tr("Run Until Expression..."), this, [this] {
        if (!ctx_.debugger.active() || ctx_.debugger.running()) { statusBar()->showMessage(tr("Start debugging first (and pause it)"), 4000); return; }
        bool ok = false;
        QString e = QInputDialog::getText(this, tr("Run until"), tr("Stop when this becomes true (e.g.  csr[0x120] == 5):"), QLineEdit::Normal, fromStd(ctx_.settings.get("debug.untilExpr")), &ok);
        if (!ok || e.trimmed().isEmpty()) return;
        ctx_.settings.set("debug.untilExpr", toStd(e));
        ctx_.debugger.runLive(toStd(e.trimmed()));
    });
    dbg->addSeparator();
    auto* focus = dbg->addMenu(tr("Step focus"));
    auto* grp = new QActionGroup(this);
    for (auto kv : {std::pair<const char*, asmcore::Domain>{QT_TR_NOOP("Main sequencer"), asmcore::Domain::Main}, {QT_TR_NOOP("Peri sequencer"), asmcore::Domain::Peri}}) {
        QAction* a = focus->addAction(tr(kv.first));
        a->setCheckable(true);
        a->setActionGroup(grp);
        a->setChecked(kv.second == asmcore::Domain::Main);
        connect(a, &QAction::triggered, this, [this, kv] { ctx_.debugger.setFocus(kv.second); updateDebugActions(); });
    }
    dbg->addSeparator();
    dbg->addAction(tr("Edit Environment File..."), this, [this] { editEnvironmentFile(); });
    addToolBarBreak(Qt::TopToolBarArea);                                    // the two cursors on a row of their own, under the debug tool bar
    addToolBar(Qt::TopToolBarArea, createCursorBar(ctx_, this));
    updateDebugActions();
}

void MainWindow::updateDebugActions() {
    if (!actStart_) return;
    const bool active = ctx_.debugger.active();
    const bool running = ctx_.debugger.running();
    actStart_->setText(active ? tr("Continue") : tr("Start Debugging"));
    actStart_->setEnabled(!running && ctx_.workspace.hasProject());
    actPause_->setEnabled(running);
    actStop_->setEnabled(active);
    actRestart_->setEnabled(active && !running);
    actInto_->setEnabled(!running && ctx_.workspace.hasProject());
    actOver_->setEnabled(!running && ctx_.workspace.hasProject());
    actOut_->setEnabled(active && !running);
    actToCursor_->setEnabled(active && !running);
    QString text;
    ViewPtr v = ctx_.debugger.session().view();
    if (!active) text = pendingStart_ ? tr("Debug: building...") : tr("Debug: off");
    else if (running) {
        const int64_t speed = ctx_.debugger.simParams().params().get("sim.speed");
        text = speed > 0 ? tr("Debug: running (%1 cycles/s)").arg((qlonglong)speed) : tr("Debug: running (full speed)");
        if (v) text += tr(", cycle %1").arg((qulonglong)v->cycle);
    }
    else text = v ? tr("Debug: paused at cycle %1").arg((qulonglong)v->cycle) : tr("Debug: starting...");
    if (active && ctx_.debugger.stale()) text += tr("  (source changed: restart to apply)");
    debugLabel_->setText(text);
}

void MainWindow::startDebug(bool thenRun) {
    if (!ctx_.workspace.hasProject()) { statusBar()->showMessage(tr("No project is open"), 4000); return; }
    runAfterLoad_ = thenRun;
    pendingStart_ = true;                                    // onSnapshot starts the session once a build of the current text is in
    updateDebugActions();
    buildNow(false);
}

void MainWindow::restartDebug() {
    if (ctx_.confirmRedo && !ctx_.confirmRedo()) return;
    bool wasRunning = false;
    if (ctx_.debugger.active()) { wasRunning = false; ctx_.debugger.stop(); }
    startDebug(wasRunning);
}

void MainWindow::setSimSpeed(int64_t v) {
    std::string err;
    if (!ctx_.debugger.simParams().set("sim.speed", std::to_string(v), err)) { statusBar()->showMessage(fromStd(err), 5000); syncSpeedBox(); return; }       // (a running simulator follows at once)
    syncSpeedBox();
    statusBar()->showMessage(v == 0 ? tr("Simulator speed: full speed") : tr("Simulator speed: %1 cycles per second").arg((qlonglong)v), 3000);
}

void MainWindow::stepSimSpeed(int direction) {
    const int64_t now = ctx_.debugger.simParams().params().get("sim.speed");
    const int64_t presets[] = {1, 10, 100, 1000, 10000, 100000, 0};                              // slow ... fast; 0 (full speed) is the fastest
    auto rank = [](int64_t v) { return v == 0 ? (int64_t)1 << 60 : v; };
    int64_t pick = now;
    if (direction > 0) { for (int64_t p : presets) if (rank(p) > rank(now)) { pick = p; break; } }
    else { for (int i = 6; i >= 0; i--) if (rank(presets[i]) < rank(now)) { pick = presets[i]; break; } }
    if (pick != now) setSimSpeed(pick);
    else statusBar()->showMessage(direction > 0 ? tr("Already at full speed") : tr("Already at the slowest speed"), 3000);
}

void MainWindow::syncSpeedBox() {
    if (!speedBox_) return;
    const int64_t v = ctx_.debugger.simParams().params().get("sim.speed");
    QSignalBlocker block(speedBox_);
    int at = -1;
    for (int i = 0; i < speedBox_->count(); i++) if (speedBox_->itemData(i).toLongLong() == v) at = i;
    if (at >= 0) speedBox_->setCurrentIndex(at);
    else speedBox_->setEditText(tr("%1 cycles/s").arg((qlonglong)v));
}

AutoFixOutcome MainWindow::runAutoFix(bool apply) { return runAutoFixAt(apply, std::string(), 0, std::string()); }

AutoFixOutcome MainWindow::runAutoFixAt(bool apply, const std::string& file, int line, const std::string& code) {
    AutoFixOutcome out;
    if (!ctx_.workspace.hasProject()) { out.error = "no project is open"; return out; }
    flushTabs();                                                                   // (what the blocks generate is in the workspace)
    std::map<std::string, BlockEditor*> generated;                                 // the files that block programs generate: repairs go into the blocks
    for (int i = 0; i < tabs_->count(); i++)
        if (auto* be = qobject_cast<BlockEditor*>(tabs_->widget(i))) generated[be->generatedPath()] = be;
    AutoFixOptions opt;
    for (const auto& kv : generated) opt.wordsOnlyFiles.insert(kv.first);
    opt.onlyFile = file;
    opt.onlyLine = line;
    opt.onlyCode = code;
    out.result = autoFix(ctx_.workspace.snapshot(), *ctx_.language, opt);
    if (!apply) return out;
    for (const auto& kv : out.result.texts) {
        std::vector<FixStep> mine;
        for (const FixStep& s : out.result.steps) if (s.file == kv.first) mine.push_back(s);
        const auto g = generated.find(kv.first);
        if (g != generated.end()) {
            std::vector<FixStep> notApplied;
            if (g->second->applyFixSteps(mine, notApplied) > 0) out.changedFiles.push_back(g->second->tabPath());
            for (const FixStep& s : notApplied) out.notApplied.push_back(s);
        } else if (CodeEditor* e = openFile(kv.first); e && e->replaceAllText(fromStd(kv.second))) {
            out.changedFiles.push_back(kv.first);
        } else {
            for (const FixStep& s : mine) out.notApplied.push_back(s);
        }
    }
    out.applied = true;
    if (!out.changedFiles.empty()) ctx_.requestBuild.fire();
    return out;
}

void MainWindow::onStopped(const SimUpdate& u, const DebugLocation& where) {
    using asmcore::sim::StopReason;
    QString why;
    switch (u.stop.reason) {
        case StopReason::Breakpoint: why = tr("breakpoint"); break;
        case StopReason::Watchpoint: why = tr("watchpoint"); break;
        case StopReason::Fault: {
            char cls = 'C';
            for (int i = 0; i < 2; i++) if (u.view && u.view->hasFault[i]) cls = asmcore::sim::faultClass(u.view->fault[i].code);
            why = tr("FAULT %1 (%2)").arg(QChar(cls)).arg(cls == 'A' ? tr("not a legal encoding") : cls == 'B' ? tr("breaks a rule of the spec") : tr("the state when it ran"));
            ctx_.showPanel.fire("problems");
            break;
        }
        case StopReason::Idle: why = tr("both sequencers are idle"); break;
        case StopReason::CycleLimit: why = tr("cycle budget used up"); break;
        case StopReason::TimeLimit: why = tr("time budget used up"); break;
        case StopReason::Cancelled: why = tr("paused"); break;
        case StopReason::Condition: why = tr("condition became true"); break;
        case StopReason::InstrLimit: why = QString(); break;           // a step: nothing to say
        case StopReason::DeviceLink: why = tr("a live connection failed"); break;
        case StopReason::ReplayMismatch: why = tr("a device got a transaction its recording does not have"); break;
        default: break;
    }
    QString msg = why;
    if (u.stop.reason == StopReason::Fault || u.stop.reason == StopReason::Watchpoint || u.stop.reason == StopReason::DeviceLink || u.stop.reason == StopReason::ReplayMismatch)
        msg += ": " + fromStd(u.stop.detail);
    if (u.stop.reason == StopReason::Idle || u.stop.reason == StopReason::CycleLimit || u.stop.reason == StopReason::TimeLimit) msg += ": " + fromStd(u.stop.detail);
    if (!msg.isEmpty()) {
        statusBar()->showMessage(msg, 8000);
        ctx_.log.fire(tr("[cycle %1] %2").arg((qulonglong)u.stop.now).arg(msg));
    }
    if (where.valid) {
        Location l;
        l.file = where.file;
        l.line = where.line;
        ctx_.showExecution.fire(l);
    }
    for (const std::string& m : u.messages) ctx_.log.fire(fromStd(m));
    updateDebugActions();
    if (u.stop.reason == StopReason::DeviceLink) {               // 10.6.1: the transaction ended as a NACK; the person decides how to go on
        const std::string detail = u.stop.detail;
        QTimer::singleShot(0, this, [this, detail] {
            std::shared_ptr<LiveRelay> r = ctx_.debugger.liveRelay();
            if (!r || !ctx_.debugger.active()) return;
            const size_t colon = detail.find(": ");
            const std::string conn = r->connectionOf(detail.substr(0, colon));
            if (conn.empty() || r->usingVirtual(conn)) return;
            const std::string why = colon == std::string::npos ? detail : detail.substr(colon + 2);
            if (askLiveFallback(*r, conn, why, true)) ctx_.debugger.runLive();
            else ctx_.debugger.stop();
        });
    }
}

void MainWindow::editEnvironmentFile() {
    if (!ctx_.workspace.hasProject()) return;
    Project& p = ctx_.workspace.project();
    if (p.environment.empty()) {
        QString f = QFileDialog::getSaveFileName(this, tr("Environment file"), fromStd(p.absolute("environment.env")), tr("Environment (*.env *.ini);;All files (*)"));
        if (f.isEmpty()) return;
        std::string abs = norm(f);
        if (!ctx_.workspace.fileSystem()->exists(abs)) ctx_.workspace.fileSystem()->write(abs, "; simulator environment (docs/SIM.md)\n");
        p.environment = relativeTo(p.baseDir(), abs);
        ctx_.workspace.projectEdited();
        std::string err;
        ctx_.workspace.saveProject(err);
    }
    openFile(p.absolute(p.environment));
}

void MainWindow::closeEvent(QCloseEvent* e) {
    saveSession();
    ctx_.debugger.saveBreakpoints();
    if (!closeProject()) { e->ignore(); return; }
    saveWindowState();
    e->accept();
}

void MainWindow::refreshAdaptersChip() {
    if (!adaptersChip_ || !ctx_.adapters) return;
    const adapters::AdapterWatch& w = *ctx_.adapters;
    int plugged = 0, lost = 0;
    QStringList lines;
    for (const adapters::AdapterStatus& s : w.adapters()) {
        if (s.state == adapters::AdapterState::Unplugged) lost++;
        else plugged++;
        lines << adapterName(s.info) + ": " + adapterStateText(s);
    }
    adaptersChip_->setText(lost ? tr("USB-I2C: %1, %2 pulled out").arg(plugged).arg(lost) : tr("USB-I2C: %1").arg(plugged));
    QString tip = lines.isEmpty() ? tr("No USB-I2C adapter is plugged in.") : lines.join("\n");
    if (!w.watching()) {
        const std::string why = w.hotplugUnavailable();
        tip += "\n\n" + (why.empty() ? tr("Not watching for adapters being plugged in (setting \"Watch for USB-I2C adapters being plugged in\" is off).")
                                       : tr("Not watching for adapters being plugged in: %1").arg(QString::fromStdString(why)));
    }
    tip += "\n" + tr("Click to look for adapters again.");
    adaptersChip_->setToolTip(tip);
}

namespace {
QString edgeHex(int v, int digits) { return "0x" + QString::number(v, 16).toUpper().rightJustified(digits, '0'); }
}  // namespace

// ---- Edge auto-detection P4 (docs/EDGE_SENSORS.md 10.19) ----------------------------------------------------------------------------------
void MainWindow::showEdgeBar(const QString& text, const QString& go, const QString& no) {
    edgeText_->setText(text);
    edgeGo_->setText(go);
    edgeGo_->setVisible(!go.isEmpty());
    edgeNo_->setText(no);
    edgeNo_->setVisible(!no.isEmpty());
    edgeBar_->show();
}

void MainWindow::offerEdge(const adapters::AdapterInfo& a) {
    const std::string mode = settingValue(ctx_.settings, "live.autodetect");
    if (mode == "off" || !ctx_.workspace.hasProject()) return;
    if (ctx_.debugger.active()) {                                        // 4a: the description is not changed while debugging
        for (const adapters::AdapterInfo& p : edgePending_) if (adapters::sameAdapter(p.id, a.id)) return;
        edgePending_.push_back(a);
        ctx_.log.fire(tr("[adapters] %1: looking for its sensors is offered when the debug session ends").arg(adapterName(a)));
        return;
    }
    if (edgeScan_->running()) return;                                    // one at a time
    const Project& p = ctx_.workspace.project();
    if (!p.hardware.empty()) {
        asmcore::Hardware hw;
        std::vector<std::string> errs;
        if (loadHardware(ctx_.workspace, p.absolute(p.hardware), hw, errs) &&
            edgeAdapterUsed(hw, a, [this](const std::string& c) { return ctx_.debugger.livePick(c); }))
            return;                                                      // a connection of the project already uses it
    }
    edgeAdapter_ = a;
    if (mode == "auto") { startEdgeScan(a); return; }
    if (p.hardware.empty())
        showEdgeBar(tr("%1 was plugged in. This project has no hardware description: create one and add the sensors found on the adapter's bus?").arg(adapterName(a)),
                    tr("Create and add devices"), tr("Not now"));
    else
        showEdgeBar(tr("%1 was plugged in: look for sensors on its bus and add them to the hardware description?").arg(adapterName(a)),
                    tr("Scan and add devices"), tr("Not now"));
}

void MainWindow::offerPendingEdge() {
    if (ctx_.debugger.active() || edgePending_.empty()) return;
    std::vector<adapters::AdapterInfo> v;
    v.swap(edgePending_);
    for (const adapters::AdapterInfo& a : v) {
        if (ctx_.adapters && !ctx_.adapters->find(a.id)) continue;      // pulled out again meanwhile
        offerEdge(a);
        if (edgeBar_->isVisible() || edgeScan_->running()) {             // one offer at a time; the rest wait for the next plug-in
            break;
        }
    }
}

std::vector<asmcore::HwSensor> MainWindow::sensorLibraryDefinitions() const {
    IFileSystem& fs = *ctx_.workspace.fileSystem();
    std::string dir;
    const QString home = installHome();
    if (!home.isEmpty()) dir = findSensorLibrary(fs, toStd(home));
    if (dir.empty()) dir = findSensorLibrary(fs, toStd(QCoreApplication::applicationDirPath()));
    std::vector<asmcore::HwSensor> v;
    if (dir.empty()) return v;
    std::vector<std::string> names = fs.list(dir);
    std::sort(names.begin(), names.end());
    for (const std::string& n : names) {
        if (n.size() < 6 || n.compare(n.size() - 5, 5, ".achw") != 0) continue;
        std::vector<asmcore::HwSensor> one;
        std::vector<std::string> errs;
        if (readSensorFile(fs, dir + "/" + n, one, errs)) v.insert(v.end(), one.begin(), one.end());
    }
    return v;
}

void MainWindow::startEdgeScan(const adapters::AdapterInfo& a) {
    if (!ctx_.workspace.hasProject() || edgeScan_->running()) return;
    edgeAdapter_ = a;
    Project& p = ctx_.workspace.project();
    if (p.hardware.empty()) {                                            // 5a: a description first
        std::string base = p.name.empty() ? std::string("board") : p.name, name;
        for (char& c : base) if (!std::isalnum((unsigned char)c) && c != '_' && c != '-') c = '_';
        std::string path;
        for (int i = 1;; i++) {
            path = p.baseDir() + "/" + base + (i == 1 ? std::string() : "_" + std::to_string(i)) + ".achw";
            if (!ctx_.workspace.fileSystem()->exists(path)) break;
        }
        std::string err;
        if (!createHardware(ctx_.workspace, path, err)) {
            showEdgeBar(tr("Cannot create a hardware description: %1").arg(fromStd(err)), QString(), tr("Close"));
            return;
        }
        ctx_.log.fire(tr("Created hardware description %1").arg(fromStd(path)));
        updateTitle();
        if (openHardwareAct_) openHardwareAct_->setEnabled(true);
    }
    asmcore::Hardware hw;
    std::vector<std::string> errs;
    if (!loadHardware(ctx_.workspace, p.absolute(p.hardware), hw, errs)) {
        showEdgeBar(tr("The hardware description cannot be read: %1").arg(fromStd(errs.empty() ? std::string() : errs[0])), QString(), tr("Close"));
        return;
    }
    const std::vector<asmcore::HwSensor> lib = sensorLibraryDefinitions();
    const EdgePlan shape = planEdge(hw, a, {}, lib);                     // the connection the plan would add: its type and speed
    showEdgeBar(tr("Looking for sensors on %1 ...").arg(adapterName(a)), QString(), tr("Stop"));
    const QString name = adapterName(a);
    edgeKhz_ = shape.connection.speed;
    edgeScan_->start(shape.connection, edgePick(a), edgeProbes(hw, lib),
                     [this, name](int addr) { edgeText_->setText(tr("Looking for sensors on %1: address %2").arg(name, edgeHex(addr, 2))); },
                     [this, a](const std::string& err, const std::vector<ScanHit>& hits) { edgeScanned(a, err, hits); });
}

void MainWindow::edgeScanned(const adapters::AdapterInfo& a, const std::string& error, const std::vector<ScanHit>& hits) {
    HwReport::Scan rec;                                                  // for Help > Adapter Diagnostics
    rec.adapter = a;
    rec.khz = edgeKhz_;
    rec.error = error;
    rec.hits = hits;
    rec.when = hwReportNow();
    ctx_.busScanned.fire(rec);
    if (!error.empty()) {
        showEdgeBar(tr("Looking for sensors on %1 failed: %2").arg(adapterName(a), fromStd(error)), QString(), tr("Close"));
        ctx_.log.fire(edgeText_->text());
        return;
    }
    if (!ctx_.workspace.hasProject() || ctx_.workspace.project().hardware.empty()) { edgeBar_->hide(); return; }
    const Project& p = ctx_.workspace.project();
    asmcore::Hardware hw;
    std::vector<std::string> errs;
    if (!loadHardware(ctx_.workspace, p.absolute(p.hardware), hw, errs)) { edgeBar_->hide(); return; }
    edgePlan_.reset(new EdgePlan(planEdge(hw, a, hits, sensorLibraryDefinitions())));
    ctx_.log.fire(tr("[adapters] %1: %2 known sensor(s), %3 other address(es) answered").arg(adapterName(a)).arg(edgePlan_->devices.size()).arg(edgePlan_->unknown.size()));
    if (edgePlan_->empty()) {
        showEdgeBar(tr("No known sensor was found on %1 (%2 other address(es) answered: assign them in the Hardware Designer's [Scan the bus]).")
                        .arg(adapterName(a)).arg(edgePlan_->unknown.size()), QString(), tr("Close"));
        return;
    }
    edgeBar_->hide();
    showEdgePlan();
}

void MainWindow::showEdgePlan() {
    if (!edgePlan_) return;
    if (edgeDialog_) { edgeDialog_->close(); edgeDialog_->deleteLater(); }
    auto* dlg = new QDialog(this);
    edgeDialog_ = dlg;
    dlg->setObjectName("edgePlanDialog");
    dlg->setWindowTitle(tr("Add the sensors found on %1").arg(adapterName(edgePlan_->adapter)));
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    connect(dlg, &QObject::destroyed, this, [this, dlg] { if (edgeDialog_ == dlg) edgeDialog_ = nullptr; });
    auto* v = new QVBoxLayout(dlg);
    const EdgePlan& pl = *edgePlan_;
    auto* head = new QLabel(tr("These changes go into the hardware description (%1). Untick a device to leave it out.")
                                .arg(fromStd(ctx_.workspace.project().hardware)));
    head->setWordWrap(true);
    v->addWidget(head);
    auto* t = new QTableWidget(0, 3);
    t->setObjectName("edgePlanTable");
    t->setHorizontalHeaderLabels({tr("Add"), tr("Address"), tr("What")});
    t->horizontalHeader()->setStretchLastSection(true);
    t->verticalHeader()->setVisible(false);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    auto row = [&](const QString& a, const QString& b, const QString& c, int device) {
        const int r = t->rowCount();
        t->insertRow(r);
        auto* it = new QTableWidgetItem(a);
        if (device >= 0) {
            it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
            it->setCheckState(Qt::Checked);
            it->setData(Qt::UserRole, device);
        }
        t->setItem(r, 0, it);
        t->setItem(r, 1, new QTableWidgetItem(b));
        t->setItem(r, 2, new QTableWidgetItem(c));
    };
    const asmcore::HwConnectionType* ct = asmcore::findHwConnectionType(pl.connection.type);
    row(QString(), QString(), tr("Connection %1 (%2, %3 kHz), bound to %4").arg(fromStd(pl.connection.name), ct ? fromStd(ct->title) : fromStd(pl.connection.type))
                                  .arg(pl.connection.speed).arg(adapterName(pl.adapter)), -1);
    for (size_t i = 0; i < pl.devices.size(); i++) {
        const EdgePlan::Device& d = pl.devices[i];
        QString what = tr("New device %1: %2, DeviceMap %3, live over %4").arg(fromStd(d.device.name), fromStd(d.device.sensor)).arg(d.device.index).arg(fromStd(pl.connection.name));
        if (d.fromLibrary) what += tr(" (its sensor definition is added from the library)");
        if (!d.note.empty()) what += " -- " + fromStd(d.note);
        row(QString(), edgeHex(d.realAddr, 2), what, (int)i);
    }
    for (const EdgePlan::Unknown& u : pl.unknown) {
        QString bytes;
        for (uint8_t b : u.bytes) bytes += (bytes.isEmpty() ? "" : " ") + edgeHex(b, 2);
        row(QString(), edgeHex(u.addr, 2), bytes.isEmpty() ? tr("Answers, identity not known (not added)") : tr("Answers (reads %1), identity not known (not added)").arg(bytes), -1);
    }
    for (const EdgePlan::Skipped& s : pl.skipped) row(QString(), edgeHex(s.addr, 2), tr("%1: not added -- %2").arg(fromStd(s.sensor), fromStd(s.why)), -1);
    t->resizeColumnsToContents();
    v->addWidget(t, 1);
    auto* bb = new QDialogButtonBox;
    QPushButton* add = bb->addButton(tr("Add"), QDialogButtonBox::AcceptRole);
    add->setObjectName("edgeApply");
    bb->addButton(QDialogButtonBox::Cancel);
    v->addWidget(bb);
    connect(bb, &QDialogButtonBox::rejected, dlg, &QDialog::reject);
    connect(add, &QPushButton::clicked, dlg, [this, dlg, t] {
        if (!edgePlan_) return;
        EdgePlan plan = *edgePlan_;
        for (int r = 0; r < t->rowCount(); r++) {
            QTableWidgetItem* it = t->item(r, 0);
            const QVariant di = it ? it->data(Qt::UserRole) : QVariant();
            if (di.isValid() && di.toInt() >= 0 && di.toInt() < (int)plan.devices.size()) plan.devices[(size_t)di.toInt()].include = it->checkState() == Qt::Checked;
        }
        QString err;
        if (applyEdgePlanNow(plan, &err)) dlg->accept();
        else warn(tr("Add devices"), err);
    });
    dlg->resize(760, 360);
    dlg->open();
}

bool MainWindow::applyEdgePlanNow(const EdgePlan& plan, QString* error) {
    auto fail = [&](const QString& m) { if (error) *error = m; return false; };
    if (!ctx_.workspace.hasProject() || ctx_.workspace.project().hardware.empty()) return fail(tr("The project has no hardware description"));
    if (ctx_.debugger.active()) return fail(tr("Stop debugging first: the hardware description is not changed while debugging"));
    const Project& p = ctx_.workspace.project();
    const std::string path = p.absolute(p.hardware);
    asmcore::Hardware hw;
    std::vector<std::string> errs;
    if (!loadHardware(ctx_.workspace, path, hw, errs)) return fail(tr("The hardware description cannot be read: %1").arg(fromStd(errs.empty() ? std::string() : errs[0])));
    std::vector<std::string> msgs;
    std::string err;
    if (!applyEdgePlan(hw, plan, msgs, err)) return fail(fromStd(err));
    applyHardware(ctx_.workspace, path, hw);
    const HardwareFiles f = hardwareFiles(path, hw);
    for (const std::string& file : {f.achw, f.include, f.env}) {
        std::string e;
        if (!ctx_.workspace.save(file, e)) return fail(fromStd(e));
    }
    ctx_.debugger.setLivePick(plan.connection.name, edgePick(plan.adapter));
    for (const std::string& m : msgs) ctx_.log.fire(tr("[adapters] added to %1: %2").arg(fromStd(p.hardware), fromStd(m)));
    statusBar()->showMessage(tr("Added the sensors found on %1 to the hardware description").arg(adapterName(plan.adapter)), 5000);
    ctx_.requestBuild.fire();
    return true;
}

// ---- Edge auto-detection P5 (docs/EDGE_HW_VERIFICATION.md): Help > Adapter Diagnostics ---------------------------------------------------
namespace {
std::string reportPlatform() {
#if defined(Q_OS_WIN)
    std::string os = "Windows";
#elif defined(Q_OS_MACOS)
    std::string os = "macOS";
#elif defined(Q_OS_LINUX)
    std::string os = "Linux";
#else
    std::string os = "unknown OS";
#endif
#if defined(_MSC_VER)
    const std::string compiler = "MSVC " + std::to_string(_MSC_VER);
#elif defined(__clang__)
    const std::string compiler = std::string("Clang ") + __clang_version__;
#elif defined(__GNUC__)
    const std::string compiler = std::string("GCC ") + __VERSION__;
#else
    const std::string compiler = "unknown compiler";
#endif
    return os + " " + toStd(QSysInfo::buildCpuArchitecture()) + " (" + compiler + "), Qt " + qVersion() + ", running on " +
           toStd(QSysInfo::prettyProductName());
}
}  // namespace

HwReport MainWindow::adapterReport() const {
    HwReport r;
    // The IDE has no version number of its own: the application's version when one is set, otherwise the date of the program file.
    const QString ver = QCoreApplication::applicationVersion();
    if (!ver.isEmpty()) r.program = "AssemblyCoreIDE " + toStd(ver);
    else {
        const QFileInfo exe(QCoreApplication::applicationFilePath());
        r.program = "AssemblyCoreIDE (build of " + toStd(exe.lastModified().toString("yyyy-MM-dd")) + ")";
    }
    r.platform = reportPlatform();
    r.libraryLinked = adapters::builtWithAdapterLibrary();
    r.ch341Driver = r.libraryLinked && settingValue(ctx_.settings, "live.ch341_driver") != "sdk" ? "library" : "sdk";
    r.types = adapters::LinkRegistry::instance().types();
    if (ctx_.adapters) {
        const adapters::AdapterWatch& w = *ctx_.adapters;
        if (!w.watching()) {
            r.hotplug = w.hotplugUnavailable();
            if (r.hotplug.empty()) r.hotplug = "the setting live.hotplug is off (the list is made when asked)";
        }
        r.adapters = w.adapters();
        for (const auto& p : w.problems()) r.problems.push_back(p);
    } else
        r.hotplug = "this window has no adapter list";
    for (const SettingInfo& s : settingCatalog())
        if (s.key.compare(0, 5, "live.") == 0) r.settings.emplace_back(s.key, settingValue(ctx_.settings, s.key));
    r.settings.emplace_back("live.record", ctx_.debugger.recordLive() ? "1" : "0");
    if (ctx_.workspace.hasProject()) {
        const Project& p = ctx_.workspace.project();
        r.project = p.file.empty() ? p.name : p.file;
        asmcore::Hardware hw;
        std::vector<std::string> errs;
        if (!p.hardware.empty() && loadHardware(ctx_.workspace, p.absolute(p.hardware), hw, errs))
            for (const asmcore::HwConnection& c : hw.connections) {
                HwReport::Connection rc;
                rc.name = c.name;
                rc.type = c.type;
                rc.pick = ctx_.debugger.livePick(c.name);
                for (const adapters::AdapterStatus& a : r.adapters)
                    if (a.state != adapters::AdapterState::Unplugged && adapters::sameAdapter(rc.pick.idOf(c.type), a.info.id)) rc.found = true;
                r.connections.push_back(rc);
            }
    }
    r.scans = busScans_;
    return r;
}

QString MainWindow::adapterReportText() const { return fromStd(formatHwReport(adapterReport())); }

QDialog* MainWindow::showAdapterDiagnostics() {
    if (auto* d = findChild<QDialog*>("hwDiagnostics")) {
        d->raise();
        d->activateWindow();
        return d;
    }
    QDialog* d = makeHwDiagnostics([this] { return adapterReportText(); }, [this] { if (ctx_.adapters) ctx_.adapters->rescan(); }, this);
    d->show();
    return d;
}

}  // namespace acide
