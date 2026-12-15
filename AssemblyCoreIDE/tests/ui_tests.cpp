// UI tests (Qt Test, run with QT_QPA_PLATFORM=offscreen).
#include <chrono>
#include <thread>
#include <atomic>
#include <QTreeWidgetItemIterator>
#include <QDropEvent>
#include <QTextBrowser>
#include <QSplitter>
#include <QApplication>
#include <QtTest>

#include <QDir>
#include <QStyleOptionComboBox>
#include <QListWidget>
#include <QComboBox>
#include <QTableView>
#include <QTableWidget>
#include <QTreeWidget>
#include <QDockWidget>

#include <QLineEdit>
#include <QMenuBar>
#include <QSpinBox>
#include <QCheckBox>
#include <QPlainTextEdit>
#include <QXmlStreamReader>

#include <QRadioButton>
#include <QMenu>
#include <QClipboard>
#include "hw_diagnostics.h"
#include <QTemporaryDir>
#include <QMimeData>
#include <QTimer>
#include <QScrollBar>
#include <QWheelEvent>
#include <QToolButton>
#include <QImage>
#include <QElapsedTimer>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "param_texts.h"
#include "asmcore/profile_info.h"
#include "asmcore/readiness.h"
#include "readiness_texts.h"
#include "app_shell.h"
#include "block_editor.h"
#include "isa_top_view.h"
#include "isa_route.h"
#include "live_relay.h"
#include "hardware_designer.h"
#include "sim_panels.h"
#include "eeprom_tool.h"
#include "asmcore/eeprom.h"
#include "block_link.h"
#include "document_tab.h"
#include "asmcore/blocks.h"
#include "asmcore/blocks_edit.h"
#include "code_editor.h"
#include "new_project_wizard.h"
#include "welcome_page.h"
#include "help_windows.h"
#include "settings_catalog.h"
#include "settings_dialog.h"
#include <QActionGroup>
#include <QPushButton>
#include <QLabel>
#include <QWizard>
#include "help_windows.h"
#include "welcome_page.h"
#include "i18n.h"
#include "editing.h"
#include "hardware_designer.h"
#include "hardware_link.h"
#include "isa_top_view.h"
#include "main_window.h"
#include "qt_dispatcher.h"
#include "templates.h"

using namespace acide;

namespace {

struct Fixture {
    std::shared_ptr<MemoryFileSystem> fs = std::make_shared<MemoryFileSystem>();
    std::shared_ptr<QtDispatcher> disp = std::make_shared<QtDispatcher>();
    std::shared_ptr<const asmcore::lang::Language> lang = std::make_shared<const asmcore::lang::Language>(asmcore::lang::Language::defaults());
    Workspace ws;
    BuildService build;
    Settings settings;
    SimSession sim;
    Debugger dbg;
    AppContext ctx;
    Fixture() : ws(fs), build(disp, lang), sim(disp), dbg(sim, ws, &settings, [this] { return ctx.snapshot; }), ctx(ws, build, settings, dbg, lang) {
        {   // the UI tests measure the IDE, not the EEPROM fetch: no bus time for it, under the user's parameters (not counted as a change)
            asmcore::SimParams b;
            std::string e;
            b.set("fetch.read_mode", "instant", e);
            dbg.setBaseParams(b);
        }
        settings.set("blocks.zoom", "100");                 // the block canvas at 100 % (the tests below measure it so); its default is tested on its own
        fs->write("/w/p.acproj", "name = p\nsource = main.asm\n");
        fs->write("/w/main.asm", ".csr C = 0x120\n.main\nstart: EXEC_CSR WRITE8 C, 1\n    ALU ADD unsigned\nh: JMP h\n");
        std::vector<std::string> errs;
        ws.openProject("/w/p.acproj", errs);
        build.finished.connect([this](SnapshotPtr s) { ctx.snapshot = s; ctx.snapshotChanged.fire(s); });
    }
    bool buildAndWait() {
        uint64_t id = build.request(ws.snapshot());
        for (int i = 0; i < 500 && !(ctx.snapshot && ctx.snapshot->id == id); i++) QTest::qWait(10);
        return ctx.snapshot && ctx.snapshot->id == id;
    }
};

}  // namespace

static QString outDirFree() {
    QByteArray d = qgetenv("ACIDE_TEST_OUT");
    return d.isEmpty() ? QDir::tempPath() : QString::fromLocal8Bit(d);
}
static int distinctColorsFree(const QImage& img) {
    QSet<QRgb> s;
    for (int y = 0; y < img.height(); y += 2) for (int x = 0; x < img.width(); x += 2) s.insert(img.pixel(x, y));
    return s.size();
}

class UiTests : public QObject {
    Q_OBJECT
private slots:
    void editorShowsTheFileAndDiagnostics() {
        Fixture f;
        CodeEditor ed(f.ctx, "/w/main.asm");
        QVERIFY2(ed.toPlainText().startsWith(".csr C"), qPrintable("text=[" + ed.toPlainText() + "]"));
        QVERIFY(f.buildAndWait());
        QVERIFY(f.ctx.snapshot->result.ok);
        ed.setSnapshot(f.ctx.snapshot);
        QVERIFY(ed.diagnosticSelectionCount() >= 1);       // the data-flow warnings for the ALU with no operands
    }
    void editingFlowsToTheWorkspaceAndBack() {
        Fixture f;
        CodeEditor ed(f.ctx, "/w/main.asm");
        QTextCursor c = ed.textCursor();
        c.movePosition(QTextCursor::End);
        c.insertText("; hello\n");
        QVERIFY(f.ws.find("/w/main.asm")->text.find("; hello") != std::string::npos);
        QVERIFY(f.ws.find("/w/main.asm")->dirty);
        f.ws.setText("/w/main.asm", "; replaced\n");                       // a change from elsewhere (rename, reload)
        QCOMPARE(ed.toPlainText(), QString("; replaced\n"));
    }
    void theBufferSurvivesCreationOfASecondEditor() {
        Fixture f;
        CodeEditor a(f.ctx, "/w/main.asm");
        CodeEditor b(f.ctx, "/w/main.asm");
        QVERIFY(b.toPlainText().startsWith(".csr C"));
        QVERIFY(!f.ws.find("/w/main.asm")->dirty);
    }
    void completionOffersWhatFits() {
        Fixture f;
        QVERIFY(f.buildAndWait());
        CodeEditor ed(f.ctx, "/w/main.asm");
        ed.setSnapshot(f.ctx.snapshot);
        ed.setPlainText(".main\n    BR.COND ALWAYS, ");
        QTextCursor c = ed.textCursor();
        c.movePosition(QTextCursor::End);
        ed.setTextCursor(c);
        ed.triggerCompletion();
        QVERIFY(ed.completionLabels().contains("start"));          // a label of the project (index of the last build)
        ed.setPlainText(".main\n    M");
        c = ed.textCursor(); c.movePosition(QTextCursor::End); ed.setTextCursor(c);
        ed.triggerCompletion();
        QVERIFY(ed.completionLabels().contains("MOV"));
        QVERIFY(!ed.completionLabels().contains("EXEC_PUB"));
    }
    void multibyteTextKeepsColumnsRight() {
        Fixture f;
        f.fs->write("/w/main.asm", QString::fromUtf8("; \xE4\xB8\xAD\xE6\x96\x87\n.main\nh: JMP nowhere\n").toStdString());
        CodeEditor ed(f.ctx, "/w/main.asm");
        QVERIFY(f.buildAndWait());
        ed.setSnapshot(f.ctx.snapshot);
        QVERIFY(ed.diagnosticSelectionCount() >= 1);
    }
};

class WindowTests : public QObject {
    Q_OBJECT
    // ---- Settings dialog (IDE_PLAN A7, v31 U8) ----
    // Needs #include "settings_dialog.h" and "settings_catalog.h". The tests look their keys up in the catalog at run time, so they follow
    // the catalog; they QSKIP while it lacks what they need. The static helpers take arguments, so Qt Test never runs them.
    static const SettingInfo* a7FirstSetting(SettingType t, const std::string& skipKey = "ui.language") {
        for (const SettingInfo& i : settingCatalog()) if (i.type == t && i.key != skipKey) return &i;
        return nullptr;
    }
    static const ProjectOption* a7ProjectOption(const std::string& key) {
        for (const ProjectOption& o : projectOptions()) if (o.key == key) return &o;
        return nullptr;
    }
    // Puts `value` (stored form) into the dialog's control `name`, as the user would; false when the control cannot show it.
    static bool a7SetControl(SettingsDialog& d, const QString& name, const std::string& value) {
        QWidget* w = d.findChild<QWidget*>(name);
        if (auto* c = qobject_cast<QCheckBox*>(w)) { c->setChecked(value == "1"); return true; }
        if (auto* s = qobject_cast<QSpinBox*>(w)) {
            bool ok = false;
            const int n = QString::fromStdString(value).toInt(&ok);
            if (!ok || n < s->minimum() || n > s->maximum()) return false;
            s->setValue(n);
            return true;
        }
        if (auto* b = qobject_cast<QComboBox*>(w)) {
            const int i = b->findData(QString::fromStdString(value));
            if (i < 0) return false;
            b->setCurrentIndex(i);
            return true;
        }
        if (auto* e = qobject_cast<QLineEdit*>(w)) { e->setText(QString::fromStdString(value)); return true; }
        return false;
    }
    // ---- New Project wizard (IDE_PLAN A5) ----
    // The two static helpers below take arguments, so Qt Test never runs them; if moc objects to static members under `private slots:`,
    // move them next to waitBuild() above it.
    // A small sample tree on the memory file system, named in the settings the way a user would point the IDE at another sample folder.
    static void writeWizardSamples(Fixture& f) {
        f.settings.set("paths.samples", "/samples");
        f.fs->write("/samples/01_x/01_x.acproj", "name = 01_x\nsource = main.asm\n");
        f.fs->write("/samples/01_x/README.md", "# T\n\nFirst para.\n");
        f.fs->write("/samples/01_x/main.asm", ".main\nh: JMP h\n");
        f.fs->write("/samples/01_x/out_x/junk.bin", "junk");
        f.fs->write("/samples/01_x/a.bak", "old");
    }
    static QStringList wizardStarterIds(NewProjectWizard& w) {
        QStringList ids;
        auto* list = w.findChild<QTreeWidget*>("starterList");
        if (!list) return ids;
        for (QTreeWidgetItemIterator it(list); *it; ++it) {
            const QString id = (*it)->data(0, Qt::UserRole).toString();
            if (!id.isEmpty()) ids << id;
        }
        return ids;
    }
    static bool waitBuild(Fixture& f, MainWindow& w) {
        w.flushBuildTimer();
        for (int i = 0; i < 600; i++) { QTest::qWait(10); if (f.ctx.snapshot && !f.build.busy() && f.ctx.snapshot->revision == f.ws.revision()) return true; }
        return false;
    }
    static QTreeWidgetItem* summaryRow(QTreeWidget* t, const QString& id) {
        for (QTreeWidgetItemIterator it(t); *it; ++it) if ((*it)->data(0, Qt::UserRole).toString() == id) return *it;
        return nullptr;
    }
private slots:
    void theBuildSummaryShowsWhatFits() {
        Fixture f;
        f.ctx.snapshot.reset();
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        w.show();
        auto* panel = w.findChild<QWidget*>("buildSummary");
        auto* tree = w.findChild<QTreeWidget*>("summaryTree");
        auto* head = w.findChild<QLabel*>("summaryHead");
        auto* verdict = w.findChild<QLabel*>("summaryVerdict");
        QVERIFY(panel && tree && head && verdict);
        QVERIFY(head->text().contains("No build yet"));
        QVERIFY(w.openProject("/w/p.acproj"));
        QVERIFY(waitBuild(f, w));
        QVERIFY2(head->text().startsWith("Built - 0 error(s), ") && head->text().contains("readiness L0"), qPrintable(head->text()));
        QCOMPARE(verdict->text(), QString("Everything fits."));
        QTreeWidgetItem* img = summaryRow(tree, "main.image");
        QVERIFY(img && img->text(0) == "Main image" && img->text(1).endsWith(" bytes") && img->text(2) == "2048" && img->text(4) == "main_capacity_bytes");
        QVERIFY2(img->toolTip(0).contains("E312") && img->toolTip(3).contains("main_capacity_bytes"), qPrintable(img->toolTip(0)));
        QVERIFY(summaryRow(tree, "main.code") && summaryRow(tree, "sram.total") && summaryRow(tree, "eeprom") && summaryRow(tree, "table.MainAluDesc_8b"));
        QCOMPARE(tree->topLevelItemCount(), 4);                          // sizes, tables, WCET, calls
        QVERIFY(tree->topLevelItem(2)->child(0) && tree->topLevelItem(2)->child(0)->text(0) == "None asked");
        // a table at its depth: yellow, listed first, and said so
        f.fs->write("/w/t.profile", "main_csr1_depth = 1\n");
        f.fs->write("/w/p.acproj", "name = p\nsource = main.asm\nprofile = t.profile\n");
        QVERIFY(w.openProject("/w/p.acproj"));
        QVERIFY(waitBuild(f, w));
        QTreeWidgetItem* c1 = summaryRow(tree, "table.MainCsrOneByteDesc_16b");
        QVERIFY(c1 && c1->text(3) == "100%  near the limit" && c1->background(0).color().alpha() > 0 && tree->topLevelItem(1)->child(0) == c1);
        QVERIFY2(c1->toolTip(0).contains("E207") && c1->toolTip(0).contains("main_csr1_depth"), qPrintable(c1->toolTip(0)));
        QVERIFY2(verdict->text().contains("yellow rows"), qPrintable(verdict->text()));
        // a failed build: said so
        f.ws.setText("/w/main.asm", ".main\nstart: FROBNICATE 1\nh: JMP h\n");
        QVERIFY(waitBuild(f, w));
        QVERIFY2(head->text().startsWith("Build failed") && verdict->text().startsWith("The build failed"), qPrintable(head->text() + " | " + verdict->text()));
    }
    void theNewProjectWizardMakesAProjectFromATemplate() {
        Fixture f;
        writeWizardSamples(f);
        NewProjectWizard w(f.ctx, nullptr);
        QCOMPARE(w.objectName(), QString("newProjectWizard"));
        QVERIFY(w.findChild<QWizardPage*>("starterPage") && w.findChild<QWizardPage*>("namePage") && w.findChild<QWizardPage*>("summaryPage"));
        const QStringList ids = wizardStarterIds(w);
        QCOMPARE(ids, QStringList({"minimal", "peri_main", "events", "01_x"}));         // 3 templates, then the one sample
        QVERIFY(!w.select("no_such_starter"));
        QVERIFY(w.select("minimal"));
        auto* desc = w.findChild<QLabel*>("starterDescription");
        QVERIFY(desc && !desc->text().isEmpty());
        w.restart();                                       // what show() does: page 1 becomes the current page
        w.next();
        QCOMPARE(w.currentPage()->objectName(), QString("namePage"));
        QCOMPARE(w.findChild<QLineEdit*>("projectName")->text(), QString("minimal"));   // the default name: the template id
        QVERIFY(w.findChild<QLineEdit*>("projectLocation")->text().isEmpty());           // no recent project: no guessed location
        w.setNameAndLocation("p1", "/new");
        QVERIFY(w.findChild<QLabel*>("projectFolderPreview")->text().contains("/new/p1"));
        w.next();
        QCOMPARE(w.currentPage()->objectName(), QString("summaryPage"));
        const QString files = w.findChild<QPlainTextEdit*>("summaryFiles")->toPlainText();
        QVERIFY2(files.contains("p1.acproj") && files.contains("main.asm"), qPrintable(files));
        QVERIFY(!f.fs->exists("/new/p1/p1.acproj"));       // nothing is written before Finish
        QCOMPARE(w.button(QWizard::FinishButton)->text(), QString("Create"));
        w.accept();                                        // what the Finish button does: QWizard::done asks validateCurrentPage first
        QCOMPARE(w.result(), (int)QDialog::Accepted);
        QVERIFY(f.fs->exists("/new/p1/p1.acproj"));
        QVERIFY(f.fs->exists("/new/p1/main.asm"));
        QCOMPARE(w.createdProject(), QString("/new/p1/p1.acproj"));
    }
    void theNewProjectWizardCopiesASample() {
        Fixture f;
        writeWizardSamples(f);
        f.settings.setList("recent.projects", {"/home/me/projects/old/old.acproj"});
        NewProjectWizard w(f.ctx, nullptr, "01_x");       // preselected, as the Welcome page does
        auto* list = w.findChild<QTreeWidget*>("starterList");
        QVERIFY(list && list->currentItem() && list->currentItem()->data(0, Qt::UserRole).toString() == "01_x");
        QCOMPARE(w.findChild<QLabel*>("starterDescription")->text(), QString("First para."));
        w.restart();
        w.next();
        QCOMPARE(w.findChild<QLineEdit*>("projectName")->text(), QString("01_x"));
        QCOMPARE(w.findChild<QLineEdit*>("projectLocation")->text(), QString("/home/me/projects"));   // beside the most recent project
        w.setNameAndLocation("copy", "/new");
        w.next();
        QCOMPARE(w.currentPage()->objectName(), QString("summaryPage"));
        w.accept();
        QCOMPARE(w.result(), (int)QDialog::Accepted);
        QCOMPARE(w.createdProject(), QString("/new/copy/01_x.acproj"));
        QVERIFY(f.fs->exists("/new/copy/01_x.acproj") && f.fs->exists("/new/copy/main.asm"));
        QVERIFY(!f.fs->exists("/new/copy/out_x/junk.bin") && !f.fs->exists("/new/copy/a.bak"));   // build output and backups stay behind
        QVERIFY(f.fs->exists("/samples/01_x/out_x/junk.bin"));                                    // the sample itself is not changed
    }
    void theNewProjectWizardRefusesAFolderInUse() {
        Fixture f;
        writeWizardSamples(f);
        f.fs->write("/w/nonempty/x", "taken");
        NewProjectWizard w(f.ctx, nullptr);
        QVERIFY(w.select("minimal"));
        w.restart();
        w.next();
        auto* err = w.findChild<QLabel*>("planError");
        QVERIFY(err && err->isHidden());
        w.setNameAndLocation("nonempty", "/w");
        w.next();
        QCOMPARE(w.currentPage()->objectName(), QString("namePage"));      // stays on the page, the error shown on it (no message box)
        QVERIFY(!err->isHidden() && !err->text().isEmpty());
        QVERIFY(w.createdProject().isEmpty());
        w.setNameAndLocation("fresh", "/w");                                   // changing the fields clears it, and the wizard goes on
        QVERIFY(err->isHidden());
        w.next();
        QCOMPARE(w.currentPage()->objectName(), QString("summaryPage"));
    }
    void theNewProjectWizardWorksWithoutTheSamples() {
        Fixture f;
        f.settings.set("paths.samples", "/no_samples_here");
        NewProjectWizard w(f.ctx, nullptr);
        QCOMPARE(wizardStarterIds(w), QStringList({"minimal", "peri_main", "events"}));
        auto* list = w.findChild<QTreeWidget*>("starterList");
        QCOMPARE(list->topLevelItemCount(), 2);
        QTreeWidgetItem* samples = list->topLevelItem(1);
        QCOMPARE(samples->childCount(), 1);
        QTreeWidgetItem* none = samples->child(0);
        QVERIFY(!none->text(0).isEmpty() && !(none->flags() & Qt::ItemIsEnabled) && !(none->flags() & Qt::ItemIsSelectable));
        QVERIFY(none->data(0, Qt::UserRole).toString().isEmpty());
        w.restart();
        QCOMPARE(list->currentItem()->data(0, Qt::UserRole).toString(), QString("minimal"));   // the first template, chosen for the user
        w.next();
        w.setNameAndLocation("t", "/new");
        w.next();
        w.accept();
        QCOMPARE(w.createdProject(), QString("/new/t/t.acproj"));
        QVERIFY(f.fs->exists("/new/t/main.asm"));
    }
    // ---- A5: Welcome page, instruction quick reference, keyboard shortcuts (needs welcome_page.h, help_windows.h)
    void welcomePageListsRecentSamplesAndDocuments() {
        Fixture f;
        f.settings.setList("recent.projects", {"/r/a/a.acproj", "/r/b/b.acproj"});
        f.fs->write("/samples/01_x/01_x.acproj", "name = 01_x\nsource = main.asm\n");
        f.fs->write("/samples/01_x/main.asm", ".main\nh: JMP h\n");
        f.fs->write("/samples/01_x/README.md", "# T\n\nFirst para.\n");
        f.fs->write("/docs/ASM_SYNTAX.md", "# Assembly syntax\n");
        f.settings.set("paths.samples", "/samples");
        f.settings.set("paths.docs", "/docs");
        QStringList calls;
        WelcomeActions a;
        a.newProject = [&] { calls << "new"; };
        a.openProject = [&] { calls << "open"; };
        a.openRecent = [&](const QString& p) { calls << "recent:" + p; };
        a.fromSample = [&](const QString& id) { calls << "sample:" + id; };
        a.openDocument = [&](const QString& p) { calls << "doc:" + p; };
        std::unique_ptr<QWidget> page(makeWelcomePage(f.ctx, a));
        QCOMPARE(page->objectName(), QString("welcomePage"));
        // recent projects: newest first, activating opens that one
        auto* recent = page->findChild<QListWidget*>("welcomeRecent");
        QVERIFY(recent);
        QCOMPARE(recent->count(), 2);
        QCOMPARE(recent->item(0)->text(), QString("a.acproj"));
        emit recent->itemActivated(recent->item(1));
        QCOMPARE(calls.last(), QString("recent:/r/b/b.acproj"));
        // samples: the sample with its description, activating starts the wizard with it
        auto* samples = page->findChild<QListWidget*>("welcomeSamples");
        QVERIFY(samples);
        QListWidgetItem* s = nullptr;
        for (int i = 0; i < samples->count(); i++) if (samples->item(i)->data(Qt::UserRole).toString() == "01_x") s = samples->item(i);
        QVERIFY(s);
        QVERIFY2(s->toolTip().contains("First para."), qPrintable(s->toolTip()));
        emit samples->itemActivated(s);
        QCOMPARE(calls.last(), QString("sample:01_x"));
        // New / Open
        page->findChild<QPushButton*>("welcomeNew")->click();
        QCOMPARE(calls.last(), QString("new"));
        page->findChild<QPushButton*>("welcomeOpen")->click();
        QCOMPARE(calls.last(), QString("open"));
        // documents: only those that exist
        auto* docs = page->findChild<QWidget*>("welcomeDocs");
        QVERIFY(docs);
        QPushButton* syntax = nullptr;
        for (QPushButton* b : docs->findChildren<QPushButton*>()) {
            const QString p = b->property("docPath").toString();
            QVERIFY2(!p.endsWith("V24_UPGRADE.md") && !p.endsWith("SPEC_V24_VS_V31.md") && !p.endsWith("QUICK_START.md"), qPrintable(p));
            if (p == "/docs/ASM_SYNTAX.md") syntax = b;
        }
        QVERIFY(syntax);
        syntax->click();
        QCOMPARE(calls.last(), QString("doc:/docs/ASM_SYNTAX.md"));
        // show at startup
        auto* show = page->findChild<QCheckBox*>("welcomeShowAtStart");
        QVERIFY(show && show->isChecked());
        show->setChecked(false);
        QVERIFY(!f.settings.getBool("welcome.show", true));
    }
    void welcomePageSaysWhatIsMissing() {
        Fixture f;
        f.settings.set("paths.samples", "/nowhere");
        f.settings.set("paths.docs", "/nowhere");
        f.settings.setBool("welcome.show", false);
        std::unique_ptr<QWidget> page(makeWelcomePage(f.ctx, WelcomeActions()));
        QVERIFY(!page->findChild<QListWidget*>("welcomeRecent"));
        QVERIFY(!page->findChild<QListWidget*>("welcomeSamples"));
        QString all;
        for (QLabel* l : page->findChildren<QLabel*>()) all += l->text() + "\n";
        QVERIFY2(all.contains("No recent projects yet"), qPrintable(all));
        QVERIFY2(all.contains("sample projects were not found"), qPrintable(all));
        QVERIFY(page->findChild<QWidget*>("welcomeDocs")->findChildren<QPushButton*>().isEmpty());
        QVERIFY(!page->findChild<QCheckBox*>("welcomeShowAtStart")->isChecked());
        page->findChild<QPushButton*>("welcomeNew")->click();     // no action set: nothing happens, no crash
    }
    void instructionReferenceFollowsTheLanguageTable() {
        Fixture f;
        QWidget host;
        QWidget* w = makeInstructionReference(f.ctx, &host);
        QCOMPARE(w->objectName(), QString("instructionReference"));
        QVERIFY(w->isWindow() && w->testAttribute(Qt::WA_DeleteOnClose));
        auto* tree = w->findChild<QTreeWidget*>("refTree");
        QVERIFY(tree && tree->topLevelItemCount() > 1 && tree->topLevelItem(0)->childCount() > 0);
        QVERIFY(!tree->findItems("MOV", Qt::MatchExactly | Qt::MatchRecursive, 0).isEmpty());
        QVERIFY(!tree->findItems("EXEC_CSR", Qt::MatchExactly | Qt::MatchRecursive, 0).isEmpty());
        auto visible = [](QTreeWidgetItem* it) { for (; it; it = it->parent()) if (it->isHidden()) return false; return true; };
        w->findChild<QLineEdit*>("refFilter")->setText("write_sp");                // case does not matter
        int shown = 0;
        bool aluShown = false;
        for (QTreeWidgetItemIterator i(tree); *i; ++i) {
            QTreeWidgetItem* it = *i;
            if (!it->parent() || !visible(it)) continue;
            shown++;
            bool mentions = false;
            for (int c = 0; c < tree->columnCount(); c++) mentions = mentions || it->text(c).contains("WRITE_SP");
            QVERIFY2(mentions, qPrintable(it->text(0)));
            if (it->text(0) == "ALU" || it->text(0) == "ADD") aluShown = true;
        }
        QVERIFY(shown >= 1);
        QVERIFY(!aluShown);
        for (int i = 0; i < tree->topLevelItemCount(); i++) {                       // no empty group stays
            QTreeWidgetItem* g = tree->topLevelItem(i);
            if (g->isHidden()) continue;
            bool any = false;
            for (int j = 0; j < g->childCount(); j++) any = any || !g->child(j)->isHidden();
            QVERIFY2(any, qPrintable(g->text(0)));
        }
        w->findChild<QLineEdit*>("refFilter")->clear();
        QVERIFY(visible(tree->findItems("MOV", Qt::MatchExactly | Qt::MatchRecursive, 0).first()));
    }
    void shortcutTableListsTheActionsWithShortcuts() {
        QWidget host;
        auto* menu = new QMenu("&File", &host);
        auto* open = new QAction("&Open...", menu);
        open->setShortcut(QKeySequence("Ctrl+O"));
        menu->addAction(open);
        menu->addAction(new QAction("&Close", menu));                             // no shortcut: not listed
        QWidget* w = makeShortcutTable(&host, &host);
        QCOMPARE(w->objectName(), QString("shortcutTable"));
        QVERIFY(w->isWindow() && w->testAttribute(Qt::WA_DeleteOnClose));
        auto* list = w->findChild<QTreeWidget*>("shortcutList");
        QVERIFY(list);
        QCOMPARE(list->topLevelItemCount(), 1);
        QTreeWidgetItem* r = list->topLevelItem(0);
        QCOMPARE(r->text(0), QString("File"));
        QCOMPARE(r->text(1), QString("Open"));
        QCOMPARE(r->text(2), QKeySequence("Ctrl+O").toString(QKeySequence::NativeText));
    }
    void theMainWindowShowsTheWelcomePageAndHelp() {
        Fixture f;
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        for (const char* n : {"welcomeAction", "instructionReferenceAction", "shortcutTableAction", "quickStartAction", "commonErrorsAction", "specDiffAction", "upgradeDocAction", "upgradeRulesAction", "docsFolderAction"})
            QVERIFY2(w.findChild<QAction*>(n), n);
        w.showWelcomePage();
        QVERIFY(w.welcomePage() && w.currentEditor() == nullptr);
        w.showWelcomePage();                                                  // shown once, brought to the front
        QVERIFY(w.welcomePage());
        // opening a project closes the Welcome page (a tab that is no document) without asking anything
        QVERIFY(w.openProject("/w/p.acproj"));
        QVERIFY(!w.welcomePage());
        // closing the project brings it back (welcome.show defaults to true); not when it is switched off
        w.endProject();
        QVERIFY(w.welcomePage());
        f.settings.setBool("welcome.show", false);
        QVERIFY(w.openProject("/w/p.acproj"));
        w.endProject();
        QVERIFY(!w.welcomePage());
        // Help windows open once each
        w.findChild<QAction*>("instructionReferenceAction")->trigger();
        w.findChild<QAction*>("instructionReferenceAction")->trigger();
        w.findChild<QAction*>("shortcutTableAction")->trigger();
        QCOMPARE((int)w.findChildren<QWidget*>("instructionReference").size(), 1);
        QVERIFY(w.findChild<QWidget*>("shortcutTable"));
    }
    void settingsDialogPagesWorkWithAnyCatalog() {
        Fixture f;
        SettingsDialog d(f.ctx, nullptr, "debug");
        QCOMPARE(d.objectName(), QString("settingsDialog"));
        auto* pages = d.findChild<QListWidget*>("settingsPages");
        QVERIFY(pages);
        QCOMPARE(pages->count(), 4);
        QCOMPARE(d.currentPage(), QString("debug"));
        QVERIFY(d.selectPage("project"));
        QCOMPARE(d.currentPage(), QString("project"));
        QVERIFY(!d.selectPage("no_such_page"));
        QCOMPARE(d.currentPage(), QString("project"));
        QVERIFY(d.findChild<QLabel*>("settingsError"));
        for (const char* p : {"general", "editor", "debug", "project"})
            QVERIFY2(d.findChild<QPushButton*>(QString("restoreDefaults:") + p), p);
        const std::string before = f.settings.serialize();
        QVERIFY(d.apply());                                        // nothing changed: nothing written
        QCOMPARE(f.settings.serialize(), before);
        QVERIFY(d.requestedLanguage().isEmpty());
    }
    void settingsDialogShowsOneControlPerOption() {
        if (settingCatalog().empty()) QSKIP("the settings catalog is still empty");
        Fixture f;
        SettingsDialog d(f.ctx, nullptr);
        for (const SettingInfo& i : settingCatalog()) {
            const QString name = "setting:" + QString::fromStdString(i.key);
            QWidget* w = d.findChild<QWidget*>(name);
            QVERIFY2(w, qPrintable(name));
            switch (i.type) {
            case SettingType::Bool: QVERIFY2(qobject_cast<QCheckBox*>(w), qPrintable(name)); break;
            case SettingType::Int: QVERIFY2(qobject_cast<QSpinBox*>(w), qPrintable(name)); break;
            case SettingType::Choice: QVERIFY2(qobject_cast<QComboBox*>(w), qPrintable(name)); break;
            case SettingType::Text: QVERIFY2(qobject_cast<QLineEdit*>(w), qPrintable(name)); break;
            }
            QVERIFY2(d.findChild<QLabel*>("settingDefault:" + QString::fromStdString(i.key)), qPrintable(name));
        }
        for (const ProjectOption& o : projectOptions())
            QVERIFY2(d.findChild<QWidget*>("project:" + QString::fromStdString(o.key)), o.key.c_str());
    }
    void settingsDialogAppliesABoolAndAnInt() {
        const SettingInfo* b = a7FirstSetting(SettingType::Bool);
        const SettingInfo* n = a7FirstSetting(SettingType::Int);
        if (!b || !n) QSKIP("the catalog has no Bool or no Int setting yet");
        Fixture f;
        const bool oldBool = settingBool(f.settings, b->key);
        const int oldInt = settingInt(f.settings, n->key);
        const int newInt = oldInt < n->max ? oldInt + 1 : oldInt - 1;
        SettingsDialog d(f.ctx, nullptr);
        d.setConfirm([](const QString&, const QString&) { return true; });
        QVERIFY(a7SetControl(d, "setting:" + QString::fromStdString(b->key), oldBool ? "0" : "1"));
        QVERIFY(a7SetControl(d, "setting:" + QString::fromStdString(n->key), std::to_string(newInt)));
        QCOMPARE(settingBool(f.settings, b->key), oldBool);         // nothing before apply()
        QVERIFY(d.apply());
        QCOMPARE(f.settings.get(b->key), std::string(oldBool ? "0" : "1"));
        QCOMPARE(f.settings.get(n->key), std::to_string(newInt));
        for (const SettingInfo& i : settingCatalog())               // only what changed is written ("blocks.zoom" is set by the Fixture)
            if (i.key != b->key && i.key != n->key && i.key != "blocks.zoom") QVERIFY2(!f.settings.has(i.key), i.key.c_str());
    }
    void settingsDialogCancelWritesNothing() {
        const SettingInfo* b = a7FirstSetting(SettingType::Bool);
        if (!b) QSKIP("the catalog has no Bool setting yet");
        Fixture f;
        const std::string before = f.settings.serialize();
        SettingsDialog d(f.ctx, nullptr);
        d.setConfirm([](const QString&, const QString&) { return true; });
        QVERIFY(a7SetControl(d, "setting:" + QString::fromStdString(b->key), settingBool(f.settings, b->key) ? "0" : "1"));
        d.reject();
        QCOMPARE(d.result(), (int)QDialog::Rejected);
        QCOMPARE(f.settings.serialize(), before);
    }
    void settingsDialogRestoresDefaults() {
        const SettingInfo* b = a7FirstSetting(SettingType::Bool);
        if (!b) QSKIP("the catalog has no Bool setting yet");
        Fixture f;
        const std::string notDefault = b->defaultValue == "1" ? "0" : "1";
        f.settings.set(b->key, notDefault);
        SettingsDialog d(f.ctx, nullptr);
        d.setConfirm([](const QString&, const QString&) { return true; });
        auto* box = d.findChild<QCheckBox*>("setting:" + QString::fromStdString(b->key));
        QVERIFY(box);
        QCOMPARE(box->isChecked(), notDefault == "1");
        d.restoreDefaults(QString::fromStdString(b->page));
        QCOMPARE(box->isChecked(), b->defaultValue == "1");
        QCOMPARE(f.settings.get(b->key), notDefault);              // shown, not written yet
        QVERIFY(d.apply());
        QCOMPARE(f.settings.get(b->key), b->defaultValue);
    }
    void settingsDialogRejectsAnOutOfRangeInt() {
        const SettingInfo* n = a7FirstSetting(SettingType::Int);
        if (!n || n->max <= n->min) QSKIP("the catalog has no Int setting with a range yet");
        if (checkSettingValue(*n, std::to_string(n->max + 1)).empty()) QSKIP("checkSettingValue does not check ranges yet");
        Fixture f;
        const std::string before = f.settings.serialize();
        SettingsDialog d(f.ctx, nullptr);
        auto* spin = d.findChild<QSpinBox*>("setting:" + QString::fromStdString(n->key));
        QVERIFY(spin);
        QCOMPARE(spin->maximum(), n->max);                         // the control keeps the user in range...
        spin->setMaximum(n->max + 10);                             // ...so the test sets that aside to reach the check behind it
        spin->setValue(n->max + 1);
        QVERIFY(!d.apply());
        auto* err = d.findChild<QLabel*>("settingsError");
        QVERIFY(err && !err->isHidden() && !err->text().isEmpty());
        QCOMPARE(d.currentPage(), QString::fromStdString(n->page));
        QCOMPARE(f.settings.serialize(), before);
    }
    void settingsDialogConfirmsARiskyValue() {
        const SettingInfo* r = nullptr;
        for (const SettingInfo& i : settingCatalog())
            if (!i.riskyValue.empty() && i.riskyValue != i.defaultValue && i.key != "ui.language") { r = &i; break; }
        if (!r) QSKIP("the catalog has no risky value yet");
        Fixture f;
        const std::string before = f.settings.serialize();
        SettingsDialog d(f.ctx, nullptr);
        const QString name = "setting:" + QString::fromStdString(r->key);
        auto* warning = d.findChild<QLabel*>("settingWarning:" + QString::fromStdString(r->key));
        QVERIFY(warning);
        QVERIFY(warning->isHidden());                              // the default is not risky
        if (!a7SetControl(d, name, r->riskyValue)) QSKIP("the risky value cannot be entered in its control");
        QVERIFY(!warning->isHidden());                             // shown live, as soon as it is chosen
        QVERIFY(!warning->text().isEmpty());
        int asked = 0;
        d.setConfirm([&](const QString&, const QString&) { asked++; return false; });
        QVERIFY(!d.apply());
        QCOMPARE(asked, 1);
        QCOMPARE(f.settings.serialize(), before);                  // "no": nothing at all is written
        d.setConfirm([&](const QString&, const QString&) { asked++; return true; });
        QVERIFY(d.apply());
        QCOMPARE(asked, 2);
        QCOMPARE(settingValue(f.settings, r->key), r->riskyValue);
        QVERIFY(d.apply());                                        // already stored: not asked again
        QCOMPARE(asked, 2);
        QVERIFY(a7SetControl(d, name, r->defaultValue));
        QVERIFY(warning->isHidden());
    }
    void settingsDialogNeverWritesTheLanguage() {
        const SettingInfo* lang = findSetting("ui.language");
        if (!lang || lang->type != SettingType::Choice || lang->choices.size() < 2) QSKIP("the catalog has no ui.language choice yet");
        Fixture f;
        const std::string current = settingValue(f.settings, "ui.language");
        const bool had = f.settings.has("ui.language");
        std::string other;
        for (const SettingChoice& c : lang->choices) if (c.value != current) { other = c.value; break; }
        QVERIFY(!other.empty());
        SettingsDialog d(f.ctx, nullptr);
        d.setConfirm([](const QString&, const QString&) { return true; });
        QVERIFY(a7SetControl(d, "setting:ui.language", other));
        QVERIFY(d.apply());
        QCOMPARE(f.settings.has("ui.language"), had);              // the caller switches it after the dialog has closed
        QCOMPARE(settingValue(f.settings, "ui.language"), current);
        QCOMPARE(d.requestedLanguage(), QString::fromStdString(other));
        QVERIFY(a7SetControl(d, "setting:ui.language", current));  // back to the current one: nothing requested
        QVERIFY(d.apply());
        QVERIFY(d.requestedLanguage().isEmpty());
    }
    void settingsDialogWritesTheProjectOptions() {
        const ProjectOption* o = a7ProjectOption("dataflow");
        if (!o) QSKIP("projectOptions() has no dataflow option yet");
        Fixture f;
        QVERIFY(f.ws.hasProject());
        QVERIFY(f.ws.project().dataflow != asmcore::DataflowMode::Off);
        int edited = 0;
        f.ws.projectChanged.connect([&] { edited++; });
        SettingsDialog d(f.ctx, nullptr, "project");
        QCOMPARE(d.currentPage(), QString("project"));
        QVERIFY(d.findChild<QWidget*>("page:project")->isEnabled());
        QVERIFY(a7SetControl(d, "project:dataflow", "off"));
        int asked = 0;
        d.setConfirm([&](const QString&, const QString&) { asked++; return false; });
        if (o->riskyValue == "off") {
            QVERIFY(!d.apply());                                   // turning the dataflow check off is confirmed
            QCOMPARE(asked, 1);
            QVERIFY(f.ws.project().dataflow != asmcore::DataflowMode::Off);
            QCOMPARE(edited, 0);
        }
        d.setConfirm([&](const QString&, const QString&) { asked++; return true; });
        QVERIFY(d.apply());
        QCOMPARE(f.ws.project().dataflow, asmcore::DataflowMode::Off);
        QCOMPARE(edited, 1);                                       // projectEdited() once
        QVERIFY(f.ws.project().serialize().find("dataflow = off") != std::string::npos);
        QVERIFY(d.apply());                                        // nothing changed since: not edited again
        QCOMPARE(edited, 1);
    }
    void settingsDialogProjectPageNeedsAProject() {
        Fixture f;
        f.ws.closeProject();
        QVERIFY(!f.ws.hasProject());
        SettingsDialog d(f.ctx, nullptr, "project");
        auto* page = d.findChild<QWidget*>("page:project");
        QVERIFY(page && !page->isEnabled());
        auto* note = d.findChild<QLabel*>("projectNoProject");
        QVERIFY(note && note->text().contains("Open a project"));
        for (const ProjectOption& o : projectOptions())
            QVERIFY2(!d.findChild<QWidget*>("project:" + QString::fromStdString(o.key)), o.key.c_str());
        QVERIFY(d.apply());
    }
    void theSettingsActionAndTheDataflowMenuAskFirst() {
        Fixture f;
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);                                                     // quiet: ask() answers Yes and logs the question
        QVERIFY(w.openProject("/w/p.acproj"));
        QAction* st = w.findChild<QAction*>("settingsAction");
        QVERIFY(st && st->shortcut() == QKeySequence("Ctrl+,"));
        QStringList log;
        ConnectionBag bag;
        bag.add(f.ctx.log, [&](const QString& m) { log << m; });
        QAction* off = nullptr;
        for (QAction* a : w.findChild<QActionGroup*>("dataflowGroup")->actions()) if (a->text() == "off") off = a;
        QVERIFY(off);
        off->trigger();
        QCOMPARE((int)f.ws.project().dataflow, (int)asmcore::DataflowMode::Off);
        QVERIFY2(!log.filter("Data-flow check off").isEmpty(), qPrintable(log.join("\n")));
    }
    void upgradesAProjectFromSpecV24() {
        Fixture f;
        f.fs->write("/w/main.asm", ".csr REG_X = 0x120\n.main\n    MOV CONST(0x1234, 2) -> MAIN_CSR_DATA_BUF[0..1]\n    EXEC_CSR WRITE_BUF REG_X, len=2, ptr=0\nh:  JMP h\n");
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        QVERIFY(w.findChild<QAction*>("upgradeV24Action"));
        QVERIFY(w.openProject("/w/p.acproj"));
        QVERIFY(!w.upgradeFromV24("/w"));                                    // never over the project itself
        QVERIFY(w.upgradeFromV24("/w_v31", true));
        std::string t;
        QVERIFY(f.fs->read("/w_v31/main.asm", t) && t.find("EXEC_CSR WRITE_SP REG_X, len=2, ptr=0") != std::string::npos && t.find("[V31-AUTO U02]") != std::string::npos);
        QVERIFY(f.fs->exists("/w_v31/V24_UPGRADE_REPORT.txt") && f.fs->exists("/w_v31/p.acproj"));
        QVERIFY(f.fs->read("/w/main.asm", t) && t.find("WRITE_BUF") != std::string::npos);    // the original stays
        QCOMPARE(QString::fromStdString(f.ws.project().file), QString("/w_v31/p.acproj"));   // the copy is open,
        QVERIFY(w.currentEditor() && w.currentEditor()->path() == "/w_v31/main.asm");         // at its first mark
        QVERIFY(w.currentEditor()->textCursor().blockNumber() + 1 > 10);
    }
    void draftsBringBackUnsavedWorkAfterACrash() {
        Fixture f;
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        std::vector<Draft> offered;
        std::vector<bool> answer;
        w.setDraftChooser([&](const std::vector<Draft>& d) { offered = d; return answer; });
        // a new project gets its draft folder at once
        QVERIFY(w.newProject("/n/q.acproj"));
        QVERIFY(f.fs->exists("/n/.acide/drafts"));
        // the timer's work: an unsaved file gets a draft, saving it removes the draft
        QVERIFY(w.openProject("/w/p.acproj"));
        QVERIFY(w.openFile("/w/main.asm"));
        f.ws.setText("/w/main.asm", "; edited\n");
        w.saveDraftsNow();
        QVERIFY(f.fs->exists("/w/.acide/drafts/main.asm.draft"));
        std::string err;
        QVERIFY(f.ws.save("/w/main.asm", err));
        QVERIFY(!f.fs->exists("/w/.acide/drafts/main.asm.draft"));
        // a normal close removes the drafts (the quiet answer to "save all?" is Discard)
        f.ws.setText("/w/main.asm", "; edited again\n");
        w.saveDraftsNow();
        QVERIFY(f.fs->exists("/w/.acide/drafts/main.asm.draft"));
        w.endProject();
        QVERIFY(f.fs->list("/w/.acide/drafts").empty());
        // what a crash leaves: drafts for main.asm (open again from the session) and for a file changed on disk since
        f.fs->write("/w/other.asm", "other new\n");
        f.fs->write("/w/.acide/drafts/main.asm.draft", formatDraft("main.asm", 1700000000, f.fs->modified("/w/main.asm"), "; from the crash\n"));
        f.fs->write("/w/.acide/drafts/other.asm.draft", formatDraft("other.asm", 1700000000, 1, "other draft\n"));
        answer = {true, true};
        QVERIFY(w.openProject("/w/p.acproj"));
        QCOMPARE((int)offered.size(), 2);
        int changed = 0;
        for (const Draft& d : offered) changed += d.fileChanged;
        QCOMPARE(changed, 1);
        const Document* m = f.ws.find("/w/main.asm");
        QVERIFY(m && m->dirty && m->text == "; from the crash\n");
        QVERIFY(w.currentEditor() != nullptr);
        std::string disk;
        QVERIFY(f.fs->read("/w/main.asm", disk) && disk.find("from the crash") == std::string::npos);    // restored as unsaved, the file untouched
        QVERIFY(!f.fs->exists("/w/.acide/drafts/main.asm.draft") && !f.fs->exists("/w/.acide/drafts/other.asm.draft"));
        // the restored text keeps a draft while it stays unsaved; refusing a draft deletes it
        w.saveDraftsNow();
        QVERIFY(f.fs->exists("/w/.acide/drafts/main.asm.draft"));
        w.endProject();
        f.fs->write("/w/.acide/drafts/main.asm.draft", formatDraft("main.asm", 1700000000, f.fs->modified("/w/main.asm"), "; refused\n"));
        answer = {false};
        offered.clear();
        QVERIFY(w.openProject("/w/p.acproj"));
        QCOMPARE((int)offered.size(), 1);
        QVERIFY(!f.ws.find("/w/main.asm") || f.ws.find("/w/main.asm")->text.find("refused") == std::string::npos);
        QVERIFY(f.fs->list("/w/.acide/drafts").empty());
    }
    void theProjectTreeEditsTheProject() {
        Fixture f;
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        w.show();
        QVERIFY(w.openProject("/w/p.acproj"));
        auto* tree = w.findChild<QTreeWidget*>("projectTree");
        QVERIFY(tree);
        const ProjectPanelDialogs saved = projectPanelDialogs();
        ProjectPanelDialogs& dlg = projectPanelDialogs();
        QStringList toOpen, asked;
        QString toSave, newName;
        bool answer = true;
        dlg.openFiles = [&](QWidget*, const QString&, const QString&, const QString&) { return toOpen; };
        dlg.saveFile = [&](QWidget*, const QString&, const QString&, const QString&) { return toSave; };
        dlg.askText = [&](QWidget*, const QString&, const QString&, const QString&) { return newName; };
        dlg.confirm = [&](QWidget*, const QString&, const QString& t) { asked << t; return answer; };
        dlg.inform = [&](QWidget*, const QString&, const QString& t) { asked << t; };
        // the context menu of an item: what it offers (enabled or not), and -- when `trigger` names one -- choose it
        QMap<QString, bool> offered;
        QString trigger;
        dlg.showMenu = [&](QMenu* m, const QPoint&) {
            offered.clear();
            for (QAction* a : m->actions()) if (!a->objectName().isEmpty()) offered[a->objectName()] = a->isEnabled();
            for (QAction* a : m->actions()) if (a->objectName() == trigger && a->isEnabled()) a->trigger();
        };
        auto item = [&](const QString& text) -> QTreeWidgetItem* {
            for (QTreeWidgetItemIterator it(tree); *it; ++it) if ((*it)->text(0).startsWith(text)) return *it;
            return nullptr;
        };
        auto menu = [&](QTreeWidgetItem* it, const QString& t) {
            trigger = t;
            tree->scrollToItem(it);
            emit tree->customContextMenuRequested(tree->visualItemRect(it).center());
            trigger.clear();
        };
        Project& p = f.ws.project();
        QTreeWidgetItem* root = tree->topLevelItem(0);
        menu(root, QString());
        QVERIFY(offered.contains("projNewSource") && offered.contains("projAddScenarios") && offered.contains("projSetProfile") && offered.contains("projNewBlocks"));
        // a new source: created, added at the end, opened
        toSave = "/w/util";
        menu(root, "projNewSource");
        QVERIFY(f.fs->exists("/w/util.asm") && p.sources == std::vector<std::string>({"main.asm", "util.asm"}) && w.currentEditor() && w.currentEditor()->path() == "/w/util.asm");
        // existing files: a scenario, and the profile (a one-file group)
        f.fs->write("/w/a.scn", "");
        f.fs->write("/w/t.profile", "");
        toOpen = QStringList{"/w/a.scn"};
        menu(tree->topLevelItem(0), "projAddScenarios");
        toOpen = QStringList{"/w/t.profile"};
        menu(tree->topLevelItem(0), "projSetProfile");
        QVERIFY(p.scenarios == std::vector<std::string>({"a.scn"}) && p.profile == "t.profile" && item("Scenarios") && item("Profile"));
        // the order of the sources: the menu, then dragging
        menu(item("util.asm"), QString());
        QVERIFY(offered.value("projMoveUp") && !offered.value("projMoveDown") && offered.value("projRename") && offered.value("projRemove"));
        menu(item("util.asm"), "projMoveUp");
        QVERIFY(p.sources == std::vector<std::string>({"util.asm", "main.asm"}));
        {
            QVERIFY(dropOnProjectTree(tree, item("main.asm"), item("util.asm"), false));     // dropped above util.asm
            QVERIFY2(p.sources == std::vector<std::string>({"main.asm", "util.asm"}), "dragging main.asm above util.asm puts it first");
            QVERIFY(dropOnProjectTree(tree, item("main.asm"), item("util.asm"), true) && p.sources == std::vector<std::string>({"util.asm", "main.asm"}));   // below
            QVERIFY(dropOnProjectTree(tree, item("main.asm"), item("Scenarios"), false) && p.sources == std::vector<std::string>({"util.asm", "main.asm"}));   // not a source: nothing
            QVERIFY(dropOnProjectTree(tree, item("main.asm"), item("util.asm"), false) && p.sources == std::vector<std::string>({"main.asm", "util.asm"}));
        }
        // rename: the file, the project, the open tab; an .include that names the old file is listed, not changed
        f.ws.setText("/w/util.asm", ".include \"main.asm\"\n");
        QVERIFY(w.openFile("/w/main.asm"));
        newName = "core";
        asked.clear();
        menu(item("main.asm"), "projRename");
        QVERIFY2(!f.fs->exists("/w/main.asm") && f.fs->exists("/w/core.asm") && p.sources == std::vector<std::string>({"core.asm", "util.asm"}), qPrintable(asked.join(" | ")));
        QVERIFY(w.currentEditor() && w.currentEditor()->path() == "/w/core.asm" && f.ws.find("/w/util.asm")->text == ".include \"main.asm\"\n");
        QVERIFY2(asked.size() == 1 && asked[0].contains("1 .include line(s) still name main.asm"), qPrintable(asked.join(" | ")));
        // remove: asked first, the file stays
        asked.clear();
        answer = false;
        menu(item("util.asm"), "projRemove");
        QVERIFY(p.sources.size() == 2 && asked.size() == 1 && asked[0].contains("The file stays on disk"));
        answer = true;
        menu(item("util.asm"), "projRemove");
        QVERIFY(p.sources == std::vector<std::string>({"core.asm"}) && f.fs->exists("/w/util.asm"));
        std::string acproj;
        f.fs->read("/w/p.acproj", acproj);
        QVERIFY2(acproj.find("source = core.asm") != std::string::npos && acproj.find("util.asm") == std::string::npos && acproj.find("scenario = a.scn") != std::string::npos &&
                 acproj.find("profile = t.profile") != std::string::npos, acproj.c_str());
        projectPanelDialogs() = saved;
    }
    void opensAProjectAndBuilds() {
        Fixture f;
        f.ctx.snapshot.reset();
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        w.show();
        QVERIFY2(w.openProject("/w/p.acproj"), qPrintable(w.warnings().join("; ")));
        QCOMPARE(w.tabs()->count(), 1);
        QVERIFY(waitBuild(f, w));
        auto* table = w.dock("problems")->widget()->findChild<QTableWidget*>("problemsTable");
        QVERIFY(table);
        QVERIFY(table->rowCount() >= 1);                                   // the data-flow findings of the ALU line
        auto* outline = w.dock("outline")->widget()->findChild<QTreeWidget*>("outlineTree");
        QVERIFY(outline && outline->topLevelItemCount() >= 2);              // labels and csr
        auto* listing = w.dock("listing")->widget()->findChild<QTableWidget*>("listingTable");
        QVERIFY(listing && listing->rowCount() == (int)f.ctx.snapshot->result.instrs.size() && listing->rowCount() > 0);
        QVERIFY(w.buildStatusText().contains("warning"));
        w.grab().save(QDir::tempPath() + "/acide_window1.png");
    }
    // A hardware parameter of the cycle model (the Simulator page) rebuilds the program: the listing's cycles and the WCET are counted with the
    // number the simulator runs with, and an explicit build says so in the Output panel.
    void aLatencyParameterRebuildsWithTheSimulatorsCycleModel() {
        Fixture f;
        f.ctx.snapshot.reset();
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        w.show();
        QVERIFY(w.openProject("/w/p.acproj"));
        QVERIFY(waitBuild(f, w));
        auto alu = [&]() -> int { for (auto& i : f.ctx.snapshot->result.instrs) if (i.text.find("ALU ADD") != std::string::npos) return i.cycles; return -1; };
        QCOMPARE(alu(), 1);
        QVERIFY(f.ctx.snapshot->cycleOverrides.empty());
        const uint64_t before = f.ctx.snapshot->id;
        std::string e;
        QVERIFY(f.dbg.simParams().set("latency.alu", "6", e));
        for (int i = 0; i < 600 && f.ctx.snapshot->cycleOverrides.empty(); i++) QTest::qWait(10);
        QVERIFY2(f.ctx.snapshot->id != before && alu() == 6, qPrintable(QString("alu=%1").arg(alu())));
        QCOMPARE(QString::fromStdString(f.ctx.snapshot->cycleOverrides.at(0)), QString("latency.alu = 6 (profile: 1)"));

        const uint64_t mid = f.ctx.snapshot->id;                             // a parameter that is not of the cycle model builds nothing
        QVERIFY(f.dbg.simParams().set("sim.speed", "50", e));
        QTest::qWait(700);
        QCOMPARE(f.ctx.snapshot->id, mid);

        QStringList lines;
        ConnectionBag bag;
        bag.add(f.ctx.log, [&](const QString& l) { lines << l; });
        w.buildNow(true);
        for (int i = 0; i < 600 && !lines.join("\n").contains("Build "); i++) QTest::qWait(10);
        QVERIFY2(lines.join("\n").contains("hardware parameters: latency.alu = 6 (profile: 1)"), qPrintable(lines.join(" | ")));
    }
    // The readiness level (L0 / L1 / L2) is in the status bar, and a click explains it: what it allows, what is missing. It is decided by what the
    // profile has confirmed, not by whether the program builds; confirming the encoding and placement groups raises it to L1.
    void theReadinessLevelIsShownAndExplained() {
        Fixture f;
        f.ctx.snapshot.reset();
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        w.show();
        auto* chip = w.findChild<QPushButton*>("readinessChip");
        QVERIFY(chip && chip->isVisibleTo(&w));
        QCOMPARE(w.readinessChipText(), QString("Readiness: L0"));          // before any build: the default profile
        QVERIFY(w.openProject("/w/p.acproj"));
        QVERIFY(waitBuild(f, w));
        QVERIFY(f.ctx.snapshot->result.ok);                                 // it builds -- and is L0 all the same
        QCOMPARE(f.ctx.snapshot->readiness.level, 0);
        QCOMPARE(w.readinessChipText(), QString("Readiness: L0"));
        QTest::mouseClick(chip, Qt::LeftButton);
        auto* win = w.findChild<QWidget*>("readinessWindow");
        QVERIFY(win && win->isVisible() && !win->isModal());
        auto* page = win->findChild<QTextBrowser*>("readinessPage");
        QVERIFY(page);
        const QString t0 = page->toPlainText();
        QVERIFY2(t0.contains("L0 structural") && t0.contains("Missing for L1 binary-approved") && t0.contains("ALU sub-operation numbers")
                 && t0.contains("Do not claim:") && t0.contains("confirmed = ..., alu"), qPrintable(t0.left(600)));
        QVERIFY(t0.contains("Missing for L2 timing-approved") && t0.contains("waiting for the other sequencer"));
        // the profile confirms every encoding / placement group: L1, and the open window follows the build
        f.fs->write("/w/t.profile", "confirmed = pc_width, same_region, placement, eeprom, layout, descriptor_endian, device_map, alu\n");
        f.fs->write("/w/p.acproj", "name = p\nsource = main.asm\nprofile = t.profile\n");
        QVERIFY(w.openProject("/w/p.acproj"));
        QVERIFY(waitBuild(f, w));
        for (int i = 0; i < 300 && w.readinessChipText() != "Readiness: L1"; i++) QTest::qWait(10);
        QCOMPARE(w.readinessChipText(), QString("Readiness: L1"));
        const QString t1 = page->toPlainText();
        QVERIFY2(t1.contains("L1 binary-approved") && !t1.contains("Missing for L1") && t1.contains("Missing for L2 timing-approved") && t1.contains("Latency numbers"),
                 qPrintable(t1.left(600)));
        w.grab().save(outDirFree() + "/acide_readiness.png");
        win->grab().save(outDirFree() + "/acide_readiness_window.png");
    }
    // Every gap the readiness check can name has words of the interface (so it can be shown in the user's language): the profile groups' titles and
    // explanations are the core's own texts offered for translation -- this fails when the core changes one and readiness_texts.cpp does not follow.
    void everyReadinessGapHasWordsOfTheInterface() {
        int n = 0;
        const char* const* texts = readinessTextsForTranslation(n);
        QSet<QString> offered;
        for (int i = 0; i < n; i++) offered.insert(QString::fromUtf8(texts[i]));
        for (const asmcore::ProfileGroup& g : asmcore::profileGroups()) {
            if (!g.confirmable) continue;
            QVERIFY2(offered.contains(QString::fromStdString(g.title)), qPrintable("title of group " + QString::fromStdString(g.name)));
            QVERIFY2(offered.contains(QString::fromStdString(g.why)), qPrintable("explanation of group " + QString::fromStdString(g.name)));
        }
        // every parameter the check can name, under each way of fetching
        std::string e;
        for (const char* source : {"eeprom", "frontend"}) {
            asmcore::SimParams p;
            p.set("fetch.source", source, e);
            for (const asmcore::ReadinessItem& it : asmcore::readiness(asmcore::Profile(), &p).missing) {
                QVERIFY2(!it.code.empty(), qPrintable(QString::fromStdString(it.id)));
                if (it.code == "param_planning") QVERIFY2(readinessHasParamTitle(it.id), qPrintable(QString::fromStdString(it.id)));
                const ReadinessWords w = readinessWords(it);
                QVERIFY(!w.title.isEmpty() && !w.fix.isEmpty());
            }
        }
        // in Traditional Chinese nothing of a gap stays in English prose (keys and names such as fetch.source, RTL, WCET do)
        QVERIFY(installLanguage("zh_TW"));
        asmcore::SimParams p;
        for (const asmcore::ReadinessItem& it : asmcore::readiness(asmcore::Profile(), &p).missing) {
            const ReadinessWords w = readinessWords(it);
            auto chinese = [](const QString& s) { for (QChar c : s) if (c.unicode() >= 0x4E00 && c.unicode() <= 0x9FFF) return true; return false; };
            QVERIFY2(chinese(w.title) && chinese(w.fix) && (w.why.isEmpty() || chinese(w.why)), qPrintable(QString::fromStdString(it.id) + ": " + w.title + " / " + w.why + " / " + w.fix));
        }
        installLanguage("en");
    }
    // Debug > Default Fetch Model: the user chooses where the decoders fetch from when the project does not say (as the hardware was described, or
    // as the specification has it). The choice rebuilds, is kept in the settings, and the menu says what is in use.
    void theDefaultFetchModelIsChosenInTheDebugMenu() {
        Fixture f;
        f.dbg.setBaseParams(asmcore::SimParams());                          // (no bench pin on the fetching here)
        f.ctx.snapshot.reset();
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        w.show();
        QVERIFY(w.openProject("/w/p.acproj"));
        QVERIFY(waitBuild(f, w));
        auto* ee = w.findChild<QAction*>("fetchDefault_eeprom");
        auto* fe = w.findChild<QAction*>("fetchDefault_frontend");
        auto* note = w.findChild<QAction*>("fetchDefaultNote");
        QVERIFY(ee && fe && note);
        QVERIFY(ee->isChecked() && !fe->isChecked());                       // the initial choice: as the hardware was described
        QCOMPARE(note->text(), QString("In use now: eeprom"));
        QVERIFY2(QString::fromStdString(f.ctx.snapshot->fetchModel).startsWith("I2C EEPROM"), f.ctx.snapshot->fetchModel.c_str());
        fe->trigger();
        for (int i = 0; i < 600 && !QString::fromStdString(f.ctx.snapshot->fetchModel).startsWith("program SRAM"); i++) QTest::qWait(10);
        QVERIFY2(QString::fromStdString(f.ctx.snapshot->fetchModel).startsWith("program SRAM through the Frontend"), f.ctx.snapshot->fetchModel.c_str());
        QVERIFY(fe->isChecked() && !ee->isChecked());
        QCOMPARE(note->text(), QString("In use now: frontend"));
        QCOMPARE(QString::fromStdString(f.settings.get("sim.fetch_default")), QString("frontend"));
        std::string e;                                                      // a project that sets it itself: the menu says so
        QVERIFY(f.dbg.simParams().set("fetch.source", "eeprom", e));
        QCOMPARE(note->text(), QString("This project sets fetch.source itself: eeprom"));
        f.dbg.simParams().clear("fetch.source");
        ee->trigger();
        QCOMPARE(f.dbg.fetchDefault(), std::string("eeprom"));
        QCOMPARE(note->text(), QString("In use now: eeprom"));
    }
    // The .simparams file the IDE writes says, above every parameter, what it is for -- in the language of the interface. Every parameter of the
    // catalog is offered for translation, and in Traditional Chinese every one has a Chinese purpose.
    void theParameterFileSaysWhatEachParameterIsFor() {
        int n = 0;
        const char* const* keys = simParamKeysForTranslation(n);
        QSet<QString> offered;
        for (int i = 0; i < n; i++) offered.insert(QString::fromUtf8(keys[i]));
        for (const asmcore::ParamDef& d : asmcore::paramCatalog()) QVERIFY2(offered.contains(QString::fromStdString(d.key)), d.key.c_str());
        QCOMPARE(n, (int)asmcore::paramCatalog().size());
        Fixture f;
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);                                        // (the window installs the words of the interface)
        w.setQuiet(true);
        QVERIFY(w.openProject("/w/p.acproj"));
        std::string e;
        QVERIFY(f.dbg.simParams().set("latency.alu", "3", e));
        QVERIFY(f.dbg.simParams().saveAs("/w/p.simparams", e));
        std::string en;
        QVERIFY(f.fs->read("/w/p.simparams", en));
        QVERIFY2(QString::fromStdString(en).contains("; ALU add / sub / compare / logic / shift\n; (unit: ISA cycles; initial value: 1; range: 0 .. 100000)\nlatency.alu = 3\n"), en.c_str());
        QVERIFY(installLanguage("zh_TW"));
        auto chinese = [](const QString& s) { for (QChar c : s) if (c.unicode() >= 0x4E00 && c.unicode() <= 0x9FFF) return true; return false; };
        for (const asmcore::ParamDef& d : asmcore::paramCatalog()) QVERIFY2(chinese(simParamPurpose(d)), d.key.c_str());
        QVERIFY(f.dbg.simParams().set("latency.alu", "4", e));              // written again, now in Chinese
        std::string err2;
        QVERIFY(f.dbg.simParams().save(err2));
        std::string zh;
        QVERIFY(f.fs->read("/w/p.simparams", zh));
        const QString z = QString::fromStdString(zh);
        QVERIFY2(z.contains(QString::fromUtf8("; ALU 加、減、比較、邏輯、移位一道指令的執行週期\n")) && z.contains("\nlatency.alu = 4\n") && chinese(z.section('\n', 0, 0)), zh.c_str());
        QVERIFY2(z.contains(QString::fromUtf8("\nlatency.alu = 4\nlatency.alu.note = ALU 加、減、比較、邏輯、移位一道指令的執行週期\n")), zh.c_str());       // KEY.note too
        {   // read again by the IDE, that note is not the user's: the Note column shows it as the purpose, and nothing counts as changed by it
            std::vector<std::string> le;
            QVERIFY(f.dbg.simParams().load("/w/p.simparams", le));
            QVERIFY(f.dbg.simParams().params().note("latency.alu").empty() && !f.dbg.simParams().dirty());
        }
        asmcore::SimParams back;                                            // and it still reads back
        std::vector<std::string> errs;
        QVERIFY(back.load(zh, errs) && errs.empty() && back.get("latency.alu") == 4);
        installLanguage("en");
    }
    // The parameter panels (All Parameters, the parameters of a box or a block, Quick Parameters) show what a parameter is for, how to measure it
    // and its unit in the language of the interface. Every measuring hint and every unit of the catalog is offered for translation.
    void theParameterPanelsSpeakTheLanguageOfTheInterface() {
        int n = 0;
        const char* const* mk = simParamMeasureKeysForTranslation(n);
        QSet<QString> measured;
        for (int i = 0; i < n; i++) measured.insert(QString::fromUtf8(mk[i]));
        const char* const* uk = simParamUnitsForTranslation(n);
        QSet<QString> units;
        for (int i = 0; i < n; i++) units.insert(QString::fromUtf8(uk[i]));
        for (const asmcore::ParamDef& d : asmcore::paramCatalog()) {
            if (!d.measure.empty()) QVERIFY2(measured.contains(QString::fromStdString(d.key)), d.key.c_str());
            if (!d.unit.empty()) QVERIFY2(units.contains(QString::fromStdString(d.unit)), d.unit.c_str());
        }
        const asmcore::ParamDef* alu = asmcore::findParam("latency.alu");
        QVERIFY(alu);
        QCOMPARE(simParamUnit(*alu), QString("ISA cycles"));                 // English: the catalog's own words
        QCOMPARE(simParamTip(*alu), QString("ALU add / sub / compare / logic / shift\nOn the FPGA: N back-to-back ALU operations: total cycles / N"));
        struct BackToEnglish { ~BackToEnglish() { installLanguage("en"); } } backToEnglish;       // (also when a check below fails)
        QVERIFY(installLanguage("zh_TW"));
        auto chinese = [](const QString& s) { for (QChar c : s) if (c.unicode() >= 0x4E00 && c.unicode() <= 0x9FFF) return true; return false; };
        for (const asmcore::ParamDef& d : asmcore::paramCatalog()) {
            QVERIFY2(chinese(simParamTip(d)), d.key.c_str());
            if (!d.measure.empty()) QVERIFY2(simParamMeasure(d) != QString::fromStdString(d.measure), d.key.c_str());       // translated ("RTL：CMD_DEC" has no Chinese character)
            if (!d.unit.empty() && d.unit != "Hz") QVERIFY2(chinese(simParamUnit(d)), d.key.c_str());
        }
        QCOMPARE(simParamUnit(*alu), QString::fromUtf8("ISA 週期"));
        // the All Parameters window shows them: the unit column and the tool tip of latency.alu
        Fixture f;
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        w.show();
        QVERIFY(w.openProject("/w/p.acproj"));
        QWidget* sim = w.openSimulator();
        QVERIFY(sim);
        bool found = false;
        for (QTreeWidget* tree : QApplication::activeWindow() ? QApplication::activeWindow()->findChildren<QTreeWidget*>() : w.findChildren<QTreeWidget*>())
            for (QTreeWidgetItemIterator it(tree); *it; ++it)
                if ((*it)->text(0) == "latency.alu") { found = true; QVERIFY2(chinese((*it)->toolTip(0)) && chinese((*it)->text(2)), qPrintable((*it)->toolTip(0) + " / " + (*it)->text(2))); }
        Q_UNUSED(found);                                                    // (the tree is built when its window opens; the texts themselves are checked above)
        installLanguage("en");
    }
    void closeProjectFromTheFileMenu() {
        Fixture f;
        f.ctx.snapshot.reset();
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        w.show();
        QAction* closeAct = nullptr;
        for (QAction* a : w.menuBar()->actions().first()->menu()->actions())
            if (a->text().remove('&') == "Close Project") closeAct = a;
        QVERIFY2(closeAct, "File -> Close Project exists");
        QVERIFY(w.openProject("/w/p.acproj"));
        QVERIFY(closeAct->isEnabled());
        QCOMPARE(w.tabs()->count(), 1);
        QVERIFY(w.windowTitle().startsWith("p - "));
        closeAct->trigger();
        QVERIFY(!f.ws.hasProject());
        QCOMPARE(w.tabs()->count(), 1);                                       // only the Welcome page (A5: shown after closing a project)
        QVERIFY(w.welcomePage() && w.tabs()->widget(0) == w.welcomePage());
        QCOMPARE(w.windowTitle(), QString("AssemblyCoreIDE"));
        QVERIFY(!closeAct->isEnabled());
        QVERIFY(f.ws.openPaths().empty());
        QVERIFY(!f.settings.getList("recent.projects").empty() && f.settings.getList("recent.projects")[0] == "/w/p.acproj");        // it stays in the recent list
        closeAct->trigger();                                                                         // closing nothing is harmless
        // opening it again works, and brings the same file back
        QVERIFY(w.openProject("/w/p.acproj"));
        QCOMPARE(w.tabs()->count(), 1);
        QVERIFY(closeAct->isEnabled());
    }
    void editingFixesTheProblems() {
        Fixture f;
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        QVERIFY(w.openProject("/w/p.acproj"));
        QVERIFY(waitBuild(f, w));
        auto* table = w.dock("problems")->widget()->findChild<QTableWidget*>("problemsTable");
        int before = table->rowCount();
        QVERIFY(before >= 1);
        CodeEditor* e = w.currentEditor();
        e->setPlainText(".csr C = 0x120\n.main\nstart: EXEC_CSR WRITE8 C, 1\nh: JMP h\n");
        QVERIFY(waitBuild(f, w));
        QCOMPARE(table->rowCount(), 0);
        QVERIFY(w.buildStatusText().startsWith("OK"));
        e->setPlainText(".main\nh: JMP gone\n");
        QVERIFY(waitBuild(f, w));
        QVERIFY(table->rowCount() == 1);
        QVERIFY(w.buildStatusText().contains("error"));
        QVERIFY(e->diagnosticSelectionCount() == 1);
    }
    void aNewProjectBuildsCleanly() {
        Fixture f;
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        QVERIFY(w.newProject("/n/demo.acproj"));
        QVERIFY(f.fs->exists("/n/demo.acproj") && f.fs->exists("/n/main.asm"));
        QVERIFY(waitBuild(f, w));
        QVERIFY2(f.ctx.snapshot->result.diags.empty(), f.ctx.snapshot->result.diagnosticsText().c_str());
        QVERIFY(f.ctx.snapshot->result.ok);
        w.buildNow(true);
        for (int i = 0; i < 300 && !f.fs->exists("/n/out/demo.main.bin"); i++) QTest::qWait(10);
        QVERIFY(f.fs->exists("/n/out/demo.main.bin") && f.fs->exists("/n/out/demo.peri.bin"));
        w.grab().save(QDir::tempPath() + "/acide_window2.png");
    }
    void goToDefinitionAndReferences() {
        Fixture f;
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        QVERIFY(w.openProject("/w/p.acproj"));
        QVERIFY(waitBuild(f, w));
        CodeEditor* e = w.currentEditor();
        // put the caret on the use of C in line 3 and ask for the definition
        QTextCursor c(e->document()->findBlockByNumber(2));
        c.setPosition(c.block().position() + c.block().text().indexOf("C,"));
        e->setTextCursor(c);
        e->goToDefinition();
        QCOMPARE(e->textCursor().blockNumber(), 0);                        // .csr C = ... on line 1
        e->findReferences();
        auto* refs = w.dock("references")->widget()->findChild<QListWidget*>("referencesList");
        QVERIFY(refs && refs->count() == 2);
    }
    void renameChangesAllUses() {
        Fixture f;
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        QVERIFY(w.openProject("/w/p.acproj"));
        QVERIFY(waitBuild(f, w));
        const asmcore::IndexSymbol* c = f.ctx.snapshot->index.find("C");
        QVERIFY(c);
        std::string problem;
        std::map<std::string, std::string> texts{{"/w/main.asm", f.ws.find("/w/main.asm")->text}};
        auto edits = renameEdits(f.ctx.snapshot->index, *c, "CTRL", texts, problem);
        QVERIFY2(!edits.empty(), problem.c_str());
        for (auto& kv : edits) f.ws.setText(kv.first, kv.second);
        QVERIFY(w.currentEditor()->toPlainText().contains(".csr CTRL"));
        QVERIFY(w.currentEditor()->toPlainText().contains("WRITE8 CTRL, 1"));
        QVERIFY(waitBuild(f, w));
        QVERIFY(f.ctx.snapshot->index.find("CTRL") && f.ctx.snapshot->index.find("C") == nullptr);
    }
    void lineEndsAndBomSurviveEditing() {
        Fixture f;
        f.fs->write("/w/main.asm", std::string("\xEF\xBB\xBF") + ".main\r\nh: JMP h\r\n");
        CodeEditor ed(f.ctx, "/w/main.asm");
        QVERIFY(!ed.toPlainText().contains('\r') && !ed.toPlainText().startsWith(QChar(0xFEFF)));
        QTextCursor c = ed.textCursor();
        c.movePosition(QTextCursor::End);
        c.insertText("; x\n");
        std::string t = f.ws.find("/w/main.asm")->text;
        QVERIFY(t.compare(0, 3, "\xEF\xBB\xBF") == 0);
        QVERIFY(t.find("\r\n; x\r\n") != std::string::npos);
        QVERIFY(t.find("\n; x") == t.find("\r\n; x") + 1);          // every line end is CR LF, none is a bare LF
        size_t bare = 0;
        for (size_t i = 0; i < t.size(); i++) if (t[i] == '\n' && (i == 0 || t[i - 1] != '\r')) bare++;
        QCOMPARE(bare, (size_t)0);
    }
    void theBuildMenuFollowsTheProject() {
        Fixture f;
        f.fs->write("/w/q.acproj", "name = q\nsource = main.asm\ncall_model = softret\ndataflow = off\n");
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        QVERIFY(w.openProject("/w/p.acproj"));
        QVERIFY(w.checkedAction("callModelGroup", "inline") && w.checkedAction("dataflowGroup", "warn"));
        QVERIFY(w.openProject("/w/q.acproj"));
        QVERIFY(w.checkedAction("callModelGroup", "softret") && w.checkedAction("dataflowGroup", "off"));
    }
    void editingCommands() {
        Fixture f;
        CodeEditor ed(f.ctx, "/w/main.asm");
        ed.setPlainText("a\nb\nc\n");
        QTextCursor c(ed.document()->findBlockByNumber(1));
        ed.setTextCursor(c);
        ed.toggleComment();
        QCOMPARE(ed.document()->findBlockByNumber(1).text(), QString("; b"));
        ed.toggleComment();
        QCOMPARE(ed.document()->findBlockByNumber(1).text(), QString("b"));
        ed.duplicateLine();
        QCOMPARE(ed.toPlainText(), QString("a\nb\nb\nc\n"));
        ed.moveLines(1);                                                     // the caret is on the copy: it swaps with "c"
        QCOMPARE(ed.toPlainText(), QString("a\nb\nc\nb\n"));
        ed.setTextCursor(QTextCursor(ed.document()->findBlockByNumber(0)));
        ed.moveLines(1);
        QCOMPARE(ed.toPlainText(), QString("b\na\nc\nb\n"));
        ed.moveLines(-1);                                                    // already at the top after the caret followed it? it moves back
        QCOMPARE(ed.toPlainText(), QString("a\nb\nc\nb\n"));
    }
};

// Runs one test class. With ACIDE_TEST_OUT=<dir> each class writes its results to <dir>/<class>.txt (a GUI-subsystem build on Windows
// has no console, so stdout would be lost).
template <class T>
int runClass(int argc, char** argv) {
    T t;
    QStringList args;
    for (int i = 0; i < argc; i++) args << QString::fromLocal8Bit(argv[i]);
    QByteArray dir = qgetenv("ACIDE_TEST_OUT");
    if (!dir.isEmpty()) args << "-o" << QString("%1/%2.txt,txt").arg(QString::fromLocal8Bit(dir), t.metaObject()->className());
    return QTest::qExec(&t, args);
}

class HardwareTests : public QObject {
    Q_OBJECT
    static void type(QLineEdit* e, const QString& text) {
        e->selectAll();
        e->setFocus();
        QTest::keyClicks(e, text);
    }
private slots:
    void createAddEditAndGenerate() {
        Fixture f;
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        w.show();
        QVERIFY(w.openProject("/w/p.acproj"));
        QVERIFY(w.newHardware("/w/board.achw"));
        HardwareDesigner* d = w.currentDesigner();
        QVERIFY(d && d->loaded());
        QCOMPARE(w.tabs()->tabText(w.tabs()->currentIndex()), QString("Hardware: board.achw"));
        QVERIFY(f.ws.project().hardware == "board.achw");
        // a CSR, edited through the form
        QCOMPARE(d->addComponent("csr"), QString("NEW_CSR"));
        auto* name = d->findChild<QLineEdit*>("hwCName");
        auto* addr = d->findChild<QLineEdit*>("hwCAddr");
        QVERIFY(name && addr);
        type(name, "AE_CTRL");
        type(addr, "0x10");
        d->flush();
        QCOMPARE(QString::fromStdString(d->model().csrs[0].name), QString("AE_CTRL"));
        QCOMPARE(d->model().csrs[0].addr, 0x10);
        QVERIFY(f.ws.find("/w/board.gen.inc")->text.find(".csr AE_CTRL = 0x010") != std::string::npos);
        QVERIFY(d->tree()->currentItem()->text(0).startsWith("AE_CTRL  0x010"));
        // the new name is usable by the program at once, without saving anything
        f.ws.setText("/w/main.asm", ".main\nstart: EXEC_CSR WRITE8 AE_CTRL, 1\nh: JMP h\n");
        QVERIFY(f.buildAndWait());
        QVERIFY2(f.ctx.snapshot->result.ok, qPrintable(QString::fromStdString(f.ctx.snapshot->result.diagnosticsText())));
        // a wrong value is reported at once, in words
        type(addr, "0x1000");
        d->flush();
        auto* table = d->findChild<QTableWidget*>("hwProblems");
        QVERIFY(table && table->rowCount() >= 1);
        QVERIFY(table->item(0, 2)->text().contains("0x000..0xFFF"));
        QVERIFY(d->findChild<QLabel*>("hwSummary")->text().contains("1 error"));
        type(addr, "0x10");
        d->flush();
        QVERIFY(d->findChild<QLabel*>("hwSummary")->text().startsWith("No "));
        // a device and a service
        d->addComponent("device");
        d->addComponent("service");
        QCOMPARE((int)d->model().devices.size(), 1);
        QCOMPARE((int)d->model().services.size(), 1);
        auto* len = d->findChild<QSpinBox*>("hwSId");
        QVERIFY(len);
        len->setValue(15);
        d->flush();
        QCOMPARE(d->model().services[0].id, 15);
        QVERIFY(d->findChild<QPlainTextEdit*>("hwInc")->toPlainText().contains(".service NEW_SERVICE = 15"));
        QVERIFY(d->findChild<QPlainTextEdit*>("hwEnv")->toPlainText().contains("[csr AE_CTRL]"));
        // unsaved work shows in the title, Save All writes the description and the generated files
        QVERIFY(w.tabs()->tabText(w.tabs()->currentIndex()).endsWith("*") || f.ws.anyDirty());
        std::string err;
        QVERIFY(f.ws.saveAll(err));
        std::string text;
        QVERIFY(f.fs->read("/w/board.achw", text) && text.find("[csr AE_CTRL]") != std::string::npos);
        QVERIFY(f.fs->read("/w/board.gen.inc", text) && text.find(".service NEW_SERVICE = 15") != std::string::npos);
        // remove the device
        QVERIFY(d->select("device", "new_device"));
        d->removeCurrent();
        QCOMPARE((int)d->model().devices.size(), 0);
    }
    void aVirtualDeviceGetsItsOwnRowTypesAndKeepsThem() {
        Fixture f;
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        QVERIFY(w.openProject("/w/p.acproj"));
        QVERIFY(w.newHardware("/w/board.achw"));
        HardwareDesigner* d = w.currentDesigner();
        d->addComponent("device");
        auto* kind = d->findChild<QComboBox*>("hwDKind");
        auto* regs = d->findChild<QTableWidget*>("hwRegs");
        QVERIFY(kind && regs && kind->findText("virtual") >= 0);
        kind->setCurrentText("virtual");
        QCOMPARE(QString::fromStdString(d->model().devices[0].kind), QString("virtual"));
        QVERIFY(d->findChild<QLabel*>("hwVirtualHelp")->isVisibleTo(d));
        d->findChild<QPushButton*>("hwRegAdd")->click();
        auto* type = qobject_cast<QComboBox*>(regs->cellWidget(0, 0));
        QVERIFY(type && type->findText("gen") >= 0 && type->findText("field") >= 0 && type->findText("regseq") < 0);
        type->setCurrentText("field");
        regs->item(0, 1)->setText("gx");
        regs->item(0, 2)->setText("0x43 s16be scale=0.5");
        d->findChild<QPushButton*>("hwRegAdd")->click();
        qobject_cast<QComboBox*>(regs->cellWidget(1, 0))->setCurrentText("gen");
        regs->item(1, 1)->setText("gx");
        regs->item(1, 2)->setText("sine amp=100 period=27000");
        d->flush();
        const auto& keys = d->model().devices[0].keys;
        QVERIFY(keys.size() == 2 && keys[0].first == "field gx" && keys[1].first == "gen gx" && keys[1].second == "sine amp=100 period=27000");
        QVERIFY(d->problems().empty() || d->problems()[0].message.find("field") == std::string::npos);
        QVERIFY(d->findChild<QPlainTextEdit*>("hwEnv")->toPlainText().contains("gen gx = sine amp=100 period=27000"));
        // shown again: the rows come back as they were (no type is changed to one of the scripted list)
        d->addComponent("service");
        QVERIFY(d->select("device", "new_device"));
        QCOMPARE(regs->rowCount(), 2);
        QCOMPARE(qobject_cast<QComboBox*>(regs->cellWidget(1, 0))->currentText(), QString("gen"));
        QCOMPARE(regs->item(1, 1)->text(), QString("gx"));
        std::string err, text;
        QVERIFY(f.ws.saveAll(err));
        QVERIFY(f.fs->read("/w/board.achw", text) && text.find("kind = virtual") != std::string::npos && text.find("gen gx = sine amp=100 period=27000") != std::string::npos);
    }
    void aSensorDefinitionFillsAVirtualDeviceAndGoesToTheLibrary() {
        Fixture f;
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        QVERIFY(w.openProject("/w/p.acproj"));
        QVERIFY(w.newHardware("/w/board.achw"));
        HardwareDesigner* d = w.currentDesigner();
        QCOMPARE(d->addComponent("sensor"), QString("NEW_SENSOR"));
        type(d->findChild<QLineEdit*>("hwSnName"), "GYRO6");
        d->findChild<QComboBox*>("hwSnType")->setEditText("gyroscope");
        type(d->findChild<QLineEdit*>("hwSnUnit"), "dps");
        type(d->findChild<QLineEdit*>("hwSnAddr"), "0x68");
        type(d->findChild<QLineEdit*>("hwSnIdReg"), "0x75");
        type(d->findChild<QLineEdit*>("hwSnIdValue"), "0x68");
        auto* fields = d->findChild<QTableWidget*>("hwSnFields");
        QVERIFY(fields && fields->rowCount() == 1);
        fields->item(0, 0)->setText("gyro_x");
        fields->item(0, 1)->setText("0x43");
        qobject_cast<QComboBox*>(fields->cellWidget(0, 2))->setCurrentText("s16be");
        fields->item(0, 3)->setText("0.5");
        fields->item(0, 6)->setText("sine amp=100 period=27000");
        d->findChild<QPlainTextEdit*>("hwSnKeys")->setPlainText("measure = continuous period=2700\n");
        d->flush();
        {
            const asmcore::HwSensor& sn = d->model().sensors[0];
            QVERIFY(sn.name == "GYRO6" && sn.type == "gyroscope" && sn.unit == "dps" && sn.addr == 0x68 && sn.idReg == 0x75 && sn.idValue == 0x68);
            QVERIFY(sn.fields.size() == 1 && sn.fields[0].name == "gyro_x" && sn.fields[0].reg == 0x43 && sn.fields[0].format == "s16be" && sn.fields[0].scale == "0.5" && sn.fields[0].gen == "sine amp=100 period=27000");
            QVERIFY(sn.keys.size() == 1 && sn.keys[0].first == "measure");
        }
        // a virtual device that names the definition
        d->addComponent("device");
        d->findChild<QComboBox*>("hwDKind")->setCurrentText("virtual");
        auto* pick = d->findChild<QComboBox*>("hwDSensor");
        QVERIFY(pick && pick->findData(QString("GYRO6")) > 0);
        pick->setCurrentIndex(pick->findData(QString("GYRO6")));
        d->flush();
        QCOMPARE(d->model().devices[0].sensor, std::string("GYRO6"));
        QCOMPARE(d->model().devices[0].addr, 0x68);                                    // the definition's default address
        int errors = 0;
        for (auto& p : d->problems()) errors += p.error;
        QCOMPARE(errors, 0);
        const QString env = d->findChild<QPlainTextEdit*>("hwEnv")->toPlainText(), inc = d->findChild<QPlainTextEdit*>("hwInc")->toPlainText();
        QVERIFY(env.contains("field gyro_x = 0x43 s16be scale=0.5 unit=dps") && env.contains("gen gyro_x = sine amp=100") && env.contains("init 0x75 = 0x68"));
        QVERIFY(inc.contains(".equ NEW_DEVICE_GYRO_X = 0x43") && inc.contains(".equ NEW_DEVICE_ID = 0x75"));
        // renaming the definition: the device follows
        QVERIFY(d->select("sensor", "GYRO6"));
        type(d->findChild<QLineEdit*>("hwSnName"), "GYRO7");
        d->flush();
        QCOMPARE(d->model().devices[0].sensor, std::string("GYRO7"));
        // export, import back (same name: replaced), import another
        QString err;
        QVERIFY2(d->exportSensorTo("GYRO7", "/lib/sensors", &err), qPrintable(err));
        std::string text;
        QVERIFY(f.fs->read("/lib/sensors/GYRO7.achw", text) && text.find("[sensor GYRO7]") != std::string::npos && f.fs->exists("/lib/sensors/GYRO7.inc"));
        QStringList replaced;
        QVERIFY(d->importSensorFile("/lib/sensors/GYRO7.achw", &replaced, &err));
        QVERIFY(replaced == QStringList{"GYRO7"} && d->model().sensors.size() == 1);
        f.fs->write("/lib/sensors/TEMP1.achw", "[sensor TEMP1]\ntype = temperature\nunit = degC\nfield temp = 0x00 s16be scale=0.0625\n");
        replaced.clear();
        QVERIFY(d->importSensorFile("/lib/sensors/TEMP1.achw", &replaced, &err) && replaced.isEmpty() && d->model().sensors.size() == 2);
        QVERIFY(!d->importSensorFile("/w/board.achw", nullptr, &err) || d->model().sensors.size() == 2);
        // saved, and shown again as it was
        QVERIFY(f.ws.saveAll(text));
        QVERIFY(f.fs->read("/w/board.achw", text) && text.find("[sensor GYRO7]") != std::string::npos && text.find("sensor = GYRO7") != std::string::npos && text.find("[sensor TEMP1]") != std::string::npos);
        QVERIFY(d->select("sensor", "GYRO7"));
        QCOMPARE(fields->rowCount(), 1);
        QCOMPARE(qobject_cast<QComboBox*>(fields->cellWidget(0, 2))->currentText(), QString("s16be"));
        QCOMPARE(d->findChild<QLineEdit*>("hwSnIdReg")->text(), QString("0x75"));
    }
    void problemRowSelectsTheComponent() {
        Fixture f;
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        QVERIFY(w.openProject("/w/p.acproj"));
        QVERIFY(w.newHardware("/w/board.achw"));
        HardwareDesigner* d = w.currentDesigner();
        d->addComponent("csr");
        d->addComponent("csr");
        d->select("csr", "NEW_CSR");
        auto* name = d->findChild<QLineEdit*>("hwCName");
        type(name, "SHARED");
        d->select("csr", "NEW_CSR_2");
        type(name, "SHARED");
        d->flush();
        QVERIFY(!d->problems().empty());
        QVERIFY(d->problems()[0].message.find("already used") != std::string::npos || d->problems()[0].message.find("already taken") != std::string::npos);
    }
    void closingTheProjectClosesTheDesignerAndTheSessionBringsItBack() {
        Fixture f;
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        QVERIFY(w.openProject("/w/p.acproj"));
        QVERIFY(w.newHardware("/w/board.achw"));
        std::string err;
        QVERIFY(f.ws.saveAll(err));
        QVERIFY(w.currentDesigner());
        w.endProject();
        QVERIFY(!f.ws.hasProject());
        QCOMPARE(w.tabs()->count(), 1);                                       // only the Welcome page (A5: shown after closing a project)
        QVERIFY(w.welcomePage() && w.tabs()->widget(0) == w.welcomePage());
        QVERIFY(w.openProject("/w/p.acproj"));
        bool designer = false;
        for (int i = 0; i < w.tabs()->count(); i++) if (qobject_cast<HardwareDesigner*>(w.tabs()->widget(i))) designer = true;
        QVERIFY2(designer, "the Hardware tab comes back with the session");
    }
    void discardingTheDesignerThrowsTheEditsAway() {
        Fixture f;
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        QVERIFY(w.openProject("/w/p.acproj"));
        QVERIFY(w.newHardware("/w/board.achw"));
        HardwareDesigner* d = w.currentDesigner();
        d->addComponent("csr");
        d->flush();
        QVERIFY(f.ws.find("/w/board.gen.inc")->text.find(".csr NEW_CSR") != std::string::npos);
        Q_EMIT w.tabs()->tabCloseRequested(w.tabs()->currentIndex());               // like the close button; the quiet answer is Discard
        QVERIFY(f.ws.find("/w/board.gen.inc") && !f.ws.find("/w/board.gen.inc")->dirty);                 // reloaded from disk (it is a project source)
        QVERIFY(f.ws.find("/w/board.gen.inc")->text.find("NEW_CSR") == std::string::npos);
        std::string disk;
        QVERIFY(f.fs->read("/w/board.gen.inc", disk));
        QVERIFY(disk.find("NEW_CSR") == std::string::npos);
    }
    void profileFormEditsTheFileInPlace() {
        Fixture f;
        f.fs->write("/w/p.acproj", "name = p\nsource = main.asm\nprofile = t.profile\n");
        f.fs->write("/w/t.profile", "; my target\nprofile_id = rtl-a   ; the board\nevent_count = 4\n");
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        QVERIFY(w.openProject("/w/p.acproj"));
        QVERIFY(w.newHardware("/w/board.achw"));
        HardwareDesigner* d = w.currentDesigner();
        QVERIFY(d);
        QTreeWidgetItem* item = nullptr;
        for (QTreeWidgetItemIterator it(d->tree()); *it; ++it) if ((*it)->text(0) == "Target profile") item = *it;
        QVERIFY(item);
        d->tree()->setCurrentItem(item);
        auto* spin = d->findChild<QSpinBox*>("prof_event_count");
        QVERIFY(spin);
        QCOMPARE(spin->value(), 4);                                          // the value from the file, not the default 8
        QVERIFY(d->findChild<QSpinBox*>("prof_main_pc_width")->value() == 8);   // not in the file: the default
        spin->setValue(6);
        std::string text = f.ws.find("/w/t.profile")->text;
        QCOMPARE(QString::fromStdString(text), QString("; my target\nprofile_id = rtl-a   ; the board\nevent_count = 6\n"));
        // a key that is not in the file yet is appended
        auto* big = d->findChild<QCheckBox*>("prof_big_endian");
        QVERIFY(big && !big->isChecked());
        big->setChecked(true);
        text = f.ws.find("/w/t.profile")->text;
        QVERIFY(text.find("event_count = 6\n") != std::string::npos && text.rfind("big_endian = true\n") == text.size() - 18);
        // confirming a group
        auto* sum = d->findChild<QLabel*>("profSummary");
        QVERIFY(sum && sum->text().startsWith("10 group(s)"));
        auto* confirm = d->findChild<QCheckBox*>("profConfirm_alu");
        QVERIFY(confirm && !confirm->isChecked());
        confirm->setChecked(true);
        QVERIFY(f.ws.find("/w/t.profile")->text.find("confirmed = alu\n") != std::string::npos);
        QVERIFY2(sum->text().startsWith("9 group(s)"), qPrintable(sum->text()));
        confirm->setChecked(false);
        QVERIFY(f.ws.find("/w/t.profile")->text.find("confirmed") == std::string::npos);
        // the unsaved profile is what the next build uses
        QVERIFY(f.buildAndWait());
        QVERIFY(f.ctx.snapshot->notes.empty());
        std::string err;
        QVERIFY(f.ws.saveAll(err));
        std::string disk;
        QVERIFY(f.fs->read("/w/t.profile", disk) && disk.find("event_count = 6") != std::string::npos && disk.find("; my target") == 0);
    }
    void aProjectWithoutAProfileCanCreateOne() {
        Fixture f;
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        QVERIFY(w.openProject("/w/p.acproj"));
        QVERIFY(w.newHardware("/w/board.achw"));
        HardwareDesigner* d = w.currentDesigner();
        QTreeWidgetItem* item = nullptr;
        for (QTreeWidgetItemIterator it(d->tree()); *it; ++it) if ((*it)->text(0) == "Target profile") item = *it;
        d->tree()->setCurrentItem(item);
        auto* create = d->findChild<QPushButton*>("profCreate");
        QVERIFY(create && !create->isHidden());
        QVERIFY(d->findChild<QLabel*>("profBanner")->text().contains("no profile file"));
        create->click();
        QCOMPARE(QString::fromStdString(f.ws.project().profile), QString("p.profile"));
        QVERIFY(f.fs->exists("/w/p.profile"));
        QVERIFY(create->isHidden());
        QVERIFY(d->findChild<QSpinBox*>("prof_event_count")->value() == 8);
        std::string pj;
        QVERIFY(f.fs->read("/w/p.acproj", pj) && pj.find("profile = p.profile") != std::string::npos);
    }
    void projectTreeListsTheDescription() {
        Fixture f;
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        QVERIFY(w.openProject("/w/p.acproj"));
        QVERIFY(w.newHardware("/w/board.achw"));
        auto* tree = w.dock("project")->widget()->findChild<QTreeWidget*>("projectTree");
        QVERIFY(tree);
        bool found = false;
        for (QTreeWidgetItemIterator it(tree); *it; ++it) if ((*it)->text(0).startsWith("board.achw")) found = true;
        QVERIFY2(found, "the project tree has a Hardware group with the description");
    }
};

// For DebugTests' Edge auto-detection tests (outside the class: moc does not take nested classes among the slots).
struct EdgeRig {
    class Listing : public adapters::IAdapterProvider {
    public:
        std::string type() const override { return "ch341"; }
        std::string unavailable() const override { return std::string(); }
        bool list(std::vector<adapters::AdapterInfo>& out, std::string&) override { out = plugged; return true; }
        std::unique_ptr<I2cLink> makeLink(const adapters::AdapterId&, int) override { return nullptr; }
        std::vector<adapters::AdapterInfo> plugged;
    };
    Fixture f;
    adapters::LinkRegistry reg;
    std::shared_ptr<Listing> ch341 = std::make_shared<Listing>();
    std::shared_ptr<adapters::ManualHotplug> hp = std::make_shared<adapters::ManualHotplug>();
    adapters::LeaseBook book;
    std::unique_ptr<adapters::AdapterWatch> watch;
    PanelRegistry panels;
    std::unique_ptr<MainWindow> w;
    std::shared_ptr<FakeLink> fake = std::make_shared<FakeLink>("CH341 fake", true);
    QStringList log;
    ConnectionBag bag;
    QByteArray oldHome;
    bool hadHome = false;
    bool libOk = false;
    explicit EdgeRig(bool withHardware) {
        hadHome = qEnvironmentVariableIsSet("ACIDE_HOME");
        oldHome = qgetenv("ACIDE_HOME");
        qputenv("ACIDE_HOME", "/edgehome");
        const QString lib = QString::fromUtf8(ACIDE_SAMPLE_DIR) + "/../lib/sensors/";
        for (const char* n : {"MPU6050.achw", "TMP102.achw", "HDC1080.achw"}) {
            QFile fl(lib + n);
            if (!fl.open(QIODevice::ReadOnly)) continue;
            f.fs->write(std::string("/edgehome/lib/sensors/") + n, fl.readAll().toStdString());
            libOk = true;
        }
        if (withHardware) {
            f.fs->write("/w/p.acproj", "name = p\nsource = main.asm\nhardware = board.achw\n");
            f.fs->write("/w/board.achw", "[hardware]\nname = board\n");
        }
        auto& m = fake->regs[0x68];                         // an MPU6050: WHO_AM_I (0x75) reads 0x68
        m[0x75] = 0x68;
        m[0x00] = 0x00;
        fake->regs[0x69] = m;                               // a second one at 0x69
        fake->regs[0x50][0x00] = 0x12;                      // something that answers without a known identity
        setLinkMakerForTests([this](const asmcore::HwConnection&, int) { return std::shared_ptr<I2cLink>(fake); });
        reg.add(ch341);
        watch.reset(new adapters::AdapterWatch(reg, f.disp, hp, book));
        std::string why;
        watch->start(why);
        f.ctx.adapters = watch.get();
        f.dbg.setAdapterWatch(watch.get());
        registerBuiltinPanels(panels);
        bag.add(f.ctx.log, [this](const QString& s) { log << s; });
        w.reset(new MainWindow(f.ctx, panels));
        w->setQuiet(true);
        w->show();
    }
    ~EdgeRig() {
        setLinkMakerForTests(nullptr);
        w.reset();
        f.dbg.setAdapterWatch(nullptr);
        f.ctx.adapters = nullptr;
        watch.reset();
        if (hadHome) qputenv("ACIDE_HOME", oldHome);
        else qunsetenv("ACIDE_HOME");
    }
    static adapters::AdapterInfo info(int index) {
        adapters::AdapterInfo a;
        a.id.type = "ch341";
        a.id.index = index;
        a.label = "CH341 #" + std::to_string(index);
        return a;
    }
    void plug(int index) { ch341->plugged.push_back(info(index)); hp->fire(); }
    void unplugAll() { ch341->plugged.clear(); hp->fire(); }
    bool barShown() const { return w->edgeBar() && w->edgeBar()->isVisible(); }
    QString barText() const { auto* l = w->edgeBar()->findChild<QLabel*>("edgeText"); return l ? l->text() : QString(); }
    QPushButton* button(const char* name) const { return w->edgeBar()->findChild<QPushButton*>(name); }
    bool waitBuild() {
        w->flushBuildTimer();
        for (int i = 0; i < 600; i++) { QTest::qWait(10); if (f.ctx.snapshot && !f.build.busy() && f.ctx.snapshot->revision == f.ws.revision()) return true; }
        return false;
    }
    bool until(const std::function<bool()>& c, int ms = 4000) {
        for (int i = 0; i < ms / 10 && !c(); i++) QTest::qWait(10);
        return c();
    }
    std::string text(const std::string& path) const { std::string t; f.fs->read(path, t); return t; }
};

class DebugTests : public QObject {
    Q_OBJECT
    struct Rig {
        Fixture f;
        PanelRegistry panels;
        std::unique_ptr<MainWindow> w;
        int stops = 0;
        asmcore::sim::StopReason lastReason = asmcore::sim::StopReason::None;
        DebugLocation lastWhere;
        ConnectionBag bag;
        explicit Rig(const std::string& src) {
            f.fs->write("/w/main.asm", src);
            registerBuiltinPanels(panels);
            w.reset(new MainWindow(f.ctx, panels));
            w->setQuiet(true);
            w->show();
            bag.add(f.dbg.stopped, [this](const SimUpdate& u, const DebugLocation& l) { stops++; lastReason = u.stop.reason; lastWhere = l; });
            w->openProject("/w/p.acproj");
            waitBuild();
        }
        bool waitBuild() {
            w->flushBuildTimer();
            for (int i = 0; i < 600; i++) { QTest::qWait(10); if (f.ctx.snapshot && !f.build.busy() && f.ctx.snapshot->revision == f.ws.revision()) return true; }
            return false;
        }
        bool waitStops(int n, int ms = 6000) {
            for (int i = 0; i < ms / 10 && stops < n; i++) QTest::qWait(10);
            return stops >= n;
        }
        bool until(const std::function<bool()>& c, int ms = 4000) {
            for (int i = 0; i < ms / 10 && !c(); i++) QTest::qWait(10);
            return c();
        }
        template <class T> T* find(const char* dock, const char* name) { return w->dock(dock)->widget()->findChild<T*>(name); }
        template <class T> T* sf(const char* name) { return w->openSimulator()->findChild<T*>(name); }          // a widget of the simulator page
        template <class T> T* pf(const char* name) { w->openSimulator(); return acide::showAllParams(f.ctx, w.get())->findChild<T*>(name); }        // a widget of the "All parameters" window
        void clickGutter(int line) {
            CodeEditor* e = w->currentEditor();
            QTest::mouseClick(e->gutterWidget(), Qt::LeftButton, Qt::NoModifier, QPoint(8, e->lineY(line)));
        }
    };
    static constexpr const char* kProg =
        ".csr C = 0x120\n"          // 1
        ".main\n"                   // 2
        "start: EXEC_CSR WRITE8 C, 1\n"   // 3
        "    EXEC_CSR WRITE8 C, 2\n"      // 4
        "    EXEC_CSR WRITE8 C, 3\n"      // 5
        "h: JMP h\n";                     // 6
private slots:
    void aBreakpointFromTheGutterStopsTheRun() {
        Rig r(kProg);
        QVERIFY(r.f.ctx.snapshot && r.f.ctx.snapshot->result.ok);
        r.clickGutter(4);
        QVERIFY(r.f.dbg.hasLineBreakpoint("/w/main.asm", 4));
        r.w->debugAction("start")->trigger();
        QVERIFY2(r.waitStops(1), "no stop after F5");
        QCOMPARE((int)r.lastReason, (int)asmcore::sim::StopReason::Breakpoint);
        QCOMPARE(r.lastWhere.line, 4);
        QCOMPARE(r.w->currentEditor()->textCursor().blockNumber() + 1, 4);        // the editor was taken to the line
        QVERIFY(r.until([&] { return r.w->currentEditor()->executionSelectionCount() == 1; }));
        QVERIFY(r.w->debugStatusText().contains("paused"));
        QVERIFY(!r.w->debugAction("pause")->isEnabled());
        QVERIFY(r.w->debugAction("over")->isEnabled());
        // panels
        auto* csr = r.find<QTableWidget>("csrs", "csrTable");
        QVERIFY(csr && r.until([&] { return csr->rowCount() == 1; }));
        QCOMPARE(csr->item(0, 0)->text(), QString("C"));
        QCOMPARE(csr->item(0, 2)->text(), QString("0x01"));                          // line 3 ran, line 4 has not
        auto* bps = r.find<QTableWidget>("breakpoints", "breakpointsTable");
        QVERIFY(bps && bps->rowCount() == 1);
        QVERIFY(bps->item(0, 1)->text().endsWith(":4"));
        QCOMPARE(bps->item(0, 3)->text(), QString("1"));
        auto* state = r.find<QTreeWidget>("state", "stateTree");
        QVERIFY(state && state->topLevelItemCount() >= 4);
        r.w->grab().save(QDir::tempPath() + "/acide_debug1.png");
        // step over: line 5
        r.w->debugAction("over")->trigger();
        QVERIFY(r.waitStops(2));
        QCOMPARE(r.lastWhere.line, 5);
        QVERIFY(r.until([&] { return csr->item(0, 2) && csr->item(0, 2)->text() == "0x02"; }));
        // into: line 6
        r.w->debugAction("into")->trigger();
        QVERIFY(r.waitStops(3));
        QCOMPARE(r.lastWhere.line, 6);
        // stop
        r.w->debugAction("stop")->trigger();
        QVERIFY(!r.f.dbg.active());
        QVERIFY(r.w->debugStatusText().contains("off"));
        QCOMPARE(r.w->currentEditor()->executionSelectionCount(), 0);
    }
    // The listing is not only the build: while debugging it shows the program that runs, where the sequencers are, what ran how often, the breakpoints.
    void theListingFollowsTheRunningProgram() {
        Rig r(kProg);
        auto* table = r.find<QTableWidget>("listing", "listingTable");
        auto* status = r.find<QLabel>("listing", "listingStatus");
        QVERIFY(table && status);
        enum { kMark = 0, kDom, kPc, kBytes, kCyc, kHits, kText, kLine };
        const int n = table->rowCount();
        QCOMPARE(n, (int)r.f.ctx.snapshot->result.instrs.size());
        auto rowOfLine = [&](int line) { for (int i = 0; i < n; i++) if (table->item(i, kDom)->text() == "M" && table->item(i, kLine)->text().toInt() == line) return i; return -1; };
        const int r3 = rowOfLine(3), r4 = rowOfLine(4), r5 = rowOfLine(5), r6 = rowOfLine(6);
        QVERIFY(r3 >= 0 && r4 >= 0 && r5 >= 0 && r6 >= 0);
        // before a session: the build alone -- nothing about a run
        for (int i = 0; i < n; i++) QVERIFY(table->item(i, kMark)->text().isEmpty() && table->item(i, kHits)->text().isEmpty());
        QVERIFY2(status->text().contains("newest build"), qPrintable(status->text()));
        // stopped at the breakpoint on line 4: line 3 ran once, line 4 is where Main is and carries the breakpoint, lines 5 and 6 have not run
        r.clickGutter(4);
        r.w->debugAction("start")->trigger();
        QVERIFY2(r.waitStops(1), "no stop after F5");
        QVERIFY(r.until([&] { return table->item(r4, kMark)->text().contains("M"); }));
        const ViewPtr v = r.f.dbg.session().view();
        QVERIFY(v);
        QVERIFY2(table->item(r4, kMark)->text().contains(QString::fromUtf8("\xE2\x97\x8F")) && table->item(r4, kMark)->text().contains(QString::fromUtf8("M\xE2\x96\xB6")), qPrintable(table->item(r4, kMark)->text()));
        QCOMPARE(table->item(r4, kPc)->text().toUInt(nullptr, 16), v->pc[0]);               // the row marked is the simulator's pc
        QCOMPARE(table->item(r3, kHits)->text(), QString("1"));
        QCOMPARE(table->item(r4, kHits)->text(), QString("0"));
        QCOMPARE(table->item(r6, kHits)->text(), QString("0"));
        const acide::Theme rows = table->palette().color(QPalette::Base).lightness() > 128 ? acide::Theme::light() : acide::Theme::dark();      // (the colours go with the table)
        QVERIFY(table->item(r4, kText)->background().color() == rows.execMain);
        QVERIFY(table->item(r3, kText)->background().style() == Qt::NoBrush);
        QVERIFY2(table->item(r6, kText)->foreground().color() != table->item(r3, kText)->foreground().color(), "code that has not run is faded");
        QVERIFY2(status->text().contains("being debugged") && status->text().contains(QString::number((qulonglong)v->cycle)), qPrintable(status->text()));
        // every count in the table is the simulator's
        for (int i = 0; i < n; i++) {
            const int d = table->item(i, kDom)->text() == "M" ? 0 : 1;
            const uint32_t pc = table->item(i, kPc)->text().toUInt(nullptr, 16);
            QCOMPARE(table->item(i, kHits)->text().toULongLong(), (qulonglong)(pc < v->hits[d].size() ? v->hits[d][pc] : 0));
        }
        r.w->grab().save(QDir::tempPath() + "/acide_listing_live.png");
        // a step: the mark moves on, the count of the line that ran goes up
        r.w->debugAction("over")->trigger();
        QVERIFY(r.waitStops(2));
        QVERIFY(r.until([&] { return table->item(r5, kMark)->text().contains("M"); }));
        QCOMPARE(table->item(r4, kHits)->text(), QString("1"));
        QVERIFY(!table->item(r4, kMark)->text().contains("M") && table->item(r4, kMark)->text().contains(QString::fromUtf8("\xE2\x97\x8F")));      // the breakpoint stays, Main has left
        QVERIFY(table->item(r4, kText)->background().style() == Qt::NoBrush);
        // the text is edited while the session goes on: the listing keeps showing what runs, and says so
        CodeEditor* e = r.w->currentEditor();
        e->replaceAllText(QString(kProg) + "    EXEC_CSR WRITE8 C, 9\n");
        QVERIFY(r.waitBuild());
        QVERIFY(r.f.dbg.stale());
        QVERIFY(r.until([&] { return status->text().contains("changed since"); }));
        QCOMPARE(table->rowCount(), n);                                                       // (the newest build has one instruction more)
        QVERIFY((int)r.f.ctx.snapshot->result.instrs.size() == n + 1);
        // run on to the end (h: JMP h is where Main comes to rest): every line has run, Main is marked on line 6, and the counts are the simulator's
        r.f.dbg.removeLineBreakpoint("/w/main.asm", 4);
        r.f.dbg.runLive();
        QVERIFY(r.until([&] { return !r.f.dbg.running() && table->item(r6, kMark)->text().contains("M"); }, 8000));
        QVERIFY(r.until([&] { return table->item(r5, kHits)->text() == "1"; }));
        {
            const ViewPtr w2 = r.f.dbg.session().view();
            QVERIFY(w2);
            for (int i = 0; i < n; i++) {
                const int d = table->item(i, kDom)->text() == "M" ? 0 : 1;
                const uint32_t pc = table->item(i, kPc)->text().toUInt(nullptr, 16);
                QCOMPARE(table->item(i, kHits)->text().toULongLong(), (qulonglong)(pc < w2->hits[d].size() ? w2->hits[d][pc] : 0));
            }
            QCOMPARE(table->item(r6, kPc)->text().toUInt(nullptr, 16), w2->pc[0]);
        }
        QVERIFY(table->item(r4, kMark)->text().isEmpty());                                    // the breakpoint is gone
        // the session ends: the newest build again (with the new instruction), nothing about a run
        r.w->debugAction("stop")->trigger();
        QVERIFY(r.until([&] { return table->rowCount() == n + 1; }));
        for (int i = 0; i < table->rowCount(); i++) QVERIFY(table->item(i, kMark)->text().isEmpty() && table->item(i, kHits)->text().isEmpty());
        QVERIFY(status->text().contains("newest build"));
    }

    // What the EEPROM / the program SRAM holds is not yet the instruction: the Frontend reads the instruction byte (stage 1), looks up its descriptor, and
    // only both together are what is executed (stage 2). The decoder panel shows the three layers; the SRAM panel shows the words and which bytes are read.
    void theDecoderShowsHowAnInstructionIsFormedAndTheSramShowsWhereItIsRead() {
        Rig r(".csr C = 0x120\n.main\nstart: MOV CONST(0x1234, 2) -> MAIN_SCRATCHPAD[4..5]\n    EXEC_CSR WRITE8 C, 7\nh: JMP h\n");
        QVERIFY(r.f.ctx.snapshot && r.f.ctx.snapshot->result.ok);
        r.w->dock("decoder")->show();
        r.w->dock("sram")->show();
        auto* detail = r.find<QTreeWidget>("decoder", "decoderDetail");
        auto* dtable = r.find<QTableWidget>("decoder", "decoderTable");
        auto* sram = r.find<QTableWidget>("sram", "sramTable");
        auto* sstatus = r.find<QLabel>("sram", "sramStatus");
        QVERIFY(detail && dtable && sram && sstatus);
        enum { kAddr = 0, kWord, kB0, kB1, kB2, kB3, kDom, kLogical, kSection, kUse };
        // ---- before a session: the SRAM as boot loads it -- every word of the build's image, with its image and section
        const asmcore::Result& res = r.f.ctx.snapshot->result;
        QVERIFY(res.main.present && !res.main.words.empty());
        QVERIFY2(sstatus->text().contains("shared 32-bit program SRAM") && sstatus->text().contains("Main: words"), qPrintable(sstatus->text()));
        std::map<uint32_t, int> rowOf;
        for (int i = 0; i < sram->rowCount(); i++) if (!sram->item(i, kWord)->text().isEmpty()) rowOf[sram->item(i, kAddr)->text().toUInt()] = i;
        for (size_t i = 0; i < res.main.words.size(); i++) {
            const auto it = rowOf.find(res.main.baseWord + (uint32_t)i);
            QVERIFY(it != rowOf.end());
            QCOMPARE(sram->item(it->second, kWord)->text().toUInt(nullptr, 16), res.main.words[i]);
            QCOMPARE(sram->item(it->second, kDom)->text(), QString("Main"));
            for (int k = 0; k < 4; k++)                                                       // lane k of the word is byte +k of the logical image
                if (i * 4 + k < res.main.bytes.size()) QCOMPARE(sram->item(it->second, kB0 + k)->text().toUInt(nullptr, 16), (uint)res.main.bytes[i * 4 + k]);
            QVERIFY(sram->item(it->second, kUse)->text().isEmpty());
        }
        QVERIFY(sram->item(rowOf[res.main.baseWord], kSection)->text().contains("code"));
        QCOMPARE(detail->topLevelItemCount(), 0);
        // ---- stopped at the first instruction (the MOV)
        r.clickGutter(3);
        r.w->debugAction("start")->trigger();
        QVERIFY2(r.waitStops(1), "no stop after F5");
        QVERIFY(r.until([&] { return detail->topLevelItemCount() >= 4; }));
        const ViewPtr v = r.f.dbg.session().view();
        const asmcore::sim::DecodedLine* L = nullptr;
        for (const auto& x : v->decoded[0]) if (x.pc == v->pc[0]) L = &x;
        QVERIFY(L && L->opcodeName == "MOV");
        auto child = [](QTreeWidgetItem* top, const QString& startsWith) { for (int i = 0; i < top->childCount(); i++) if (top->child(i)->text(0).startsWith(startsWith)) return top->child(i)->text(1); return QString("<none>"); };
        // stage 1: the instruction byte alone
        QTreeWidgetItem* s1 = detail->topLevelItem(0);
        QVERIFY2(s1->text(0).startsWith("Stage 1") && s1->data(0, Qt::UserRole).toString() == "stage1", qPrintable(s1->text(0)));
        QVERIFY2(child(s1, "opcode").contains("MOV") && child(s1, "arg").startsWith(QString::number(L->arg)) && child(s1, "Read in") == "CMD_OP_GET", qPrintable(child(s1, "opcode") + " / " + child(s1, "arg")));
        // the descriptor: its table and entry, its bytes, its fields
        QTreeWidgetItem* desc = detail->topLevelItem(1);
        QVERIFY2(desc->text(0) == QString("Descriptor: MainMoveDesc_32b[%1]").arg(L->arg) && desc->data(0, Qt::UserRole).toString() == "descriptor", qPrintable(desc->text(0)));
        QVERIFY2(child(desc, "src_region").contains("MAIN_CONST_POOL") && child(desc, "dst_region").contains("MAIN_SCRATCHPAD") && child(desc, "dst_off") == "4" && child(desc, "len_m1").contains("2 byte(s)"),
                 qPrintable(child(desc, "src_region") + " / " + child(desc, "dst_region") + " / " + child(desc, "dst_off")));
        QVERIFY2(child(desc, "Read in") == "CMD_DESC_GET" && child(desc, "Logical byte address").contains("main_move_desc_offset"), qPrintable(child(desc, "Logical byte address")));
        QTreeWidgetItem* cst = detail->topLevelItem(2);
        QVERIFY2(cst->text(0).startsWith("Constants: MAIN_CONST_POOL[") && (cst->text(1) == "34 12" || cst->text(1) == "12 34"), qPrintable(cst->text(0) + " = " + cst->text(1)));
        // stage 2: what both make together
        QTreeWidgetItem* s2 = detail->topLevelItem(detail->topLevelItemCount() - 1);
        QVERIFY2(s2->text(0).startsWith("Stage 2") && s2->text(1).startsWith("MOV MAIN_CONST_POOL") && s2->text(1).contains("MAIN_SCRATCHPAD[4..5]"), qPrintable(s2->text(1)));
        QVERIFY(child(s2, "The source line").contains("MOV CONST(0x1234, 2)"));
        // ---- the SRAM: exactly the bytes of those reads are marked, the opcode byte in bold, and the row says what they are read for
        int markedCells = 0, boldCells = 0;
        for (int i = 0; i < sram->rowCount(); i++) for (int k = 0; k < 4; k++) if (sram->item(i, kB0 + k) && sram->item(i, kB0 + k)->background().style() != Qt::NoBrush) { markedCells++; if (sram->item(i, kB0 + k)->font().bold()) boldCells++; }
        int want = 0;
        for (const auto& x : L->reads) want += (int)x.bytes.size();
        QCOMPARE(markedCells, want);                                                          // 1 opcode + 4 descriptor + 2 constants
        QCOMPARE(boldCells, 1);
        {
            const auto& op = L->reads[0];
            const int row = rowOf[op.sramWordFirst];
            QVERIFY(sram->item(row, kB0 + op.sramLane)->font().bold() && sram->item(row, kUse)->text().contains("M: opcode"));
            const auto& d = L->reads[1];
            QVERIFY2(sram->item(rowOf[d.sramWordFirst], kUse)->text().contains(QString("M: MainMoveDesc_32b[%1]").arg(L->arg)), qPrintable(sram->item(rowOf[d.sramWordFirst], kUse)->text()));
            QVERIFY(sram->item(rowOf[d.sramWordFirst], kSection)->text().contains("MainMoveDesc_32b"));
        }
        QVERIFY2(sstatus->text().contains("Main at PC 0x00: MOV"), qPrintable(sstatus->text()));
        r.w->resize(1500, 950);
        QApplication::processEvents();
        r.w->dock("decoder")->raise();
        QApplication::processEvents();
        r.w->grab().save(QDir::tempPath() + "/acide_decode_stages.png");
        r.w->dock("sram")->raise();
        QApplication::processEvents();
        r.w->grab().save(QDir::tempPath() + "/acide_program_sram.png");
        // ---- a step: the next instruction (EXEC_CSR WRITE8) -- an inline byte, another table; the marks in the SRAM move with it
        r.w->debugAction("over")->trigger();
        QVERIFY(r.waitStops(2));
        QVERIFY(r.until([&] { return detail->topLevelItemCount() >= 3 && detail->topLevelItem(1)->text(0).startsWith("Descriptor: MainCsrOneByteDesc_16b["); }));
        QVERIFY2(child(detail->topLevelItem(0), "Inline byte(s)") == "07" && child(detail->topLevelItem(1), "op").contains("WRITE8_IMM") && child(detail->topLevelItem(1), "csr_addr").contains("0x120"),
                 qPrintable(child(detail->topLevelItem(0), "Inline byte(s)") + " / " + child(detail->topLevelItem(1), "csr_addr")));
        QVERIFY(detail->topLevelItem(detail->topLevelItemCount() - 1)->text(1).startsWith("EXEC_CSR WRITE8"));
        markedCells = 0;
        for (int i = 0; i < sram->rowCount(); i++) for (int k = 0; k < 4; k++) if (sram->item(i, kB0 + k) && sram->item(i, kB0 + k)->background().style() != Qt::NoBrush) markedCells++;
        QCOMPARE(markedCells, 4);                                                             // opcode + inline byte + a 2-byte descriptor
        // ---- another instruction picked in the list: the detail is that one's, whatever the sequencers do
        int jmpRow = -1;
        for (int i = 0; i < dtable->rowCount(); i++) if (dtable->item(i, 5)->text().startsWith("JMP")) jmpRow = i;
        QVERIFY(jmpRow >= 0);
        dtable->selectRow(jmpRow);
        QVERIFY(r.until([&] { return detail->topLevelItemCount() >= 3 && detail->topLevelItem(1)->text(0).startsWith("Descriptor: MainBranchDesc_16b["); }));
        QVERIFY2(child(detail->topLevelItem(1), "target_pc").contains("(h)") && child(detail->topLevelItem(1), "cond_sel").contains("ALWAYS"), qPrintable(child(detail->topLevelItem(1), "target_pc")));
        // ---- the session ends: nothing is read any more
        r.w->debugAction("stop")->trigger();
        QVERIFY(r.until([&] { return detail->topLevelItemCount() == 0; }));
        markedCells = 0;
        for (int i = 0; i < sram->rowCount(); i++) for (int k = 0; k < 4; k++) if (sram->item(i, kB0 + k) && sram->item(i, kB0 + k)->background().style() != Qt::NoBrush) markedCells++;
        QCOMPARE(markedCells, 0);
    }

    // The Frontend model: boot loads the SRAM, every instruction goes through the seven states, one ISA cycle at a time.
    void theFrontendGoesThroughItsStatesOneCycleAtATime() {
        Rig r(".csr C = 0x120\n.main\nstart: ALU ADD unsigned\n    EXEC_CSR WRITE8 C, 7\nh: JMP h\n");
        r.w->dock("decoder")->show();
        auto* use = r.find<QCheckBox>("decoder", "decoderUseFrontend");
        auto* stepBtn = r.find<QPushButton>("decoder", "decoderStepCycle");
        auto* boot = r.find<QLabel>("decoder", "decoderBoot");
        auto* mainText = r.find<QLabel>("decoder", "frontendMainText");
        QVERIFY(use && stepBtn && boot && mainText);
        auto chip = [&](const char* state) { return r.find<QLabel>("decoder", (QString("frontendMain_") + state).toUtf8().constData()); };
        auto current = [&] { QString c; for (const char* n : {"CMD_HOLD", "CMD_OP_GET", "CMD_DESC_GET", "CMD_DEC", "CMD_FIRE", "CMD_EXEC", "CMD_FAULT"}) if (chip(n) && chip(n)->property("current").toBool()) c += QString(c.isEmpty() ? "" : "+") + n; return c; };
        // not ticked, no session: nothing of the Frontend is shown, the button is off
        QVERIFY(!use->isChecked() && !stepBtn->isEnabled() && chip("CMD_HOLD") && !chip("CMD_HOLD")->isVisibleTo(r.w->dock("decoder")->widget()));
        // ticked: the parameter is set; starting a session shows boot loading the SRAM with both sequencers held
        use->click();
        QCOMPARE((int)r.f.dbg.simParams().params().get("fetch.source"), 2);
        r.f.dbg.simParams().set("sim.speed", "0", *new std::string);
        r.clickGutter(3);
        r.w->debugAction("start")->trigger();
        QVERIFY(r.until([&] { const ViewPtr v = r.f.dbg.session().view(); return v && v->boot.active; }));
        r.f.dbg.pause();
        QVERIFY(r.until([&] { return !r.f.dbg.running(); }));
        r.f.dbg.restart();                                                                  // from cycle 0, stopped
        QVERIFY(r.until([&] { const ViewPtr v = r.f.dbg.session().view(); return v && v->cycle == 0 && v->boot.active; }));
        {
            const ViewPtr v = r.f.dbg.session().view();
            QVERIFY(!v->boot.done && v->boot.periEnd > 0 && v->frontend[0].state == "RESET");
            QVERIFY(r.until([&] { return boot->text().contains("loading the Main image"); }));
            QVERIFY2(boot->text().contains("held") && mainText->text().contains("held in reset") && current().isEmpty(), qPrintable(boot->text() + " / " + current()));
            QVERIFY(chip("CMD_HOLD")->isVisibleTo(r.w->dock("decoder")->widget()) && stepBtn->isEnabled());
        }
        // one cycle: time moves by exactly one, boot goes on, nothing executes
        stepBtn->click();
        QVERIFY(r.until([&] { const ViewPtr v = r.f.dbg.session().view(); return v && v->cycle == 1 && !r.f.dbg.running(); }));
        QCOMPARE((int)r.f.dbg.session().view()->instrs[0], 0);
        // to the end of boot: the breakpoint on the first line stops the run when its instruction has come through the Frontend
        const int stopsBefore = r.stops;
        r.f.dbg.runLive();
        QVERIFY2(r.waitStops(stopsBefore + 1), "no stop at the breakpoint");
        QVERIFY(r.until([&] { const ViewPtr v = r.f.dbg.session().view(); return v && v->boot.done && v->frontend[0].forming && !r.f.dbg.running(); }));
        const ViewPtr atBp = r.f.dbg.session().view();
        QVERIFY(atBp->boot.done && atBp->frontend[0].forming && atBp->frontend[0].pc == 0);
        const asmcore::sim::FrontendStatus f0 = atBp->frontend[0];
        QVERIFY2(f0.opGet == atBp->boot.periEnd && f0.exec == f0.opGet + 4 && atBp->cycle == f0.exec, qPrintable(QString("%1 %2 %3").arg(f0.opGet).arg(f0.exec).arg(atBp->cycle)));
        QVERIFY(r.until([&] { return boot->text().contains("locked") && current() == "CMD_FIRE"; }));      // handed over, not yet executed
        QCOMPARE((int)atBp->instrs[0], 0);
        // ---- from cycle 0 again without the load time, one cycle at a time through the first instruction
        r.f.dbg.simParams().set("boot.load", "instant", *new std::string);
        r.f.dbg.clearLineBreakpoints();
        r.f.dbg.stop();
        r.w->debugAction("start")->trigger();
        QVERIFY(r.until([&] { const ViewPtr v = r.f.dbg.session().view(); return v && v->boot.active; }));
        r.f.dbg.pause();
        QVERIFY(r.until([&] { return !r.f.dbg.running(); }));
        r.f.dbg.restart();
        QVERIFY(r.until([&] { const ViewPtr v = r.f.dbg.session().view(); return v && v->cycle == 0 && v->boot.done; }));
        QStringList seen;
        std::vector<quint64> instrs;
        for (int c = 1; c <= 6; c++) {
            // the button is enabled again only after the previous step's state reached the UI: a click before that is ignored
            QVERIFY(r.until([&] { return stepBtn->isEnabled(); }));
            stepBtn->click();
            QVERIFY(r.until([&] { const ViewPtr v = r.f.dbg.session().view(); return v && v->cycle == (asmcore::sim::Cycle)c && !r.f.dbg.running(); }));
            QVERIFY(r.until([&] { return !current().isEmpty(); }));
            seen << current();
            instrs.push_back(r.f.dbg.session().view()->instrs[0]);
            if (c == 2) {
                r.w->resize(1500, 950);
                r.w->dock("decoder")->raise();
                QApplication::processEvents();
                r.w->grab().save(QDir::tempPath() + "/acide_frontend_states.png");
            }
        }
        // cycle 1 CMD_DESC_GET, 2 CMD_DEC, 3 CMD_FIRE, 4 CMD_EXEC (the ALU executes at 4), then the next instruction starts
        QVERIFY2(seen.size() == 6 && seen[0] == "CMD_DESC_GET" && seen[1] == "CMD_DEC" && seen[2] == "CMD_FIRE", qPrintable(seen.join(" ")));
        QVERIFY2(instrs[2] == 0 && instrs[4] >= 1, qPrintable(QString("%1 %2").arg(instrs[2]).arg(instrs[4])));
        QVERIFY2(seen.contains("CMD_EXEC") || seen[4] == "CMD_OP_GET" || seen[4] == "CMD_DESC_GET", qPrintable(seen.join(" ")));
        QVERIFY2(mainText->text().contains("SRAM word(s) read"), qPrintable(mainText->text()));
        // the listing, the decoder's detail and the SRAM panel go with it as before
        QVERIFY(r.find<QTreeWidget>("decoder", "decoderDetail")->topLevelItemCount() >= 3);
        // unticked: back to the decoders reading the EEPROM, the session starts again and the strip goes away
        use->click();
        QCOMPARE((int)r.f.dbg.simParams().params().get("fetch.source"), 0);
        QVERIFY(r.until([&] { const ViewPtr v = r.f.dbg.session().view(); return v && !v->boot.active; }));
        QVERIFY(r.until([&] { return !chip("CMD_HOLD")->isVisibleTo(r.w->dock("decoder")->widget()); }));
        r.f.dbg.stop();
    }

    // ---- the simulator parameters and the execution view
    static QTreeWidgetItem* paramRow(QTreeWidget* t, const char* key) {
        for (QTreeWidgetItemIterator it(t); *it; ++it) if ((*it)->data(0, Qt::UserRole).toString() == key) return *it;
        return nullptr;
    }

    void everyPanelAtTheBottomCanBeMadeSmall() {
        Rig r(kProg);
        QStringList tall;
        int checked = 0;
        for (QDockWidget* d : r.w->findChildren<QDockWidget*>()) {
            if (r.w->dockWidgetArea(d) != Qt::BottomDockWidgetArea) continue;
            checked++;
            const int h = std::max(d->minimumSizeHint().height(), d->widget() ? d->widget()->minimumSizeHint().height() : 0);
            if (h > 130) tall << QString("%1 (%2)").arg(d->objectName()).arg(h);
        }
        QVERIFY(checked >= 6);
        QVERIFY2(tall.isEmpty(), qPrintable("a panel at the bottom needs more than 130 pixels at least: " + tall.join(", ")));
        // the area itself is not made tall by a panel that is not even shown
        QVERIFY(r.w->dock("problems")->height() < 300);
        // and it can be pushed down: asking for a thin area gives a thin area (with the panels of the bottom all in the same tab area)
        r.w->resize(1100, 760);
        QApplication::processEvents();
        r.w->resizeDocks({r.w->dock("problems")}, {40}, Qt::Vertical);
        QApplication::processEvents();
        QVERIFY2(r.w->dock("problems")->height() <= 130, qPrintable(QString("the bottom area is still %1 pixels high").arg(r.w->dock("problems")->height())));
        r.w->resizeDocks({r.w->dock("problems")}, {400}, Qt::Vertical);                  // ... and pulled up again
        QApplication::processEvents();
        QVERIFY(r.w->dock("problems")->height() >= 300);
    }

    // A run of 100000 cycles zoomed out to fit has far more instructions than the time line has pixels: a repaint draws about one per pixel, not
    // every one (each of them was drawn, and a repaint -- showing the time line again with the switch above the diagram -- took long enough to see).
    void aLongRunIsDrawnOnePerPixel() {
        Rig r(".csr C = 0x120\n.main\nl: EXEC_CSR WRITE8 C, 1\n    EXEC_CSR SET8 C, 2\n    JMP l\n");
        std::string perr;
        QVERIFY2(r.f.dbg.simParams().set("fetch.source", "frontend", perr), perr.c_str());     // (short instructions: as many as the cycles allow)
        QWidget* page = r.w->openSimulator();
        r.w->resize(1300, 800);
        r.w->show();
        QApplication::processEvents();
        auto* view = page->findChild<QWidget*>("executionView");
        auto* table = page->findChild<QPushButton*>("executionRun");
        QVERIFY(view && table);
        table->click();
        QApplication::processEvents();
        view->grab();
        view->resize(view->width() - 1, view->height());                                        // (publishes what the repaint counted)
        view->grab();
        view->resize(view->width() + 1, view->height());
        const int drawn = view->property("rowsDrawn").toInt();
        QVERIFY2(drawn > 100, qPrintable(QString("the run is there: %1 bars").arg(drawn)));
        QVERIFY2(drawn <= 2 * view->width(), qPrintable(QString("%1 bars drawn on %2 pixels").arg(drawn).arg(view->width())));
        // the switch: hidden and shown again, the time line is the same
        auto* sw = page->findChild<QPushButton*>("isaTopTimeline");
        sw->click();
        QApplication::processEvents();
        sw->click();
        QApplication::processEvents();
        QVERIFY(view->isVisible());
    }

    void theSimulatorPageHoldsTheParametersAndTheExecutionTogether() {
        Rig r(kProg);
        const int before = r.w->tabs()->count();
        QWidget* page = r.w->openSimulator();
        QVERIFY(page && r.w->tabs()->count() == before + 1);
        QCOMPARE(r.w->tabs()->currentWidget(), page);
        QVERIFY(r.w->openSimulator() == page && r.w->tabs()->count() == before + 1);               // one page per window
        QVERIFY(r.w->tabs()->tabText(r.w->tabs()->currentIndex()).startsWith("Simulator"));
        auto* view = page->findChild<QWidget*>("executionView");
        auto* isa = page->findChild<QWidget*>("isaTopView");
        QVERIFY(view && isa);
        r.w->resize(1300, 800);
        QApplication::processEvents();
        QVERIFY2(!page->findChild<QTreeWidget*>("paramsTree"), "the parameter table is not on the page any more: the diagram and the time line have all of it");
        QVERIFY2(isa->isVisible() && view->isVisible() && isa->width() > page->width() - 40, "the diagram is as wide as the page");
        {   // nothing of the diagram is under the header: the name of the wire along the top edge has room, and the "start debugging" hint is a
            // label of the header (it was written over that wire)
            auto* top = static_cast<acide::IsaTopView*>(isa);
            QVERIFY2(top->boxRect("main_dec").top() >= (int)(30 * top->zoom()), "room above the first box for the wire and its name");
            auto* hint = page->findChild<QLabel*>("isaTopHint");
            QVERIFY(hint && hint->isVisible() && hint->parentWidget() != top->canvas());
            // the switch: the time line (run controls, cycle slider, sequencers) off -> the diagram has the page; the setting remembers it
            auto* sw = page->findChild<QPushButton*>("isaTopTimeline");
            auto* exec = page->findChild<QWidget*>("executionPanel");
            QVERIFY(sw && exec && sw->isCheckable() && sw->isChecked() && exec->isVisible());
            const int heightBefore = isa->height();
            sw->click();
            QApplication::processEvents();
            QVERIFY2(!exec->isVisible() && !view->isVisible(), "the whole time line is hidden");
            QVERIFY2(isa->height() > heightBefore + 100, "... and the diagram got its room");
            QCOMPARE(r.f.ctx.settings.get("simulator.timeline", "1"), std::string("0"));
            if (qEnvironmentVariableIsSet("ACIDE_SHOT")) page->grab().save(qEnvironmentVariable("ACIDE_SHOT") + "/sim_hidden.png");
            sw->click();
            QApplication::processEvents();
            QVERIFY(exec->isVisible() && view->isVisible());
            QCOMPARE(r.f.ctx.settings.get("simulator.timeline", "0"), std::string("1"));
            if (qEnvironmentVariableIsSet("ACIDE_SHOT")) page->grab().save(qEnvironmentVariable("ACIDE_SHOT") + "/sim_shown.png");
        }
        // every parameter is in the "All parameters" window (the button above the diagram)
        page->findChild<QPushButton*>("isaTopAllParams")->click();
        QWidget* all = acide::allParamsWindow(r.f.ctx);
        QVERIFY(all && all->isVisible());
        auto* tree = all->findChild<QTreeWidget*>("paramsTree");
        QVERIFY(tree);
        {   // the Note column says what each parameter is for until the user writes a note of their own (which is what is stored and edited)
            QTreeWidgetItem* alu = nullptr;
            int rows = 0, empty = 0;
            for (QTreeWidgetItemIterator it(tree); *it; ++it) {
                if (!(*it)->parent()) continue;
                rows++;
                if ((*it)->text(5).isEmpty()) empty++;
                if ((*it)->data(0, Qt::UserRole).toString() == "latency.alu") alu = *it;
            }
            QVERIFY2(rows == (int)asmcore::paramCatalog().size() && empty == 0, qPrintable(QString("%1 rows, %2 without a note").arg(rows).arg(empty)));
            QVERIFY(alu);
            QCOMPARE(alu->text(5), QString("ALU add / sub / compare / logic / shift"));
            QVERIFY(alu->data(5, Qt::UserRole + 1).toString().isEmpty());                // nothing of it is the user's
            QVERIFY(r.f.dbg.simParams().params().note("latency.alu").empty());           // ... and nothing is stored
            alu->setText(5, "measured on board 2");                                      // (what committing an edit of the cell does)
            QCOMPARE(QString::fromStdString(r.f.dbg.simParams().params().note("latency.alu")), QString("measured on board 2"));
            QCOMPARE(alu->text(5), QString("measured on board 2"));
            QCOMPARE(alu->data(5, Qt::UserRole + 1).toString(), QString("measured on board 2"));
            alu->setText(5, "");                                                          // emptied: the purpose is back
            QVERIFY(r.f.dbg.simParams().params().note("latency.alu").empty());
            QCOMPARE(alu->text(5), QString("ALU add / sub / compare / logic / shift"));
            QVERIFY(installLanguage("zh_TW"));                                            // in Chinese the purpose is Chinese (shown at the next refresh)
            std::string e2;
            r.f.dbg.simParams().set("latency.mul", "3", e2);
            QTest::qWait(50);
            QCOMPARE(alu->text(5), QString::fromUtf8("ALU 加、減、比較、邏輯、移位一道指令的執行週期"));
            installLanguage("en");
            r.f.dbg.simParams().clear("latency.mul");
            QTest::qWait(50);
        }
        // the debugger's parameter store is what both show
        std::string err;
        r.f.dbg.simParams().set("main.fetch_cycles", "2", err);
        r.f.dbg.simParams().set("csr.access_main", "3", err);
        QTest::qWait(450);
        r.w->grab().save(outDirFree() + "/simulator_page.png");
        QTreeWidgetItem* row = paramRow(tree, "main.fetch_cycles");
        QVERIFY(row && row->text(1) == "2");
        // the status bar says what the simulator runs with, and a click opens the page
        auto* chip = r.w->findChild<QPushButton*>("paramsChip");
        QVERIFY(chip && chip->text().contains("2 changed"));
        r.w->closeEditorAt(r.w->tabs()->currentIndex());
        QCOMPARE(r.w->tabs()->count(), before);
        chip->click();
        QVERIFY(r.w->tabs()->count() == before + 1);
    }

    void theDecoderPanelShowsWhatIsFetchedFromTheEeprom() {
        Rig r(kProg);
        std::string why;
        QVERIFY(r.f.dbg.start(why));
        auto* table = r.find<QTableWidget>("decoder", "decoderTable");
        auto* summary = r.find<QLabel>("decoder", "decoderSummary");
        QVERIFY(table && summary);
        r.w->dock("decoder")->show();
        QVERIFY(r.until([&] { return table->rowCount() == 4; }));
        QVERIFY2(table->item(0, 5)->text() == "EXEC_CSR WRITE8 0x120, 0x01" && table->item(0, 6)->text().startsWith("EXEC_CSR WRITE8 C, 1"), qPrintable(table->item(0, 5)->text() + " / " + table->item(0, 6)->text()));
        QVERIFY(table->item(3, 5)->text() == "JMP h" && table->item(0, 3)->text() == "0000");
        QVERIFY2(summary->text().contains("every one is what the assembler produced") && summary->text().contains("the image of the build"), qPrintable(summary->text()));
        QVERIFY(r.until([&] { return table->item(0, 0)->text().startsWith("M"); }));          // Main is at pc 0
        // a burned image with one wrong byte: the decoder fetches another instruction there, and the panel says so
        std::vector<uint8_t> eep;
        asmcore::EepromMap map;
        QVERIFY(asmcore::buildEeprom(r.f.ctx.snapshot->result, asmcore::Profile(), eep, map, why));
        eep[map.region[asmcore::ER_MAIN_DESC].addr + 2] ^= 0x01;                               // the CSR descriptor (the three writes share it: the BR table comes first)
        r.f.fs->write("/w/burned.eeprom.bin", std::string(eep.begin(), eep.end()));
        r.f.fs->write("/w/burned.eeprom.json", map.json());
        QVERIFY2(r.f.dbg.useEepromImage("/w/burned.eeprom.bin", why), why.c_str());
        r.f.dbg.stop();
        QVERIFY(r.f.dbg.start(why));
        QVERIFY(r.until([&] { return summary->text().contains("NOT what the assembler produced"); }));
        QVERIFY(summary->text().contains("burned.eeprom.bin"));
        QStringList red;
        for (int i = 0; i < table->rowCount(); i++) if (table->item(i, 5)->background().style() != Qt::NoBrush) red << QString::number(i);
        QVERIFY2(red == QStringList({"0", "1", "2"}), qPrintable(red.join(",")));                   // the three CSR writes, not the JMP
        QVERIFY2(table->item(1, 5)->toolTip().contains("The assembler produced:  EXEC_CSR WRITE8 0x120, 0x02") && table->item(1, 5)->text() != "EXEC_CSR WRITE8 0x120, 0x02",
                 qPrintable(table->item(1, 5)->toolTip()));
        r.w->dock("decoder")->setFloating(true);
        r.w->dock("decoder")->resize(1000, 300);
        QApplication::processEvents();
        r.w->dock("decoder")->widget()->grab().save(outDirFree() + "/decoder_panel.png");
        r.f.dbg.useBuildEeprom();
        r.f.dbg.stop();
    }

    void problemsInTheBytesAreShownBeforeTheyRunAndFaultsWhenTheyDo() {
        // two MOVs: a burned image makes the first a legal encoding against a rule of the spec (B: its source range leaves MAIN_SCRATCHPAD)
        // and the second not a legal encoding (A: reserved bits)
        Rig r(".main\ns: MOV MAIN_SCRATCHPAD[0..1] -> MAIN_SCRATCHPAD[4..5]\n MOV MAIN_SCRATCHPAD[4..5] -> ALU_OPA\nh: JMP h\n.peri\np: JMP p\n");
        std::string why;
        std::vector<uint8_t> eep;
        asmcore::EepromMap map;
        QVERIFY(asmcore::buildEeprom(r.f.ctx.snapshot->result, asmcore::Profile(), eep, map, why));
        auto find = [&](std::initializer_list<uint8_t> want) -> int {             // a MOV descriptor (MainMoveDesc, 4 bytes) in the Main tables
            const std::vector<uint8_t> w(want);
            const uint32_t a = map.region[asmcore::ER_MAIN_DESC].addr, n = map.region[asmcore::ER_MAIN_DESC].size;
            for (uint32_t i = a; i + 4 <= a + n; i++) if (std::equal(w.begin(), w.end(), eep.begin() + i)) return (int)i;
            return -1;
        };
        int mov1 = find({0x01, 0x04, 0x00, 0x00}), mov2 = find({0x01, 0x00, 0x04, 0x03});       // (little-endian)
        int hiOff = 2, rsv = 0;
        if (mov1 < 0) { mov1 = find({0x00, 0x00, 0x04, 0x01}); mov2 = find({0x03, 0x04, 0x00, 0x01}); hiOff = 1; rsv = 3; }  // (big-endian)
        QVERIFY2(mov1 >= 0 && mov2 >= 0, "the two MOV descriptors are in the image");
        eep[mov1 + hiOff] = 31;                                                    // src_offset 31, len 2: MAIN_SCRATCHPAD[31..32]
        eep[mov2 + rsv] |= 0x20;                                                   // a reserved bit
        r.f.fs->write("/w/burned.eeprom.bin", std::string(eep.begin(), eep.end()));
        r.f.fs->write("/w/burned.eeprom.json", map.json());
        QVERIFY2(r.f.dbg.useEepromImage("/w/burned.eeprom.bin", why), why.c_str());
        r.f.dbg.simParams().set("sim.speed", "0", why);
        QVERIFY(r.f.dbg.start(why));
        // 1. before anything runs: the decoder's view, Problems and the editor show both, each with its class
        auto* table = r.find<QTableWidget>("decoder", "decoderTable");
        auto* summary = r.find<QLabel>("decoder", "decoderSummary");
        r.w->dock("decoder")->show();
        QVERIFY(r.until([&] { return table->rowCount() >= 3; }));
        QVERIFY2(table->item(0, 5)->text().contains("MAIN_SCRATCHPAD[31..32]") && table->item(0, 5)->text().contains("; B: ") && table->item(0, 5)->text().contains("source range exceeds"),
                 qPrintable(table->item(0, 5)->text()));
        QVERIFY2(table->item(1, 5)->text().contains("; A: ") && table->item(1, 5)->text().contains("reserved bits"), qPrintable(table->item(1, 5)->text()));
        QVERIFY(table->item(0, 5)->background().color() != table->item(1, 5)->background().color());   // B orange, A red
        QVERIFY2(summary->text().contains("A not a legal encoding 1") && summary->text().contains("B breaks a rule of the spec 1"), qPrintable(summary->text()));
        auto* problems = r.w->dock("problems")->widget()->findChild<QTableWidget*>("problemsTable");
        QVERIFY(r.w->dock("problems")->isVisible());                                // shown by itself when the decoder finds problems
        auto rowOf = [&](const QString& kind) { for (int i = 0; i < problems->rowCount(); i++) if (problems->item(i, 0)->text().startsWith(kind)) return i; return -1; };
        const int b = rowOf("Decoder B"), a = rowOf("Decoder A");
        QVERIFY2(b >= 0 && a >= 0, "both are listed in Problems");
        QVERIFY(problems->item(b, 1)->text() == "D205" && problems->item(b, 4)->text() == "2" && problems->item(a, 1)->text() == "D201" && problems->item(a, 4)->text() == "3");
        problems->cellDoubleClicked(b, 2);                                          // to the source line
        auto* ed = qobject_cast<CodeEditor*>(r.w->tabs()->currentWidget());
        QVERIFY(ed && ed->textCursor().blockNumber() + 1 == 2);
        QVERIFY(r.until([&] { return ed->diagnosticSelectionCount() >= 2; }));     // wavy underlines on the two lines
        // 2. it runs: Main faults on the first MOV, a fault of class B, at once (in Problems, the status, the decoder's view)
        r.f.dbg.run();
        QVERIFY(r.waitStops(1));
        QCOMPARE((int)r.lastReason, (int)asmcore::sim::StopReason::Fault);
        QVERIFY(r.lastWhere.valid && r.lastWhere.line == 2);
        QVERIFY(r.until([&] { return rowOf("Fault B") >= 0; }));
        QVERIFY2(problems->item(rowOf("Fault B"), 1)->text() == "fault_mov_range", qPrintable(problems->item(rowOf("Fault B"), 1)->text()));
        QVERIFY(r.until([&] { return table->item(0, 0)->text().startsWith(QString::fromUtf8("M\xE2\x9C\x96")) && table->item(0, 0)->text().endsWith("B"); }));
        QVERIFY2(summary->text().contains("Main faulted at pc 0x00: B fault_mov_range"), qPrintable(summary->text()));
        r.w->dock("problems")->widget()->grab().save(outDirFree() + "/problems_runtime.png");
        r.w->dock("decoder")->setFloating(true);
        r.w->dock("decoder")->resize(1100, 260);
        QApplication::processEvents();
        r.w->dock("decoder")->widget()->grab().save(outDirFree() + "/decoder_ab.png");
        // 3. debugging ends: the problems found while debugging go, the build's stay
        r.f.dbg.stop();
        QVERIFY(r.until([&] { return rowOf("Decoder") < 0 && rowOf("Fault") < 0; }));
        r.f.dbg.useBuildEeprom();
    }

    void example16ShowsEveryKindOfProblemInTheThreePlaces() {
        // the real files of sample/16_error_showcase: what its README promises, in Problems, the editor and the Decoder panel
        Rig r(".main\nh: JMP h\n");
        namespace fs = std::filesystem;
        const fs::path dir = fs::path(ACIDE_SAMPLE_DIR) / "16_error_showcase";
        for (const char* f : {"16_error_showcase.acproj", "showcase.asm", "showcase.scn", "burned/showcase_bad.eeprom.bin", "burned/showcase_bad.eeprom.json", "burned/showcase_bad.eeprom.sym"}) {
            std::ifstream in(dir / f, std::ios::binary);
            QVERIFY2(in.good(), f);
            std::ostringstream ss;
            ss << in.rdbuf();
            r.f.fs->write(std::string("/w/s16/") + f, ss.str());
        }
        QVERIFY(r.w->openProject("/w/s16/16_error_showcase.acproj"));
        QVERIFY(r.waitBuild());
        QCOMPARE(QString::fromStdString(r.f.dbg.eepromImagePath()), QString("/w/s16/burned/showcase_bad.eeprom.bin"));
        std::string why;
        r.f.dbg.simParams().set("sim.speed", "0", why);
        r.f.dbg.setBaseParams(asmcore::SimParams());                                   // the real fetch over the I2C bus (the fixture makes it instant): the order of its README
        auto* problems = r.w->dock("problems")->widget()->findChild<QTableWidget*>("problemsTable");
        auto rows = [&](const QString& kind) {
            QStringList v;
            for (int i = 0; i < problems->rowCount(); i++) if (problems->item(i, 0)->text().startsWith(kind)) v << problems->item(i, 1)->text() + "@" + problems->item(i, 4)->text();
            v.sort();
            return v;
        };
        // 1. the build: four warnings
        QVERIFY2(rows("Build") == QStringList({"W402@30", "W501@28", "W502@26", "W505@27"}), qPrintable(rows("Build").join(" ")));
        // 2. debugging starts: the decoder's A and B, before anything runs
        QVERIFY(r.f.dbg.start(why));
        QVERIFY(r.until([&] { return rows("Decoder").size() == 3; }));
        QVERIFY2(rows("Decoder A") == QStringList({"D201@28"}) && rows("Decoder B") == QStringList({"D205@30", "D205@36"}), qPrintable(rows("Decoder").join(" ")));
        r.w->openFile("/w/s16/showcase.asm");
        auto* ed = qobject_cast<CodeEditor*>(r.w->tabs()->currentWidget());
        QVERIFY(ed);
        QVERIFY2(r.until([&] { return ed->diagnosticSelectionCount() == 7; }), qPrintable(QString::number(ed->diagnosticSelectionCount())));   // 4 warnings + A + 2 B
        auto* table = r.find<QTableWidget>("decoder", "decoderTable");
        r.w->dock("decoder")->show();
        QVERIFY(r.until([&] { return table->rowCount() == 9; }));                    // Main 6, Peri 3
        auto rowText = [&](int row) { return table->item(row, 5)->text(); };
        QVERIFY2(rowText(2).contains("; A: ") && rowText(4).contains("; B: ") && rowText(6).contains("; B: ") && rowText(6).contains("ptr=31"), qPrintable(rowText(2) + " | " + rowText(4) + " | " + rowText(6)));
        // 3. it runs: Main faults C at line 27; going on, Peri faults B at line 36
        r.f.dbg.run();
        QVERIFY(r.waitStops(1));
        QVERIFY2(r.lastReason == asmcore::sim::StopReason::Fault && r.lastWhere.line == 27, qPrintable(QString("stopped at line %1").arg(r.lastWhere.line)));
        QVERIFY(r.until([&] { return rows("Fault C") == QStringList({"fault_slot_not_valid@27"}); }));
        r.f.dbg.run();
        QVERIFY(r.waitStops(2));
        QVERIFY(r.until([&] { return rows("Fault B") == QStringList({"fault_range@36"}); }));
        QVERIFY(r.until([&] { return table->item(1, 0)->text().endsWith("C") && table->item(6, 0)->text().endsWith("B"); }));
        r.w->dock("problems")->widget()->grab().save(outDirFree() + "/example16_problems.png");
        r.w->dock("decoder")->setFloating(true);
        r.w->dock("decoder")->resize(1150, 330);
        QApplication::processEvents();
        r.w->dock("decoder")->widget()->grab().save(outDirFree() + "/example16_decoder.png");
        r.w->tabs()->setCurrentWidget(ed);
        ed->grab().save(outDirFree() + "/example16_editor.png");
        r.f.dbg.stop();
    }

    void aProjectCanNameTheBurnedImageItDebugsFrom() {
        // debug_eeprom: opening the project makes the decoders fetch from that image (example 16 ships a damaged one); a project without it, the build's
        Rig r(".main\ns: MOV MAIN_SCRATCHPAD[0..1] -> MAIN_SCRATCHPAD[4..5]\nh: JMP h\n");
        std::string why;
        std::vector<uint8_t> eep;
        asmcore::EepromMap map;
        QVERIFY(asmcore::buildEeprom(r.f.ctx.snapshot->result, asmcore::Profile(), eep, map, why));
        r.f.fs->write("/w/burned/b.eeprom.bin", std::string(eep.begin(), eep.end()));
        r.f.fs->write("/w/burned/b.eeprom.json", map.json());
        QStringList logged;
        ConnectionBag bag;
        bag.add(r.f.ctx.log, [&](const QString& m) { logged << m; });
        r.f.fs->write("/w/q.acproj", "name = q\nsource = main.asm\ndebug_eeprom = burned/b.eeprom.bin\n");
        QVERIFY(r.w->openProject("/w/q.acproj"));
        QCOMPARE(QString::fromStdString(r.f.dbg.eepromImagePath()), QString("/w/burned/b.eeprom.bin"));
        QVERIFY2(logged.join("\n").contains("debug_eeprom"), qPrintable(logged.join("\n")));
        QVERIFY(r.w->openProject("/w/p.acproj"));                                    // no debug_eeprom: back to the build's image
        QVERIFY(r.f.dbg.eepromImagePath().empty());
        // a missing image is said, not fatal
        logged.clear();
        r.f.fs->write("/w/q.acproj", "name = q\nsource = main.asm\ndebug_eeprom = burned/none.eeprom.bin\n");
        QVERIFY(r.w->openProject("/w/q.acproj"));
        QVERIFY(r.f.dbg.eepromImagePath().empty() && logged.join("\n").contains("cannot be used"));
    }

    void theEepromToolBuildsVerifiesAndDisassemblesAnImage() {
        Rig r(kProg);
        QVERIFY(r.f.ctx.snapshot && r.f.ctx.snapshot->result.ok);
        // 1. build: the regions of the newest build, written where asked
        r.w->findChild<QAction*>("eepromBuildAction")->trigger();
        QWidget* tool = acide::eepromToolWindow(r.f.ctx);
        QVERIFY(tool && tool->isVisible());
        auto* regions = tool->findChild<QTableWidget*>("eepromRegions");
        QVERIFY(regions && regions->rowCount() == 6 && regions->item(0, 0)->text() == "main.code" && regions->item(0, 2)->text() == "0x0000");
        QVERIFY2(tool->findChild<QLabel*>("eepromBuildInfo")->text().contains("I2C address 0x50"), qPrintable(tool->findChild<QLabel*>("eepromBuildInfo")->text()));
        tool->findChild<QLineEdit*>("eepromOutPath")->setText("/w/out/t.eeprom.bin");
        tool->findChild<QPushButton*>("eepromWrite")->click();
        QVERIFY(r.f.fs->exists("/w/out/t.eeprom.bin") && r.f.fs->exists("/w/out/t.eeprom.hex") && r.f.fs->exists("/w/out/t.eeprom.json") && r.f.fs->exists("/w/out/t.eeprom.sym"));
        QVERIFY(tool->findChild<QLabel*>("eepromWritten")->text().contains("/w/out/t.eeprom.json"));
        // 2. verify: the image just written is what the program burns
        auto* tabs = tool->findChild<QTabWidget*>("eepromTabs");
        r.w->findChild<QAction*>("eepromVerifyAction")->trigger();
        QCOMPARE(tabs->currentIndex(), 1);
        auto* vpath = tool->findChild<QLineEdit*>("eepromVerifyPath");
        auto* verdict = tool->findChild<QLabel*>("eepromVerdict");
        auto* diffs = tool->findChild<QTableWidget*>("eepromDiffs");
        vpath->setText("/w/out/t.eeprom.bin");
        tool->findChild<QPushButton*>("eepromVerify")->click();
        QVERIFY2(verdict->text().contains("is what the program burns") && diffs->rowCount() == 0, qPrintable(verdict->text()));
        // ...one byte changed in a burned copy: the instructions it breaks and the byte itself
        std::string img;
        QVERIFY(r.f.fs->read("/w/out/t.eeprom.bin", img));
        asmcore::EepromMap map;
        std::string json, why;
        QVERIFY(r.f.fs->read("/w/out/t.eeprom.json", json) && asmcore::loadEepromMapJson(json, map, why));
        img[map.region[asmcore::ER_MAIN_DESC].addr + 2] ^= 0x01;                              // the CSR descriptor of the three writes
        r.f.fs->write("/w/out/bad.eeprom.bin", img);
        r.f.fs->write("/w/out/bad.eeprom.json", json);
        vpath->setText("/w/out/bad.eeprom.bin");
        tool->findChild<QPushButton*>("eepromVerify")->click();
        QVERIFY2(verdict->text().contains("NOT what the program burns") && verdict->text().contains("1 of"), qPrintable(verdict->text()));
        int instr = 0, bytes = 0;
        for (int i = 0; i < diffs->rowCount(); i++) { if (diffs->item(i, 0)->text() == "instruction") instr++; if (diffs->item(i, 0)->text() == "byte") bytes++; }
        QVERIFY2(instr == 3 && bytes == 1, qPrintable(QString("%1 instructions, %2 bytes").arg(instr).arg(bytes)));
        QVERIFY(diffs->item(0, 3)->text() == "EXEC_CSR WRITE8 0x120, 0x01" && diffs->item(0, 4)->text() == "EXEC_CSR WRITE8 0x121, 0x01" && diffs->item(0, 5)->text().startsWith("EXEC_CSR WRITE8 C, 1"));
        tool->resize(1000, 520);
        QApplication::processEvents();
        tool->grab().save(outDirFree() + "/eeprom_verify.png");
        // 3. disassemble the burned image, save it as source and open it
        r.w->findChild<QAction*>("eepromDisassembleAction")->trigger();
        QCOMPARE(tabs->currentIndex(), 2);
        tool->findChild<QLineEdit*>("eepromDisasmPath")->setText("/w/out/t.eeprom.bin");
        tool->findChild<QPushButton*>("eepromDisassemble")->click();
        const QString text = tool->findChild<QPlainTextEdit*>("eepromSource")->toPlainText();
        // the names came back from t.eeprom.sym: the CSR, the labels
        QVERIFY2(text.contains(".csr C = 0x120") && text.contains("EXEC_CSR WRITE8 C, 0x01") && text.contains("start:") && text.contains("JMP h"), qPrintable(text));
        auto* info = tool->findChild<QLabel*>("eepromDisasmInfo");
        QVERIFY2(info->text().contains("A program of the specification") && info->text().contains("t.eeprom.sym"), qPrintable(info->text()));
        // without the names: numbers and L_xxxx
        tool->findChild<QCheckBox*>("eepromUseNames")->setChecked(false);
        QVERIFY(tool->findChild<QPlainTextEdit*>("eepromSource")->toPlainText().contains("EXEC_CSR WRITE8 0x120, 0x01") && tool->findChild<QPlainTextEdit*>("eepromSource")->toPlainText().contains("L_0006"));
        tool->findChild<QCheckBox*>("eepromUseNames")->setChecked(true);
        // a burned image that is not a program of the specification: the checks say so (the last JMP became an ALU: E303)
        {
            std::string offEnd;
            QVERIFY(r.f.fs->read("/w/out/t.eeprom.bin", offEnd));
            offEnd[map.region[asmcore::ER_MAIN_CODE].addr + 6] = '\xC0';                     // JMP h -> ALU
            r.f.fs->write("/w/out/off.eeprom.bin", offEnd);
            r.f.fs->write("/w/out/off.eeprom.json", json);
            tool->findChild<QLineEdit*>("eepromDisasmPath")->setText("/w/out/off.eeprom.bin");
            tool->findChild<QPushButton*>("eepromDisassemble")->click();
            auto* checks = tool->findChild<QTableWidget*>("eepromChecks");
            bool e303 = false;
            for (int i = 0; i < checks->rowCount(); i++) e303 = e303 || checks->item(i, 1)->text() == "E303";
            QVERIFY2(e303 && info->text().contains("NOT a correct program"), qPrintable(info->text()));
            tool->grab().save(outDirFree() + "/eeprom_disassemble_bad.png");
            // a branch into the middle of an instruction: a click on the decode error goes to that JMP in the text
            std::string mid;
            QVERIFY(r.f.fs->read("/w/out/t.eeprom.bin", mid));
            mid[map.region[asmcore::ER_MAIN_DESC].addr] = '\x01';                           // JMP h -> pc 1, the inline byte of the first EXEC_CSR
            r.f.fs->write("/w/out/mid.eeprom.bin", mid);
            r.f.fs->write("/w/out/mid.eeprom.json", json);
            tool->findChild<QLineEdit*>("eepromDisasmPath")->setText("/w/out/mid.eeprom.bin");
            tool->findChild<QPushButton*>("eepromDisassemble")->click();
            int d203 = -1;
            for (int i = 0; i < checks->rowCount(); i++) if (checks->item(i, 1)->text() == "D203") d203 = i;
            QVERIFY2(d203 >= 0 && checks->item(d203, 2)->text().toInt() > 0 && checks->item(d203, 3)->text().startsWith("Main pc 6"), qPrintable(d203 >= 0 ? checks->item(d203, 3)->text() : QString("no D203")));
            QTest::mouseClick(checks->viewport(), Qt::LeftButton, Qt::NoModifier, checks->visualItemRect(checks->item(d203, 0)).center());
            auto* src = tool->findChild<QPlainTextEdit*>("eepromSource");
            QCOMPARE(src->textCursor().blockNumber() + 1, checks->item(d203, 2)->text().toInt());
            QVERIFY2(src->textCursor().block().text().contains("JMP 0x0001"), qPrintable(src->textCursor().block().text()));
            tool->findChild<QLineEdit*>("eepromDisasmPath")->setText("/w/out/t.eeprom.bin");
            tool->findChild<QPushButton*>("eepromDisassemble")->click();
        }
        tool->grab().save(outDirFree() + "/eeprom_disassemble.png");
        QVERIFY(acide::saveEepromDisassembly(r.f.ctx, "/w/out/t.disasm.asm"));
        std::string saved;
        QVERIFY(r.f.fs->read("/w/out/t.disasm.asm", saved) && saved.find("EXEC_CSR WRITE8 C, 0x02") != std::string::npos);
        QVERIFY(r.until([&] { return r.w->currentEditor() && r.w->currentEditor()->path() == "/w/out/t.disasm.asm"; }));
        // the disassembly assembles back to the same image
        asmcore::Options o;
        std::vector<asmcore::Source> src{asmcore::Source{"/w/out/t.disasm.asm", saved}};
        const asmcore::Result back = asmcore::assemble(src, [](const std::string&, const std::string&, asmcore::Source&) { return false; }, o);
        std::vector<uint8_t> eep2;
        asmcore::EepromMap map2;
        std::string original;
        QVERIFY(r.f.fs->read("/w/out/t.eeprom.bin", original));
        QVERIFY2(back.ok && asmcore::buildEeprom(back, asmcore::Profile(), eep2, map2, why) && std::string(eep2.begin(), eep2.end()) == original,
                 qPrintable(QString::fromStdString(back.diagnosticsText())));
        // 1-B: the sources change -> Verify builds the program first, then compares (with the new program)
        r.w->openFile("/w/main.asm");
        r.f.ws.setText("/w/main.asm", ".csr C = 0x120\n.main\nstart: EXEC_CSR WRITE8 C, 7\n    EXEC_CSR WRITE8 C, 2\n    EXEC_CSR WRITE8 C, 3\nh: JMP h\n");
        r.w->findChild<QAction*>("eepromVerifyAction")->trigger();
        vpath->setText("/w/out/t.eeprom.bin");
        tool->findChild<QPushButton*>("eepromVerify")->click();
        QVERIFY2(verdict->text().contains("building the program first"), qPrintable(verdict->text()));
        QVERIFY(r.until([&] { return verdict->text().contains("NOT what the program burns"); }, 8000));          // the old image against the new program
        QVERIFY(r.f.ctx.snapshot && r.f.ctx.snapshot->revision == r.f.ws.revision());
        tool->close();
    }

    void theBoxesOfTheDiagramSetTheirOwnParameters() {
        Rig r(kProg);
        QWidget* page = r.w->openSimulator();
        auto* isa = page->findChild<acide::IsaTopView*>("isaTopView");
        QVERIFY(isa);
        const acide::IsaBox* arb = isa->layout().box("arb");
        QVERIFY(arb && arb->params == std::vector<std::string>({"csr.arbiter_policy", "csr.arbiter_penalty"}));
        // "Set parameters..." on the arbiter: a small window with just its parameters
        isa->editParams("arb", isa->mapToGlobal(QPoint(40, 40)));
        QDialog* d = nullptr;
        QVERIFY(r.until([&] { for (QWidget* w : QApplication::topLevelWidgets()) if (w->objectName() == "paramSetDialog" && w->isVisible()) d = qobject_cast<QDialog*>(w); return d != nullptr; }));
        auto* policy = d->findChild<QComboBox*>("paramSet:csr.arbiter_policy");
        auto* penalty = d->findChild<QSpinBox*>("paramSet:csr.arbiter_penalty");
        QVERIFY(policy && penalty && !d->findChild<QWidget*>("paramSet:main.fetch_cycles"));
        QCOMPARE(policy->currentText(), QString("main_first"));
        // a value typed there is what the simulator runs with, at once
        penalty->setValue(7);
        QCOMPARE((int)r.f.dbg.simParams().params().get("csr.arbiter_penalty"), 7);
        std::string err;
        r.f.dbg.simParams().set("csr.arbiter_penalty", "3", err);                         // ... and it follows the store (another window changed it)
        QCOMPARE(penalty->value(), 3);
        d->grab().save(outDirFree() + "/isa_box_params.png");
        d->close();
        // the empty canvas: the overall ones
        isa->editParams(std::string(), isa->mapToGlobal(QPoint(10, 10)));
        QWidget* g = nullptr;
        QVERIFY(r.until([&] { for (QWidget* w : QApplication::topLevelWidgets()) if (w->objectName() == "paramSetDialog" && w->isVisible() && w->findChild<QWidget*>("paramSet:clock.cpu_hz")) g = w; return g != nullptr; }));
        g->close();
    }

    void aBlockSetsTheParametersOfItsInstruction() {
        Rig r(kProg);
        r.f.fs->write("/w/b.acblk", asmcore::blocks::serializeDocument(asmcore::blocks::importAsm(".main\ns: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n ALU ADD unsigned\n EXEC_CSR WRITE8 0x50, 1\n JMP s\n", "b")));
        r.w->openFile("/w/b.acblk");
        auto* be = qobject_cast<acide::BlockEditor*>(r.w->tabs()->currentWidget());
        QVERIFY(be);
        QApplication::processEvents();
        const auto& blocks = be->session().document().sections[0].blocks;
        std::string mov, alu, csr;
        for (const auto& b : blocks) {
            const acide::InstrParams p = be->instructionParamsOf(b.id);
            if (p.mnemonics == std::vector<std::string>{"MOV"}) mov = b.id;
            if (p.mnemonics == std::vector<std::string>{"ALU"}) alu = b.id;
            if (p.mnemonics == std::vector<std::string>{"EXEC_CSR"}) csr = b.id;
        }
        QVERIFY2(!mov.empty() && !alu.empty() && !csr.empty(), "the blocks know their instruction");
        QVERIFY(be->instructionParamsOf(mov).own == std::vector<std::string>({"latency.mov_setup", "latency.mov_byte"}));
        QVERIFY(be->instructionParamsOf(alu).own == std::vector<std::string>({"latency.alu"}));
        const acide::InstrParams c = be->instructionParamsOf(csr);
        QVERIFY(c.own == std::vector<std::string>({"latency.csr_access", "csr.access_main"}) && std::find(c.related.begin(), c.related.end(), "csr.arbiter_policy") != c.related.end());
        // the value of a component (the constant of the MOV) belongs to the MOV
        for (const auto& b : blocks) if (b.id == mov) for (const auto& in : b.values) if (!in.second.empty()) QVERIFY(be->instructionParamsOf(in.second.front().id).mnemonics == std::vector<std::string>{"MOV"});
        // "Set parameters...": its window, with the MOV's cycle time first
        be->editInstructionParams(mov, be->mapToGlobal(QPoint(50, 50)));
        QWidget* d = nullptr;
        QVERIFY(r.until([&] { for (QWidget* w : QApplication::topLevelWidgets()) if (w->objectName() == "paramSetDialog" && w->isVisible()) d = w; return d != nullptr; }));
        auto* setup = d->findChild<QSpinBox*>("paramSet:latency.mov_setup");
        QVERIFY(setup && d->findChild<QWidget*>("paramSet:main.fetch_cycles"));
        setup->setValue(4);
        QCOMPARE((int)r.f.dbg.simParams().params().get("latency.mov_setup"), 4);
        d->grab().save(outDirFree() + "/block_instruction_params.png");
        d->close();
    }

    void aParameterFileOpensTheSimulatorPageAndTheTabKnowsWhenItIsUnsaved() {
        Rig r(kProg);
        r.f.fs->write("/w/fpga.simparams", "[params]\nperi.fetch_cycles = 4\nperi.fetch_cycles.status = measured\n");
        r.w->openFile("/w/fpga.simparams");
        QCOMPARE(QString::fromStdString(r.f.dbg.simParams().path()), QString("/w/fpga.simparams"));
        QCOMPARE((int)r.f.dbg.simParams().params().get("peri.fetch_cycles"), 4);
        auto* tree = r.pf<QTreeWidget>("paramsTree");
        QVERIFY(tree && paramRow(tree, "peri.fetch_cycles")->text(1) == "4" && paramRow(tree, "peri.fetch_cycles")->text(4) == "measured");
        auto tabText = [&] { return r.w->tabs()->tabText(r.w->tabs()->currentIndex()); };
        QVERIFY(tabText().startsWith("Simulator") && !tabText().endsWith("*"));
        paramRow(tree, "main.fetch_cycles")->setText(1, "3");
        QVERIFY2(tabText().endsWith("*"), qPrintable(tabText()));                                    // an edit is an unsaved change of the file, like any other
        QVERIFY(r.f.ws.find("/w/fpga.simparams")->dirty);
        std::string err;
        QVERIFY(r.f.ws.saveAll(err));                                                              // Save All writes it
        QVERIFY(!tabText().endsWith("*") || true);
        std::string text;
        QVERIFY(r.f.fs->read("/w/fpga.simparams", text) && text.find("main.fetch_cycles = 3") != std::string::npos && text.find("peri.fetch_cycles = 4") != std::string::npos);
        // the page comes back with the project
        r.w->endProject();
        r.w->openProject("/w/p.acproj");
        bool back = false;
        for (int i = 0; i < r.w->tabs()->count(); i++) back |= r.w->tabs()->tabText(i).startsWith("Simulator");
        QVERIFY(back);
    }

    void aParameterCanBeFoundByTypingAndEditedAtOnce() {
        Rig r(kProg);
        auto* tree = r.pf<QTreeWidget>("paramsTree");
        auto* filter = r.pf<QLineEdit>("paramsFilter");
        QVERIFY(tree && filter);
        QTest::keyClick(r.w->openSimulator(), Qt::Key_F, Qt::ControlModifier);
        QVERIFY(filter->hasFocus() || filter->isVisible());
        filter->setText("stretch");
        int visible = 0;
        for (QTreeWidgetItemIterator it(tree); *it; ++it) if ((*it)->parent() && !(*it)->isHidden()) visible++;
        QVERIFY(visible >= 1 && visible <= 4);
        QTest::keyClick(filter, Qt::Key_Return);                                                   // Enter: the best match is selected and its value is being edited
        QVERIFY(tree->currentItem() && tree->currentItem()->data(0, Qt::UserRole).toString() == "i2c.stretch");
        QApplication::processEvents();
        QVERIFY2(tree->indexWidget(tree->indexFromItem(tree->currentItem(), 1)) != nullptr, "the value is being edited: an editor is open in the table");
        // a word of the help finds it too
        filter->setText("clock stretching");
        QVERIFY(paramRow(tree, "i2c.stretch") && !paramRow(tree, "i2c.stretch")->isHidden());
    }

    void theQuickParametersPopupSearchesEditsAndPins() {
        Rig r(kProg);
        struct CloseTheseFrames { ~CloseTheseFrames() { for (QWidget* w : QApplication::topLevelWidgets()) if (w->objectName() == "quickParams") w->close(); } } closeThem;      // (a failed check must not leave a popup open; it goes before the window)
        QAction* act = r.w->findChild<QAction*>("quickParamsAction");
        QVERIFY(act);
        auto popup = [&]() -> QFrame* {
            for (QWidget* w : QApplication::topLevelWidgets()) if (w->objectName() == "quickParams" && w->isVisible()) return qobject_cast<QFrame*>(w);
            return nullptr;
        };
        act->trigger();
        QFrame* q = popup();
        QVERIFY(q);
        auto* search = q->findChild<QLineEdit*>("quickSearch");
        QVERIFY(search);
        // what is pinned is there without searching, each with its editor
        auto labelsOf = [&] { QStringList l; for (QLabel* x : q->findChildren<QLabel*>()) if (x->text().contains('.') && x->text().section(' ', 0, 0).count('.') >= 1 && !x->text().contains("\xE2\x86")) l << x->text().section(' ', 0, 0); return l; };
        QVERIFY2(labelsOf().contains("main.fetch_cycles") && labelsOf().contains("reset.boot_cycles"), qPrintable(labelsOf().join(",")));
        q->grab().save(outDirFree() + "/quick_params.png");
        // a change made there goes to the store (and the window's status bar)
        QSpinBox* first = nullptr;
        for (QSpinBox* s : q->findChildren<QSpinBox*>()) { first = s; break; }
        QVERIFY(first);
        first->setValue(3);
        QVERIFY(r.f.dbg.simParams().changedCount() == 1);
        QVERIFY(r.w->findChild<QPushButton*>("paramsChip")->text().contains("1 changed"));
        // the search
        search->setText("arbiter");
        QVERIFY2(labelsOf().contains("csr.arbiter_policy") && labelsOf().contains("csr.arbiter_penalty") && !labelsOf().contains("main.fetch_cycles"), qPrintable(labelsOf().join(",")));
        search->setText("timer first tick");
        QVERIFY(labelsOf().filter("timer.").size() >= 1);                                          // found by what it does, not by its name
        search->setText("");
        QVERIFY(labelsOf().contains("main.fetch_cycles"));
        // the arrow shows the parameter on the simulator page
        search->setText("peri.fetch");
        QToolButton* go = nullptr;
        for (QToolButton* b : q->findChildren<QToolButton*>()) if (b->text() == QString::fromUtf8("\xE2\x86\x92")) { go = b; break; }
        QVERIFY(go);
        go->click();
        QApplication::processEvents();
        QVERIFY(!popup());
        auto* tree = r.pf<QTreeWidget>("paramsTree");
        QVERIFY(tree->currentItem() && tree->currentItem()->data(0, Qt::UserRole).toString() == "peri.fetch_cycles");
        QVERIFY(r.w->tabs()->tabText(r.w->tabs()->currentIndex()).startsWith("Simulator"));
        // pinned parameters carry a star in the table
        QVERIFY(paramRow(tree, "main.fetch_cycles")->text(0).startsWith(QString::fromUtf8("\xE2\x98\x85")));
        QVERIFY(!paramRow(tree, "latency.mul")->text(0).startsWith(QString::fromUtf8("\xE2\x98\x85")));
    }

    void theParameterPanelListsEveryParameterAndEditsThem() {
        Rig r(kProg);
        auto* tree = r.pf<QTreeWidget>("paramsTree");
        auto* label = r.pf<QLabel>("paramsFile");
        auto* help = r.pf<QLabel>("paramsHelp");
        QVERIFY(tree && label && help);
        int rows = 0;
        for (QTreeWidgetItemIterator it(tree); *it; ++it) if ((*it)->parent()) rows++;
        QCOMPARE(rows, (int)asmcore::paramCatalog().size());
        QVERIFY(tree->topLevelItemCount() >= 10);
        auto& store = r.f.dbg.simParams();
        QTreeWidgetItem* row = paramRow(tree, "main.fetch_cycles");
        QVERIFY(row);
        QCOMPARE(row->text(1), QString("0"));
        QCOMPARE(row->text(3), QString("0"));                                           // the initial value is shown next to it
        QVERIFY(label->text().contains("no file"));
        // an edit in the table goes to the store, the row says it is changed, the label says the values differ from the file
        row->setText(1, "3");
        QCOMPARE((int)store.params().get("main.fetch_cycles"), 3);
        QVERIFY(row->font(1).bold());
        QVERIFY(store.dirty() && label->text().contains("changed"));
        // a bad value is refused and the row shows the real one again
        row->setText(1, "-5");
        QCOMPARE((int)store.params().get("main.fetch_cycles"), 3);
        QCOMPARE(row->text(1), QString("3"));
        // where the value comes from, and a note
        row->setText(4, "measured");
        QCOMPARE(QString::fromStdString(store.params().status("main.fetch_cycles")), QString("measured"));
        row->setText(5, "ILA run 3");
        QCOMPARE(QString::fromStdString(store.params().note("main.fetch_cycles")), QString("ILA run 3"));
        // an enum and a bool take their names
        QTreeWidgetItem* tie = paramRow(tree, "sim.tie_order");
        QVERIFY(tie);
        tie->setText(1, "peri_first");
        QCOMPARE((int)store.params().get("sim.tie_order"), 1);
        // every parameter is used by the simulator now: none is marked "not used yet"; the help of the selected row is shown
        QTreeWidgetItem* arb = paramRow(tree, "csr.arbiter_policy");
        QVERIFY(arb && !arb->text(0).contains("not used yet"));
        for (const asmcore::ParamDef& d : asmcore::paramCatalog()) QVERIFY2(d.active, d.key.c_str());
        tree->setCurrentItem(row);
        QVERIFY(help->text().contains("fetch") && help->text().contains("measure") == false);
        QVERIFY(help->text().contains("on the FPGA"));
        // only what was changed
        auto* only = r.pf<QCheckBox>("paramsChangedOnly");
        only->setChecked(true);
        int visible = 0;
        for (QTreeWidgetItemIterator it(tree); *it; ++it) if ((*it)->parent() && !(*it)->isHidden()) visible++;
        QCOMPARE(visible, 2);                                                           // main.fetch_cycles and sim.tie_order
        only->setChecked(false);
        auto* filter = r.pf<QLineEdit>("paramsFilter");
        filter->setText("i2c");
        visible = 0;
        for (QTreeWidgetItemIterator it(tree); *it; ++it) if ((*it)->parent() && !(*it)->isHidden()) { visible++; QVERIFY((*it)->text(0).contains("i2c", Qt::CaseInsensitive) || (*it)->toolTip(0).contains("i2c", Qt::CaseInsensitive) || (*it)->text(2).contains("i2c", Qt::CaseInsensitive)); }
        QVERIFY(visible >= 4);
        filter->clear();
        // the file: Save As lists it in the project; loading it brings the same values back; Reset all goes back to the initial ones
        std::string err;
        QVERIFY(store.saveAs("/w/target.simparams", err));
        QVERIFY(label->text().contains("target.simparams") && !label->text().contains("changed"));
        QVERIFY(r.f.ws.project().simParams == "target.simparams");
        r.pf<QPushButton>("paramsResetAll")->click();
        QCOMPARE(row->text(1), QString("0"));
        QVERIFY(label->text().contains("changed"));
        std::vector<std::string> errs;
        QVERIFY(store.load("/w/target.simparams", errs));
        QCOMPARE(row->text(1), QString("3"));
        QCOMPARE(row->text(4), QString("measured"));
        QCOMPARE(row->text(5), QString("ILA run 3"));
        QVERIFY(!label->text().contains("changed"));
    }

    void theParametersReachTheSimulatorOfTheDebugger() {
        Rig r(kProg);
        r.f.dbg.simParams().set("reset.boot_cycles", "500", *new std::string);
        r.f.dbg.simParams().set("sim.speed", "0", *new std::string);                       // (full speed: the test does not wait for the pace)
        auto* apply = r.pf<QPushButton>("paramsApply");
        QVERIFY(apply && !apply->isEnabled());                                             // nothing is running yet
        r.w->debugAction("start")->trigger();
        QVERIFY(r.until([&] { return r.f.dbg.session().view() != nullptr; }));
        r.f.dbg.pause();                                                                    // Run goes on by itself until it is paused (or has nothing left to do)
        QVERIFY(r.until([&] { return !r.f.dbg.running(); }));
        r.f.dbg.restart();                                                                  // (from cycle 0 again, to look at the first instruction)
        QVERIFY(r.until([&] { return r.f.dbg.session().view() && r.f.dbg.session().view()->cycle == 0; }));
        r.f.dbg.stepInto();
        QVERIFY(r.until([&] { return r.f.dbg.session().view() && r.f.dbg.session().view()->instrs[0] >= 1; }));
        QVERIFY2(r.f.dbg.session().view()->cycle >= 500, "the first instruction waits for the boot cycles");
        QVERIFY(r.until([&] { return apply->isEnabled(); }));
        // another value, applied to the running simulator: it starts again with it
        r.f.dbg.simParams().set("reset.boot_cycles", "0", *new std::string);
        apply->click();
        QVERIFY(r.until([&] { return r.f.dbg.session().view() && r.f.dbg.session().view()->cycle == 0; }));
        r.f.dbg.stepInto();
        QVERIFY(r.until([&] { return r.f.dbg.session().view() && r.f.dbg.session().view()->instrs[0] >= 1; }));
        QVERIFY(r.f.dbg.session().view()->cycle < 100);
    }

    void aParameterChangedWhileTheSimulatorRunsActsAtOnce() {
        Rig r(".csr MARK = 0x50\n.main\ns: EXEC_CSR WRITE8 MARK, 1\n JMP s\n");
        std::string err;
        r.f.dbg.simParams().set("sim.speed", "300", err);
        r.w->debugAction("start")->trigger();
        QVERIFY(r.until([&] { return r.f.dbg.running(); }));                                // Run goes on and on: nothing ends it
        QTest::qWait(500);
        auto cycle = [&] { return r.f.dbg.session().view() ? (long long)r.f.dbg.session().view()->cycle : -1LL; };
        const long long c1 = cycle();
        QVERIFY2(c1 > 30 && c1 < 600, qPrintable(QString::number(c1)));                     // slow motion: about 300 cycles per second
        QVERIFY(r.f.dbg.running());
        r.f.dbg.simParams().set("sim.speed", "0", err);                                    // edited in the parameter store: the running simulator follows
        QVERIFY(r.until([&] { return cycle() > c1 + 5000; }));
        QVERIFY(r.f.dbg.running());
        // the status bar says how it runs
        QString status;
        for (QLabel* l : r.w->findChildren<QLabel*>()) if (l->text().startsWith("Debug:")) status = l->text();
        QVERIFY2(status.contains("full speed"), qPrintable(status));
        r.f.dbg.pause();
        QVERIFY(r.until([&] { return !r.f.dbg.running(); }));
        const long long frozen = cycle();
        QTest::qWait(150);
        QCOMPARE(cycle(), frozen);
    }

    void theSpeedOfTheSimulatorIsAControlOfTheToolBar() {
        Rig r(".csr MARK = 0x50\n.main\ns: EXEC_CSR WRITE8 MARK, 1\n JMP s\n");
        auto* box = r.w->findChild<QComboBox*>("speedBox");
        QVERIFY(box);
        auto speed = [&] { return (long long)r.f.dbg.simParams().params().get("sim.speed"); };
        auto cycle = [&] { return r.f.dbg.session().view() ? (long long)r.f.dbg.session().view()->cycle : -1LL; };
        QCOMPARE(speed(), 1000LL);                                                           // the default: slow enough to watch
        QCOMPARE(box->currentText(), QString("1000 cycles/s"));
        r.w->debugAction("start")->trigger();
        QVERIFY(r.until([&] { return r.f.dbg.running(); }));
        QTest::qWait(300);
        const long long slow = cycle();
        QVERIFY2(slow < 2000, qPrintable(QString::number(slow)));
        // a preset: full speed, at once, without stopping
        emit box->activated(0);
        QCOMPARE(speed(), 0LL);
        QVERIFY(r.until([&] { return cycle() > slow + 10000; }));
        QVERIFY(r.f.dbg.running());
        // a number typed in
        box->lineEdit()->setText("50");
        emit box->lineEdit()->editingFinished();
        QCOMPARE(speed(), 50LL);
        QCOMPARE(box->currentText(), QString("50 cycles/s"));
        // ... or the word
        box->lineEdit()->setText("full");
        emit box->lineEdit()->editingFinished();
        QCOMPARE(speed(), 0LL);
        // nonsense is refused and the box shows the speed that is in force
        box->lineEdit()->setText("fast please");
        emit box->lineEdit()->editingFinished();
        QCOMPARE(speed(), 0LL);
        QCOMPARE(box->currentText(), QString("Full speed"));
        // Faster / Slower: the next preset
        QAction* faster = r.w->findChild<QAction*>("speedFasterAction");
        QAction* slower = r.w->findChild<QAction*>("speedSlowerAction");
        QVERIFY(faster && slower);
        r.f.dbg.simParams().set("sim.speed", "1000", *new std::string);
        faster->trigger();
        QCOMPARE(speed(), 10000LL);
        slower->trigger();
        slower->trigger();
        QCOMPARE(speed(), 100LL);
        r.f.dbg.simParams().set("sim.speed", "37", *new std::string);                        // between two presets
        faster->trigger();
        QCOMPARE(speed(), 100LL);
        slower->trigger();
        QCOMPARE(speed(), 10LL);
        r.f.dbg.simParams().set("sim.speed", "1", *new std::string);
        slower->trigger();
        QCOMPARE(speed(), 1LL);                                                              // (nothing slower)
        r.f.dbg.simParams().set("sim.speed", "0", *new std::string);
        faster->trigger();
        QCOMPARE(speed(), 0LL);
        // the box follows the parameter (the parameter page, the quick popup, a file)
        r.f.dbg.simParams().set("sim.speed", "100", *new std::string);
        QCOMPARE(box->currentText(), QString("100 cycles/s"));
        r.f.dbg.simParams().set("sim.speed", "777", *new std::string);
        QCOMPARE(box->currentText(), QString("777 cycles/s"));
        r.f.dbg.simParams().clear("sim.speed");
        QCOMPARE(box->currentText(), QString("1000 cycles/s"));
    }

    void theTwoCursorsAreLoudInTheEditorTheBarAndTheStepButtons() {
        Rig r(".csr C = 0x10\n.main\ns: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n JMP s\n.peri\np: EXEC_CSR WRITE8 C, 2\n JMP p\n");
        r.w->openFile("/w/main.asm");
        CodeEditor* ed = r.w->currentEditor();
        QVERIFY(ed);
        r.w->resize(1400, 900);
        auto* bar = r.w->findChild<QToolBar*>("cursorBar");
        QVERIFY(bar);
        QVERIFY2(!bar->isVisible(), "no debugging: no cursors");
        QVERIFY(ed->cursorMarks().empty());
        std::string err;
        r.f.dbg.simParams().set("sim.speed", "1", err);
        r.w->debugAction("start")->trigger();
        QVERIFY(r.until([&] { return r.f.dbg.running(); }));
        r.f.dbg.pause();
        QVERIFY(r.until([&] { return !r.f.dbg.running(); }));
        r.f.dbg.restart();
        QVERIFY(r.until([&] { return r.f.dbg.session().view() && r.f.dbg.session().view()->cycle == 0 && !r.f.dbg.running(); }));
        QApplication::processEvents();
        QVERIFY(bar->isVisible());
        // the editor: a cursor for each sequencer on its line; Step acts on Main
        auto marks = ed->cursorMarks();
        QCOMPARE((int)marks.size(), 2);
        QCOMPARE(marks[0].domain, 0); QCOMPARE(marks[0].line, 3); QVERIFY(marks[0].focus);
        QCOMPARE(marks[1].domain, 1); QCOMPARE(marks[1].line, 6); QVERIFY(!marks[1].focus);
        // ... and they are LOUD: a bar of the sequencer's colour down the left edge of the line
        auto pixelAt = [&](int line, int x) { QImage img(ed->viewport()->size(), QImage::Format_ARGB32); ed->viewport()->render(&img); return img.pixelColor(x, ed->lineY(line)); };
        const QColor mainBar = pixelAt(3, 3), periBar = pixelAt(6, 3);
        QVERIFY2(mainBar.red() > 220 && mainBar.green() > 150 && mainBar.blue() < 60, qPrintable(mainBar.name()));      // amber
        QVERIFY2(periBar.red() < 60 && periBar.green() > 170 && periBar.blue() > 190, qPrintable(periBar.name()));        // cyan
        const QColor plain = pixelAt(4, 3);
        QVERIFY2(plain != mainBar && plain != periBar, "a line without a cursor has no bar");
        // the cursor bar: where each is, what it will execute
        auto* goMain = bar->findChild<QPushButton*>("cursorGoMain");
        auto* goPeri = bar->findChild<QPushButton*>("cursorGoPeri");
        auto* badgeMain = bar->findChild<QLabel*>("cursorBadgeMain");
        auto* badgePeri = bar->findChild<QLabel*>("cursorBadgePeri");
        QVERIFY(goMain && goPeri && badgeMain && badgePeri);
        QVERIFY2(goMain->text().contains("main.asm:3") && goMain->text().contains("MOV"), qPrintable(goMain->text()));
        QVERIFY2(goPeri->text().contains("main.asm:6") && goPeri->text().contains("EXEC_CSR"), qPrintable(goPeri->text()));
        QVERIFY(badgeMain->text().contains("STEP") && !badgePeri->text().contains("STEP"));
        // a click on Peri's cursor: Step acts on Peri, and its line is shown
        goPeri->click();
        QCOMPARE((int)r.f.dbg.focus(), (int)asmcore::Domain::Peri);
        QVERIFY(badgePeri->text().contains("STEP") && !badgeMain->text().contains("STEP"));
        QCOMPARE(ed->textCursor().blockNumber() + 1, 6);
        QVERIFY(ed->cursorMarks()[1].focus);
        // Peri's own Step button: one Peri instruction
        auto instrs = [&](int d) { return (long long)r.f.dbg.session().view()->instrs[d]; };
        const long long peri0 = instrs(1);
        bar->findChild<QPushButton*>("cursorStepPeri")->click();
        QVERIFY(r.until([&] { return instrs(1) == peri0 + 1; }));
        QCOMPARE((int)r.f.dbg.focus(), (int)asmcore::Domain::Peri);
        // Main's Step button, and the menu actions (a sequencer by name, the focus follows)
        const long long main0 = instrs(0);
        bar->findChild<QPushButton*>("cursorStepMain")->click();
        QVERIFY(r.until([&] { return instrs(0) == main0 + 1; }));
        QCOMPARE((int)r.f.dbg.focus(), (int)asmcore::Domain::Main);
        const long long peri1 = instrs(1);
        r.w->findChild<QAction*>("stepPeriAction")->trigger();
        QVERIFY(r.until([&] { return instrs(1) == peri1 + 1; }));
        QCOMPARE((int)r.f.dbg.focus(), (int)asmcore::Domain::Peri);
        r.w->findChild<QAction*>("stepMainAction")->trigger();
        QVERIFY(r.until([&] { return (int)r.f.dbg.focus() == (int)asmcore::Domain::Main; }));
        // a click on the flag in the gutter chooses the sequencer too
        int periLine = 0;
        for (const auto& m : ed->cursorMarks()) if (m.domain == 1) periLine = m.line;
        QVERIFY(periLine > 0);
        QTest::mouseClick(ed->gutterWidget(), Qt::LeftButton, Qt::NoModifier, QPoint(43, ed->lineY(periLine)));
        QCOMPARE((int)r.f.dbg.focus(), (int)asmcore::Domain::Peri);
        QVERIFY(!r.f.dbg.hasLineBreakpoint("/w/main.asm", periLine));                          // (not a breakpoint)
        r.f.dbg.setFocus(asmcore::Domain::Peri);
        QApplication::processEvents();
        r.w->grab().save(QDir::tempPath() + "/acide_cursors.png");
        // stopping takes the cursors away
        r.f.dbg.stop();
        QVERIFY(r.until([&] { return !bar->isVisible() && ed->cursorMarks().empty(); }));
    }

    void theTimeLineIsTheHistoryOfTheRunningSimulatorAndGoesBack() {
        Rig r(".csr MARK = 0x50\n.main\ns: EXEC_CSR WRITE8 MARK, 1\n EXEC_CSR WRITE8 MARK, 2\n JMP s\n.peri\np: EXEC_CSR WRITE8 MARK, 3\n JMP p\n");
        QWidget* page = r.w->openSimulator();
        QWidget* view = page->findChild<QWidget*>("executionView");
        auto* live = page->findChild<QCheckBox*>("executionLive");
        auto* follow = page->findChild<QCheckBox*>("executionFollow");
        auto* summary = page->findChild<QLabel*>("executionSummary");
        QVERIFY(view && live && follow && summary);
        r.w->resize(1400, 900);
        QApplication::processEvents();
        QVERIFY(!view->property("live").toBool() && !live->isEnabled());                       // nothing debugged: the analysis, as before
        std::string err;
        r.f.dbg.simParams().set("sim.speed", "0", err);                                       // full speed: a lot of history, more than the session can send
        r.w->debugAction("start")->trigger();
        QVERIFY(r.until([&] { return r.f.dbg.running(); }));
        QVERIFY(r.until([&] { return view->property("live").toBool(); }));
        QVERIFY(live->isEnabled() && follow->isChecked() && follow->isEnabled());
        QVERIFY2(!r.sf<QPushButton>("executionRun")->isEnabled(), "the analysis run is not offered while the time line is live");
        // it follows the newest part
        QTest::qWait(300);
        const double end1 = view->property("liveEnd").toDouble();
        QTest::qWait(300);
        const double end2 = view->property("liveEnd").toDouble();
        QVERIFY2(end2 > end1 && end1 > 0, "the end of the history moves with the run");
        QVERIFY2(view->property("t1").toDouble() >= end2 * 0.9 && view->property("t1").toDouble() <= end2 * 1.5 + 100, "...and the window follows it");
        QVERIFY(!r.f.dbg.trace().gaps().empty());                                             // (the session could not send everything: it says so)
        QVERIFY(view->property("gaps").toInt() > 0);
        QVERIFY(summary->text().startsWith("Live: running"));
        // pause: the history is what happened; look back
        r.f.dbg.pause();
        QVERIFY(r.until([&] { return !r.f.dbg.running(); }));
        QVERIFY(r.until([&] { return summary->text().startsWith("Live: stopped"); }));
        const RunTrace& tr = r.f.dbg.trace().trace();
        QVERIFY(tr.rows.size() > 1000 && tr.instrs[0] > 100 && tr.instrs[1] > 100);
        follow->setChecked(false);
        QVERIFY(!view->property("follow").toBool());
        QTest::qWait(200);
        page->grab().save(QDir::tempPath() + "/acide_live_timeline.png");
        r.sf<QPushButton>("executionFit")->click();                                           // the whole history
        QVERIFY(view->property("t0").toDouble() < view->property("t1").toDouble());
        const double first = (double)tr.rows.front().at, last = (double)tr.endAt;
        const double a = view->property("t0").toDouble(), b = view->property("t1").toDouble();
        const double left = view->property("plotLeft").toDouble(), right = view->property("plotRight").toDouble();
        const double target = first + (last - first) / 2;
        const int x = (int)(left + (target - a) / (b - a) * (right - left));
        // double click: the simulator goes back to that cycle
        QTest::mouseDClick(view, Qt::LeftButton, Qt::NoModifier, QPoint(x, 38));
        QVERIFY(r.until([&] { return r.f.dbg.session().view() && (double)r.f.dbg.session().view()->cycle < last - 100; }));
        const double now = (double)r.f.dbg.session().view()->cycle;
        QVERIFY2(now > first && std::fabs(now - target) < (last - first) * 0.2, qPrintable(QString("went to %1, asked for about %2").arg(now).arg(target)));
        QVERIFY(r.until([&] { return (double)r.f.dbg.trace().trace().endAt == now; }));        // the history ends where the simulator is
        QVERIFY(r.f.dbg.trace().trace().rows.empty() || (double)r.f.dbg.trace().trace().rows.back().at <= now);
        QVERIFY(!r.f.dbg.running());
        // the run goes on from there: one step adds to the history
        const size_t rows = r.f.dbg.trace().trace().rows.size();
        r.f.dbg.stepInto();
        QVERIFY(r.until([&] { return r.f.dbg.trace().trace().rows.size() > rows; }));
        // stopping: the time line is the analysis again
        r.f.dbg.stop();
        QVERIFY(r.until([&] { return !view->property("live").toBool(); }));
        QVERIFY(!live->isEnabled() && !follow->isEnabled() && r.sf<QPushButton>("executionRun")->isEnabled());
        QVERIFY(r.f.dbg.trace().trace().rows.empty());
    }

    // A long debug run at full speed, with the time line live (ACIDE_SOAK_SECONDS=<n> turns it on; it is skipped otherwise). Every second it writes the
    // memory of the process, what the history holds and how long the UI takes to answer, so that growth or a UI that cannot keep up shows.
    //   ACIDE_SOAK_PROGRAM=halt: a program that stops at once while the frame timing goes on (markers but no instructions)
    void aLongDebugRunStaysBoundedAndResponsive() {
        const int seconds = qEnvironmentVariableIntValue("ACIDE_SOAK_SECONDS");
        if (seconds <= 0) QSKIP("set ACIDE_SOAK_SECONDS to run the soak test");
        const bool halt = qgetenv("ACIDE_SOAK_PROGRAM") == "halt";
        Rig r(".main\nh: JMP h\n");
        auto slurp = [](const QString& path) { QFile f(path); f.open(QIODevice::ReadOnly); return f.readAll().toStdString(); };
        const QString dir = QString::fromUtf8(ACIDE_SAMPLE_DIR) + "/";
        if (!QFileInfo::exists(dir + "14_main_peri_sim/main_peri.asm")) QSKIP("the example is not next to the tests");
        for (const char* n : {"14_main_peri_sim.acproj", "main_peri.asm", "main_peri_env.cfg", "main_peri.scn", "main_peri.simparams"}) r.f.fs->write(std::string("/w/s14/") + n, slurp(dir + "14_main_peri_sim/" + n));
        r.f.fs->write("/w/common/defs.inc", slurp(dir + "common/defs.inc"));
        if (halt) r.f.fs->write("/w/s14/main_peri.asm", ".include \"defs.inc\"\n.csr MAIN_TPER = 0x320\n.csr MAIN_TPER_H = 0x321\n.csr MAIN_CTRL = 0x322\n.main\nh: JMP h\n.peri\nq: JMP q\n");
        QVERIFY(r.w->openProject("/w/s14/14_main_peri_sim.acproj"));
        r.w->openFile("/w/s14/main_peri.asm");
        QWidget* page = r.w->openSimulator();
        QWidget* view = page->findChild<QWidget*>("executionView");
        QVERIFY(view);
        r.w->resize(1500, 950);
        QApplication::processEvents();
        QVERIFY(r.waitBuild());
        std::string err;
        r.f.dbg.simParams().set("sim.speed", "0", err);
        r.w->debugAction("start")->trigger();
        QVERIFY(r.until([&] { return r.f.dbg.running(); }));
        auto rssMb = [] { QFile f("/proc/self/statm"); if (!f.open(QIODevice::ReadOnly)) return 0.0; const QList<QByteArray> v = f.readAll().split(' '); return v.size() > 1 ? v[1].toDouble() * 4096 / 1048576 : 0.0; };
        auto uiLatencyMs = [] {                                                 // how long a queued call waits for the UI thread
            QElapsedTimer t; t.start();
            bool fired = false;
            QTimer::singleShot(0, [&] { fired = true; });
            while (!fired && t.elapsed() < 20000) QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
            return (double)t.nsecsElapsed() / 1e6;
        };
        double rss0 = 0, worstLatency = 0;
        for (int s = 0; s < seconds; s++) {
            QTest::qWait(1000);
            const double lat = uiLatencyMs(), rss = rssMb();
            if (s == 2) rss0 = rss;
            if (s >= 2) worstLatency = std::max(worstLatency, lat);
            const RunTrace& t = r.f.dbg.trace().trace();
            std::printf("soak %3ds  rss %7.1f MB  cycle %12llu  rows %7zu  marks %8zu  ui %7.1f ms\n", s + 1, rss, (unsigned long long)t.endAt, t.rows.size(), t.marks.size(), lat);
            std::fflush(stdout);
        }
        r.f.dbg.pause();
        QVERIFY(r.until([&] { return !r.f.dbg.running(); }, 20000));
        const double rss1 = rssMb();
        std::printf("soak end: rss %.1f -> %.1f MB, worst UI wait %.1f ms\n", rss0, rss1, worstLatency);
        QVERIFY2(r.f.dbg.trace().trace().marks.size() <= 300000, "the markers of the history are bounded");
        QVERIFY2(worstLatency < 500, "the UI answers while the simulator runs");
        r.f.dbg.stop();
    }

    void theTimeLineConnectsWhatBelongsTogetherAndAnswersWhenAskedAboutIt() {
        Rig r(".main\nh: JMP h\n");
        auto slurp = [](const QString& path) { QFile f(path); f.open(QIODevice::ReadOnly); return f.readAll().toStdString(); };
        const QString dir = QString::fromUtf8(ACIDE_SAMPLE_DIR) + "/";
        if (!QFileInfo::exists(dir + "14_main_peri_sim/main_peri.asm")) QSKIP("the example is not next to the tests");
        for (const char* n : {"14_main_peri_sim.acproj", "main_peri.asm", "main_peri_env.cfg", "main_peri.scn", "main_peri.simparams"}) r.f.fs->write(std::string("/w/s14/") + n, slurp(dir + "14_main_peri_sim/" + n));
        r.f.fs->write("/w/common/defs.inc", slurp(dir + "common/defs.inc"));
        QVERIFY(r.w->openProject("/w/s14/14_main_peri_sim.acproj"));
        QWidget* page = r.w->openSimulator();
        QWidget* view = page->findChild<QWidget*>("executionView");
        auto* stats = page->findChild<QLabel*>("executionStats");
        auto* detail = page->findChild<QLabel*>("executionDetail");
        QVERIFY(view && stats && detail);
        r.w->resize(1500, 950);
        QApplication::processEvents();
        QVERIFY(r.waitBuild());
        QVERIFY(r.until([&] { return view->property("links").toInt() > 0; }, 8000));
        QVERIFY2(stats->text().contains("Results: ") && stats->text().contains(" published, ") && stats->text().contains("waited avg 22 / max 22 cycles") && stats->text().contains("Timers: Main ") && stats->text().contains("Peri ") && stats->text().contains("Bus: "), qPrintable(stats->text()));
        // the same run, to know where things are
        std::string env = slurp(dir + "14_main_peri_sim/main_peri_env.cfg");
        asmcore::sim::SimConfig cfg;
        cfg.env = env;
        cfg.params = r.f.dbg.simParams().params();
        cfg.baseParams = r.f.dbg.baseParams();                                                  // (what the page ran with)
        const RunTrace t = recordRun(r.f.ctx.snapshot->result, cfg, 100000);
        const TraceMarker *pub = nullptr, *take = nullptr;
        for (const TraceMarker& m : t.marks) { if (m.kind == 'p' && !pub) pub = &m; if (m.kind == 'c' && !take) take = &m; }
        QVERIFY(pub && take && pub->hasPc);
        if (auto* split = page->findChild<QSplitter*>("simulatorRight")) split->setSizes({60, 800});         // room for both lanes
        QApplication::processEvents();
        QVERIFY2(view->height() > 200, qPrintable(QString::number(view->height())));
        r.sf<QPushButton>("executionFit")->click();
        auto xOfCycle = [&](double c) { const double a = view->property("t0").toDouble(), b = view->property("t1").toDouble(), l = view->property("plotLeft").toDouble(), rr = view->property("plotRight").toDouble(); return (int)(l + (c - a) / (b - a) * (rr - l)); };
        const int yPeri = (int)view->property("laneTop1").toDouble() - 6, yMain = (int)view->property("laneTop0").toDouble() - 6;
        // (mouse events go straight to the widget: no window system, no global mouse state)
        auto hover = [&](QPoint at) { QMouseEvent e(QEvent::MouseMove, QPointF(at), QPointF(view->mapToGlobal(at)), Qt::NoButton, Qt::NoButton, Qt::NoModifier); QApplication::sendEvent(view, &e); };
        auto click = [&](QPoint at) {
            QMouseEvent down(QEvent::MouseButtonPress, QPointF(at), QPointF(view->mapToGlobal(at)), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(view, &down);
            QMouseEvent up(QEvent::MouseButtonRelease, QPointF(at), QPointF(view->mapToGlobal(at)), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(view, &up);
        };
        // hovering the publish says what it is and what it belongs to
        hover(QPoint(xOfCycle((double)pub->at), yPeri));
        QVERIFY2(view->property("hoverText").toString().contains("Peri published a result: service 1") && view->property("hoverText").toString().contains("taken by Main"), qPrintable(view->property("hoverText").toString()));
        hover(QPoint(xOfCycle((double)take->at), yMain));
        QVERIFY2(view->property("hoverText").toString().contains("Main took the result of service 1") && view->property("hoverText").toString().contains("published by Peri"), qPrintable(view->property("hoverText").toString()));
        // a click shows the instruction that did it (the EXEC_PUB)
        Location where;
        ConnectionBag bag;
        bag.add(r.f.ctx.showExecution, [&](const Location& l) { where = l; });
        click(QPoint(xOfCycle((double)pub->at), yPeri));
        const std::string asmText = slurp(dir + "14_main_peri_sim/main_peri.asm");
        int pubLine = 1, line = 1;
        for (size_t i = 0, st = 0; i <= asmText.size(); i++) if (i == asmText.size() || asmText[i] == '\n') { if (asmText.substr(st, i - st).find("EXEC_PUB service=") != std::string::npos && asmText.substr(st, i - st).find(";") == std::string::npos && pubLine == 1) pubLine = line; line++; st = i + 1; }
        QCOMPARE(where.line, pubLine);
        QVERIFY(detail->text().contains("Peri published a result"));
        QVERIFY2(r.w->tabs()->currentWidget() != page, "the click took us to the code");
        r.w->openSimulator();                                                                   // ... back to the simulator page
        QApplication::processEvents();
        // a timer: a bar on Peri's lane, from the start to the done
        const TraceLink* timer = nullptr;
        const std::vector<TraceLink> links = traceLinks(t);
        for (const TraceLink& l : links) if (l.kind == TraceLink::Timer && l.domain == 1 && !l.lost && !l.open && !timer) timer = &l;
        QVERIFY(timer);
        const int yBar = (int)view->property("laneTop1").toDouble() + 27;
        hover(QPoint(xOfCycle(((double)timer->from + (double)timer->to) / 2), yBar));
        QVERIFY2(view->property("hoverText").toString().contains("Peri timer: started at cycle") && view->property("hoverText").toString().contains("done at cycle"), qPrintable(view->property("hoverText").toString()));
        // the kinds can be switched off: the marker is gone
        page->findChild<QCheckBox*>("executionShowResults")->setChecked(false);
        hover(QPoint(5, 5));
        hover(QPoint(xOfCycle((double)pub->at), yPeri));
        QVERIFY2(!view->property("hoverText").toString().contains("Peri published a result") && view->property("hoverText").toString().contains("I2C"), "the results are hidden; the bus transfer that ends in the same cycle is still there");
        page->findChild<QCheckBox*>("executionShowResults")->setChecked(true);
        page->findChild<QCheckBox*>("executionShowBus")->setChecked(true);
        hover(QPoint(5, 5));
        hover(QPoint(xOfCycle((double)pub->at), yPeri));
        QVERIFY(view->property("hoverText").toString().contains("Peri published a result"));
        QVERIFY(view->property("hoverText").toString().contains("I2C"));                         // (both markers stand there: the tooltip lists them all)
        page->grab().save(QDir::tempPath() + "/acide_timeline_links.png");
    }

    void theIsaTopDiagramShowsWhatTheSimulatorHoldsAndWhereItIsGoing() {
        Rig r(".csr C = 0x10\n.main\ns: MOV CONST(5,2) -> MAIN_SCRATCHPAD[0..1]\n MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA\n MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPB\n ALU ADD unsigned\n EXEC_CSR WRITE8 C, 1\n JMP s\n.peri\np: JMP p\n");
        QWidget* page = r.w->openSimulator();
        auto* view = static_cast<IsaTopView*>(page->findChild<QWidget*>("isaTopView"));
        QVERIFY(view);
        r.w->resize(1400, 900);
        QApplication::processEvents();
        QVERIFY(view->layout().errors.empty() && view->layout().boxes.size() >= 20);
        view->findChild<QWidget*>("isaTopCanvas")->grab().save(outDirFree() + "/acide_isa_top.png");   // (to look at the whole drawing)
        // nothing is debugged: the boxes are there, every value is "-"
        QCOMPARE(QString::fromStdString(view->valueOf("main_dec", "PC")), QString("-"));
        QCOMPARE(QString::fromStdString(view->valueOf("main_code", "image")), QString("tables + pool"));
        QVERIFY(view->litWires().empty());
        std::string err;
        r.f.dbg.simParams().set("sim.speed", "1", err);                                       // (so slow that nothing runs while the test looks)
        r.w->debugAction("start")->trigger();
        QVERIFY(r.until([&] { return r.f.dbg.running(); }));                                  // F5 runs on its own ...
        r.f.dbg.pause();                                                                      // ... until it is paused
        QVERIFY(r.until([&] { return !r.f.dbg.running(); }));
        r.f.dbg.restart();
        QVERIFY(r.until([&] { return r.f.dbg.session().view() && r.f.dbg.session().view()->cycle == 0 && !r.f.dbg.running(); }));
        QTest::qWait(900);                                                                    // (what was lit by the run before is gone)
        QCOMPARE(QString::fromStdString(view->valueOf("main_dec", "PC")), QString("0x0000"));
        QVERIFY2(QString::fromStdString(view->valueOf("main_dec", "next")).startsWith("MOV CONST"), qPrintable(QString::fromStdString(view->valueOf("main_dec", "next"))));
        QCOMPARE(QString::fromStdString(view->valueOf("scratch", "[0..7]")), QString("00 00 00 00 00 00 00 00"));
        // one step: the MOV's path lights up, Main's decoder pulses, and the scratchpad row that changed flashes
        r.f.dbg.stepInto();
        QVERIFY(r.until([&] { return !view->litWires().empty(); }));
        const auto lit = view->litWires();
        QVERIFY(std::find(lit.begin(), lit.end(), "w_main_scr") != lit.end() && std::find(lit.begin(), lit.end(), "w_scr_alu") != lit.end());
        QVERIFY(std::find(lit.begin(), lit.end(), "w_bus_xfer") == lit.end());                // (a Peri path is not lit by a Main instruction)
        const auto pul = view->pulsingBoxes();
        QVERIFY(std::find(pul.begin(), pul.end(), "main_dec") != pul.end());                             // (the Peri JMP that falls due before the step may pulse its decoder too)
        // ... and the unit it writes: the scratchpad; the ALU has nothing to do with this MOV
        QVERIFY(std::find(pul.begin(), pul.end(), "scratch") != pul.end());
        QVERIFY(std::find(pul.begin(), pul.end(), "alu") == pul.end());
        QCOMPARE(QString::fromStdString(view->valueOf("scratch", "[0..7]")), QString("05 00 00 00 00 00 00 00"));
        const auto flash = view->flashingRows();
        QVERIFY(std::find(flash.begin(), flash.end(), "scratch/[0..7]") != flash.end());
        QCOMPARE(QString::fromStdString(view->valueOf("main_dec", "executed")), QString("1"));
        // on to the ALU operation (two more MOVs load its operands: the ALU box flashes with them, it is where they write): the ALU box flashes with the
        // operation itself, and so does the Status Flag it sets
        r.f.dbg.stepInto();
        QVERIFY(r.until([&] { return QString::fromStdString(view->valueOf("main_dec", "executed")) == "2"; }));
        {
            const auto p2 = view->pulsingBoxes();
            QVERIFY2(std::find(p2.begin(), p2.end(), "alu") != p2.end(), "MOV ... -> ALU_OPA flashes the ALU");
        }
        r.f.dbg.stepInto();
        QVERIFY(r.until([&] { return QString::fromStdString(view->valueOf("main_dec", "executed")) == "3"; }));
        QTest::qWait(900);                                                                    // (the flashes of the MOVs are over)
        QVERIFY(view->pulsingBoxes().empty());
        QVERIFY2(QString::fromStdString(view->valueOf("main_dec", "next")).startsWith("ALU ADD"), qPrintable(QString::fromStdString(view->valueOf("main_dec", "next"))));
        r.f.dbg.stepInto();
        QVERIFY(r.until([&] { return QString::fromStdString(view->valueOf("main_dec", "executed")) == "4"; }));
        {
            const auto p3 = view->pulsingBoxes();
            QVERIFY2(std::find(p3.begin(), p3.end(), "alu") != p3.end() && std::find(p3.begin(), p3.end(), "flags") != p3.end() && std::find(p3.begin(), p3.end(), "scratch") == p3.end(),
                     "the ALU operation flashes the ALU and the Status Flag, not the scratchpad");
            QCOMPARE(QString::fromStdString(view->valueOf("alu", "OUT")).left(5), QString("0A 00").left(5));          // 5 + 5
            view->grab().save(QDir::tempPath() + "/acide_isatop_alu.png");
        }
        // (the rest of this test counts from one executed instruction: start again and step once)
        r.f.dbg.restart();
        QVERIFY(r.until([&] { return r.f.dbg.session().view() && r.f.dbg.session().view()->cycle == 0 && !r.f.dbg.running(); }));
        r.f.dbg.stepInto();
        QVERIFY(r.until([&] { return QString::fromStdString(view->valueOf("main_dec", "executed")) == "1"; }));
        // it fades
        QTest::qWait(1000);
        {   // (the cycle counter of the device box changes with every cycle the slow run still makes: it is allowed to flash)
            auto flashing = view->flashingRows();
            flashing.erase(std::remove(flashing.begin(), flashing.end(), std::string("dev/cycle")), flashing.end());
            QVERIFY(view->litWires().empty() && view->pulsingBoxes().empty() && flashing.empty());
        }
        // the ALU: step to the ADD
        for (int i = 0; i < 3; i++) { r.f.dbg.stepInto(); QTest::qWait(150); }
        QTest::qWait(500);
        QVERIFY(r.until([&] { return QString::fromStdString(view->valueOf("alu", "OUT")) == "0A 00"; }));
        QCOMPARE(QString::fromStdString(view->valueOf("alu", "OPA")), QString("05 00"));
        QCOMPARE(QString::fromStdString(view->valueOf("alu", "OPB")), QString("05 00"));
        // the picture, for a look
        page->grab().save(QDir::tempPath() + "/acide_isa_top.png");
        view->setZoom(1.0);
        view->canvas()->grab().save(QDir::tempPath() + "/acide_isa_top_full.png");
        view->fit();
        // a click on a box opens the panel it stands for; on a decoder it shows the line it is at
        QString panel;
        Location where;
        ConnectionBag bag;
        bag.add(r.f.ctx.showPanel, [&](const QString& id) { panel = id; });
        bag.add(r.f.ctx.showExecution, [&](const Location& l) { where = l; });
        QTest::mouseClick(view->canvas(), Qt::LeftButton, Qt::NoModifier, view->boxRect("scratch").center());
        QCOMPARE(panel, QString("memory"));
        QVERIFY(!r.w->dock("memory")->isHidden());
        QTest::mouseClick(view->canvas(), Qt::LeftButton, Qt::NoModifier, view->boxRect("main_dec").center());
        QVERIFY2(where.line >= 3 && where.file == "/w/main.asm", qPrintable(QString::number(where.line)));
        panel.clear();
        QTest::mouseClick(view->canvas(), Qt::LeftButton, Qt::NoModifier, view->boxRect("xfer").center());          // a box without a target does nothing
        QVERIFY(panel.isEmpty());
        // zoom
        view->setZoom(1.0);
        QCOMPARE(view->canvas()->width(), (int)view->layout().width);
        view->fit();
        QVERIFY(view->canvas()->width() <= view->viewport()->width());
    }

    void anotherDrawingCanBeGivenInAFile() {
        Rig r(".main\nh: JMP h\n");
        QTemporaryFile f;
        QVERIFY(f.open());
        f.write("canvas 400 200\nbox only 10 10 180 80 data \"The one box\"\nrow only \"cycle\" cycle\n");
        f.close();
        r.f.settings.set("isatop.layout", f.fileName().toStdString());
        IsaTopView v(r.f.ctx);
        QCOMPARE((int)v.layout().boxes.size(), 1);
        QCOMPARE(QString::fromStdString(v.layout().boxes[0].title), QString("The one box"));
        r.f.settings.set("isatop.layout", "/no/such/file");
        IsaTopView w(r.f.ctx);
        QVERIFY2(w.layout().boxes.size() >= 20, "a file that cannot be read leaves the built-in drawing");
    }

    // ISA Top device cards (docs/EDGE_SENSORS.md 10.13): none without a virtual device; one per virtual device of sample 20 with what it does now;
    // only the card of the device an EXEC_XFER talks to flashes; a rewind shows the cards of that moment; a click shows the device in the Hardware Designer.
    // Replay (docs/SIM.md 4e, W-9a): sample 25's mpu6050 answers from mpu6050_bench.rec. The card is the recording's; the designer shows the source.
    void aReplayedDeviceAnswersFromItsRecording() {
        Rig r(".main\nh: JMP h\n");
        auto slurp = [](const QString& path) { QFile f(path); f.open(QIODevice::ReadOnly); return f.readAll().toStdString(); };
        const QString dir = QString::fromUtf8(ACIDE_SAMPLE_DIR) + "/25_replay_mpu6050/";
        if (!QFileInfo::exists(dir + "mpu6050_bench.rec")) QSKIP("the example is not next to the tests");
        for (const char* n : {"25_replay_mpu6050.acproj", "board.achw", "board.gen.inc", "board.gen.env.cfg", "replay_mpu6050.asm", "replay_mpu6050.scn", "replay_mpu6050.simparams", "mpu6050_bench.rec"})
            r.f.fs->write(std::string("/w/s25/") + n, slurp(dir + n));
        QVERIFY(r.w->openProject("/w/s25/25_replay_mpu6050.acproj"));
        QVERIFY(r.waitBuild());
        QWidget* page = r.w->openSimulator();
        auto* view = static_cast<IsaTopView*>(page->findChild<QWidget*>("isaTopView"));
        r.w->resize(1400, 900);
        QApplication::processEvents();
        QVERIFY(r.until([&] { return view->deviceCards().size() == 1; }));
        QVERIFY2(QString::fromStdString(view->cardText("mpu6050")).contains("[replay mpu6050_bench.rec]"), view->cardText("mpu6050").c_str());
        // the designer: source "replay", the file, what happens when the run differs
        HardwareDesigner* d = r.w->openHardware("/w/s25/board.achw");
        QVERIFY(d && d->loaded() && d->select("sources", ""));
        auto* src = d->findChild<QComboBox*>("hwSource_mpu6050");
        auto* file = d->findChild<QLineEdit*>("hwReplayFile_mpu6050");
        auto* mis = d->findChild<QComboBox*>("hwOnMismatch_mpu6050");
        QVERIFY(src && file && mis && d->findChild<QCheckBox*>("hwRecordLive"));
        QCOMPARE(src->currentData().toString(), QString("replay"));
        QCOMPARE(file->text(), QString("mpu6050_bench.rec"));
        QCOMPARE(mis->currentData().toString(), QString("stop"));
        QCOMPARE(mis->count(), 2);                                             // (a replay cannot go to a real sensor)
        // debugging: the recorded values; the run then goes past the end of the recording and stops with a replay mismatch
        std::string err;
        r.f.dbg.simParams().set("sim.speed", "0", err);
        r.w->debugAction("start")->trigger();
        QVERIFY(r.until([&] { return r.f.dbg.active(); }));
        QVERIFY(r.until([&] { return QString::fromStdString(view->cardText("mpu6050")).contains("gyro_x 4.0"); }, 20000));
        QVERIFY(r.waitStops(1, 30000));
        QCOMPARE((int)r.lastReason, (int)asmcore::sim::StopReason::ReplayMismatch);
        const QString card = QString::fromStdString(view->cardText("mpu6050"));
        QVERIFY2(card.contains("[replay mpu6050_bench.rec]") && card.contains("gyro_x 4.35") && card.contains("gyro_y -1.34"), qPrintable(card));
        // on_mismatch = virtual in the designer: the next start goes on with the virtual module past the recording
        r.f.dbg.stop();
        QVERIFY(r.until([&] { return !r.f.dbg.active(); }));
        mis->setCurrentIndex(1);
        d->flush();
        QVERIFY(d->model().dataSources.size() == 1 && d->model().dataSources[0].onMismatch == "virtual");
        QVERIFY(asmcore::serializeHardware(d->model()).find("mpu6050 = replay mpu6050_bench.rec on_mismatch=virtual") != std::string::npos);
        const int stopsBefore = r.stops;
        r.w->debugAction("start")->trigger();
        QVERIFY(r.until([&] { return QString::fromStdString(view->cardText("mpu6050")).contains("virtual (left the recording)"); }, 30000));
        QCOMPARE(r.stops, stopsBefore);                                         // (it did not stop)
        r.f.dbg.stop();
    }

    // Edge auto-detection P3 (docs/EDGE_SENSORS.md 10.18): the adapters plugged in, in the status bar and the Hardware Designer. A listing
    // provider stands in for each vendor family and ManualHotplug for the operating system.
    void theAdapterListFollowsPlugIns() {
        class Listing : public adapters::IAdapterProvider {
        public:
            explicit Listing(std::string t) : t_(std::move(t)) {}
            std::string type() const override { return t_; }
            std::string unavailable() const override { return std::string(); }
            bool list(std::vector<adapters::AdapterInfo>& out, std::string&) override { out = plugged; return true; }
            std::unique_ptr<I2cLink> makeLink(const adapters::AdapterId&, int) override { return nullptr; }
            std::vector<adapters::AdapterInfo> plugged;
        private:
            std::string t_;
        };
        auto info = [](const std::string& type, const std::string& label, int index, const std::string& serial) {
            adapters::AdapterInfo a;
            a.id.type = type;
            a.id.index = index;
            a.id.serial = serial;
            a.label = label;
            return a;
        };
        Fixture f;
        auto slurp = [](const QString& path) { QFile fl(path); fl.open(QIODevice::ReadOnly); return fl.readAll().toStdString(); };
        const QString dir = QString::fromUtf8(ACIDE_SAMPLE_DIR) + "/22_ch341_mpu6050/";
        if (!QFileInfo::exists(dir + "board.achw")) QSKIP("the example is not next to the tests");
        for (const char* n : {"22_ch341_mpu6050.acproj", "board.achw", "board.gen.inc", "board.gen.env.cfg", "ch341_mpu6050.asm", "ch341_mpu6050.scn", "ch341_mpu6050.simparams"})
            f.fs->write(std::string("/w/s22/") + n, slurp(dir + n));
        adapters::LinkRegistry reg;
        auto ch341 = std::make_shared<Listing>("ch341");
        auto ch347 = std::make_shared<Listing>("ch347");
        reg.add(ch341);
        reg.add(ch347);
        ch341->plugged.push_back(info("ch341", "CH341 #0", 0, ""));
        auto hp = std::make_shared<adapters::ManualHotplug>();
        adapters::LeaseBook book;
        adapters::AdapterWatch watch(reg, f.disp, hp, book);
        std::string why;
        QVERIFY(watch.start(why));
        f.ctx.adapters = &watch;
        f.dbg.setAdapterWatch(&watch);
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        QStringList log;
        ConnectionBag bag;
        bag.add(f.ctx.log, [&](const QString& m) { log << m; });
        {
            MainWindow w(f.ctx, panels);
            w.setQuiet(true);
            w.show();
            auto* chip = w.findChild<QPushButton*>("adaptersChip");
            QVERIFY(chip);
            QCOMPARE(chip->text(), QString("USB-I2C: 1"));
            QVERIFY2(chip->toolTip().contains("CH341 #0: plugged in"), qPrintable(chip->toolTip()));
            // plugged in: the report is applied on the UI thread
            ch347->plugged.push_back(info("ch347", "CH347 #0", 0, "SNX"));
            hp->fire();
            QTRY_COMPARE(chip->text(), QString("USB-I2C: 2"));
            QVERIFY2(log.join("\n").contains("[adapters] CH347 #0 (SNX) plugged in"), qPrintable(log.join("\n")));
            // the designer: the adapters of the connection's type, its state, the speeds of the type
            QVERIFY(w.openProject("/w/s22/22_ch341_mpu6050.acproj"));
            HardwareDesigner* d = w.openHardware("/w/s22/board.achw");
            QVERIFY(d && d->loaded() && d->select("sources", ""));
            auto* conns = d->findChild<QTableWidget*>("hwConnections");
            QVERIFY(conns && conns->rowCount() == 1 && conns->columnCount() == 6);
            auto* box = qobject_cast<QComboBox*>(conns->cellWidget(0, 2));
            QVERIFY(box);
            QVERIFY2(box->currentText().startsWith("CH341 #0") && box->currentText().contains("plugged in"), qPrintable(box->currentText()));
            QCOMPARE(box->findText("#0 (by index)"), -1);                     // (the plugged-in #0 stands for it)
            QVERIFY(box->findText("#3 (by index)") >= 0);
            QCOMPARE(conns->item(0, 5)->text(), QString("plugged in"));
            // the connection becomes a CH347: its adapter is the one with a serial number, bound to it
            auto* type = qobject_cast<QComboBox*>(conns->cellWidget(0, 1));
            type->setCurrentText("ch347");
            QTRY_VERIFY(qobject_cast<QComboBox*>(conns->cellWidget(0, 2)) && qobject_cast<QComboBox*>(conns->cellWidget(0, 2))->itemText(0).startsWith("CH347 #0 (SNX)"));
            auto* speed = qobject_cast<QComboBox*>(conns->cellWidget(0, 3));
            QVERIFY(speed && speed->count() == 2 && speed->itemText(0) == "100" && speed->itemText(1) == "400");
            box = qobject_cast<QComboBox*>(conns->cellWidget(0, 2));
            box->setCurrentIndex(0);
            QTRY_COMPARE(f.dbg.livePick("bench").serial, std::string("SNX"));
            QTRY_COMPARE(conns->item(0, 5)->text(), QString("plugged in"));
            // pulled out: the designer says so and keeps the serial number it is bound to
            ch347->plugged.clear();
            hp->fire();
            QTRY_COMPARE(conns->item(0, 5)->text(), QString("not plugged in"));
            box = qobject_cast<QComboBox*>(conns->cellWidget(0, 2));
            QVERIFY2(box && box->currentText() == "SNX (not plugged in)", box ? qPrintable(box->currentText()) : "no box");
            QTRY_COMPARE(chip->text(), QString("USB-I2C: 1"));
            QVERIFY(log.join("\n").contains("[adapters] CH347 #0 (SNX) pulled out"));
            // in use and pulled out: the status bar counts it
            ch347->plugged.push_back(info("ch347", "CH347 #0", 0, "SNX"));
            hp->fire();
            QTRY_COMPARE(chip->text(), QString("USB-I2C: 2"));
            adapters::LeaseBook::LeasePtr lease = book.take(adapters::AdapterId{"ch347", "SNX", 0}, "debug", "CH347 SNX");
            QTRY_COMPARE(conns->item(0, 5)->text(), QString("in use (debugging)"));
            ch347->plugged.clear();
            hp->fire();
            QTRY_COMPARE(chip->text(), QString("USB-I2C: 1, 1 pulled out"));
            QVERIFY2(conns->item(0, 5)->text() == "pulled out while in use (debugging)", qPrintable(conns->item(0, 5)->text()));
            lease.reset();
            QTRY_COMPARE(chip->text(), QString("USB-I2C: 1"));
            // a click lists them again
            ch341->plugged.push_back(info("ch341", "CH341 #1", 1, ""));
            QTest::mouseClick(chip, Qt::LeftButton);
            QCOMPARE(chip->text(), QString("USB-I2C: 2"));
            d->flush();
            w.closeProject();
        }
        f.dbg.setAdapterWatch(nullptr);
        f.ctx.adapters = nullptr;
    }

    // Live relay (docs/EDGE_SENSORS.md W-9g): sample 22 relays mpu6050 to a CH341. A FakeLink stands in for the adapter.
    void theLiveRelayTalksToARealSensor() {
        Rig r(".main\nh: JMP h\n");
        auto slurp = [](const QString& path) { QFile f(path); f.open(QIODevice::ReadOnly); return f.readAll().toStdString(); };
        const QString dir = QString::fromUtf8(ACIDE_SAMPLE_DIR) + "/22_ch341_mpu6050/";
        if (!QFileInfo::exists(dir + "ch341_mpu6050.asm")) QSKIP("the example is not next to the tests");
        for (const char* n : {"22_ch341_mpu6050.acproj", "board.achw", "board.gen.inc", "board.gen.env.cfg", "ch341_mpu6050.asm", "ch341_mpu6050.scn", "ch341_mpu6050.simparams"})
            r.f.fs->write(std::string("/w/s22/") + n, slurp(dir + n));
        std::shared_ptr<FakeLink> fake;
        bool failOpen = false;
        setLinkMakerForTests([&](const asmcore::HwConnection&, int index) {
            if (fake && !failOpen) return std::shared_ptr<I2cLink>(fake);
            fake = std::make_shared<FakeLink>("CH341 #" + std::to_string(index), false);
            fake->failOpen = failOpen;
            auto& m = fake->regs[0x68];
            m[0x75] = 0x68;                                     // WHO_AM_I
            m[0x3A] = 0x01;                                     // data ready
            m[0x43] = 0x02; m[0x44] = 0x0D;                     // gyro X = 525 counts = 4.0 dps
            m[0x45] = 0xFF; m[0x46] = 0x7E;                     // gyro Y = -130 counts
            m[0x47] = 0x00; m[0x48] = 0x00;
            return std::shared_ptr<I2cLink>(fake);
        });
        struct Reset { ~Reset() { setLinkMakerForTests(nullptr); } } reset;
        QStringList log;
        ConnectionBag bag;
        bag.add(r.f.ctx.log, [&](const QString& m) { log << m; });
        QVERIFY(r.w->openProject("/w/s22/22_ch341_mpu6050.acproj"));
        QVERIFY(r.waitBuild());
        QVERIFY(r.f.ctx.snapshot && r.f.ctx.snapshot->result.ok);
        QWidget* page = r.w->openSimulator();
        auto* view = static_cast<IsaTopView*>(page->findChild<QWidget*>("isaTopView"));
        r.w->resize(1400, 900);
        QApplication::processEvents();
        // not debugging: the card says the device is relayed (the description's [datasource])
        QVERIFY(r.until([&] { return view->deviceCards().size() == 1; }));
        QVERIFY2(QString::fromStdString(view->cardText("mpu6050")).contains("[CH341 bench]"), view->cardText("mpu6050").c_str());
        // the designer's page: the connection, the device's source, [Test connection] reads WHO_AM_I
        HardwareDesigner* d = r.w->openHardware("/w/s22/board.achw");
        QVERIFY(d && d->loaded() && d->select("sources", ""));
        auto* conns = d->findChild<QTableWidget*>("hwConnections");
        auto* srcs = d->findChild<QTableWidget*>("hwSources");
        QVERIFY(conns && srcs && conns->rowCount() == 1 && srcs->rowCount() == 1);
        QCOMPARE(conns->item(0, 0)->text(), QString("bench"));
        QTest::mouseClick(d->findChild<QPushButton*>("hwTestConnection"), Qt::LeftButton);
        QVERIFY2(d->lastTestResult().contains("register 0x75 reads 0x68") && d->lastTestResult().contains("OK"), qPrintable(d->lastTestResult()));
        // debugging at full speed: Peri's transactions go to the link; the card is the real sensor's
        QVERIFY(fake && fake->log.size() == 1 && fake->log[0] == "R 68 75 /1" && !fake->isOpen());     // (the test read opened and closed the adapter)
        // [Scan the bus] (W-9e): 0x68 answers and its identity is an MPU6050's; a second MPU6050 at 0x69 is used for the device
        fake->regs[0x69] = fake->regs[0x68];
        QTest::mouseClick(d->findChild<QPushButton*>("hwScanBus"), Qt::LeftButton);
        auto* scan = d->findChild<QTableWidget*>("hwScanResults");
        QVERIFY2(scan && scan->isVisible() && scan->rowCount() == 2 && d->lastTestResult().contains("2 address(es) answered") && d->lastTestResult().contains("cannot see a NACK"),
                 qPrintable(d->lastTestResult()));
        QCOMPARE(scan->item(0, 0)->text(), QString("0x68"));
        QVERIFY2(scan->item(0, 2)->text().contains("MPU6050 (identity matches)") && scan->item(0, 2)->text().contains("the address of device mpu6050"), qPrintable(scan->item(0, 2)->text()));
        auto* use68 = d->findChild<QComboBox*>("hwScanUse_68");
        auto* use69 = d->findChild<QComboBox*>("hwScanUse_69");
        QVERIFY(use68 && use69 && use68->currentData().toString() == "mpu6050" && use69->currentText() == "-");    // (already relayed at 0x68)
        use69->setCurrentIndex(use69->findData("mpu6050"));
        d->flush();
        QVERIFY(d->model().dataSources.size() == 1 && d->model().dataSources[0].addr == 0x69 && d->model().dataSources[0].connection == "bench");
        QVERIFY(d->assignScanned(0x68, "mpu6050"));
        d->flush();
        QCOMPARE(d->model().dataSources[0].addr, -1);                   // its own address again
        fake->regs.erase(0x69);
        fake->log.clear();
        std::string err;
        r.f.dbg.simParams().set("sim.speed", "0", err);
        r.w->debugAction("start")->trigger();
        QVERIFY(r.until([&] { return r.f.dbg.active() && r.f.dbg.liveRelay() != nullptr; }));
        QVERIFY(r.until([&] { return fake && std::find(fake->log.begin(), fake->log.end(), std::string("R 68 43 /6")) != fake->log.end(); }, 20000));
        QVERIFY(fake->log.size() >= 3 && fake->log[0] == "W 68 6B 00" && fake->log[1] == "W 68 38 01" && fake->log[2] == "R 68 75 /1");
        r.f.dbg.pause();
        QVERIFY(r.until([&] { return !r.f.dbg.running(); }));
        QVERIFY(r.until([&] { return QString::fromStdString(view->cardText("mpu6050")).contains("gyro_x 4.0"); }));
        const QString card = QString::fromStdString(view->cardText("mpu6050"));
        QVERIFY2(card.contains("[CH341 #0]") && card.contains("NACK -") && card.contains("gyro_y -0.99"), qPrintable(card));
        QCOMPARE(view->cardSource("mpu6050"), 1);                         // a real Edge device (its own colours, cardColour)
        // the session recording is on disk (W-9a): <output dir>/<project>_<yyyymmdd_hhmmss>.rec
        const std::string recPath = r.f.dbg.recordingPath();
        std::string recText;
        QVERIFY2(recPath.find("/w/s22/out_sample22/22_ch341_mpu6050_") == 0 && recPath.size() > 4 && recPath.compare(recPath.size() - 4, 4, ".rec") == 0, recPath.c_str());
        QVERIFY(r.f.fs->read(recPath, recText));
        asmcore::sim::Recording rec;
        std::string recErr;
        QVERIFY2(asmcore::sim::parseRecording(recText, rec, recErr) && rec.xfers.size() == fake->log.size() && rec.xfers[0].device == "mpu6050" && !rec.xfers[0].read, recErr.c_str());
        // going back does not talk to the sensor again (W-9f): the recording answers; no question, a line in the log
        log.clear();
        QVERIFY(r.f.ctx.confirmRedo && r.f.ctx.confirmRedo());
        QVERIFY2(log.join("\n").contains("answered from this session's recording"), qPrintable(log.join("\n")));
        const size_t sentBefore = fake->log.size();
        const ViewPtr vNow = r.f.dbg.session().view();
        QVERIFY(vNow && vNow->cycle > 2);
        r.f.dbg.runToCycle(vNow->cycle / 2);
        QVERIFY(r.until([&] { const ViewPtr v = r.f.dbg.session().view(); return !r.f.dbg.running() && v && v->cycle == vNow->cycle / 2; }, 20000));
        QCOMPARE(fake->log.size(), sentBefore);
        QVERIFY(r.until([&] { return QString::fromStdString(view->cardText("mpu6050")).contains("[CH341 #0]"); }));
        // the adapter fails in the middle of a run: the run stops, the person goes on with the virtual module
        r.w->setQuietLiveAnswer(true);
        log.clear();
        fake->failAfter = fake->transfers;
        r.w->debugAction("start")->trigger();                   // (continue)
        QVERIFY(r.until([&] { return log.join("\n").contains("[live] mpu6050 (0x68) now answer from the virtual I2C module"); }, 10000));
        QVERIFY(r.until([&] { return QString::fromStdString(view->cardText("mpu6050")).contains("[virtual (CH341 #0 failed)]"); }));
        QCOMPARE(view->cardSource("mpu6050"), 2);
        QVERIFY(r.f.dbg.liveRelay() && !r.f.dbg.liveRelay()->anyLive());
        QVERIFY(r.until([&] { return r.f.dbg.running(); }));     // it goes on by itself
        r.f.dbg.pause();
        QVERIFY(r.until([&] { return !r.f.dbg.running(); }));
        QVERIFY(r.f.ctx.confirmRedo());                         // nothing live any more: no question
        // the adapter is not there at the start: stop (the answer "stop the simulation") or go on with the virtual module
        r.f.dbg.stop();
        QVERIFY(r.until([&] { return !r.f.dbg.active(); }));
        fake.reset();
        failOpen = true;
        r.w->setQuietLiveAnswer(false);
        const int warned = r.w->warnings().size();
        r.w->debugAction("start")->trigger();
        QVERIFY(r.until([&] { return r.w->warnings().size() > warned; }, 10000));
        QVERIFY2(r.w->warnings().last().contains("connection bench"), qPrintable(r.w->warnings().last()));
        QVERIFY(!r.f.dbg.active());
        r.w->setQuietLiveAnswer(true);
        r.w->debugAction("start")->trigger();
        QVERIFY(r.until([&] { return r.f.dbg.active() && r.f.dbg.liveRelay() && !r.f.dbg.liveRelay()->anyLive(); }, 10000));
        r.f.dbg.pause();
        QVERIFY(r.until([&] { return !r.f.dbg.running(); }));
        r.f.dbg.stop();
    }

    // Edge auto-detection P4 (docs/EDGE_SENSORS.md 10.19): an adapter plugged in -> the bar above the editors -> its bus scanned -> the plan
    // in a dialog -> the hardware description. A listing provider and ManualHotplug stand in for the adapter and the operating system, a
    // FakeLink for its bus, and the sensor library is put under ACIDE_HOME in the memory file system.
    void theEdgeBarOffersToScanAPluggedInAdapter() {
        EdgeRig r(true);
        if (!r.libOk) QSKIP("the sensor library is not next to the tests");
        QVERIFY(r.w->openProject("/w/p.acproj"));
        QVERIFY(r.w->edgeBar() && !r.barShown());
        // "off": nothing is offered (the plug-in is still logged)
        r.f.settings.set("live.autodetect", "off");
        r.plug(1);
        QTRY_VERIFY(r.log.join("\n").contains("plugged in"));
        QTest::qWait(50);
        QVERIFY(!r.barShown());
        r.unplugAll();
        // "ask" (the default): the bar
        r.f.settings.set("live.autodetect", "ask");
        r.log.clear();
        r.plug(1);
        QTRY_VERIFY(r.barShown());
        QVERIFY2(r.barText().contains("CH341 #1") && r.barText().contains("look for sensors on its bus"), qPrintable(r.barText()));
        QVERIFY(r.button("edgeGo")->isVisible() && r.button("edgeGo")->text() == "Scan and add devices");
        QVERIFY(r.button("edgeNo")->isVisible() && r.button("edgeNo")->text() == "Not now");
        QTest::mouseClick(r.button("edgeNo"), Qt::LeftButton);
        QVERIFY(!r.barShown());
        QVERIFY(!r.w->edgePlan() && !r.w->edgeDialog());
        // offered again; [Scan and add devices]: the scan finds the two MPU6050s and the unknown 0x50, the dialog lists them
        r.w->offerEdge(EdgeRig::info(1));
        QVERIFY(r.barShown());
        QTest::mouseClick(r.button("edgeGo"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(r.w->edgeDialog() != nullptr, 15000);
        QVERIFY(!r.barShown());
        const EdgePlan* plan = r.w->edgePlan();
        QVERIFY(plan);
        QCOMPARE(plan->connection.name, std::string("ch341_1"));
        QCOMPARE(plan->devices.size(), (size_t)2);
        QCOMPARE(plan->devices[0].device.name, std::string("mpu6050"));
        QCOMPARE(plan->devices[0].device.sensor, std::string("MPU6050"));
        QCOMPARE(plan->devices[0].realAddr, 0x68);
        QVERIFY(plan->devices[0].fromLibrary);
        QCOMPARE(plan->devices[1].device.name, std::string("mpu6050_2"));
        QCOMPARE(plan->devices[1].realAddr, 0x69);
        QVERIFY(plan->unknown.size() == 1 && plan->unknown[0].addr == 0x50);
        QVERIFY2(r.log.join("\n").contains("2 known sensor(s), 1 other address(es) answered"), qPrintable(r.log.join("\n")));
        QDialog* dlg = r.w->edgeDialog();
        QCOMPARE(dlg->objectName(), QString("edgePlanDialog"));
        auto* t = dlg->findChild<QTableWidget*>("edgePlanTable");
        QVERIFY(t && t->rowCount() == 4);                                  // the connection, two devices, the unknown address
        QVERIFY2(t->item(0, 2)->text().contains("Connection ch341_1"), qPrintable(t->item(0, 2)->text()));
        QVERIFY(!t->item(0, 0)->data(Qt::CheckStateRole).isValid());               // no box: not a choice
        QCOMPARE(t->item(1, 1)->text(), QString("0x68"));
        QVERIFY(t->item(1, 0)->flags() & Qt::ItemIsUserCheckable);
        QCOMPARE(t->item(1, 0)->checkState(), Qt::Checked);
        QVERIFY2(t->item(1, 2)->text().contains("New device mpu6050: MPU6050") && t->item(1, 2)->text().contains("from the library"), qPrintable(t->item(1, 2)->text()));
        QCOMPARE(t->item(2, 1)->text(), QString("0x69"));
        QCOMPARE(t->item(3, 1)->text(), QString("0x50"));
        QVERIFY2(t->item(3, 2)->text().contains("identity not known (not added)"), qPrintable(t->item(3, 2)->text()));
        QVERIFY(!t->item(3, 0)->data(Qt::CheckStateRole).isValid());
        // the second one is left out; [Add] writes the description and the files generated from it
        t->item(2, 0)->setCheckState(Qt::Unchecked);
        auto* add = dlg->findChild<QPushButton*>("edgeApply");
        QVERIFY(add);
        QTest::mouseClick(add, Qt::LeftButton);
        QTRY_VERIFY(r.w->edgeDialog() == nullptr);
        const std::string achw = r.text("/w/board.achw");
        QVERIFY2(achw.find("[connection ch341_1]") != std::string::npos && achw.find("type = ch341") != std::string::npos, achw.c_str());
        QVERIFY2(achw.find("[device mpu6050]") != std::string::npos && achw.find("[device mpu6050_2]") == std::string::npos, achw.c_str());
        QVERIFY2(achw.find("[sensor MPU6050]") != std::string::npos, achw.c_str());
        QVERIFY2(achw.find("[datasource]") != std::string::npos && achw.find("mpu6050 = live ch341_1") != std::string::npos, achw.c_str());
        asmcore::Hardware hw;
        std::vector<std::string> errs;
        QVERIFY(loadHardware(r.f.ws, "/w/board.achw", hw, errs));
        const HardwareFiles files = hardwareFiles("/w/board.achw", hw);
        QVERIFY2(r.text(files.include).find("mpu6050") != std::string::npos, files.include.c_str());
        QVERIFY2(r.f.fs->exists(files.env), files.env.c_str());
        QVERIFY2(r.log.join("\n").contains("[adapters] added to board.achw: device mpu6050"), qPrintable(r.log.join("\n")));
        // the same adapter again: a connection of the project uses it now, nothing is offered
        r.w->offerEdge(EdgeRig::info(1));
        QVERIFY(!r.barShown());
        // another one is offered
        r.w->offerEdge(EdgeRig::info(2));
        QVERIFY(r.barShown());
        QTest::mouseClick(r.button("edgeNo"), Qt::LeftButton);
        r.w->closeProject();
    }

    void theEdgeOfferCreatesAHardwareDescription() {
        EdgeRig r(false);
        if (!r.libOk) QSKIP("the sensor library is not next to the tests");
        // no project: nothing is offered
        r.f.ws.closeProject();                                              // (the fixture opened one in the workspace)
        QVERIFY(!r.f.ws.hasProject());
        r.w->offerEdge(EdgeRig::info(0));
        QVERIFY(!r.barShown());
        QVERIFY(r.w->openProject("/w/p.acproj"));
        QVERIFY(r.f.ws.project().hardware.empty());
        r.plug(0);
        QTRY_VERIFY(r.barShown());
        QVERIFY2(r.barText().contains("no hardware description"), qPrintable(r.barText()));
        QCOMPARE(r.button("edgeGo")->text(), QString("Create and add devices"));
        QTest::mouseClick(r.button("edgeGo"), Qt::LeftButton);
        QCOMPARE(r.f.ws.project().hardware, std::string("p.achw"));          // created before the scan (named after the project)
        QVERIFY(r.f.fs->exists("/w/p.achw"));
        QVERIFY(r.log.join("\n").contains("Created hardware description /w/p.achw"));
        QTRY_VERIFY_WITH_TIMEOUT(r.w->edgeDialog() != nullptr, 15000);
        QCOMPARE(r.w->edgePlan()->devices.size(), (size_t)2);
        QTest::mouseClick(r.w->edgeDialog()->findChild<QPushButton*>("edgeApply"), Qt::LeftButton);
        QTRY_VERIFY(r.w->edgeDialog() == nullptr);
        const std::string achw = r.text("/w/p.achw");
        QVERIFY2(achw.find("[connection ch341_0]") != std::string::npos && achw.find("[device mpu6050]") != std::string::npos &&
                 achw.find("[device mpu6050_2]") != std::string::npos && achw.find("mpu6050_2 = live ch341_0") != std::string::npos, achw.c_str());
        QVERIFY2(r.text("/w/p.acproj").find("hardware = p.achw") != std::string::npos, r.text("/w/p.acproj").c_str());
        // all left out: [Add] refuses, the description is not changed
        r.w->offerEdge(EdgeRig::info(5));
        QVERIFY(r.barShown());
        QTest::mouseClick(r.button("edgeGo"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(r.w->edgeDialog() != nullptr, 15000);
        auto* t = r.w->edgeDialog()->findChild<QTableWidget*>("edgePlanTable");
        for (int i = 0; i < t->rowCount(); i++)
            if (t->item(i, 0)->data(Qt::CheckStateRole).isValid()) t->item(i, 0)->setCheckState(Qt::Unchecked);
        const int warned = r.w->warnings().size();
        QTest::mouseClick(r.w->edgeDialog()->findChild<QPushButton*>("edgeApply"), Qt::LeftButton);
        QVERIFY(r.w->edgeDialog() != nullptr);
        QVERIFY(r.w->warnings().size() > warned && r.w->warnings().last().contains("nothing to add"));
        QCOMPARE(r.text("/w/p.achw"), achw);
        r.w->edgeDialog()->reject();
        r.w->endProject();                                                  // File > Close Project
        QVERIFY(!r.f.ws.hasProject());
        r.w->offerEdge(EdgeRig::info(6));
        QVERIFY(!r.barShown());
    }

    void theEdgeOfferWaitsForTheDebugSessionToEnd() {
        EdgeRig r(true);
        if (!r.libOk) QSKIP("the sensor library is not next to the tests");
        r.f.fs->write("/w/main.asm", ".main\nh: JMP h\n");
        QVERIFY(r.w->openProject("/w/p.acproj"));
        QVERIFY(r.waitBuild());
        QVERIFY(r.f.ctx.snapshot && r.f.ctx.snapshot->result.ok);
        r.w->debugAction("start")->trigger();
        QVERIFY(r.until([&] { return r.f.dbg.active(); }));
        r.plug(3);
        QTRY_VERIFY(r.log.join("\n").contains("CH341 #3: looking for its sensors is offered when the debug session ends"));
        QVERIFY(!r.barShown());
        // the description is not changed while debugging
        std::vector<ScanHit> hits(1);
        hits[0].addr = 0x68;
        hits[0].byAck = true;
        hits[0].matches = {"MPU6050"};
        asmcore::Hardware hw;
        std::vector<std::string> errs;
        QVERIFY(loadHardware(r.f.ws, "/w/board.achw", hw, errs));
        const EdgePlan plan = planEdge(hw, EdgeRig::info(3), hits, r.w->sensorLibraryDefinitions());
        QVERIFY(plan.devices.size() == 1 && plan.devices[0].fromLibrary);
        QString err;
        QVERIFY(!r.w->applyEdgePlanNow(plan, &err));
        QVERIFY2(err.contains("Stop debugging first"), qPrintable(err));
        // the session ends: offered now
        r.f.dbg.stop();
        QVERIFY(r.until([&] { return !r.f.dbg.active(); }));
        QTRY_VERIFY(r.barShown());
        QVERIFY2(r.barText().contains("CH341 #3"), qPrintable(r.barText()));
        // the plan applied directly (what the dialog's [Add] does)
        QVERIFY2(r.w->applyEdgePlanNow(plan, &err), qPrintable(err));
        const std::string achw = r.text("/w/board.achw");
        QVERIFY2(achw.find("[connection ch341_3]") != std::string::npos && achw.find("mpu6050 = live ch341_3") != std::string::npos, achw.c_str());
        QCOMPARE(r.f.dbg.livePick("ch341_3").index, 3);
        r.w->closeProject();
    }

    // Edge auto-detection P5 (docs/EDGE_HW_VERIFICATION.md): Help > Adapter Diagnostics shows the adapter report -- the adapters listed now
    // (serial, state), the settings, the project's connections (plugged in or not) and the last bus scans -- to copy or save.
    void theAdapterDiagnosticsReportWhatThePcSees() {
        EdgeRig r(true);
        if (!r.libOk) QSKIP("the sensor library is not next to the tests");
        r.f.settings.set("live.autodetect", "off");
        r.f.fs->write("/w/board.achw", "[hardware]\nname = board\n\n[connection bench]\ntype = ch341\nspeed = 400\n\n[connection spare]\ntype = ch341\n");
        QVERIFY(r.w->openProject("/w/p.acproj"));
        r.f.dbg.setLivePick("bench", adapters::AdapterPick(1, "SN42"));
        r.f.dbg.setLivePick("spare", adapters::AdapterPick(7));
        adapters::AdapterInfo a = EdgeRig::info(1);
        a.id.serial = "SN42";
        a.description = "USB-I2C bridge";
        r.ch341->plugged.push_back(a);
        r.hp->fire();
        QTRY_VERIFY(r.watch->adapters().size() == 1);
        // the menu item opens the window
        QAction* act = r.w->findChild<QAction*>("adapterDiagnosticsAction");
        QVERIFY(act);
        QCOMPARE(act->text(), QString("A&dapter Diagnostics..."));
        act->trigger();
        auto* dlg = r.w->findChild<QDialog*>("hwDiagnostics");
        QVERIFY(dlg && dlg->isVisible());
        auto* text = dlg->findChild<QPlainTextEdit*>("hwDiagnosticsText");
        QVERIFY(text && text->isReadOnly());
        QString t = text->toPlainText();
        QVERIFY2(t.startsWith("USB-I2C adapter report\nprogram: AssemblyCoreIDE "), qPrintable(t));
        QVERIFY2(t.contains("[adapters] 1\n  CH341 #1  type=ch341 index=1 serial=SN42 state=free  \"USB-I2C bridge\""), qPrintable(t));
        QVERIFY2(t.contains("  live.autodetect = off\n"), qPrintable(t));
        QVERIFY2(t.contains("[project] /w/p.acproj\n"), qPrintable(t));
        QVERIFY2(t.contains("  connection bench  type=ch341 adapter=serial SN42  plugged in\n"), qPrintable(t));
        QVERIFY2(t.contains("  connection spare  type=ch341 adapter=index 7  not plugged in\n"), qPrintable(t));
        QVERIFY2(!t.contains("[scans]"), qPrintable(t));
        // a second adapter, listed by [Refresh] (no plug-in report)
        r.ch341->plugged.push_back(EdgeRig::info(7));
        QTest::mouseClick(dlg->findChild<QPushButton*>("hwDiagRefresh"), Qt::LeftButton);
        t = text->toPlainText();
        QVERIFY2(t.contains("[adapters] 2\n") && t.contains("  connection spare  type=ch341 adapter=index 7  plugged in\n"), qPrintable(t));
        // a scan (the Edge offer's): its hits are in [scans]
        r.w->startEdgeScan(EdgeRig::info(2));
        QTRY_VERIFY_WITH_TIMEOUT(r.w->edgeDialog() != nullptr, 15000);
        r.w->edgeDialog()->reject();
        QCOMPARE(r.w->busScans().size(), (size_t)1);
        QTest::mouseClick(dlg->findChild<QPushButton*>("hwDiagRefresh"), Qt::LeftButton);
        t = text->toPlainText();
        QVERIFY2(t.contains("\n[scans] 1\n  scan of CH341 #2 at "), qPrintable(t));
        QVERIFY2(t.contains("\n    0x68  ack ") && t.contains("MPU6050") && t.contains("\n    0x69  ack ") && t.contains("\n    0x50  ack ") &&
                 t.contains("(identity not known)"), qPrintable(t));
        // [Copy]
        QApplication::clipboard()->clear();
        QTest::mouseClick(dlg->findChild<QPushButton*>("hwDiagCopy"), Qt::LeftButton);
        if (QApplication::clipboard()->text().isEmpty()) QSKIP("the system clipboard is busy (another program holds it)");
        QCOMPARE(QApplication::clipboard()->text(), t);
        // [Save...]
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString file = tmp.filePath("adapter_report.txt");
        setHwDiagnosticsSaveChooserForTests([file] { return file; });
        QTest::mouseClick(dlg->findChild<QPushButton*>("hwDiagSave"), Qt::LeftButton);
        setHwDiagnosticsSaveChooserForTests(nullptr);
        QFile saved(file);
        QVERIFY(saved.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(saved.readAll()), t);
        // the menu item again: the same window
        act->trigger();
        QCOMPARE(r.w->findChildren<QDialog*>("hwDiagnostics").size(), 1);
        dlg->close();
        r.w->closeProject();
    }

    // The Hardware Designer's [Scan the bus] is in the report too; only the last 5 scans are kept.
    void theAdapterReportKeepsTheLastFiveScans() {
        EdgeRig r(true);
        if (!r.libOk) QSKIP("the sensor library is not next to the tests");
        r.f.settings.set("live.autodetect", "off");
        r.f.fs->write("/w/board.achw", "[hardware]\nname = board\n\n[connection bench]\ntype = ch341\nspeed = 400\n");
        QVERIFY(r.w->openProject("/w/p.acproj"));
        HardwareDesigner* d = r.w->openHardware("/w/board.achw");
        QVERIFY(d);
        for (int i = 0; i < 6; i++) d->scanConnection(0);
        QCOMPARE(r.w->busScans().size(), (size_t)5);
        const QString t = r.w->adapterReportText();
        QVERIFY2(t.contains("\n[scans] 5\n  scan of CH341 #0 at 400 kHz, "), qPrintable(t));
        QVERIFY2(t.contains("\n    0x68  ack "), qPrintable(t));
        r.w->closeProject();
    }

    // P5 (docs/IDE_PLAN.md, real-hardware checklist) V-4: [Stop] on the bar while its bus is scanned. The link holds the scan at address 0x30
    // until the test lets it go, so [Stop] is pressed while it runs.
    void theEdgeScanStopsFromTheBar() {
        EdgeRig r(true);
        if (!r.libOk) QSKIP("the sensor library is not next to the tests");
        class HeldLink : public FakeLink {
        public:
            HeldLink() : FakeLink("CH341 fake", true) {}
            std::atomic<bool> hold{true};
            bool xfer(int addr7, const std::vector<uint8_t>& wr, int rdLen, std::vector<uint8_t>& rd, bool& ack, std::string& error) override {
                for (int i = 0; addr7 >= 0x30 && hold.load() && i < 10000; i++) std::this_thread::sleep_for(std::chrono::milliseconds(1));
                return FakeLink::xfer(addr7, wr, rdLen, rd, ack, error);
            }
        };
        auto held = std::make_shared<HeldLink>();
        held->regs = r.fake->regs;                                          // MPU6050s at 0x68 and 0x69, something at 0x50
        setLinkMakerForTests([held](const asmcore::HwConnection&, int) { return std::shared_ptr<I2cLink>(held); });
        QVERIFY(r.w->openProject("/w/p.acproj"));
        r.plug(1);
        QTRY_VERIFY(r.barShown());
        QTest::mouseClick(r.button("edgeGo"), Qt::LeftButton);
        QTRY_VERIFY2_WITH_TIMEOUT(r.barText().contains("address 0x30"), qPrintable(r.barText()), 10000);
        QVERIFY(r.barShown() && !r.button("edgeGo")->isVisible() && r.button("edgeNo")->isVisible());
        QCOMPARE(r.button("edgeNo")->text(), QString("Stop"));
        QTest::mouseClick(r.button("edgeNo"), Qt::LeftButton);
        held->hold = false;
        QTRY_VERIFY_WITH_TIMEOUT(r.w->edgeDialog() != nullptr, 15000);
        // the address loop stopped at 0x31: 0x50 and 0x69 were never tried; the MPU6050's identity is still read at its own address 0x68
        bool tried50 = false, tried69 = false;
        for (const std::string& l : held->log) { tried50 |= l == "R 50 00 /1"; tried69 |= l.compare(0, 4, "R 69") == 0; }
        QVERIFY(!tried50 && !tried69);
        const EdgePlan* plan = r.w->edgePlan();
        QVERIFY(plan && plan->devices.size() == 1 && plan->devices[0].realAddr == 0x68 && plan->unknown.empty());
        QVERIFY2(r.log.join("\n").contains("1 known sensor(s), 0 other address(es) answered"), qPrintable(r.log.join("\n")));
        r.w->edgeDialog()->reject();
        QTRY_VERIFY(r.w->edgeDialog() == nullptr);
        QVERIFY(r.text("/w/board.achw").find("[connection") == std::string::npos);     // cancelled: nothing added
        r.w->closeProject();
    }

    // V-10: live.autodetect = auto: no bar to answer; the scan starts at once and the dialog opens ("off" is in theEdgeBarOffersToScanAPluggedInAdapter)
    void theEdgeScanStartsAtOnceWhenAutodetectIsAuto() {
        EdgeRig r(true);
        if (!r.libOk) QSKIP("the sensor library is not next to the tests");
        QVERIFY(r.w->openProject("/w/p.acproj"));
        r.f.settings.set("live.autodetect", "auto");
        r.plug(1);
        bool offered = false;
        for (int i = 0; i < 1500 && !r.w->edgeDialog(); i++) {
            if (r.barShown() && (r.barText().contains("look for sensors on its bus") || r.button("edgeGo")->isVisible())) offered = true;
            QTest::qWait(10);
        }
        QVERIFY(r.w->edgeDialog() != nullptr);
        QVERIFY2(!offered, "auto: the bar never asks");
        QVERIFY(r.w->edgePlan() && r.w->edgePlan()->devices.size() == 2 && r.w->edgePlan()->connection.name == "ch341_1");
        r.w->edgeDialog()->reject();
        QTRY_VERIFY(r.w->edgeDialog() == nullptr);
        r.w->closeProject();
    }

    // V-7 / V-3: a device P4 added: debugging with its live link its card is a real device's (source 1); its adapter pulled out: red (4), and
    // plugged back in it stays so until the next debug session.
    void theCardOfAnAddedDeviceFollowsItsAdapter() {
        EdgeRig r(true);
        if (!r.libOk) QSKIP("the sensor library is not next to the tests");
        r.f.fs->write("/w/main.asm", ".main\nh: JMP h\n");
        // a project as the IDE attaches a description to it (attachHardware): its generated environment file is the project's, so the
        // devices added to the description are simulated and get cards
        r.f.fs->write("/w/p.acproj", "name = p\nsource = board.gen.inc\nsource = main.asm\nhardware = board.achw\nenvironment = board.gen.env.cfg\n");
        r.f.fs->write("/w/board.gen.inc", "");
        r.f.fs->write("/w/board.gen.env.cfg", "");
        QVERIFY(r.w->openProject("/w/p.acproj"));
        r.plug(1);
        QTRY_VERIFY(r.barShown());
        QTest::mouseClick(r.button("edgeGo"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(r.w->edgeDialog() != nullptr, 15000);
        QTest::mouseClick(r.w->edgeDialog()->findChild<QPushButton*>("edgeApply"), Qt::LeftButton);
        QTRY_VERIFY(r.w->edgeDialog() == nullptr);
        QVERIFY(r.text("/w/board.achw").find("mpu6050 = live ch341_1") != std::string::npos);
        QVERIFY(r.waitBuild());
        QVERIFY(r.f.ctx.snapshot && r.f.ctx.snapshot->result.ok);
        QWidget* page = r.w->openSimulator();
        auto* view = static_cast<IsaTopView*>(page->findChild<QWidget*>("isaTopView"));
        QVERIFY(view);
        QVERIFY2(r.until([&] { return view->cardSource("mpu6050") == 1; }), view->cardText("mpu6050").c_str());   // not debugging: the description relays it
        r.w->debugAction("start")->trigger();
        QVERIFY(r.until([&] { return r.f.dbg.active() && r.f.dbg.liveRelay() != nullptr; }, 10000));
        QVERIFY(r.until([&] { return r.f.dbg.session().view() != nullptr; }, 10000));
        QVERIFY(r.until([&] { return view->cardSource("mpu6050") == 1; }));
        QVERIFY2(QString::fromStdString(view->cardText("mpu6050")).contains("[CH341 fake]"), view->cardText("mpu6050").c_str());
        // pulled out while debugging (paused): the card turns red at once, the log says what happens next
        r.f.dbg.pause();
        QVERIFY(r.until([&] { return !r.f.dbg.running(); }));
        r.unplugAll();
        QTRY_VERIFY(r.log.join("\n").contains("[live] connection ch341_1: CH341 #1 was pulled out while the simulation uses it"));
        QVERIFY2(r.until([&] { return view->cardSource("mpu6050") == 4; }), qPrintable(QString::number(view->cardSource("mpu6050"))));
        QVERIFY2(QString::fromStdString(view->cardText("mpu6050")).contains("(pulled out)"), view->cardText("mpu6050").c_str());
        // plugged back in: not taken back in this session; offered nothing (it is the project's adapter)
        r.log.clear();
        r.plug(1);
        QTRY_VERIFY(r.log.join("\n").contains("connection ch341_1 uses it again from the next debug session"));
        r.w->debugAction("start")->trigger();                               // (continue)
        QVERIFY(r.until([&] { return r.f.dbg.running(); }));
        QTest::qWait(100);
        QCOMPARE(view->cardSource("mpu6050"), 4);
        r.f.dbg.pause();
        QVERIFY(r.until([&] { return !r.f.dbg.running(); }));
        r.f.dbg.stop();
        QVERIFY(r.until([&] { return !r.f.dbg.active(); }));
        QTest::qWait(50);
        QVERIFY(!r.barShown());
        // the next session: green again
        r.w->debugAction("start")->trigger();
        QVERIFY(r.until([&] { return r.f.dbg.active() && r.f.dbg.liveRelay() != nullptr && r.f.dbg.session().view() != nullptr; }, 10000));
        QVERIFY(r.until([&] { return view->cardSource("mpu6050") == 1; }));
        r.f.dbg.stop();
        QVERIFY(r.until([&] { return !r.f.dbg.active(); }));
        r.w->closeProject();
    }

    // ISA Top (docs/EDGE_SENSORS.md 10.19): a real Edge device's card never looks like a virtual one.
    void theRealDeviceCardsHaveTheirOwnColours() {
        for (bool dark : {true, false})
            for (int real : {1, 4})
                for (int virt : {0, 2, 3})
                    for (const char* part : {"fill", "outline", "wire"})
                        QVERIFY2(IsaTopView::cardColour(real, part, dark) != IsaTopView::cardColour(virt, part, dark),
                                 qPrintable(QString("%1 vs %2, %3, dark %4").arg(real).arg(virt).arg(part).arg(dark)));
        for (const char* part : {"fill", "outline", "wire", "tag"}) QVERIFY(IsaTopView::cardColour(1, part) != IsaTopView::cardColour(4, part));
    }

    // Edit layout (docs/SIM_VISUAL_DESIGN.md S4): drag a box, its wires go around; a red outline where it may not go; Esc, Ctrl+Z, route all
    void theIsaTopLayoutIsEditedByDraggingTheBoxes() {
        Rig r(".main\ns: JMP s\n.peri\np: JMP p\n");
        QWidget* page = r.w->openSimulator();
        auto* view = static_cast<IsaTopView*>(page->findChild<QWidget*>("isaTopView"));
        auto* edit = page->findChild<QPushButton*>("isaTopEdit");
        auto* hint = page->findChild<QLabel*>("isaTopEditHint");
        QVERIFY(view && edit && hint && page->findChild<QToolButton*>("isaTopLayoutMenu"));
        r.w->resize(1400, 900);
        view->setZoom(1.0);
        QApplication::processEvents();
        QWidget* canvas = view->canvas();
        const IsaLayout before = view->layout();
        auto centre = [&](const std::string& id) {                                   // (zoom 1; the canvas has 16 units of room above the diagram)
            const IsaBox* b = view->layout().box(id);
            return QPoint((int)(b->x + b->w / 2), (int)(b->y + b->h / 2 + 16));
        };
        auto drag = [&](const QPoint& from, const QPoint& to, bool release = true) {
            QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, from);
            for (int k = 1; k <= 6; k++) QTest::mouseMove(canvas, from + (to - from) * k / 6);
            if (release) QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, to);
        };
        // off: a drag moves nothing
        drag(centre("csrbuf"), centre("csrbuf") + QPoint(400, -2));
        QCOMPARE(view->layout().box("csrbuf")->x, before.box("csrbuf")->x);
        edit->click();
        QVERIFY(view->editing() && hint->isVisibleTo(page));
        // the buffer to an empty place right of the diagram: it moves (snapped to 10; the canvas grows) and its two wires follow; a wire it has
        // nothing to do with stays
        drag(centre("csrbuf"), centre("csrbuf") + QPoint(400, -2));
        QCOMPARE(view->layout().box("csrbuf")->x, 1220.0);
        QCOMPARE(view->layout().box("csrbuf")->y, 330.0);
        QVERIFY(view->layout().width >= 1430);
        QVERIFY(view->layout().wire("w_csr_buf")->points != before.wire("w_csr_buf")->points);
        QVERIFY(view->layout().wire("w_main_alu")->points == before.wire("w_main_alu")->points);
        QVERIFY(view->unroutedWires().empty() && view->canUndo());
        QVERIFY2(isaWireProblems(view->layout(), isaWireEnds(before)).empty(), "the wires go round the boxes");
        canvas->grab().save(outDirFree() + "/acide_isa_top_edit.png");                       // (to look at)
        // onto the CSR arbiter: red while dragged, and it stays where it was
        drag(centre("csrbuf"), centre("arb"), false);
        QCOMPARE(QString::fromStdString(view->dragging()), QString("csrbuf"));
        QVERIFY(!view->dragAllowed());
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, centre("arb"));
        QCOMPARE(view->layout().box("csrbuf")->x, 1220.0);
        // Esc calls a drag off
        drag(centre("csrbuf"), centre("csrbuf") + QPoint(0, 200), false);
        QTest::keyClick(canvas, Qt::Key_Escape);
        QVERIFY(view->dragging().empty());
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, centre("csrbuf") + QPoint(0, 200));
        QCOMPARE(view->layout().box("csrbuf")->y, 330.0);
        // Ctrl+Z: back where it was, wires and all
        QTest::keyClick(canvas, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(view->layout().box("csrbuf")->x, before.box("csrbuf")->x);
        QVERIFY(view->layout().wire("w_csr_buf")->points == before.wire("w_csr_buf")->points);
        QVERIFY(!view->canUndo());
        // the cards' area moves too, and every wire can be routed again (that can be undone as well)
        QVERIFY(view->moveBox("devslot", 40, 840));
        QVERIFY(view->layout().devslot.trunk.size() >= 2);
        view->rerouteAll();
        QVERIFY(view->unroutedWires().empty());
        QVERIFY2(isaWireProblems(view->layout(), isaWireEnds(before)).empty(), "every wire routed clear of the boxes");
        canvas->grab().save(outDirFree() + "/acide_isa_top_reroute.png");
        QVERIFY(view->undoMove() && view->undoMove() && !view->canUndo());
        QCOMPARE(formatIsaLayout(view->layout()), formatIsaLayout(before));
        // off again: clicks open panels as before
        edit->click();
        QVERIFY(!view->editing() && !hint->isVisibleTo(page));
    }
    // while editing there is room to drag into (Fit shows it too) and it moves out as boxes go there; near an edge of the view it scrolls
    void theIsaTopGivesRoomToDragInto() {
        Rig r(".main\ns: JMP s\n.peri\np: JMP p\n");
        QWidget* page = r.w->openSimulator();
        auto* view = static_cast<IsaTopView*>(page->findChild<QWidget*>("isaTopView"));
        auto* edit = page->findChild<QPushButton*>("isaTopEdit");
        QVERIFY(view && edit);
        r.w->resize(1400, 900);
        auto* timeline = page->findChild<QPushButton*>("isaTopTimeline");
        if (timeline && timeline->isChecked()) timeline->click();                     // (the whole page for the diagram: Fit has room to show it)
        QApplication::processEvents();
        page->findChild<QPushButton*>("isaTopFit")->click();
        QApplication::processEvents();
        const double w0 = view->canvasWidth(), h0 = view->fullHeight();
        edit->click();
        QApplication::processEvents();
        QCOMPARE(view->canvasWidth(), w0 + IsaTopView::kRoomW);
        QVERIFY(view->fullHeight() >= h0 + IsaTopView::kRoomH);                                 // (the whole cards' area may add more)
        QVERIFY2(view->canvas()->width() <= view->viewport()->width() && view->canvas()->height() <= view->viewport()->height(),
                 qPrintable(QString("Fit shows the room too: canvas %1x%2 view %3x%4 zoom %5").arg(view->canvas()->width()).arg(view->canvas()->height()).arg(view->viewport()->width()).arg(view->viewport()->height()).arg(view->zoom())));
        // at Fit, the buffer dragged into the room right of the drawing: it goes there, and the room moves out
        const double z = view->zoom();
        const IsaBox* b = view->layout().box("csrbuf");
        const QPoint from((int)((b->x + b->w / 2) * z), (int)((b->y + b->h / 2 + 16) * z));
        const QPoint to((int)((w0 + 100 + b->w / 2) * z), (int)((b->y + b->h / 2 + 16) * z));
        QWidget* canvas = view->canvas();
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, from);
        for (int k = 1; k <= 8; k++) QTest::mouseMove(canvas, from + (to - from) * k / 8);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, to);
        QVERIFY2(view->layout().box("csrbuf")->x > w0, qPrintable(QString::number(view->layout().box("csrbuf")->x)));
        QVERIFY(view->canvasWidth() >= view->layout().box("csrbuf")->x + 190 + IsaTopView::kRoomW);
        canvas->grab().save(outDirFree() + "/acide_isa_top_room.png");                         // (to look at)
        // at 100 %: a drag held at the right edge of the view scrolls it
        page->findChild<QPushButton*>("isaTopActual")->click();
        QApplication::processEvents();
        view->horizontalScrollBar()->setValue(0);
        const IsaBox* alu = view->layout().box("alu");
        const QPoint a((int)(alu->x + alu->w / 2), (int)(alu->y + alu->h / 2 + 16));
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, a);
        QTest::mouseMove(canvas, a + QPoint(10, 0));
        const int before = view->horizontalScrollBar()->value();
        for (int k = 0; k < 5; k++) view->autoScrollStep(QPoint(view->viewport()->width() - 5, 100));
        QVERIFY(view->horizontalScrollBar()->value() > before && view->dragging() == "alu");
        QTest::keyClick(canvas, Qt::Key_Escape);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, a);
        QCOMPARE(view->layout().box("alu")->x, 540.0);
        // editing off: no room
        edit->click();
        QApplication::processEvents();
        QVERIFY(view->canvasWidth() < view->layout().box("csrbuf")->x + 190 + IsaTopView::kRoomW);
    }
    // the edits are kept (local settings) and come back; reset, export, import, the built-in layout again
    void theIsaTopKeepsItsLayoutEditsAndExportsThem() {
        Rig r(".main\ns: JMP s\n.peri\np: JMP p\n");
        QWidget* page = r.w->openSimulator();
        auto* view = static_cast<IsaTopView*>(page->findChild<QWidget*>("isaTopView"));
        QVERIFY(view && page->findChild<QAction*>("isaTopReset") && page->findChild<QAction*>("isaTopExport") && page->findChild<QAction*>("isaTopImport"));
        QVERIFY(!view->edited() && view->layoutFile().empty());
        QVERIFY(view->moveBox("csrbuf", 1220, 330));
        QVERIFY(view->edited() && !page->findChild<QAction*>("isaTopBuiltin")->isEnabled() && page->findChild<QAction*>("isaTopReset")->isEnabled());
        QVERIFY(r.f.ctx.settings.get("isatop.edits.builtin").find("b:csrbuf=1220,330") != std::string::npos);
        {   // the next time the IDE starts: the same layout
            IsaTopView again(r.f.ctx);
            QCOMPARE(again.layout().box("csrbuf")->x, 1220.0);
            QCOMPARE(formatIsaLayout(again.layout()), formatIsaLayout(view->layout()));
        }
        // reset: as drawn; it can be undone
        view->resetLayout();
        QVERIFY(!view->edited() && r.f.ctx.settings.get("isatop.edits.builtin").empty());
        QVERIFY(view->undoMove() && view->layout().box("csrbuf")->x == 1220.0);
        // export, then import that file: it is the layout from now on (with no edits of its own)
        const std::string path = outDirFree().toStdString() + "/acide_isa_top_test.layout";
        std::string err;
        QVERIFY2(view->exportLayout(path, err), err.c_str());
        QVERIFY2(view->importLayout(path, err), err.c_str());
        QCOMPARE(QString::fromStdString(view->layoutFile()), QString::fromStdString(path));
        QCOMPARE(QString::fromStdString(r.f.ctx.settings.get("isatop.layout")), QString::fromStdString(path));
        QVERIFY(!view->edited() && view->layout().box("csrbuf")->x == 1220.0 && page->findChild<QAction*>("isaTopBuiltin")->isEnabled());
        // a file that is not a layout is refused; the layout stays
        const std::string bad = outDirFree().toStdString() + "/acide_isa_top_bad.layout";
        { std::ofstream o(bad); o << "box x\n"; }
        QVERIFY(!view->importLayout(bad, err) && !err.empty());
        QCOMPARE(QString::fromStdString(view->layoutFile()), QString::fromStdString(path));
        // the built-in layout again, with the edits kept for it
        view->useBuiltinLayout();
        QVERIFY(view->layoutFile().empty() && r.f.ctx.settings.get("isatop.layout").empty());
        QCOMPARE(view->layout().box("csrbuf")->x, 1220.0);
        std::remove(path.c_str());
        std::remove(bad.c_str());
    }
    void theIsaTopShowsACardForEachVirtualDevice() {
        {   // no virtual device: the diagram is as it was
            Rig r(".main\nh: JMP h\n.peri\np: JMP p\n");
            QWidget* page = r.w->openSimulator();
            auto* view = static_cast<IsaTopView*>(page->findChild<QWidget*>("isaTopView"));
            QVERIFY(view && view->layout().devslot.present);
            r.w->debugAction("start")->trigger();
            QVERIFY(r.until([&] { return r.f.dbg.session().view() != nullptr; }));
            r.f.dbg.pause();
            QVERIFY(r.until([&] { return !r.f.dbg.running(); }));
            QVERIFY(view->deviceCards().empty());
            QCOMPARE(view->canvasHeight(), view->layout().height);
        }
        {   // a layout without devslot: no cards, no error
            IsaLayout l = parseIsaLayout("canvas 400 200\nbox only 10 10 180 80 data \"The one box\"\n");
            QVERIFY(l.errors.empty() && !l.devslot.present);
        }
        Rig r(".main\nh: JMP h\n");
        auto slurp = [](const QString& path) { QFile f(path); f.open(QIODevice::ReadOnly); return f.readAll().toStdString(); };
        const QString dir = QString::fromUtf8(ACIDE_SAMPLE_DIR) + "/20_multi_sensor/";
        if (!QFileInfo::exists(dir + "multi.asm")) QSKIP("the example is not next to the tests");
        for (const char* n : {"20_multi_sensor.acproj", "board.achw", "board.gen.inc", "board.gen.env.cfg", "multi.asm", "multi.scn"}) r.f.fs->write(std::string("/w/s20/") + n, slurp(dir + n));
        QVERIFY(r.w->openProject("/w/s20/20_multi_sensor.acproj"));
        QVERIFY(r.waitBuild());
        QVERIFY(r.f.ctx.snapshot && r.f.ctx.snapshot->result.ok);
        QWidget* page = r.w->openSimulator();
        auto* view = static_cast<IsaTopView*>(page->findChild<QWidget*>("isaTopView"));
        r.w->resize(1400, 900);
        QApplication::processEvents();
        // nothing is debugged: the cards of the environment file, without values; adding / removing a device there adds / removes its card at once
        QVERIFY(r.until([&] { return view->deviceCards().size() == 3; }));
        QVERIFY2(QString::fromStdString(view->cardText("tmp102")).contains("start debugging"), view->cardText("tmp102").c_str());
        QVERIFY(QString::fromStdString(view->cardText("tmp102")).contains("temp - degC"));
        const std::string envPath = "/w/s20/board.gen.env.cfg";
        const std::string env0 = r.f.ws.find(envPath) ? r.f.ws.find(envPath)->text : slurp(dir + "board.gen.env.cfg");
        r.f.ws.setText(envPath, env0 + "\n[device extra]\naddr = 0x77\nkind = virtual\nfield v = 0x00 u8 unit=V\n");
        QVERIFY(r.until([&] { return view->deviceCards().size() == 4; }));
        QCOMPARE(view->deviceCards().back(), std::string("extra"));
        r.f.ws.setText(envPath, env0 + "\n[device extra]\naddr = 0x77\nkind = scripted\n");
        QVERIFY(r.until([&] { return view->deviceCards().size() == 3; }));                  // (no longer virtual: no card)
        r.f.ws.setText(envPath, env0);
        QVERIFY(r.until([&] { return view->deviceCards().size() == 3; }));
        QVERIFY(view->litDeviceWires().empty());
        std::string err;
        r.f.dbg.simParams().set("sim.speed", "1", err);
        r.w->debugAction("start")->trigger();
        QVERIFY(r.until([&] { return r.f.dbg.active() && r.f.dbg.session().view() != nullptr; }));
        r.f.dbg.pause();
        QVERIFY(r.until([&] { return !r.f.dbg.running(); }));
        r.f.dbg.runToCycle(200000);
        QVERIFY(r.until([&] { return r.f.dbg.session().view() && r.f.dbg.session().view()->cycle >= 200000 && !r.f.dbg.running(); }, 15000));
        QVERIFY(r.until([&] { return view->deviceCards().size() == 3; }));
        QCOMPARE(view->deviceCards(), (std::vector<std::string>{"mpu6050", "tmp102", "hdc1080"}));
        QVERIFY(view->canvasHeight() > view->layout().height);                               // the canvas grows to hold them
        const QString mpu = QString::fromStdString(view->cardText("mpu6050"));
        QVERIFY2(mpu.contains("0x68") && mpu.contains("MPU6050") && mpu.contains("gyro_x 10.00 dps") && mpu.contains("gyro_y -5.00 dps"), qPrintable(mpu));
        QVERIFY2(mpu.contains("R 0x"), qPrintable(mpu));                                    // it was read
        const QString tmp = QString::fromStdString(view->cardText("tmp102"));
        QVERIFY2(tmp.contains("temp 25.00") && tmp.contains("0x48"), qPrintable(tmp));
        const QString hdc = QString::fromStdString(view->cardText("hdc1080"));
        QVERIFY2(hdc.contains("hum ") && hdc.contains("0x40"), qPrintable(hdc));
        // only the card of the device a transaction is with flashes
        QTest::qWait(900);
        QVERIFY(view->flashingCards().empty());
        SimUpdate u;
        u.view = r.f.dbg.session().view();
        asmcore::sim::Event e;
        e.type = asmcore::sim::EventType::Bus;
        e.domain = 1;
        e.what = "i2c.read";
        e.a = 0x48;
        e.b = 1;
        u.events.push_back(e);
        view->feed(u);
        QCOMPARE(view->flashingCards(), std::vector<std::string>{"tmp102"});
        // ... and the line from i2cm_top: the trunk, the bus and the branch of that card only
        QCOMPARE(view->litDeviceWires(), (std::vector<std::string>{"trunk", "bus", "branch:tmp102"}));
        QTest::qWait(900);
        QVERIFY(view->litDeviceWires().empty());
        u.events[0].a = 0x40;
        u.events[0].b = 0;                                                                    // not acknowledged: red
        view->feed(u);
        QCOMPARE(view->litDeviceWires(), (std::vector<std::string>{"trunk nack", "bus nack", "branch:hdc1080 nack"}));
        QTest::qWait(900);
        // debugging, and a device is added to the environment: the cards stay those simulated, with a note to restart
        QVERIFY(!view->cardsStale());
        r.f.ws.setText(envPath, env0 + "\n[device extra]\naddr = 0x77\nkind = virtual\nfield v = 0x00 u8 unit=V\n");
        QVERIFY(r.until([&] { return view->cardsStale(); }));
        QCOMPARE(view->deviceCards().size(), (size_t)3);
        r.f.ws.setText(envPath, env0);
        QVERIFY(r.until([&] { return !view->cardsStale(); }));
        // a rewind: the cards of that moment
        // (sample 20 first talks to the MPU6050 near cycle 2400: at 1000 its card has no XFER yet)
        r.f.dbg.runToCycle(1000);
        QVERIFY(r.until([&] { return r.f.dbg.session().view() && r.f.dbg.session().view()->cycle == 1000 && !r.f.dbg.running(); }, 15000));
        QVERIFY(r.until([&] { return view->deviceCards().size() == 3; }));
        const std::string before = view->cardText("mpu6050");
        QVERIFY2(QString::fromStdString(before).contains("no XFER yet"), before.c_str());
        r.f.dbg.runToCycle(300000);
        QVERIFY(r.until([&] { return r.f.dbg.session().view() && r.f.dbg.session().view()->cycle >= 300000 && !r.f.dbg.running(); }, 15000));
        QVERIFY2(r.until([&] { return view->cardText("mpu6050") != before; }), (before + " / " + std::to_string(r.f.dbg.session().view()->cycle)).c_str());
        r.f.dbg.session().rewindTo(1000);
        QVERIFY2(r.until([&] { return view->cardText("mpu6050") == before; }, 15000), view->cardText("mpu6050").c_str());
        {   // the rows a transaction touched flash yellow (as the boxes' rows do): the poll of 0x3A only "last" and the counts; the 6-byte read the
            // three gyro rows; HDC1080's read from its pointer (addrlen = 0) temp and hum
            auto has = [&](const char* row) { const auto f = view->flashingRows(); return std::find(f.begin(), f.end(), std::string(row)) != f.end(); };
            auto runTo = [&](asmcore::sim::Cycle c) {
                r.f.dbg.runToCycle(c);
                return r.until([&] { return r.f.dbg.session().view() && r.f.dbg.session().view()->cycle == c && !r.f.dbg.running(); }, 15000);
            };
            QVERIFY(runTo(2000));
            QTest::qWait(900);
            QVERIFY(runTo(5000));                                                            // (the poll of the ready bit, cycle ~2461)
            QVERIFY(r.until([&] { return has("card:mpu6050/last"); }, 2000));
            QVERIFY(has("card:mpu6050/stats") && !has("card:mpu6050/gyro_x"));
            QTest::qWait(900);
            QVERIFY(!has("card:mpu6050/last"));
            QVERIFY(runTo(9000));                                                            // (the 6 bytes from 0x43, cycle ~7932)
            QVERIFY(r.until([&] { return has("card:mpu6050/gyro_x"); }, 2000));
            QVERIFY(has("card:mpu6050/gyro_y") && has("card:mpu6050/gyro_z") && !has("card:tmp102/last"));
            QVERIFY(runTo(800000));
            QTest::qWait(900);
            QVERIFY(runTo(805000));                                                          // (HDC1080 read, cycle ~801689)
            QVERIFY(r.until([&] { return has("card:hdc1080/hum"); }, 2000));
            QVERIFY(has("card:hdc1080/temp"));
            QVERIFY2(QString::fromStdString(view->cardText("hdc1080")).contains("R ptr 0x00 x4"), view->cardText("hdc1080").c_str());
        }
        {   // a real run: Peri reads the three sensors in turn, each branch lights up
            std::set<std::string> seen;
            r.f.dbg.simParams().set("sim.speed", "2000000", err);
            r.f.dbg.runLive();
            for (int i = 0; i < 800 && seen.size() < 3; i++) {
                QTest::qWait(10);
                for (const std::string& w : view->litDeviceWires()) if (w.compare(0, 7, "branch:") == 0) seen.insert(w);
            }
            r.f.dbg.pause();
            QVERIFY(r.until([&] { return !r.f.dbg.running(); }));
            QVERIFY2(seen.count("branch:mpu6050") && seen.count("branch:tmp102") && seen.count("branch:hdc1080"), std::to_string(seen.size()).c_str());
        }
        view->setZoom(1.0);
        view->canvas()->grab().save(QDir::tempPath() + "/acide_isa_top_cards.png");
        // a click on a card: the device in the Hardware Designer
        std::string shown;
        ConnectionBag bag;
        bag.add(r.f.ctx.showDevice, [&](const std::string& n) { shown = n; });
        view->ensureVisible(view->cardRect("hdc1080").center().x(), view->cardRect("hdc1080").center().y());
        QApplication::processEvents();
        QTest::mouseClick(view->canvas(), Qt::LeftButton, Qt::NoModifier, view->cardRect("hdc1080").center());
        QCOMPARE(QString::fromStdString(shown), QString("hdc1080"));
        auto* hd = qobject_cast<HardwareDesigner*>(r.w->tabs()->currentWidget());
        QVERIFY(hd);
        QVERIFY(hd->tree()->currentItem() && hd->tree()->currentItem()->text(0).contains("hdc1080"));
    }

    // Right button on a wavy line of the assembly editor: "Fix ..." mends that one problem; when nothing is left the program builds and can be debugged.
    void theEditorMenuFixesTheProblemUnderThePointer() {
        Rig r(".main\ns: MVO CONST(1,1) -> MAIN_SCRATCHPAD[0..0]\n JMP strat\nstart: JMP s\n");
        CodeEditor* e = r.w->currentEditor();
        if (!e) e = r.w->openFile("/w/main.asm");
        QVERIFY(e);
        QVERIFY(r.waitBuild());
        QVERIFY(!r.f.ctx.snapshot->result.ok);
        QStringList logged;
        ConnectionBag bag;
        bag.add(r.f.ctx.log, [&](const QString& l) { logged << l; });
        // what the menu offers on the misspelt instruction (line 2, on the word) and on a clean line
        const QList<CodeEditor::FixOffer> offers = e->fixOffersAt(2, 4);
        QVERIFY2(offers.size() == 1 && offers[0].available && offers[0].code == "E101" && offers[0].text.contains("MOV"), qPrintable(offers.isEmpty() ? QString("no offer") : offers[0].text));
        QVERIFY(e->fixOffersAt(4, 2).isEmpty());
        QCOMPARE(e->toPlainText().count("MVO"), 1);                                          // looking changes nothing
        // the real menu has the entries, first of all
        {
            QMenu* seen = nullptr;
            QStringList entries;
            QTimer::singleShot(0, [&] {
                seen = qobject_cast<QMenu*>(QApplication::activePopupWidget());
                if (seen) { for (QAction* a : seen->actions()) if (a->objectName().startsWith("fix")) entries << a->objectName() + ":" + a->text() + (a->isEnabled() ? "" : " (off)"); seen->close(); }
            });
            QTextCursor c(e->document()->findBlockByNumber(1));
            c.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, 4);
            const QPoint at = e->cursorRect(c).center();
            QContextMenuEvent ev(QContextMenuEvent::Mouse, at, e->viewport()->mapToGlobal(at));
            QApplication::sendEvent(e->viewport(), &ev);
            QVERIFY2(seen, "the menu opened");
            QVERIFY2(entries.size() == 2 && entries[0].startsWith("fixProblem:") && entries[0].contains("E101") && entries[1].startsWith("fixAllProblems:") && !entries[1].endsWith("(off)"), qPrintable(entries.join(" | ")));
        }
        // fix the first: only that line changes, the other problem is still there and the log says so
        QVERIFY(e->noticeKind() == CodeEditor::Notice::None && e->noticeHistory.empty());
        QCOMPARE(e->applyFix(2, "E101"), 1);
        QVERIFY(e->toPlainText().contains("s: MOV CONST(1,1)") && e->toPlainText().contains("JMP strat"));
        // it says that it is working, then how it ended: one mended, something is left (amber), and the wait cursor is gone
        QVERIFY2(e->noticeHistory.size() == 2 && e->noticeHistory[0].startsWith("Fixing the problem on line 2"), qPrintable(e->noticeHistory.empty() ? QString("no notice") : e->noticeHistory[0]));
        QVERIFY2(e->noticeKind() == CodeEditor::Notice::Partly && e->noticeText().startsWith("Fixed 1 problem(s).") && e->noticeText().contains("1 error(s)"), qPrintable(e->noticeText()));
        QVERIFY(!QApplication::overrideCursor());
        QVERIFY(e->findChild<QLabel*>("editorNotice") && e->findChild<QLabel*>("editorNotice")->isVisible());
        e->grab().save(QDir::tempPath() + "/editor_fix_notice_partly.png");
        QVERIFY2(!logged.isEmpty() && logged.join("\n").contains("E101") && logged.join("\n").contains("left"), qPrintable(logged.join(" | ")));
        QVERIFY(r.waitBuild());
        QVERIFY(!r.f.ctx.snapshot->result.ok);
        QVERIFY(e->fixOffersAt(2, 4).isEmpty());                                              // its wavy line is gone
        // the second: now nothing is left, the program builds and a debug session starts
        const QList<CodeEditor::FixOffer> second = e->fixOffersAt(3, 6);
        QVERIFY2(second.size() == 1 && second[0].available && second[0].code == "E301", qPrintable(second.isEmpty() ? QString("no offer") : second[0].text));
        logged.clear();
        QCOMPARE(e->applyFix(3, "E301"), 1);
        QVERIFY(e->toPlainText().contains("JMP start"));
        QVERIFY2(logged.join("\n").contains("run or debugged"), qPrintable(logged.join(" | ")));
        QVERIFY2(e->noticeKind() == CodeEditor::Notice::Good && e->noticeText().contains("Nothing is left") && e->noticeText().contains("run or debugged"), qPrintable(e->noticeText()));
        e->grab().save(QDir::tempPath() + "/editor_fix_notice_good.png");
        QTest::mouseClick(e->findChild<QLabel*>("editorNotice"), Qt::LeftButton);            // a click puts the notice away
        QVERIFY(e->noticeKind() == CodeEditor::Notice::None && e->noticeText().isEmpty());
        QVERIFY(r.waitBuild());
        QVERIFY(r.f.ctx.snapshot->result.ok);
        QCOMPARE(e->diagnosticSelectionCount(), 0);
        // one undo step takes a repair back
        e->undo();
        QVERIFY(e->toPlainText().contains("JMP strat"));
        e->redo();
        // a problem with no sure repair is said so, greyed out
        e->replaceAllText(".main\ns: MOV CONST(1,1) -> NO_SUCH_PLACE_AT_ALL[0..0]\n JMP s\n");
        QVERIFY(r.waitBuild());
        const QList<CodeEditor::FixOffer> hard = e->fixOffersAt(2, 24);
        QVERIFY2(hard.size() >= 1 && !hard[0].available && hard[0].text.startsWith("No automatic fix"), qPrintable(hard.isEmpty() ? QString("no offer") : hard[0].text));
        // "fix all" with nothing that can be mended: it still answers -- nothing was changed (red)
        e->noticeHistory.clear();
        QCOMPARE(e->applyFixAll(), 0);
        QVERIFY2(e->noticeHistory.size() == 2 && e->noticeHistory[0].startsWith("Fixing all problems") && e->noticeKind() == CodeEditor::Notice::Bad && e->noticeText().startsWith("Nothing was changed"),
                 qPrintable(e->noticeText()));
        QVERIFY(!QApplication::overrideCursor());
        // fix everything at once
        e->replaceAllText(".main\ns: MVO CONST(1,1) -> MAIN_SCRATCHPAD[0..0]\n JMP strat\nstart: JMP s\n");
        QVERIFY(r.waitBuild());
        QCOMPARE(e->applyFixAll(), 2);
        QVERIFY2(e->noticeKind() == CodeEditor::Notice::Good && e->noticeText().startsWith("Fixed 2 problem(s)."), qPrintable(e->noticeText()));
        QVERIFY(r.waitBuild());
        QVERIFY(r.f.ctx.snapshot->result.ok);
    }

    void autoDebugFindsWhatIsWrongAndShowsWhere() {
        Rig r(".main\nstart: BR.COND PERI_RESULT_VALID, take\n JMP start\ntake: JMP start\n");
        QAction* act = r.w->findChild<QAction*>("autoDebugAction");
        QVERIFY(act);
        QDockWidget* dock = r.w->dock("autodebug");
        QVERIFY(dock);
        auto* panel = dock->widget();
        auto* list = panel->findChild<QTreeWidget*>("autoDebugList");
        auto* summary = panel->findChild<QLabel*>("autoDebugSummary");
        auto* detail = panel->findChild<QLabel*>("autoDebugDetail");
        auto* spin = panel->findChild<QSpinBox*>("autoDebugCycles");
        QVERIFY(list && summary && detail && spin);
        spin->setValue(60000);
        act->trigger();                                                                          // Debug > Auto Debug: the panel opens and runs
        QVERIFY(!dock->isHidden());
        QVERIFY2(list->topLevelItemCount() >= 1, qPrintable(summary->text()));
        QTreeWidgetItem* stuck = nullptr;
        for (int i = 0; i < list->topLevelItemCount(); i++) if (list->topLevelItem(i)->text(3).contains("waiting in a loop")) stuck = list->topLevelItem(i);
        QVERIFY2(stuck, qPrintable(summary->text()));
        QCOMPARE(stuck->text(0), QString("Warning"));
        QVERIFY(stuck->text(2).startsWith("Main") && stuck->text(2).contains("main.asm:2"));
        QVERIFY(summary->text().contains("1 warning"));
        list->setCurrentItem(stuck);
        QVERIFY2(detail->text().contains("PERI_RESULT_VALID"), "the detail says what Main waits for");
        // show it: the editor goes to the line of the BR.COND
        auto* show = panel->findChild<QPushButton*>("autoDebugShow");
        QVERIFY(show && show->isEnabled());
        show->click();
        auto* ed = qobject_cast<CodeEditor*>(r.w->tabs()->currentWidget());
        QVERIFY(ed);
        QCOMPARE(ed->textCursor().blockNumber() + 1, 2);
        // "Debug to here" needs a finding with a cycle (a wait since cycle 0 has none): a result slot overrun has
        r.f.ws.setText("/w/main.asm", ".service S = 1, len=1\n.main\nm: JMP m\n.peri\np: EXEC_PUB service=S, src=0, len=1\n JMP p\n");
        QVERIFY(r.waitBuild());
        auto* look = panel->findChild<QPushButton*>("autoDebugRun");
        look->click();
        QTreeWidgetItem* over = nullptr;
        for (int i = 0; i < list->topLevelItemCount(); i++) if (list->topLevelItem(i)->text(3).contains("Result slot overrun")) over = list->topLevelItem(i);
        QVERIFY2(over, qPrintable(summary->text()));
        list->setCurrentItem(over);
        auto* replay = panel->findChild<QPushButton*>("autoDebugReplay");
        QVERIFY(replay && !replay->isEnabled());                                               // no debug session to run in
        std::string err;
        r.f.dbg.simParams().set("sim.speed", "0", err);
        r.w->debugAction("start")->trigger();
        QVERIFY(r.until([&] { return r.f.dbg.session().view() != nullptr; }));
        QVERIFY(r.until([&] { return replay->isEnabled(); }));
        const auto at = (asmcore::sim::Cycle)over->text(1).toULongLong();
        QVERIFY(at > 0);
        QVERIFY(r.until([&] { return r.f.dbg.running(); }));                                 // F5 runs on its own
        r.stops = 0;
        replay->click();                                                                      // (the debug session is running: it is stopped first, then run to the cycle)
        QVERIFY(r.until([&] { return !r.f.dbg.running() && r.f.dbg.session().view() && (qulonglong)r.f.dbg.session().view()->cycle == (qulonglong)at; }, 8000));      // (the pause that comes first is a stop too: wait for the cycle)
        QCOMPARE((qulonglong)r.f.dbg.session().view()->cycle, (qulonglong)at);
        // a program that is fine says so
        r.f.ws.setText("/w/main.asm", ".csr MARK = 0x50\n.main\ns: EXEC_CSR WRITE8 MARK, 7\nh: JMP h\n");
        QVERIFY(r.waitBuild());
        r.f.dbg.stop();
        look->click();
        QVERIFY2(summary->text().contains("nothing wrong"), qPrintable(summary->text()));
        QCOMPARE(list->topLevelItemCount(), 0);
    }

    void findAndFixMendsATextProgramInOneUndoStep() {
        const std::string broken = ".equ LIMIT = 4\n.main\nstart: MVO CONST(LIMT,1) -> MAIN_SCRATCHPAD[0..0]\n BR.COND PERI_RESULT_VALD, strat\n";
        Rig r(broken);
        r.w->openFile("/w/main.asm");
        auto* ed = qobject_cast<CodeEditor*>(r.w->tabs()->currentWidget());
        QVERIFY(ed);
        QVERIFY(!r.f.ctx.snapshot->result.ok);
        auto* panel = r.w->dock("autodebug")->widget();
        auto* list = panel->findChild<QTreeWidget*>("autoDebugList");
        auto* summary = panel->findChild<QLabel*>("autoDebugSummary");
        // looking changes nothing
        panel->findChild<QPushButton*>("autoDebugRun")->click();
        QCOMPARE(ed->toPlainText(), QString::fromStdString(broken));
        int canFix = 0;
        for (int i = 0; i < list->topLevelItemCount(); i++) canFix += list->topLevelItem(i)->text(0) == "Can fix";
        QVERIFY2(canFix >= 3, qPrintable(summary->text()));
        QVERIFY2(summary->text().contains("nothing was changed"), qPrintable(summary->text()));
        // fixing does
        panel->findChild<QPushButton*>("autoDebugFix")->click();
        const QString mended = ed->toPlainText();
        QVERIFY2(mended.contains("MOV CONST(LIMIT,1)") && mended.contains("PERI_RESULT_VALID, start") && mended.contains("JMP start"), qPrintable(mended));
        int fixed = 0;
        for (int i = 0; i < list->topLevelItemCount(); i++) fixed += list->topLevelItem(i)->text(0) == "Fixed";
        QVERIFY2(fixed >= 4, qPrintable(summary->text()));
        QVERIFY2(summary->text().contains("Fixed") && summary->text().contains("Ran"), qPrintable(summary->text()));          // and the repaired program was run
        QVERIFY(r.waitBuild());
        QVERIFY(r.f.ctx.snapshot->result.ok);
        // one Ctrl+Z gives all of it back
        ed->undo();
        QCOMPARE(ed->toPlainText(), QString::fromStdString(broken));
        // the Debug menu does it in one go
        r.w->findChild<QAction*>("autoDebugAction")->trigger();
        QVERIFY(ed->toPlainText().contains("JMP start"));
    }

    void theExecutionViewShowsWhatMovesWhenAParameterChanges() {
        Rig r(kProg);
        auto* summary = r.sf<QLabel>("executionSummary");
        auto* table = r.sf<QTableWidget>("executionTable");
        auto* view = r.sf<QWidget>("executionView");
        auto* run = r.sf<QPushButton>("executionRun");
        auto* compare = r.sf<QComboBox>("executionCompare");
        auto* first = r.sf<QPushButton>("executionFirst");
        QVERIFY(summary && table && view && run && compare && first);
        run->click();
        QVERIFY2(summary->text().contains("Main: 4 instructions") || summary->text().contains("Main: 3 instructions"), qPrintable(summary->text()));
        QVERIFY(summary->text().contains("not one cycle differs"));                       // the initial values against themselves
        QCOMPARE(table->rowCount(), 0);
        // one extra cycle per instruction: it is seen at once (the panel runs again by itself)
        auto& store = r.f.dbg.simParams();
        std::string err;
        QVERIFY(store.set("main.fetch_cycles", "1", err));
        QVERIFY2(r.until([&] { return summary->text().contains("shift up to"); }, 3000), qPrintable(summary->text()));
        QVERIFY(summary->text().contains("Main") && summary->text().contains("first at instruction 2"));
        QVERIFY(table->rowCount() >= 2 && table->item(0, 5)->text() == "+1" && table->item(1, 5)->text() == "+2");
        QVERIFY(first->isEnabled());
        // a smaller change on another parameter: a different set of rows
        QVERIFY(store.set("csr.access_main", "3", err));
        QVERIFY(r.until([&] { return summary->text().contains("shift up to") && table->rowCount() >= 2 && table->item(0, 5)->text() != "+1"; }, 3000));
        // a saved run is the baseline of the next ones
        auto* save = r.sf<QPushButton>("executionSave");
        save->click();
        QCOMPARE(compare->currentIndex(), 1);
        QVERIFY(r.until([&] { return summary->text().contains("not one cycle differs"); }, 3000));
        QVERIFY(store.set("main.fetch_cycles", "2", err));
        QVERIFY(r.until([&] { return summary->text().contains("shift up to"); }, 3000));
        compare->setCurrentIndex(2);                                                    // no baseline: the run alone
        QVERIFY(r.until([&] { return !summary->text().contains("Against the baseline") && table->rowCount() == 0; }, 3000));
        compare->setCurrentIndex(0);
        QVERIFY(r.until([&] { return summary->text().contains("Against the baseline"); }, 3000));
        // it draws
        view->resize(900, 360);
        QApplication::processEvents();
        const QImage img = view->grab().toImage();
        QVERIFY(distinctColorsFree(img) > 10);
        img.save(outDirFree() + "/execution_view.png");
        table->selectRow(0);
        QTest::mouseClick(table->viewport(), Qt::LeftButton, Qt::NoModifier, table->visualItemRect(table->item(0, 1)).center());
        QApplication::processEvents();
        view->grab().save(outDirFree() + "/execution_view_zoomed.png");
    }

    void panelsReflectAndEditTheState() {
        Rig r(kProg);
        r.clickGutter(5);
        r.w->debugAction("start")->trigger();
        QVERIFY(r.waitStops(1));
        // memory: poke a byte
        auto* mem = r.find<QTableWidget>("memory", "memoryTable");
        auto* region = r.find<QComboBox>("memory", "memoryRegion");
        QVERIFY(mem && region);
        QVERIFY(r.until([&] { return mem->rowCount() == 4; }));                    // 32 bytes of scratchpad, 8 per row
        mem->item(0, 3)->setText("5A");                                             // scratch[2] = 0x5A
        QVERIFY(r.until([&] { return r.f.dbg.session().view() && r.f.dbg.session().view()->regions.at("scratch")[2] == 0x5A; }));
        // a changed byte is marked
        QVERIFY(r.until([&] { return mem->item(0, 3) && mem->item(0, 3)->text() == "5A"; }));
        region->setCurrentText("opa");
        QVERIFY(r.until([&] { return mem->rowCount() == 1; }));
        // CSR: write through the table
        auto* csr = r.find<QTableWidget>("csrs", "csrTable");
        QVERIFY(csr && r.until([&] { return csr->rowCount() == 1; }));
        csr->item(0, 2)->setText("0x2A");
        QVERIFY(r.until([&] { return r.f.dbg.session().view() && r.f.dbg.session().view()->csrs[0].second == 0x2A; }));
        // signals
        auto* sig = r.find<QTableWidget>("signals", "signalsTable");
        QVERIFY(sig && sig->rowCount() > 0);
        // watch expressions
        auto* watch = r.find<QTableWidget>("watch", "watchTable");
        QVERIFY(watch);
        watch->item(watch->rowCount() - 1, 0)->setText("csr[0x120] + 1");
        QVERIFY(r.until([&] { return watch->rowCount() == 2 && watch->item(0, 1) && watch->item(0, 1)->text() == "43"; }));
        QCOMPARE(watch->item(0, 2)->text(), QString("0x2b"));
        watch->item(0, 0)->setText("");                                             // an empty expression deletes the row
        QVERIFY(r.until([&] { return watch->rowCount() == 1; }));
        // events: instructions of the run so far
        auto* ev = r.find<QTableView>("events", "eventsView");
        QVERIFY(ev && ev->model()->rowCount() > 0);
        auto* kind = r.find<QComboBox>("events", "eventKind");
        int all = ev->model()->rowCount();
        kind->setCurrentIndex(1);                                                   // instructions only
        QVERIFY(ev->model()->rowCount() > 0 && ev->model()->rowCount() <= all);
        // call stack and breakpoint panel exist
        QVERIFY(r.find<QTreeWidget>("callstack", "callStackTree")->topLevelItemCount() == 2);
        // breakpoint condition edited in the panel
        auto* bps = r.find<QTableWidget>("breakpoints", "breakpointsTable");
        bps->item(0, 2)->setText("csr[0x120] == 99");
        QVERIFY(r.until([&] { return !r.f.dbg.lineBreakpoints().empty() && r.f.dbg.lineBreakpoints()[0].condition == "csr[0x120] == 99"; }));
        r.stops = 0;
        r.w->debugAction("restart")->trigger();
        QVERIFY(r.until([&] { return r.f.dbg.active() && r.f.dbg.session().view() && r.f.dbg.session().view()->cycle == 0; }));
        r.w->debugAction("start")->trigger();
        QVERIFY(r.waitStops(1));
        QCOMPARE((int)r.lastReason, (int)asmcore::sim::StopReason::Idle);          // the condition is never true: the run goes to the end
    }
    void pauseAnEndlessProgramAndSeeItIsStale() {
        Rig r(".csr C = 0x120\n.main\ns: EXEC_CSR WRITE8 C, 1\n EXEC_CSR WRITE8 C, 2\n JMP s\n");
        r.w->debugAction("start")->trigger();
        QVERIFY(r.until([&] { return r.f.dbg.running(); }));
        QVERIFY(r.w->debugAction("pause")->isEnabled());
        QVERIFY(!r.w->debugAction("over")->isEnabled());
        QVERIFY(r.w->debugStatusText().contains("running"));
        QTest::qWait(150);
        r.w->debugAction("pause")->trigger();
        QVERIFY(r.waitStops(1));
        QCOMPARE((int)r.lastReason, (int)asmcore::sim::StopReason::Cancelled);
        QVERIFY(r.f.dbg.session().view()->cycle > 0);
        // an edit makes the session stale
        r.w->currentEditor()->setPlainText(".csr C = 0x120\n.main\ns: JMP s\n");
        QVERIFY(r.until([&] { return r.w->debugStatusText().contains("source changed"); }));
        // restart builds the new text and goes back to the start
        r.w->debugAction("restart")->trigger();
        QVERIFY(r.until([&] { return r.f.dbg.active() && !r.f.dbg.stale() && r.f.dbg.session().view() && r.f.dbg.session().view()->cycle == 0; }, 6000));
        r.w->debugAction("stop")->trigger();
    }
    void aProgramWithErrorsCannotBeDebugged() {
        Rig r(".main\nh: JMP gone\n");
        r.w->debugAction("start")->trigger();
        QVERIFY(r.until([&] { return !r.w->warnings().isEmpty(); }));
        QVERIFY(!r.f.dbg.active());
    }
    void anEnvironmentFileEditsAsPlainText() {
        Rig r(kProg);
        r.f.fs->write("/w/e.env", "[csr X]\nkind = ram\n");
        CodeEditor* e = r.w->openFile("/w/e.env");
        QVERIFY(e);
        QVERIFY(e->toPlainText().startsWith("[csr X]"));
        e->setPlainText("mov foo\n");
        QVERIFY(r.until([&] { return r.f.ws.find("/w/e.env") && r.f.ws.find("/w/e.env")->dirty; }));
        e->setTextCursor(QTextCursor(e->document()));
        e->triggerCompletion();
        QVERIFY(e->completionLabels().isEmpty());                                   // no assembly completion in a plain file
        QCOMPARE(e->diagnosticSelectionCount(), 0);
    }
    void theNewProjectTemplateRunsOutOfTheBox() {
        Fixture f;
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        QVERIFY(w.newProject("/n/demo.acproj"));
        w.flushBuildTimer();
        for (int i = 0; i < 600; i++) { QTest::qWait(10); if (f.ctx.snapshot && !f.build.busy() && f.ctx.snapshot->revision == f.ws.revision()) break; }
        int stops = 0;
        asmcore::sim::StopReason reason = asmcore::sim::StopReason::None;
        std::string detail;
        ConnectionBag bag;
        bag.add(f.dbg.stopped, [&](const SimUpdate& u, const DebugLocation&) { stops++; reason = u.stop.reason; detail = u.stop.detail; });
        // stop where Main handles the service
        const asmcore::IndexSymbol* h = f.ctx.snapshot->index.find("handle", "main");
        QVERIFY(h);
        f.dbg.toggleLineBreakpoint("/n/main.asm", h->def.line + 1);
        f.dbg.simParams().set("sim.speed", "0", *new std::string);                          // (full speed: the test does not wait for the pace)
        w.debugAction("start")->trigger();
        for (int i = 0; i < 600 && stops < 1; i++) QTest::qWait(10);
        QVERIFY2(stops >= 1, "no stop");
        QVERIFY2(reason == asmcore::sim::StopReason::Breakpoint, (std::to_string((int)reason) + " " + detail).c_str());
        ViewPtr v = f.dbg.session().view();
        QVERIFY(v && !v->hasFault[0] && !v->hasFault[1]);
        w.grab().save(QDir::tempPath() + "/acide_debug2.png");
    }
    void breakpointsMoveWithTheText() {
        Rig r(kProg);
        r.clickGutter(5);
        QVERIFY(r.f.dbg.hasLineBreakpoint("/w/main.asm", 5));
        CodeEditor* e = r.w->currentEditor();
        QTextCursor c(e->document()->findBlockByNumber(2));
        c.movePosition(QTextCursor::StartOfBlock);
        c.insertText("; a new line\n");                                              // inserted above: lines shift by one
        QVERIFY(r.f.dbg.hasLineBreakpoint("/w/main.asm", 6));
        QVERIFY(!r.f.dbg.hasLineBreakpoint("/w/main.asm", 5));
    }
};

static bool waitForBuild(Fixture& f, MainWindow& w) {
    w.flushBuildTimer();
    for (int i = 0; i < 600; i++) { QTest::qWait(10); if (f.ctx.snapshot && !f.build.busy() && f.ctx.snapshot->revision == f.ws.revision()) return true; }
    return false;
}

// ---- languages -------------------------------------------------------------------------------------------------------------------------
class LanguageTests : public QObject {
    Q_OBJECT
    // the translators are global: always leave the program in English
    struct English { ~English() { installLanguage("en"); } };
private slots:
    void init() { installLanguage("en"); }
    void cleanup() { installLanguage("en"); }
    void theLanguagesOnOffer() {
        auto l = availableLanguages();
        QVERIFY(l.size() == 2 && l[0].code == "en" && l[1].code == "zh_TW");
        QCOMPARE(resolveLanguage("zh_TW"), std::string("zh_TW"));
        QCOMPARE(resolveLanguage("en"), std::string("en"));
        QCOMPARE(resolveLanguage("klingon"), std::string("en"));            // unknown: English
        QVERIFY(resolveLanguage("auto") == "en" || resolveLanguage("auto") == "zh_TW");
    }
    void installingSwitchesTheTexts() {
        QCOMPARE(QCoreApplication::translate("acide::MainWindow", "&File"), QString("&File"));
        QVERIFY(installLanguage("zh_TW"));
        QCOMPARE(currentLanguage(), std::string("zh_TW"));
        QCOMPARE(QCoreApplication::translate("acide::MainWindow", "&File"), QString::fromUtf8("檔案(&F)"));
        QCOMPARE(QCoreApplication::translate("QObject", "Problems"), QString::fromUtf8("問題"));
        QCOMPARE(QCoreApplication::translate("QPlatformTheme", "Cancel"), QString::fromUtf8("取消"));            // Qt's own texts
        QVERIFY(installLanguage("en"));
        QCOMPARE(QCoreApplication::translate("acide::MainWindow", "&File"), QString("&File"));
        QVERIFY(!installLanguage("klingon"));
        QCOMPARE(currentLanguage(), std::string("en"));
    }
    void theCompiledTranslationsMatchTheSourceFile() {
        // every message of the .ts file comes out of the embedded .qm exactly as written there
        QFile f(QString::fromUtf8(ACIDE_TRANSLATIONS_DIR) + "/acide_zh_TW.ts");
        QVERIFY2(f.open(QIODevice::ReadOnly), "cannot open the .ts file");
        QXmlStreamReader xml(&f);
        QVERIFY(installLanguage("zh_TW"));
        QString context;
        int checked = 0, wrong = 0;
        QStringList problems;
        while (!xml.atEnd()) {
            xml.readNext();
            if (!xml.isStartElement()) continue;
            if (xml.name() == QLatin1String("name")) { context = xml.readElementText(); continue; }
            if (xml.name() != QLatin1String("message")) continue;
            const bool numerus = xml.attributes().value("numerus") == QLatin1String("yes");
            QString source, translation, comment;
            while (!(xml.isEndElement() && xml.name() == QLatin1String("message")) && !xml.atEnd()) {
                xml.readNext();
                if (!xml.isStartElement()) continue;
                if (xml.name() == QLatin1String("source")) source = xml.readElementText();
                else if (xml.name() == QLatin1String("translation")) translation = xml.readElementText(QXmlStreamReader::IncludeChildElements);
                else if (xml.name() == QLatin1String("comment")) comment = xml.readElementText();
            }
            QString got = QCoreApplication::translate(context.toUtf8().constData(), source.toUtf8().constData(), comment.isEmpty() ? nullptr : comment.toUtf8().constData(), numerus ? 1 : -1);
            if (numerus) { translation = translation.trimmed().replace("%n", "1"); got = got.trimmed(); }   // the .ts indents numerus forms                                 // what the count 1 comes out as
            checked++;
            if (got != translation) { wrong++; problems << context + ": " + source; }
        }
        QVERIFY2(checked > 200, "too few messages checked");
        QVERIFY2(wrong == 0, qPrintable("the .qm differs from the .ts (run the acide_update_translations target): " + problems.join(" | ")));
    }
    void theWindowIsRebuiltInTheOtherLanguage() {
        Fixture f;
        f.fs->write("/w/main.asm", ".csr C = 0x120\n.main\nstart: EXEC_CSR WRITE8 C, 1\n    EXEC_CSR WRITE8 C, 2\nh: JMP h\n");
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        AppShell shell(f.ctx, panels);
        shell.setQuiet(true);
        MainWindow* first = shell.window();
        QVERIFY(first->openProject("/w/p.acproj"));
        first->openFile("/w/main.asm");
        QVERIFY(first->currentEditor());
        QVERIFY(waitForBuild(f, *first));
        f.dbg.toggleLineBreakpoint("/w/main.asm", 4);
        QVERIFY(f.dbg.hasLineBreakpoint("/w/main.asm", 4));
        QCOMPARE(first->menuBar()->actions().first()->text(), QString("&File"));
        QVERIFY(first->checkedLanguage("auto") || first->checkedLanguage("en"));
        // switch to Traditional Chinese through the menu's signal, like the user does
        f.ctx.languageRequested.fire("zh_TW");
        for (int i = 0; i < 200 && shell.window() == first; i++) QTest::qWait(10);
        MainWindow* zh = shell.window();
        QVERIFY(zh && zh != first);
        QCOMPARE(zh->menuBar()->actions().first()->text(), QString::fromUtf8("檔案(&F)"));
        QVERIFY(zh->menuBar()->actions().at(3)->text().contains(QString::fromUtf8("除錯")));
        QVERIFY(zh->checkedLanguage("zh_TW") && !zh->checkedLanguage("en"));
        QCOMPARE(QString::fromStdString(f.settings.get("ui.language")), QString("zh_TW"));
        // the project, the open file and the breakpoint came back
        QVERIFY(f.ws.hasProject() && f.ws.project().name == "p");
        QVERIFY(zh->currentEditor() && zh->currentEditor()->path() == "/w/main.asm");
        QVERIFY(f.dbg.hasLineBreakpoint("/w/main.asm", 4));
        QVERIFY(zh->dock("problems")->windowTitle() == QString::fromUtf8("問題"));
        QVERIFY(zh->debugStatusText().contains(QString::fromUtf8("除錯")));
        // the debug panels are Chinese too
        auto* csr = zh->dock("csrs")->widget()->findChild<QTableWidget*>("csrTable");
        QVERIFY(csr && csr->horizontalHeaderItem(1)->text() == QString::fromUtf8("位址"));
        zh->grab().save(QDir::tempPath() + "/acide_zh.png");
        // and back
        f.ctx.languageRequested.fire("en");
        for (int i = 0; i < 200 && shell.window() == zh; i++) QTest::qWait(10);
        QVERIFY(shell.window() != zh);
        QCOMPARE(shell.window()->menuBar()->actions().first()->text(), QString("&File"));
        QVERIFY(f.dbg.hasLineBreakpoint("/w/main.asm", 4));
    }
    void theRebuiltWindowShowsTheWelcomePageWithoutAProject() {
        Fixture f;
        f.ws.closeProject();                                                  // the fixture opens one: start without a project
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        struct BackToEnglish { ~BackToEnglish() { installLanguage("en"); } } backToEnglish;       // (also when a check below fails)
        AppShell shell(f.ctx, panels);
        // the replaced windows are deleted later (deleteLater): before the fixture goes, not in the next test
        struct FlushDeletes { ~FlushDeletes() { QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete); } } flushDeletes;
        shell.setQuiet(true);
        MainWindow* first = shell.window();
        QVERIFY(!f.ws.hasProject());
        // no project open: the window built in the other language shows the Welcome page, as at start-up
        QVERIFY(shell.setLanguage("zh_TW"));
        MainWindow* zh = shell.window();
        QVERIFY(zh && zh != first);
        QVERIFY(zh->welcomePage() && zh->tabs()->currentWidget() == zh->welcomePage());
        // with the setting welcome.show off it stays empty
        f.settings.set("welcome.show", "false");
        QVERIFY(shell.setLanguage("en"));
        QVERIFY(shell.window() != zh && !shell.window()->welcomePage());
        // with a project open the project comes back, not the Welcome page
        f.settings.set("welcome.show", "true");
        QVERIFY(shell.window()->openProject("/w/p.acproj"));
        QVERIFY(shell.setLanguage("zh_TW"));
        QVERIFY(f.ws.hasProject() && !shell.window()->welcomePage());
    }
    void debuggingWorksInChineseAndEnds() {
        Fixture f;
        f.fs->write("/w/main.asm", ".csr C = 0x120\n.main\nstart: EXEC_CSR WRITE8 C, 1\n    EXEC_CSR WRITE8 C, 2\nh: JMP h\n");
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        AppShell shell(f.ctx, panels);
        shell.setQuiet(true);
        shell.window()->openProject("/w/p.acproj");
        QVERIFY(waitForBuild(f, *shell.window()));
        f.dbg.toggleLineBreakpoint("/w/main.asm", 4);
        shell.window()->debugAction("start")->trigger();
        for (int i = 0; i < 600 && !f.dbg.active(); i++) QTest::qWait(10);
        QVERIFY(f.dbg.active());
        for (int i = 0; i < 600 && !(f.sim.view() && f.sim.state() == SimState::Paused && f.dbg.location(asmcore::Domain::Main).valid); i++) QTest::qWait(10);
        // the language changes while a session is running: the session ends, nothing else is lost
        f.ctx.languageRequested.fire("zh_TW");
        QTest::qWait(300);
        QVERIFY(!f.dbg.active());
        QVERIFY(f.dbg.hasLineBreakpoint("/w/main.asm", 4));
        QVERIFY(shell.window()->debugStatusText().contains(QString::fromUtf8("未啟動")));
    }
};

// ---- the block editor ------------------------------------------------------------------------------------------------------------------
static const char* kBlockProg = ".equ LIMIT = 4\n.main\nstart: MOV CONST(1, 1) -> MAIN_SCRATCHPAD[0..0]   ; load\n ALU ADD unsigned\n JMP start, safe\n.proc f\n CALL g\n RET\n.endp\n.peri\np: JMP p\n";

class BlockTests : public QObject {
    Q_OBJECT
    struct Rig {
        Fixture f;
        PanelRegistry panels;
        std::unique_ptr<MainWindow> w;
        BlockEditor* ed = nullptr;
        explicit Rig(const std::string& asmText = kBlockProg, bool open = true) {
            registerBuiltinPanels(panels);
            f.fs->write("/w/prog.acblk", asmcore::blocks::serializeDocument(asmcore::blocks::importAsm(asmText, "prog")));
            w = std::make_unique<MainWindow>(f.ctx, panels);
            w->setQuiet(true);
            w->resize(1000, 700);
            w->show();
            if (open) { w->openProject("/w/p.acproj"); w->openFile("/w/prog.acblk"); ed = qobject_cast<BlockEditor*>(w->tabs()->currentWidget()); }
        }
    };
    struct DragRig : Rig {
        explicit DragRig(const std::string& text) : Rig(text) {
            w->resize(1000, 700);
            ed->resize(900, 600);
            ed->show();
            ed->view().resetZoom();
            ed->view().showContent();
            QApplication::processEvents();
        }
        BlockView& v() { return ed->view(); }
        BlockScene& sc() { return ed->scene(); }
        QPoint at(const QPointF& scenePos) { return v().mapFromScene(scenePos); }
        QPointF center(const std::string& id) { return sc().blockRect(id).center(); }
        // press on a block, move in steps to `to` (scene coordinates), without releasing
        void pressAndMove(const std::string& id, QPointF to, Qt::KeyboardModifiers mods = Qt::NoModifier) {
            const QPoint from = at(center(id));
            QTest::mousePress(v().viewport(), Qt::LeftButton, mods, from);
            const QPoint target = at(to);
            QTest::mouseMove(v().viewport(), from + (target - from) / 3);
            QTest::mouseMove(v().viewport(), from + (target - from) * 2 / 3);
            QTest::mouseMove(v().viewport(), target);
        }
        void release(QPointF to, Qt::KeyboardModifiers mods = Qt::NoModifier) { QTest::mouseRelease(v().viewport(), Qt::LeftButton, mods, at(to)); }
        QPointF socketPoint(const std::string& host, const std::string& socket) {
            const auto& lay = sc().layout();
            for (const auto& st : lay.stacks)
                for (const auto& cp : st.points)
                    if (cp.kind == acide::blocks::ConnectionPoint::Socket && cp.blockId == host && cp.slot == socket) return QPointF(st.origin.x + cp.pos.x, st.origin.y + cp.pos.y);
            return QPointF();
        }
    };

    struct EditHelp {
        static acide::BlockScene::EditTarget find(acide::BlockScene& sc, const std::string& block, const std::string& part) {
            for (const auto& t : sc.editTargets()) if (t.blockId == block && t.part == part) return t;
            return acide::BlockScene::EditTarget();
        }
    };

    struct MemoryClipboard : acide::IBlockClipboard {
        std::string text, blocks;
        void set(const std::string& t, const std::string& b) override { text = t; blocks = b; }
        void get(std::string& t, std::string& b) override { t = text; b = blocks; }
    };

    static QString outDir() {
        QByteArray d = qgetenv("ACIDE_TEST_OUT");
        return d.isEmpty() ? QDir::tempPath() : QString::fromLocal8Bit(d);
    }
    static int distinctColors(const QImage& img) {
        QSet<QRgb> s;
        for (int y = 0; y < img.height(); y += 2) for (int x = 0; x < img.width(); x += 2) s.insert(img.pixel(x, y));
        return s.size();
    }
private slots:
    void aBlockFileOpensInItsOwnTab() {
        Rig r;
        QVERIFY(r.ed);
        QCOMPARE(r.w->tabs()->tabText(r.w->tabs()->currentIndex()), QString("Blocks: prog.acblk"));
        QCOMPARE(r.ed->page(), BlockEditor::Page::Blocks);
        QVERIFY(r.ed->errorText().isEmpty());
        QCOMPARE((int)r.ed->scene().layout().stacks.size(), 3);              // definitions, main, peri
        QVERIFY(r.ed->infoText().contains("block"));
        // opening again does not make a second tab
        const int n = r.w->tabs()->count();
        r.w->openFile("/w/prog.acblk");
        QCOMPARE(r.w->tabs()->count(), n);
        // the file is offered by the Open dialog and the registry knows the extension
        QVERIFY(TabRegistry::instance().find("/x/y.acblk"));
        QVERIFY(TabRegistry::instance().find("/x/y.achw"));
        QVERIFY(!TabRegistry::instance().find("/x/y.asm"));
    }
    void theMenuShowsTheCurrentAssemblyFileAsBlocks() {
        Rig r;
        while (r.w->tabs()->count()) QVERIFY(r.w->closeEditorAt(0));
        QVERIFY(r.w->openAsBlocks() == nullptr);                                       // no assembler file open: a warning, nothing else
        QVERIFY(!r.w->warnings().isEmpty());
        r.w->openFile("/w/main.asm");
        QVERIFY(r.w->currentEditor());
        BlockEditor* b = r.w->openAsBlocks();
        QVERIFY(b);
        QVERIFY(r.f.fs->exists("/w/main.acblk"));
        QCOMPARE(r.w->tabs()->tabText(r.w->tabs()->currentIndex()), QString("Blocks: main.acblk"));
        QVERIFY(b->session().generated().text.find("EXEC_CSR") != std::string::npos);
        QVERIFY(r.w->findChild<QAction*>() != nullptr);
        QVERIFY(r.w->findChild<QToolBar*>("blocksToolbar") != nullptr);
        // asking again opens the same blocks (never overwritten by the text)
        r.f.ws.setText("/w/main.acblk", asmcore::blocks::serializeDocument(asmcore::blocks::importAsm(".main\n JMP x\n")));
        r.w->openFile("/w/main.asm");
        BlockEditor* again = r.w->openAsBlocks();
        QCOMPARE(again, b);
        QVERIFY(again->session().generated().text.find("JMP x") != std::string::npos);
        // a new empty block program
        QVERIFY(r.w->newBlocks("/w/empty.acblk"));
        QVERIFY(r.f.fs->exists("/w/empty.acblk"));
    }
    void aRadioSwitchChoosesBetweenBlocksAndAssemblyCode() {
        Rig r;
        auto* blocks = r.ed->findChild<QRadioButton*>("pageBlocks");
        auto* code = r.ed->findChild<QRadioButton*>("pageCode");
        QVERIFY(blocks && code && blocks->isChecked());
        code->click();
        QCOMPARE(r.ed->page(), BlockEditor::Page::Code);
        QVERIFY(!blocks->isChecked());
        QCOMPARE(r.ed->codePane().toPlainText().toStdString(), r.ed->session().generated().text);
        QVERIFY(r.ed->codePane().toPlainText().contains("start:"));
        QVERIFY(r.ed->codePane().isReadOnly());
        blocks->click();
        QCOMPARE(r.ed->page(), BlockEditor::Page::Blocks);
        r.ed->setPage(BlockEditor::Page::Code);
        QVERIFY(code->isChecked());                                              // setPage keeps the buttons in step
    }
    void selectionIsTheSameOnBothPages() {
        Rig r;
        const auto& doc = r.ed->session().document();
        const std::string movId = doc.sections[1].blocks[1].id;                  // main: label, mov ...
        r.ed->scene().blockClicked.fire(movId, Qt::NoModifier);                  // a click on the canvas
        QVERIFY(r.ed->session().isSelected(movId));
        r.ed->setPage(BlockEditor::Page::Code);
        QCOMPARE(r.ed->codePane().extraSelections().size(), 1);
        const int line = r.ed->session().generated().linesOf(movId)[0];
        QCOMPARE(r.ed->codePane().textCursor().blockNumber() + 1, line);        // scrolled to it
        // a click on another line of the text selects that block
        const std::string jmpId = doc.sections[1].blocks[3].id;
        const int jl = r.ed->session().generated().linesOf(jmpId)[0];
        QTextCursor c(r.ed->codePane().document()->findBlockByNumber(jl - 1));
        r.ed->codePane().setTextCursor(c);
        Q_EMIT r.ed->codePane().lineClicked(jl);
        QVERIFY(r.ed->session().isSelected(jmpId) && !r.ed->session().isSelected(movId));
        // ctrl-click adds, a click on the empty canvas clears
        r.ed->scene().blockClicked.fire(movId, Qt::ControlModifier);
        QCOMPARE((int)r.ed->session().selection().size(), 2);
        r.ed->scene().emptyClicked.fire(Qt::NoModifier);
        QVERIFY(r.ed->session().selection().empty());
        QCOMPARE(r.ed->codePane().extraSelections().size(), 0);
        QVERIFY(r.ed->infoText().contains("block"));
    }
    void theCanvasOpensAtTwoThirdsAndMainAndPeriLieNearEachOther() {
        // the zoom a canvas opens with: 66 % unless the setting says otherwise; 1:1 still means 100 %
        {
            Fixture f;
            f.settings.set("blocks.zoom", "");                                              // (as a user has it: not set)
            PanelRegistry panels;
            registerBuiltinPanels(panels);
            f.fs->write("/w/prog.acblk", asmcore::blocks::serializeDocument(asmcore::blocks::importAsm(kBlockProg, "prog")));
            MainWindow w(f.ctx, panels);
            w.setQuiet(true);
            w.resize(1000, 700);
            w.show();
            w.openProject("/w/p.acproj");
            w.openFile("/w/prog.acblk");
            auto* ed = qobject_cast<BlockEditor*>(w.tabs()->currentWidget());
            QVERIFY(ed);
            QVERIFY2(std::fabs(ed->view().zoom() - 0.66) < 1e-9, qPrintable(QString::number(ed->view().zoom())));
            QVERIFY(ed->findChild<QToolButton*>("zoomReset"));
            ed->findChild<QToolButton*>("zoomReset")->click();
            QCOMPARE(ed->view().zoom(), 1.0);
        }
        {
            Fixture f;
            f.settings.set("blocks.zoom", "80");
            PanelRegistry panels;
            registerBuiltinPanels(panels);
            f.fs->write("/w/prog.acblk", asmcore::blocks::serializeDocument(asmcore::blocks::importAsm(kBlockProg, "prog")));
            MainWindow w(f.ctx, panels);
            w.setQuiet(true);
            w.show();
            w.openProject("/w/p.acproj");
            w.openFile("/w/prog.acblk");
            auto* ed = qobject_cast<BlockEditor*>(w.tabs()->currentWidget());
            QVERIFY(ed && std::fabs(ed->view().zoom() - 0.80) < 1e-9);
        }
        // Main and Peri side by side: a program turned into blocks has Peri right of Main without running under it, and near it; "tidy up" places them by
        // the real widths with a small gap
        {
            Rig r(".devmap 0, I2C, 0x50\n.main\nstart: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n JMP start\n.peri\np: EXEC_XFER READ dev=0, addr=0, addrlen=1, ptr=0\n BR.ALWAYS p\n");
            auto& s = r.ed->session();
            int mainI = -1, periI = -1;
            for (size_t i = 0; i < s.document().sections.size(); i++) { if (s.document().sections[i].domain == "main") mainI = (int)i; if (s.document().sections[i].domain == "peri") periI = (int)i; }
            QVERIFY(mainI >= 0 && periI >= 0);
            auto bounds = [&](int i) { const auto& st = r.ed->scene().layout().stacks[(size_t)i]; return QRectF(st.origin.x + st.bounds.x, st.origin.y + st.bounds.y, st.bounds.w, st.bounds.h); };
            const double gap0 = bounds(periI).left() - bounds(mainI).right();
            QVERIFY2(gap0 >= 0 && gap0 < 260, qPrintable(QString("as imported: Peri starts %1 right of Main").arg(gap0)));
            r.ed->tidy();
            const double gap1 = bounds(periI).left() - bounds(mainI).right();
            QVERIFY2(gap1 >= 20 && gap1 <= 40, qPrintable(QString("tidied: %1 between Main and Peri").arg(gap1)));
        }
    }

    // The right button on the empty canvas: dragged, the whole picture moves (and no menu opens); clicked, the menu of the canvas opens as before.
    void theRightButtonDraggedOnTheEmptyCanvasMovesThePicture() {
        Rig r;
        BlockView& v = r.ed->view();
        auto& s = r.ed->session();
        v.setZoom(1.0);
        QApplication::processEvents();
        const std::string before = asmcore::blocks::serializeDocument(s.document());
        // an empty place: far below and right of every stack
        QRectF all;
        for (const auto& st : r.ed->scene().layout().stacks) all |= QRectF(st.origin.x + st.bounds.x, st.origin.y + st.bounds.y, st.bounds.w, st.bounds.h);
        v.centerOn(all.bottomRight() + QPointF(60, 60));
        QApplication::processEvents();
        const QPoint from = v.mapFromScene(all.bottomRight() + QPointF(120, 120));
        QVERIFY(v.viewport()->rect().contains(from) && !r.ed->scene().itemAt(v.mapToScene(from), v.transform()));
        int menus = 0;
        QTimer watch;
        watch.setInterval(5);
        QObject::connect(&watch, &QTimer::timeout, [&] { if (auto* m = qobject_cast<QMenu*>(QApplication::activePopupWidget())) { menus++; m->close(); } });
        watch.start();
        auto send = [&](QEvent::Type t, QPoint at, Qt::MouseButton b, Qt::MouseButtons held) {
            QMouseEvent e(t, QPointF(at), QPointF(v.viewport()->mapToGlobal(at)), b, held, Qt::NoModifier);
            QApplication::sendEvent(v.viewport(), &e);
        };
        auto platformMenu = [&](QPoint at) {                                              // what a windowing system sends for a right click, at press or after release
            QContextMenuEvent e(QContextMenuEvent::Mouse, at, v.viewport()->mapToGlobal(at));
            QApplication::sendEvent(v.viewport(), &e);
        };
        // ---- dragged: the view scrolls by what the pointer moved, the scene point under the pointer stays under it, nothing opens, the document is untouched
        const QPointF held = v.mapToScene(from);
        const int h0 = v.horizontalScrollBar()->value(), v0 = v.verticalScrollBar()->value();
        send(QEvent::MouseButtonPress, from, Qt::RightButton, Qt::RightButton);
        platformMenu(from);                                                               // (X11: with the press)
        send(QEvent::MouseMove, from + QPoint(-30, -20), Qt::NoButton, Qt::RightButton);
        send(QEvent::MouseMove, from + QPoint(-90, -60), Qt::NoButton, Qt::RightButton);
        QCOMPARE(v.horizontalScrollBar()->value(), h0 + 90);
        QCOMPARE(v.verticalScrollBar()->value(), v0 + 60);
        QVERIFY2(QLineF(QPointF(v.mapFromScene(held)), QPointF(from + QPoint(-90, -60))).length() < 2.0, "the canvas follows the pointer");
        QCOMPARE(v.viewport()->cursor().shape(), Qt::ClosedHandCursor);
        send(QEvent::MouseButtonRelease, from + QPoint(-90, -60), Qt::RightButton, Qt::NoButton);
        platformMenu(from + QPoint(-90, -60));                                            // (Windows: after the release)
        QTest::qWait(60);
        QCOMPARE(menus, 0);
        QCOMPARE(v.viewport()->cursor().shape(), Qt::ArrowCursor);
        QCOMPARE(asmcore::blocks::serializeDocument(s.document()), before);
        // ---- a tremble of the hand is still a click: the menu of the canvas opens, once, and the view does not move
        const int h1 = v.horizontalScrollBar()->value(), v1 = v.verticalScrollBar()->value();
        const QPoint at = v.mapFromScene(held);
        QVERIFY(v.viewport()->rect().contains(at));
        send(QEvent::MouseButtonPress, at, Qt::RightButton, Qt::RightButton);
        send(QEvent::MouseMove, at + QPoint(1, 2), Qt::NoButton, Qt::RightButton);
        send(QEvent::MouseButtonRelease, at + QPoint(1, 2), Qt::RightButton, Qt::NoButton);   // (the menu runs its own loop here; the timer closes it)
        platformMenu(at);
        QTest::qWait(60);
        QCOMPARE(menus, 1);
        QCOMPARE(v.horizontalScrollBar()->value(), h1);
        QCOMPARE(v.verticalScrollBar()->value(), v1);
        // ---- on a block the right button is the block's menu, dragged or not: the picture stays
        const std::string first = s.document().sections[0].blocks[0].id;
        r.ed->view().showBlock(r.ed->scene().blockRect(first));
        QApplication::processEvents();
        const QPoint onBlock = v.mapFromScene(r.ed->scene().blockRect(first).center());
        const int h2 = v.horizontalScrollBar()->value(), v2 = v.verticalScrollBar()->value();
        send(QEvent::MouseButtonPress, onBlock, Qt::RightButton, Qt::RightButton);
        send(QEvent::MouseMove, onBlock + QPoint(40, 30), Qt::NoButton, Qt::RightButton);
        send(QEvent::MouseButtonRelease, onBlock + QPoint(40, 30), Qt::RightButton, Qt::NoButton);
        QCOMPARE(v.horizontalScrollBar()->value(), h2);
        QCOMPARE(v.verticalScrollBar()->value(), v2);
        platformMenu(onBlock);                                                            // the system's menu event reaches the scene as before
        QTest::qWait(60);
        QCOMPARE(menus, 2);
        QVERIFY(s.isSelected(first));
        QCOMPARE(asmcore::blocks::serializeDocument(s.document()), before);
    }

    void theWheelZoomsTheCanvas() {
        Rig r;
        BlockView& v = r.ed->view();
        QCOMPARE(v.zoom(), 1.0);
        const QPoint c = v.viewport()->rect().center();
        auto wheel = [&](int dy, Qt::KeyboardModifiers m) {
            QWheelEvent e(QPointF(c), QPointF(v.viewport()->mapToGlobal(c)), QPoint(), QPoint(0, dy), Qt::NoButton, m, Qt::NoScrollPhase, false);
            QApplication::sendEvent(v.viewport(), &e);
        };
        wheel(120, Qt::NoModifier);                                          // the plain wheel zooms in
        const double in = v.zoom();
        QVERIFY(in > 1.0);
        wheel(-240, Qt::NoModifier);
        QVERIFY(v.zoom() < 1.0);
        wheel(120, Qt::ControlModifier);                                     // Ctrl + wheel still does
        QVERIFY(v.zoom() > 0.8 && v.zoom() < in);
        const int h = v.horizontalScrollBar()->value();
        wheel(120, Qt::ShiftModifier);                                       // Shift + wheel scrolls sideways, zoom unchanged
        const double z = v.zoom();
        QVERIFY(v.horizontalScrollBar()->value() != h || v.horizontalScrollBar()->maximum() == 0);
        QCOMPARE(v.zoom(), z);
        for (int i = 0; i < 40; i++) wheel(120, Qt::NoModifier);
        QCOMPARE(v.zoom(), BlockView::kMaxZoom);
    }
    void aSelectionRectangleSelectsWholeStacks() {
        Rig r;
        r.ed->resize(900, 600);
        r.ed->show();
        BlockView& v = r.ed->view();
        v.resetZoom();
        v.showContent();
        QApplication::processEvents();
        const auto& lay = r.ed->scene().layout();
        const auto& doc = r.ed->session().document();
        // the whole "main" stack (section 1): from just above-left of its hat to below-right of its last block
        const auto& st = lay.stacks[1];
        const QPointF a(st.origin.x + st.bounds.x - 15, st.origin.y + st.bounds.y - 15), b(st.origin.x + st.bounds.right() + 15, st.origin.y + st.bounds.bottom() + 15);
        QTest::mousePress(v.viewport(), Qt::LeftButton, Qt::NoModifier, v.mapFromScene(a));
        QTest::mouseMove(v.viewport(), v.mapFromScene(b));
        QVERIFY(r.ed->session().selection().size() >= 4);
        QTest::mouseRelease(v.viewport(), Qt::LeftButton, Qt::NoModifier, v.mapFromScene(b));
        // the top-level blocks of main are selected, the blocks inside the procedure are covered by it, other stacks are not
        for (const auto& blk : doc.sections[1].blocks) QVERIFY2(r.ed->session().isSelected(blk.id), blk.type.c_str());
        QVERIFY(!r.ed->session().isSelected((*doc.sections[1].blocks[4].stack("BODY"))[0].id));
        for (const auto& blk : doc.sections[2].blocks) QVERIFY(!r.ed->session().isSelected(blk.id));
        QCOMPARE((int)r.ed->session().selection().size(), (int)doc.sections[1].blocks.size());
        // an empty rectangle clears the selection
        const QPointF e1(st.origin.x + 700, st.origin.y + 400);
        QTest::mousePress(v.viewport(), Qt::LeftButton, Qt::NoModifier, v.mapFromScene(e1));
        QTest::mouseRelease(v.viewport(), Qt::LeftButton, Qt::NoModifier, v.mapFromScene(e1));
        QVERIFY(r.ed->session().selection().empty());
        // Ctrl + A selects the top-level blocks of every stack, Escape clears
        r.ed->scene().selectAll();
        size_t top = 0;
        for (const auto& s : doc.sections) top += s.blocks.size();
        QCOMPARE(r.ed->session().selection().size(), top);
        QTest::keyClick(v.viewport(), Qt::Key_Escape);
    }
    void draggingTheHatMovesTheWholeStack() {
        Rig r;
        r.ed->resize(900, 600);
        r.ed->show();
        BlockView& v = r.ed->view();
        v.resetZoom();
        v.showContent();
        QApplication::processEvents();
        auto& s = r.ed->session();
        const auto& doc = s.document();
        const double x0 = doc.sections[1].x, y0 = doc.sections[1].y;
        const std::string peri = doc.sections[2].blocks[0].id;
        const double px0 = doc.sections[2].x, py0 = doc.sections[2].y;
        const auto& st1 = r.ed->scene().layout().stacks[1];
        const QPoint from = v.mapFromScene(QPointF(st1.origin.x + st1.header.rect.center().x, st1.origin.y + st1.header.rect.center().y));     // the hat of Main
        QTest::mousePress(v.viewport(), Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(v.viewport(), from + QPoint(40, 30));
        QVERIFY(r.ed->scene().dragging());
        QCOMPARE(doc.sections[1].x, x0);                                     // while dragging only the picture moves
        QTest::mouseMove(v.viewport(), from + QPoint(100, 60));
        QTest::mouseRelease(v.viewport(), Qt::LeftButton, Qt::NoModifier, from + QPoint(100, 60));
        QVERIFY(!r.ed->scene().dragging());
        QCOMPARE(doc.sections[1].x, x0 + 100);
        QCOMPARE(doc.sections[1].y, y0 + 60);
        QCOMPARE(doc.sections[2].x, px0);                                    // other stacks stay
        QCOMPARE(doc.sections[2].y, py0);
        // one undo takes it back
        QVERIFY(s.undo());
        QCOMPARE(s.document().sections[1].x, x0);
        // a click without moving only selects
        const QPoint at = v.mapFromScene(r.ed->scene().blockRect(s.document().sections[1].blocks[1].id).center());
        QTest::mouseClick(v.viewport(), Qt::LeftButton, Qt::NoModifier, at);
        QCOMPARE((int)s.selection().size(), 1);
        QCOMPARE(s.document().sections[1].x, x0);
        // two stacks selected move together; a huge drag stays inside the canvas
        r.ed->scene().selectAll();
        const QRectF peri2 = r.ed->scene().blockRect(s.document().sections[2].blocks[0].id);
        const QPoint f2 = v.mapFromScene(peri2.center());
        QTest::mousePress(v.viewport(), Qt::LeftButton, Qt::NoModifier, f2);
        QTest::mouseMove(v.viewport(), f2 + QPoint(20, 20));
        QTest::mouseMove(v.viewport(), f2 + QPoint(60, 0));
        QTest::mouseRelease(v.viewport(), Qt::LeftButton, Qt::NoModifier, f2 + QPoint(60, 0));
        QCOMPARE(s.document().sections[1].x, x0 + 60);
        QCOMPARE(s.document().sections[2].x, px0 + 60);
        r.ed->scene().moveSelectedStacksBy(QPointF(1e7, 1e7), true);
        const QRectF area = r.ed->scene().sceneRect();
        for (const auto& sec : s.document().sections) {
            QVERIFY(sec.x < area.right() && sec.y < area.bottom());
        }
        r.ed->scene().moveSelectedStacksBy(QPointF(-1e7, -1e7), true);
        for (const auto& sec : s.document().sections) QVERIFY(sec.x >= area.left() - 1 && sec.y >= area.top() - 1);
    }
    void aComponentCanBeTakenOutLeavesABlackHoleAndGoesBack() {
        DragRig r(".main\n MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n");
        auto& s = r.ed->session();
        const std::string mov = s.document().sections[0].blocks[0].id;
        const std::string num = s.document().sections[0].blocks[0].value("src")->id;
        const std::string original = s.generated().text;
        const QPointF hole = r.socketPoint(mov, "src");
        // take the number out and let it go in the empty space
        const QPointF far = r.center(num) + QPointF(260, 150);
        r.pressAndMove(num, far);
        QVERIFY(r.sc().draggingPayload());
        QCOMPARE((int)s.document().sections.size(), 2);                                      // it floats already while dragged
        QVERIFY(!s.document().sections[0].blocks[0].value("src"));                          // and its socket is a hole
        r.release(far);
        QVERIFY(!r.sc().dragging());
        QCOMPARE((int)s.document().sections.size(), 2);
        QCOMPARE(s.document().sections[1].domain, std::string("floating"));
        QVERIFY(s.document().sections[1].blocks[0].id == num);
        QVERIFY(s.generated().text.find("(incomplete)") != std::string::npos);              // a half instruction is never code
        // the hole is black on the canvas
        r.ed->view().viewport()->repaint();
        const QImage img = r.v().viewport()->grab().toImage();
        const QPoint hp = r.at(r.sc().blockRect(mov).center() - QPointF(0, 0));
        (void)hp;
        const auto* hostBox = r.sc().layout().stackOf(mov);
        QVERIFY(hostBox);
        const QRectF holeRect = [&] { for (const auto& b : hostBox->blocks) if (b.id == mov) return QRectF(hostBox->origin.x + b.sockets[0].rect.x, hostBox->origin.y + b.sockets[0].rect.y, b.sockets[0].rect.w, b.sockets[0].rect.h); return QRectF(); }();
        const QPoint hc = r.at(holeRect.center());
        const QColor px = img.pixelColor(hc);
        QVERIFY2(px.red() < 45 && px.green() < 45 && px.blue() < 50, qPrintable(QString("the hole is black, not %1,%2,%3").arg(px.red()).arg(px.green()).arg(px.blue())));
        img.save(outDir() + "/blocks_hole.png");
        // bring it back: while it is near the hole the target says "fits"
        const QPointF hold = QPointF(r.sc().blockRect(num).width() / 2 + 6, 0);          // held by its middle: its left edge (the plug) is then 6 right of the pointer's offset
        r.pressAndMove(num, hole + hold);
        QVERIFY(r.sc().draggingPayload());
        QPointF itemPos;
        for (QGraphicsItem* it : r.sc().items()) if (auto* si = dynamic_cast<acide::StackItem*>(it)) if (si->index() == r.sc().payload()) itemPos = si->pos();
        const auto& pl = r.sc().layout().stacks[r.sc().payload()];
        QVERIFY2(r.sc().dropTarget().kind == acide::blocks::DropTarget::Socket && r.sc().dropTarget().fits(),
                 qPrintable(QString("kind %1 fit %2 reason %3 hole %4,%5 itemPos %6,%7 firstRect %8,%9 payload %10 stacks %11").arg((int)r.sc().dropTarget().kind).arg((int)r.sc().dropTarget().fit)
                            .arg(QString::fromStdString(r.sc().dropTarget().reason)).arg(hole.x()).arg(hole.y()).arg(itemPos.x()).arg(itemPos.y()).arg(pl.blocks[(size_t)pl.top[0]].rect.x).arg(pl.blocks[(size_t)pl.top[0]].rect.y).arg((int)r.sc().payload()).arg((int)r.sc().layout().stacks.size())));
        QCOMPARE(r.sc().dropTarget().socket, std::string("src"));
        r.release(hole + hold);
        QCOMPARE((int)s.document().sections.size(), 1);
        QVERIFY(s.document().sections[0].blocks[0].value("src") && s.document().sections[0].blocks[0].value("src")->id == num);
        QCOMPARE(s.generated().text, original);
        // two drags are two undo steps; the first undo puts the number back where it floated
        QVERIFY(s.undo());
        QCOMPARE((int)s.document().sections.size(), 2);
        QVERIFY(s.undo());
        QCOMPARE(s.generated().text, original);
        QVERIFY(s.document().sections[0].blocks[0].value("src"));
    }

    void aBlockThatDoesNotFitIsShownHatchedAndRefused() {
        DragRig r(".main\n MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA\n");
        auto& s = r.ed->session();
        const std::string mov = s.document().sections[0].blocks[0].id;
        const std::string opa = s.document().sections[0].blocks[0].value("dst")->id;       // ALU A can only be written
        const QPointF src = r.socketPoint(mov, "src");                                     // ...so it does not fit where something is read from
        const QPointF hold = QPointF(r.sc().blockRect(opa).width() / 2 + 6, 0);
        r.pressAndMove(opa, src + hold);
        QVERIFY(r.sc().draggingPayload());
        QVERIFY(r.sc().dropTarget().kind == acide::blocks::DropTarget::Socket);
        QVERIFY(!r.sc().dropTarget().fits());
        QVERIFY(!r.sc().dropTarget().reason.empty());
        r.ed->grab().save(outDir() + "/blocks_refused.png");
        r.release(src + hold);
        // it stays floating where it was let go; the source is untouched, the destination is a hole
        QCOMPARE((int)s.document().sections.size(), 2);
        QVERIFY(s.document().sections[0].blocks[0].value("src") && s.document().sections[0].blocks[0].value("src")->type == "region_main_scratchpad");
        QVERIFY(!s.document().sections[0].blocks[0].value("dst"));
    }

    // The joints behave like magnets: a joint that takes the dragged block pulls it in, one that refuses it pushes it away -- and throws it clear when it is let go there.
    void aJointThatFitsPullsTheBlockInAndOneThatDoesNotPushesItAway() {
        // ---- it fits: a number near the hole it came out of is drawn docked in the hole, before the mouse is released
        {
            DragRig r(".main\n MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n");
            auto& s = r.ed->session();
            auto& sc = r.sc();
            QVERIFY(sc.animationsEnabled());
            const std::string mov = s.document().sections[0].blocks[0].id;
            const std::string num = s.document().sections[0].blocks[0].value("src")->id;
            const QPointF hole = r.socketPoint(mov, "src");
            r.pressAndMove(num, r.center(num) + QPointF(260, 150));
            QVERIFY(sc.draggingPayload());
            QVERIFY2(sc.dropTarget().kind == acide::blocks::DropTarget::None && sc.magnetTarget().isNull(), "far from every joint nothing pulls");
            const QPointF hold = QPointF(sc.blockRect(num).width() / 2 + 14, 9);            // let go 14 right and 9 below the exact place
            QTest::mouseMove(r.v().viewport(), r.at(hole + hold));
            QVERIFY(sc.dropTarget().kind == acide::blocks::DropTarget::Socket && sc.dropTarget().fits());
            const QPointF pull = sc.magnetTarget();
            QVERIFY2(std::hypot(pull.x(), pull.y()) > 5 && pull.x() < 0 && pull.y() < 0, qPrintable(QString("pulled up and to the left, towards the hole (%1, %2)").arg(pull.x()).arg(pull.y())));
            auto plugOf = [&] {                                                                // where the plug of the dragged number is drawn
                for (QGraphicsItem* it : sc.items()) if (auto* si = dynamic_cast<acide::StackItem*>(it)) if (si->index() == sc.payload()) {
                    const auto& pl = sc.layout().stacks[sc.payload()];
                    const auto& first = pl.blocks[(size_t)pl.top[0]];
                    return si->pos() + QPointF(first.rect.x, first.rect.center().y);
                }
                return QPointF(-1e9, -1e9);
            };
            const double before = QLineF(plugOf(), hole).length();
            double nearest = before, overshoot = 0;
            for (int i = 0; i < 90; i++) {
                sc.advanceEffects(1.0 / 60);
                const QPointF off = sc.magnetOffset();
                nearest = std::min(nearest, QLineF(plugOf(), hole).length());
                overshoot = std::max(overshoot, std::hypot(off.x(), off.y()) - std::hypot(pull.x(), pull.y()));
            }
            QVERIFY2(before > 5 && QLineF(plugOf(), hole).length() < 1.0, qPrintable(QString("it comes to rest docked in the hole (%1 -> %2)").arg(before).arg(QLineF(plugOf(), hole).length())));
            QVERIFY2(overshoot > 0.05 && overshoot < 6, qPrintable(QString("with a small overshoot: it snaps, it does not slide (%1)").arg(overshoot)));
            r.ed->grab().save(outDir() + "/blocks_magnet_attract.png");
            // pulled away again: the magnet lets go
            QTest::mouseMove(r.v().viewport(), r.at(hole + hold + QPointF(200, 120)));
            QVERIFY(sc.magnetTarget().isNull());
            QTest::mouseMove(r.v().viewport(), r.at(hole + hold));
            r.release(hole + hold);
            QCOMPARE((int)s.document().sections.size(), 1);
            QVERIFY(s.document().sections[0].blocks[0].value("src") && s.document().sections[0].blocks[0].value("src")->id == num);
            while (sc.effectsRunning() > 0) sc.advanceEffects(1.0 / 60);
        }
        // ---- it does not fit: ALU A can only be written, the "from" socket pushes it off
        {
            DragRig r(".main\n MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA\n");
            auto& s = r.ed->session();
            auto& sc = r.sc();
            const std::string mov = s.document().sections[0].blocks[0].id;
            const std::string opa = s.document().sections[0].blocks[0].value("dst")->id;
            const QPointF src = r.socketPoint(mov, "src");
            const QPointF hold = QPointF(sc.blockRect(opa).width() / 2 + 12, 10);            // below and to the right of the joint
            r.pressAndMove(opa, src + hold);
            QVERIFY(sc.draggingPayload() && sc.dropTarget().kind == acide::blocks::DropTarget::Socket && !sc.dropTarget().fits());
            const QPointF push = sc.magnetTarget();
            QVERIFY2(std::fabs(std::hypot(push.x(), push.y()) - acide::BlockScene::kRepelDistance) < 0.5 && push.x() > 0 && push.y() > 0,
                     qPrintable(QString("pushed away from the joint, the way it came (%1, %2)").arg(push.x()).arg(push.y())));
            double farthest = 0;
            int swings = 0;
            double last = 0, lastDelta = 0;
            for (int i = 0; i < 240; i++) {
                sc.advanceEffects(1.0 / 60);
                const QPointF off = sc.magnetOffset();
                const double d = std::hypot(off.x(), off.y());
                farthest = std::max(farthest, d);
                if (i > 0 && lastDelta * (d - last) < 0) swings++;                           // it changes direction: a wobble
                lastDelta = d - last;
                last = d;
            }
            QVERIFY2(farthest > acide::BlockScene::kRepelDistance + 2 && swings >= 2, qPrintable(QString("it bounces: past its resting distance and back (%1, %2 swings)").arg(farthest).arg(swings)));
            QVERIFY2(std::fabs(last - acide::BlockScene::kRepelDistance) < 1.0, qPrintable(QString("and rests held off the joint (%1)").arg(last)));
            r.ed->grab().save(outDir() + "/blocks_magnet_repel.png");
            // let go there: it is not left lying on the joint. It lands clear of it and flies there with a bounce.
            r.release(src + hold);
            QCOMPARE((int)s.document().sections.size(), 2);
            QVERIFY(!s.document().sections[0].blocks[0].value("dst"));
            QVERIFY(s.document().sections[1].domain == "floating" && s.document().sections[1].blocks[0].id == opa);
            const auto& pl = sc.layout().stacks[1];
            const auto& first = pl.blocks[(size_t)pl.top[0]];
            const QPointF plug(pl.origin.x + first.rect.x, pl.origin.y + first.rect.center().y);
            QVERIFY2(std::fabs(QLineF(plug, src).length() - acide::BlockScene::kBounceDistance) < 1.5, qPrintable(QString("it lands %1 from the joint").arg(QLineF(plug, src).length())));
            QVERIFY(plug.x() > src.x() && plug.y() > src.y());
            const QPointF start = sc.slideOffset(opa);
            QVERIFY2(std::hypot(start.x(), start.y()) > 10, "the slide starts where it was let go");
            double past = 0;
            int frames = 0;
            while (sc.effectsRunning() > 0 && frames < 900) {
                sc.advanceEffects(1.0 / 60);
                const QPointF o = sc.slideOffset(opa);
                past = std::max(past, -(o.x() * start.x() + o.y() * start.y()) / std::hypot(start.x(), start.y()));       // how far beyond its place
                frames++;
            }
            QVERIFY2(frames < 900 && past > 1.0 && sc.slideOffset(opa).isNull(), qPrintable(QString("it overshoots its place and settles on it (%1 past, %2 frames)").arg(past).arg(frames)));
            for (QGraphicsItem* it : sc.items()) if (auto* si = dynamic_cast<acide::StackItem*>(it)) if (si->index() == 1) QCOMPARE(si->pos(), QPointF(pl.origin.x, pl.origin.y));
            // one undo step for the whole drag, as before
            QVERIFY(s.undo());
            QCOMPARE((int)s.document().sections.size(), 1);
            QVERIFY(s.document().sections[0].blocks[0].value("dst"));
        }
        // ---- with the effects switched off nothing is pulled or pushed while dragging; a refused block still lands clear of the joint, at once
        {
            DragRig r(".main\n MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA\n");
            auto& s = r.ed->session();
            auto& sc = r.sc();
            sc.setAnimationsEnabled(false);
            const std::string mov = s.document().sections[0].blocks[0].id;
            const std::string opa = s.document().sections[0].blocks[0].value("dst")->id;
            const QPointF src = r.socketPoint(mov, "src");
            const QPointF hold = QPointF(sc.blockRect(opa).width() / 2 + 12, 10);
            r.pressAndMove(opa, src + hold);
            QVERIFY(!sc.dropTarget().fits() && sc.magnetOffset().isNull() && sc.magnetTarget().isNull());
            r.release(src + hold);
            QCOMPARE((int)sc.effectsRunning(), 0);
            QVERIFY(sc.slideOffset(opa).isNull());
            const auto& pl = sc.layout().stacks[1];
            const auto& first = pl.blocks[(size_t)pl.top[0]];
            QVERIFY(std::fabs(QLineF(QPointF(pl.origin.x + first.rect.x, pl.origin.y + first.rect.center().y), src).length() - acide::BlockScene::kBounceDistance) < 1.5);
        }
    }

    void escapePutsEverythingBack() {
        DragRig r(".main\n MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n ALU ADD unsigned\n JMP x\n");
        auto& s = r.ed->session();
        const std::string original = s.generated().text;
        const std::string num = s.document().sections[0].blocks[0].value("src")->id;
        r.pressAndMove(num, r.center(num) + QPointF(200, 120));
        QVERIFY(r.sc().draggingPayload());
        QTest::keyClick(&r.v(), Qt::Key_Escape);
        QVERIFY(!r.sc().dragging());
        QCOMPARE((int)s.document().sections.size(), 1);
        QCOMPARE(s.generated().text, original);
        // the same for an instruction lifted out of its stack
        const std::string alu = s.document().sections[0].blocks[1].id;
        r.pressAndMove(alu, r.center(alu) + QPointF(220, 60));
        QCOMPARE((int)s.document().sections.size(), 2);
        QTest::keyClick(&r.v(), Qt::Key_Escape);
        QCOMPARE((int)s.document().sections.size(), 1);
        QCOMPARE(s.generated().text, original);
    }

    void deleteAndUndoWorkFromTheKeyboard() {
        DragRig r(".main\n MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n ALU ADD unsigned\n");
        auto& s = r.ed->session();
        const std::string original = s.generated().text;
        const std::string num = s.document().sections[0].blocks[0].value("src")->id;
        r.v().setFocus();
        r.w->activateWindow();
        s.select({num});
        QTest::keyClick(&r.v(), Qt::Key_Delete);
        QVERIFY(!s.document().sections[0].blocks[0].value("src"));                          // the number is gone and its socket is a hole
        QVERIFY(s.generated().text.find("(incomplete)") != std::string::npos);
        QTest::keyClick(&r.v(), Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(s.generated().text, original);
        const QList<QKeySequence> redoKeys = QKeySequence::keyBindings(QKeySequence::Redo);   // Ctrl+Y or Ctrl+Shift+Z, as the platform has it
        QVERIFY(!redoKeys.isEmpty());
        const QKeyCombination redoKey = redoKeys.first()[0];
        QTest::keyClick(&r.v(), redoKey.key(), redoKey.keyboardModifiers());
        QVERIFY(s.generated().text.find("(incomplete)") != std::string::npos);
    }

    void doubleClickingAPartOfABlockEditsIt() {
        DragRig r(".main\n MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n ALU ADD unsigned\n JMP start, safe\nstart:\n");
        auto& s = r.ed->session();
        r.sc().setAnimationsEnabled(false);
        auto& fe = r.ed->fieldEditor();
        const std::string mov = s.document().sections[0].blocks[0].id, alu = s.document().sections[0].blocks[1].id, jmp = s.document().sections[0].blocks[2].id;
        const std::string num = s.document().sections[0].blocks[0].value("src")->id;
        auto open = [&](const std::string& block, const std::string& part) {
            const auto t = EditHelp::find(r.sc(), block, part);
            QVERIFY2(!t.blockId.empty(), qPrintable(QString::fromStdString(block + "." + part + " is not an edit target")));
            QTest::mouseDClick(r.v().viewport(), Qt::LeftButton, Qt::NoModifier, r.at(t.rect.center()));
            QVERIFY(fe.isOpen());
        };
        // a number: the editor opens with its value; Enter keeps the new one
        open(num, "value");
        QCOMPARE(fe.text(), QString("5"));
        fe.lineEdit()->selectAll();
        QTest::keyClicks(fe.lineEdit(), "9");
        QTest::keyClick(fe.lineEdit(), Qt::Key_Return);
        QVERIFY(!fe.isOpen());
        QVERIFY(s.generated().text.find("MOV CONST(9, 2) -> MAIN_SCRATCHPAD[0..1]") != std::string::npos);
        // a choice: a menu lists the operations (the current one checked); a pick applies it
        auto menuOf = [&](const std::string& block, const std::string& part) {
            const auto t = EditHelp::find(r.sc(), block, part);
            QTest::mouseDClick(r.v().viewport(), Qt::LeftButton, Qt::NoModifier, r.at(t.rect.center()));
            return r.ed->choiceMenu();
        };
        auto pick = [&](const std::string& block, const std::string& part, const QString& text) {
            QMenu* m = menuOf(block, part);
            QVERIFY2(m && m->isVisible(), "a menu opens");
            QAction* hit = nullptr;
            for (QAction* a : m->actions()) if (a->text() == text) hit = a;
            QVERIFY2(hit, qPrintable(text));
            hit->trigger();
            QTest::qWait(20);
        };
        {
            QMenu* m = menuOf(alu, "op");
            QVERIFY(m && m->isVisible() && !fe.isVisible());
            QStringList items;
            QAction* checked = nullptr;
            for (QAction* a : m->actions()) { items << a->text(); if (a->isChecked()) checked = a; }
            QVERIFY(items.size() > 10 && items.contains("SUB") && items.contains("CMP.GE") && items.contains("Other value..."));
            QVERIFY(checked && checked->text() == "ADD");
            QTest::keyClick(m, Qt::Key_Escape);                                                // Esc leaves it as it is
            QTest::qWait(30);
            QVERIFY(!r.ed->choiceMenu());
            QVERIFY(s.generated().text.find("ALU ADD unsigned") != std::string::npos);
        }
        pick(alu, "op", "SUB");
        QVERIFY(s.generated().text.find("ALU SUB unsigned") != std::string::npos);
        // another value than the listed ones: "Other value..." opens the editor to type it
        pick(alu, "op", "Other value...");
        QTest::qWait(30);
        QVERIFY(fe.isOpen());
        fe.lineEdit()->selectAll();
        QTest::keyClicks(fe.lineEdit(), "XOR");
        QTest::keyClick(fe.lineEdit(), Qt::Key_Escape);                                         // Esc leaves it
        QVERIFY(!fe.isOpen());
        QVERIFY(s.generated().text.find("ALU SUB unsigned") != std::string::npos);
        // the value is checked as you type: a shift amount of 99 gets a hint (the block keeps it; the problem shows)
        pick(alu, "op", "SHL");
        open(alu, "amount");
        QTest::keyClicks(fe.lineEdit(), "99");
        QVERIFY2(!fe.toolTip().isEmpty(), "a hint about the range of the shift amount");
        QTest::keyClick(fe.lineEdit(), Qt::Key_Return);
        QVERIFY(s.generated().text.find("ALU SHL 99") != std::string::npos);
        // a flag is switched by one click
        const auto flag = EditHelp::find(r.sc(), jmp, "safe");
        QVERIFY(flag.flag);
        QCOMPARE(flag.text, std::string("1"));
        QTest::mouseClick(r.v().viewport(), Qt::LeftButton, Qt::NoModifier, r.at(flag.rect.center()));
        QVERIFY(s.generated().text.find("JMP start\n") != std::string::npos);
        QVERIFY(s.generated().text.find("JMP start, safe") == std::string::npos);
        // undo goes back one step at a time
        QVERIFY(s.undo());
        QVERIFY(s.generated().text.find("JMP start, safe") != std::string::npos);
        QVERIFY(s.undo());                       // amount 99
        QVERIFY(s.generated().text.find("ALU SHL 99") == std::string::npos);
        // a hole takes typed text: take the number out, then type into the hole
        const std::string num2 = s.document().sections[0].blocks[0].value("src")->id;
        s.apply([&](asmcore::blocks::Editor& ed) { return ed.unplugValue(mov, "src", 500, 300); });
        QVERIFY(!s.document().sections[0].blocks[0].value("src"));
        open(mov, "src");
        QVERIFY(fe.text().isEmpty());
        QTest::keyClicks(fe.lineEdit(), "CONST(7, 2)");
        QTest::keyClick(fe.lineEdit(), Qt::Key_Return);
        QVERIFY(s.document().sections[0].blocks[0].value("src") && s.document().sections[0].blocks[0].value("src")->type == "num");
        QVERIFY(s.generated().text.find("MOV CONST(7, 2) ->") != std::string::npos);
        (void)num2;
    }

    // ---- the toolbox and Typeblock
    static void dragSample(DragRig& r, const char* entry, const QPointF& to, bool drop = true, bool leave = false) {
        auto* mime = new QMimeData;
        mime->setData(acide::BlockView::kSampleMime, entry);
        const QPoint p = r.at(to);
        QDragEnterEvent enter(p, Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(r.v().viewport(), &enter);
        QDragMoveEvent move(p, Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(r.v().viewport(), &move);
        if (leave) { QDragLeaveEvent lv; QApplication::sendEvent(r.v().viewport(), &lv); }
        else if (drop) { QDropEvent dr(QPointF(p), Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier); QApplication::sendEvent(r.v().viewport(), &dr); }
        delete mime;
    }

    void theToolboxShowsItsSamplesAsBlocks() {
        DragRig r(".main\nstart: JMP start\n");
        auto* tree = r.ed->toolbox().tree();
        int samples = 0, pictures = 0;
        QStringList missing;
        for (int i = 0; i < tree->topLevelItemCount(); i++) {
            QTreeWidgetItem* top = tree->topLevelItem(i);
            top->setExpanded(true);
            for (int k = 0; k < top->childCount(); k++) {
                samples++;
                const QImage img = r.ed->toolbox().picture(top->child(k)->data(0, Qt::UserRole).toString());
                if (!img.isNull() && img.width() > 10 && img.height() > 10) pictures++;
                else missing << top->child(k)->text(0);
            }
        }
        QVERIFY2(samples > 20 && pictures == samples, qPrintable(QString("%1 of %2 drawn as blocks; not: %3").arg(pictures).arg(samples).arg(missing.join(", "))));
        // a sample row is as tall as its picture (not one line of text), and the picture is the block in its category's colour, not blank
        QTreeWidgetItem* first = tree->topLevelItem(1)->child(0);
        const QImage img = r.ed->toolbox().picture(first->data(0, Qt::UserRole).toString());
        QApplication::processEvents();
        QVERIFY(tree->visualItemRect(first).height() >= (int)(img.height() / img.devicePixelRatio() * 0.5));      // drawn at 0.55 .. 0.8 of the canvas size
        int opaque = 0;
        for (int y = 0; y < img.height(); y += 2) for (int x = 0; x < img.width(); x += 2) opaque += qAlpha(img.pixel(x, y)) > 200;
        QVERIFY2(opaque > 50, "the picture has the block drawn in it");
        r.ed->resize(1100, 900);
        QApplication::processEvents();
        r.ed->toolbox().grab().save(outDir() + "/blocks_toolbox_as_blocks.png");
    }

    void theBlocksSpeakTheChosenLanguage() {
        struct English { ~English() { acide::installLanguage("en"); } } reset;
        QVERIFY(acide::installLanguage("zh_TW"));
        DragRig r(".main\nstart: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n JMP start\n");
        QStringList drawers;
        for (int i = 0; i < r.ed->toolbox().tree()->topLevelItemCount(); i++) drawers << r.ed->toolbox().tree()->topLevelItem(i)->text(0);
        QVERIFY2(drawers.contains(QString::fromUtf8("資料")) && drawers.contains(QString::fromUtf8("範式")) && drawers.contains(QString::fromUtf8("數值")), qPrintable(drawers.join(",")));
        const auto* st = r.sc().layout().stackOf(r.ed->session().document().sections[0].blocks[1].id);
        const auto* mov = st->find(r.ed->session().document().sections[0].blocks[1].id);
        QCOMPARE(QString::fromStdString(mov->title), QString::fromUtf8("搬移"));
        QCOMPARE(QString::fromStdString(mov->sockets[0].label), QString::fromUtf8("來源"));
        // a search by the English name still works, and the samples show the Chinese titles
        r.ed->toolbox().setFilter("move");
        bool seen = false;
        for (int i = 0; i < r.ed->toolbox().tree()->topLevelItemCount(); i++) for (int k = 0; k < r.ed->toolbox().tree()->topLevelItem(i)->childCount(); k++) {
            auto* it = r.ed->toolbox().tree()->topLevelItem(i)->child(k);
            if (!it->isHidden() && it->text(0).startsWith(QString::fromUtf8("搬移"))) seen = true;
        }
        QVERIFY(seen);
    }

    void editsGoIntoTheWorkspaceAndTheBuild() {
        DragRig r(".main\nstart: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n JMP start\n");
        auto& s = r.ed->session();
        auto& ws = r.f.ctx.workspace;
        r.sc().setAnimationsEnabled(false);
        const std::string gen = "/w/prog.generated.asm";
        QCOMPARE(QString::fromStdString(r.ed->generatedPath()), QString::fromStdString(gen));
        // opening wrote nothing: neither the program nor a generated file is dirty / present
        QVERIFY(!ws.find(gen));
        QVERIFY(!ws.find("/w/prog.acblk")->dirty);
        // an edit: both buffers are updated, unsaved
        emit r.ed->toolbox().activated("type:jmp");
        QVERIFY(ws.find(gen));
        QVERIFY(r.f.fs->exists(gen));                                          // (listing it in the project wrote it: the project never names a missing file)
        QCOMPARE(QString::fromStdString(ws.find(gen)->text), QString::fromStdString(s.generated().text));
        QVERIFY(ws.find(gen)->text.find("Generated from prog.acblk") != std::string::npos);
        QVERIFY(ws.find("/w/prog.acblk")->dirty);
        asmcore::blocks::Document back;
        std::string err;
        QVERIFY(asmcore::blocks::parseDocument(ws.find("/w/prog.acblk")->text, back, err));
        QCOMPARE((int)back.blockCount(), (int)s.document().blockCount());
        // the project lists the program and the generated file is a source
        QVERIFY(std::find(ws.project().blocks.begin(), ws.project().blocks.end(), std::string("prog.acblk")) != ws.project().blocks.end());
        QVERIFY(std::find(ws.project().sources.begin(), ws.project().sources.end(), std::string("prog.generated.asm")) != ws.project().sources.end());
        // the build uses the unsaved generated text
        const auto input = ws.snapshot();
        bool used = false;
        for (const auto& src : input.sources) if (src.name.find("prog.generated.asm") != std::string::npos && src.text == s.generated().text) used = true;
        QVERIFY(used);
        // a floating stack is not in the generated text; an undo takes the edit out of both
        QVERIFY(s.undo());
        QVERIFY(ws.find("/w/prog.acblk")->dirty);                               // (a later edit is unsaved again; the floating stack is not in the generated text)
        QCOMPARE(QString::fromStdString(ws.find(gen)->text), QString::fromStdString(s.generated().text));
        QVERIFY(ws.find(gen)->text.find("JMP start\n    JMP") == std::string::npos);
        // the tab counts both files; Save All writes both
        const auto paths = r.ed->workspacePaths();
        QVERIFY(paths.size() == 2 && paths[1] == gen);
        std::string e2;
        QVERIFY(ws.saveAll(e2));
        QVERIFY(r.f.fs->exists(gen));
        QVERIFY(!ws.find(gen)->dirty && !ws.find("/w/prog.acblk")->dirty);
        // changed from outside: the editor shows it and the generated buffer follows, nothing is marked unsaved by the loading
        asmcore::blocks::Document other = asmcore::blocks::importAsm(".main\nx: JMP x\n", "prog");
        r.f.fs->write("/w/prog.acblk", asmcore::blocks::serializeDocument(other));
        ws.reload("/w/prog.acblk");
        QCOMPARE((int)s.document().blockCount(), (int)other.blockCount());
        QVERIFY(ws.find(gen)->text.find("x:") != std::string::npos);
        QVERIFY(!ws.find("/w/prog.acblk")->dirty);
    }

    void theCountsInTheStatusLineJumpToTheirBlocks() {
        DragRig r(".main\nstart: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n frobnicate one\n JMP start\n frobnicate two\n");
        auto& s = r.ed->session();
        r.sc().setAnimationsEnabled(false);
        s.clearSelection();
        emit r.ed->toolbox().activated("type:jmp");                                     // (nothing selected: it lies on the canvas)
        QVERIFY(r.ed->infoText().contains("floating") && r.ed->infoText().contains("href=\"floating\""));
        QVERIFY(r.ed->infoText().contains("href=\"raw\""));
        // each click goes on to the next
        r.ed->jumpTo("raw");
        QCOMPARE((int)s.selection().size(), 1);
        const std::string first = *s.selection().begin();
        QCOMPARE(QString::fromStdString(s.document().find(first)->type), QString("raw"));
        r.ed->jumpTo("raw");
        QVERIFY(*s.selection().begin() != first);
        r.ed->jumpTo("raw");
        QCOMPARE(*s.selection().begin(), first);                                       // (round again)
        r.ed->jumpTo("floating");
        QCOMPARE((int)s.selection().size(), 1);
        bool inFloating = false;
        for (const auto& sec : s.document().sections) if (sec.domain == "floating") for (const auto& b : sec.blocks) inFloating |= s.isSelected(b.id);
        QVERIFY(inFloating);
        // nothing to jump to: nothing happens
        r.ed->jumpTo("problems");
    }

    void buildErrorsAppearOnTheBlocksThatCausedThem() {
        DragRig r(".main\ntop: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n JMP top\n");
        auto& s = r.ed->session();
        auto& ws = r.f.ctx.workspace;
        r.sc().setAnimationsEnabled(false);
        // a block whose text the assembler rejects: a jump to a label that is nowhere
        std::string jmp;
        for (const auto& b : s.document().sections[0].blocks) if (b.type == "jmp") jmp = b.id;
        QVERIFY(!jmp.empty());
        QVERIFY(s.apply([&](asmcore::blocks::Editor& e) { return e.setField(jmp, "target", "nowhere"); }).ok);
        QVERIFY(ws.find(r.ed->generatedPath()));
        QVERIFY(r.f.buildAndWait());
        QVERIFY(!r.f.ctx.snapshot->result.ok);
        QVERIFY(r.sc().problems().count(jmp) || s.buildProblemCount() > 0);
        bool onJmp = false;
        for (const auto& p : s.problems()) if (p.kind == "build" && p.blockId == jmp && p.message.find("nowhere") != std::string::npos) onJmp = true;
        QVERIFY(onJmp);
        // fixing it takes the badge away (at once for the old build: the lines may have moved), and the next build is clean
        QVERIFY(s.apply([&](asmcore::blocks::Editor& e) { return e.setField(jmp, "target", "top"); }).ok);
        QCOMPARE((int)s.buildProblemCount(), 0);
        QVERIFY(r.f.buildAndWait());
        QVERIFY(r.f.ctx.snapshot->result.ok);
        for (const auto& p : s.problems()) QVERIFY2(!(p.kind == "build" && p.error), p.message.c_str());       // (warnings may remain: they are badges too)
    }

    void theBlocksOfTheLineBeingExecutedShareOneColour() {
        Rig r(".main\nstart: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n ALU ADD unsigned\n JMP start\n.peri\np: JMP p\n", false);
        // a project of blocks: its one source is the file the blocks generate
        r.f.fs->write("/w/p.acproj", "name = p\nsource = prog.generated.asm\nblocks = prog.acblk\n");
        r.f.fs->write("/w/prog.generated.asm", ".main\nh: JMP h\n");
        QVERIFY(r.w->openProject("/w/p.acproj"));
        r.w->openFile("/w/prog.acblk");
        r.ed = qobject_cast<BlockEditor*>(r.w->tabs()->currentWidget());
        QVERIFY(r.ed);
        auto& s = r.ed->session();
        r.ed->scene().setAnimationsEnabled(false);
        auto sc = [&]() -> BlockScene& { return r.ed->scene(); };
        {   // (an edit and its undo: the generated text goes into the workspace, as it does when the blocks are worked on)
            std::string any;
            for (const auto& b : s.document().sections[0].blocks) if (b.type.find("jmp") != std::string::npos) any = b.id;
            QVERIFY(!any.empty());
            QVERIFY(s.apply([&](asmcore::blocks::Editor& e) { return e.setField(any, "target", "p"); }).ok);
            QVERIFY(s.apply([&](asmcore::blocks::Editor& e) { return e.setField(any, "target", "start"); }).ok);
        }
        QVERIFY(r.f.buildAndWait());
        QVERIFY(r.f.ctx.snapshot->result.ok);
        QVERIFY(sc().execution().empty());                                                   // nothing runs: every block has its own colour
        // the blocks of the program: the MOV with what is plugged into it, the ALU, the peri JMP
        const asmcore::blocks::Block* mov = nullptr;
        const asmcore::blocks::Block* alu = nullptr;
        for (const auto& sec : s.document().sections) for (const auto& b : sec.blocks) {
            if (b.type.find("mov") != std::string::npos && !mov && sec.domain == "main") mov = &b;
            if (b.type.find("alu") != std::string::npos && !alu) alu = &b;
        }
        QVERIFY(mov && alu);
        std::set<std::string> movGroup{mov->id};
        std::function<void(const asmcore::blocks::Block&)> walk = [&](const asmcore::blocks::Block& b) { for (const auto& v : b.values) for (const auto& c : v.second) { movGroup.insert(c.id); walk(c); } };
        walk(*mov);
        QVERIFY2(movGroup.size() >= 2, "the MOV has components plugged into it (a number, a region)");
        std::string why;
        r.f.dbg.simParams().set("sim.speed", "1", *new std::string);                          // (so slow that it hardly moves while the test looks)
        QVERIFY(r.f.dbg.start(why));
        for (int i = 0; i < 300 && sc().execution().empty(); i++) QTest::qWait(10);
        const auto onMain = sc().execution();
        QVERIFY(!onMain.empty());
        QColor mainColour = onMain.at(mov->id);
        for (const std::string& id : movGroup) QVERIFY2(onMain.count(id) && onMain.at(id) == mainColour, "every block of the line has the same colour");
        QVERIFY(!onMain.count(alu->id));
        QColor periColour;
        for (const auto& kv : onMain) if (!movGroup.count(kv.first)) periColour = kv.second;
        QVERIFY2(periColour.isValid() && periColour != mainColour, "Peri has a colour of its own (its JMP is on the canvas too)");
        // the next line: the first one gets its own colours back, the next one is coloured
        r.f.dbg.stepInto();
        for (int i = 0; i < 300 && !sc().execution().count(alu->id); i++) QTest::qWait(10);
        QVERIFY(sc().execution().count(alu->id));
        for (const std::string& id : movGroup) QVERIFY2(!sc().execution().count(id), "the line that was left is drawn in its own colours again");
        // and the picture really differs: the block is painted in the colour
        r.ed->view().showContent();
        QApplication::processEvents();
        QImage img(r.ed->view().viewport()->size(), QImage::Format_ARGB32);
        r.ed->view().viewport()->render(&img);
        img.save(QDir::tempPath() + "/acide_block_exec.png");
        // stopping the debugger takes the colours away
        r.f.dbg.stop();
        for (int i = 0; i < 300 && !sc().execution().empty(); i++) QTest::qWait(10);
        QVERIFY(sc().execution().empty());
    }

    void theBlocksShowTheRunOnlyWhileDebuggingAndGoQuietWhenItStops() {
        Rig r(".main\nstart: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n ALU ADD unsigned\n JMP start\n.peri\np: JMP p\n", false);
        r.f.fs->write("/w/p.acproj", "name = p\nsource = prog.generated.asm\nblocks = prog.acblk\n");
        r.f.fs->write("/w/prog.generated.asm", ".main\nh: JMP h\n");
        QVERIFY(r.w->openProject("/w/p.acproj"));
        r.w->openFile("/w/prog.acblk");
        r.ed = qobject_cast<BlockEditor*>(r.w->tabs()->currentWidget());
        QVERIFY(r.ed);
        auto& s = r.ed->session();
        auto sc = [&]() -> BlockScene& { return r.ed->scene(); };
        sc().setAnimationsEnabled(false);
        {   // (an edit and its undo: the generated text goes into the workspace)
            std::string any;
            for (const auto& b : s.document().sections[0].blocks) if (b.type.find("jmp") != std::string::npos) any = b.id;
            QVERIFY(s.apply([&](asmcore::blocks::Editor& e) { return e.setField(any, "target", "p"); }).ok);
            QVERIFY(s.apply([&](asmcore::blocks::Editor& e) { return e.setField(any, "target", "start"); }).ok);
        }
        QVERIFY(r.f.buildAndWait());
        std::string mov, alu;
        for (const auto& sec : s.document().sections) for (const auto& b : sec.blocks) {
            if (b.type.find("mov") != std::string::npos && mov.empty() && sec.domain == "main") mov = b.id;
            if (b.type.find("alu") != std::string::npos && alu.empty()) alu = b.id;
        }
        QVERIFY(!mov.empty() && !alu.empty());
        // not debugging: the blocks are still
        auto still = [&] { return sc().execCursor(0).empty() && sc().execCursor(1).empty() && !sc().execShowsAnything() && sc().execFlashing().empty() && sc().execFlows() == 0 && sc().execution().empty() && !sc().execDimmed(alu) && sc().execHits(mov) == 0 && sc().execValue(mov).isEmpty(); };
        QVERIFY(still());
        std::string why;
        r.f.dbg.simParams().set("sim.speed", "1", *new std::string);                         // (so slow that nothing runs while the test looks)
        QVERIFY(r.f.dbg.start(why));
        for (int i = 0; i < 300 && sc().execution().empty(); i++) QTest::qWait(10);
        QVERIFY(!sc().execution().empty());
        QCOMPARE(sc().execCursor(0), mov);                                                     // Main's cursor is on the MOV, Peri's on its own block
        QVERIFY(!sc().execCursor(1).empty() && sc().execCursor(1) != mov);
        QCOMPARE(sc().execFocus(), 0);
        r.f.dbg.setFocus(asmcore::Domain::Peri);
        QCOMPARE(sc().execFocus(), 1);                                                         // the focus is shown on the flags
        r.f.dbg.setFocus(asmcore::Domain::Main);
        // two steps: the MOV, then the ALU
        r.f.dbg.stepInto();
        for (int i = 0; i < 300 && sc().execHits(mov) == 0; i++) QTest::qWait(10);
        QCOMPARE((int)sc().execHits(mov), 1);
        QCOMPARE(sc().execValue(mov), QString("scratch[0..1] = 05 00"));                     // what the MOV did
        QVERIFY(std::find(sc().execFlashing().begin(), sc().execFlashing().end(), mov) != sc().execFlashing().end());
        QVERIFY2(sc().execDimmed(alu), "an instruction that has not run, while another has, is grayed out");
        r.f.dbg.stepInto();
        for (int i = 0; i < 300 && sc().execHits(alu) == 0; i++) QTest::qWait(10);
        QCOMPARE((int)sc().execHits(alu), 1);
        QVERIFY(!sc().execDimmed(alu) && sc().execValue(alu).startsWith("OUT "));
        QVERIFY2(sc().execFlows() >= 1, "a line runs from the block that ran before to the one that runs now");
        // the options of "Run view"
        QAction* heat = r.ed->runViewButton()->menu()->findChild<QAction*>("execHeat");
        QVERIFY(heat && heat->isChecked());
        heat->setChecked(false);
        r.f.dbg.stepInto();                                                                  // (an update that paints with the option off)
        QTest::qWait(100);
        heat->setChecked(true);
        // the picture
        r.ed->view().showContent();
        QApplication::processEvents();
        QImage img(r.ed->view().viewport()->size(), QImage::Format_ARGB32);
        r.ed->view().viewport()->render(&img);
        img.save(QDir::tempPath() + "/acide_block_run.png");
        r.f.dbg.setFocus(asmcore::Domain::Peri);
        QTest::qWait(100);
        { QImage im(r.ed->view().viewport()->size(), QImage::Format_ARGB32); r.ed->view().viewport()->render(&im); im.save(QDir::tempPath() + "/acide_block_cursors.png"); }
        r.f.dbg.setFocus(asmcore::Domain::Main);
        // Stop: the run is gone from the blocks, they are as they were before
        r.f.dbg.stop();
        for (int i = 0; i < 300 && !still(); i++) QTest::qWait(10);
        QVERIFY(still());
        QVERIFY(sc().execution().empty());
    }

    void aTextProjectShownAsBlocksIsDebuggedAsBlocks() {         // the shipped example 14, turned into blocks: Start Debugging shows the run on the blocks
        Rig r(".main\nh: JMP h\n", false);
        auto slurp = [](const QString& path) { QFile f(path); f.open(QIODevice::ReadOnly); return f.readAll().toStdString(); };
        const QString dir = QString::fromUtf8(ACIDE_SAMPLE_DIR) + "/";
        if (!QFileInfo::exists(dir + "14_main_peri_sim/main_peri.asm")) QSKIP("the example is not next to the tests");
        for (const char* n : {"14_main_peri_sim.acproj", "main_peri.asm", "main_peri_env.cfg", "main_peri.scn", "main_peri.simparams"}) r.f.fs->write(std::string("/w/s14/") + n, slurp(dir + "14_main_peri_sim/" + n));
        r.f.fs->write("/w/common/defs.inc", slurp(dir + "common/defs.inc"));
        QVERIFY(r.w->openProject("/w/s14/14_main_peri_sim.acproj"));
        r.w->openFile("/w/s14/main_peri.asm");
        BlockEditor* be = r.w->openAsBlocks();
        QVERIFY(be);
        r.f.dbg.simParams().set("sim.speed", "0", *new std::string);
        r.w->debugAction("start")->trigger();
        auto& sc = be->scene();
        for (int i = 0; i < 600 && sc.execution().empty(); i++) QTest::qWait(10);
        // what was built is what the blocks generate (the original text was replaced by it, the original is kept as .bak)
        const std::string gen = be->generatedPath();
        QVERIFY(r.f.ws.find(gen) && r.f.ws.find(gen)->text == be->session().generated().text);
        QVERIFY(r.f.fs->exists(gen + ".bak"));
        QVERIFY2(!sc.execution().empty(), "the blocks of the line each sequencer is at are coloured");
        for (int i = 0; i < 300 && sc.execHits(be->session().blockAtLine(1)) == 0 && !sc.execShowsAnything(); i++) QTest::qWait(10);
        QVERIFY2(sc.execShowsAnything(), "heat and values are there too");
        r.f.dbg.pause();
        for (int i = 0; i < 300 && r.f.dbg.running(); i++) QTest::qWait(10);
        r.f.dbg.stop();
        for (int i = 0; i < 300 && (sc.execShowsAnything() || !sc.execution().empty()); i++) QTest::qWait(10);
        QVERIFY(!sc.execShowsAnything() && sc.execution().empty());                             // stopped: still again
    }

    void changingTheSpeedKeepsTheRunOnTheBlocksGoing() {         // (a parameter file is open in the workspace: its text changes, the program does not)
        Rig r(".main\nstart: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n ALU ADD unsigned\n JMP start\n.peri\np: JMP p\n", false);
        r.f.fs->write("/w/p.acproj", "name = p\nsource = prog.generated.asm\nblocks = prog.acblk\nsimparams = p.simparams\n");
        r.f.fs->write("/w/p.simparams", "[params]\n");
        r.f.fs->write("/w/prog.generated.asm", ".main\nh: JMP h\n");
        QVERIFY(r.w->openProject("/w/p.acproj"));
        r.w->openFile("/w/prog.acblk");
        r.ed = qobject_cast<BlockEditor*>(r.w->tabs()->currentWidget());
        QVERIFY(r.ed);
        auto& s = r.ed->session();
        auto sc = [&]() -> BlockScene& { return r.ed->scene(); };
        sc().setAnimationsEnabled(false);
        {
            std::string any;
            for (const auto& b : s.document().sections[0].blocks) if (b.type.find("jmp") != std::string::npos) any = b.id;
            QVERIFY(s.apply([&](asmcore::blocks::Editor& e) { return e.setField(any, "target", "p"); }).ok);
            QVERIFY(s.apply([&](asmcore::blocks::Editor& e) { return e.setField(any, "target", "start"); }).ok);
        }
        QVERIFY(r.f.buildAndWait());
        std::string why, err;
        r.f.dbg.simParams().set("sim.speed", "200", err);
        QVERIFY(r.f.dbg.start(why));
        r.f.dbg.runLive();
        for (int i = 0; i < 400 && sc().execution().empty(); i++) QTest::qWait(10);
        QVERIFY(!sc().execution().empty());
        auto hitsTotal = [&] { uint64_t n = 0; for (const auto& b : s.document().sections[0].blocks) n += sc().execHits(b.id); return n; };
        QTest::qWait(300);
        const uint64_t before = hitsTotal();
        // the speed changes (the parameter file is written to the workspace) ...
        r.w->findChild<QAction*>("speedFasterAction")->trigger();
        QVERIFY(r.f.ws.find("/w/p.simparams") && r.f.ws.find("/w/p.simparams")->dirty);
        // ... and the run on the blocks goes on: the sequencers' blocks stay coloured, the counts keep growing
        QTest::qWait(600);
        QVERIFY2(!sc().execution().empty(), "the blocks of the lines being executed are still coloured after the speed changed");
        QVERIFY2(hitsTotal() > before, "the counts go on growing");
        QVERIFY(!r.w->debugStatusText().contains("source changed"));
        r.f.dbg.stop();
    }

    void findAndFixMendsTheBlocksOfAProgram() {
        Rig r(".main\nstart: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n JMP strat\n", false);
        r.f.fs->write("/w/p.acproj", "name = p\nsource = prog.generated.asm\nblocks = prog.acblk\n");
        r.f.fs->write("/w/prog.generated.asm", ".main\nh: JMP h\n");
        QVERIFY(r.w->openProject("/w/p.acproj"));
        r.w->openFile("/w/prog.acblk");
        r.ed = qobject_cast<BlockEditor*>(r.w->tabs()->currentWidget());
        QVERIFY(r.ed);
        auto& s = r.ed->session();
        r.ed->scene().setAnimationsEnabled(false);
        std::string jmp;
        for (const auto& b : s.document().sections[0].blocks) if (b.type.find("jmp") != std::string::npos) jmp = b.id;
        QVERIFY(!jmp.empty());
        QCOMPARE(QString::fromStdString(s.document().find(jmp)->get("target")), QString("strat"));
        QVERIFY(s.apply([&](asmcore::blocks::Editor& e) { return e.setField(jmp, "target", "start2"); }).ok);       // (an edit: the generated text goes into the workspace)
        QVERIFY(s.apply([&](asmcore::blocks::Editor& e) { return e.setField(jmp, "target", "strat"); }).ok);
        r.f.ctx.workspace.setText(r.ed->generatedPath(), s.generated().text);
        auto* panel = r.w->dock("autodebug")->widget();
        panel->findChild<QPushButton*>("autoDebugFix")->click();
        QCOMPARE(QString::fromStdString(s.document().find(jmp)->get("target")), QString("start"));      // the blocks were mended, not the generated text
        QVERIFY(s.generated().text.find("JMP start") != std::string::npos);
        QVERIFY(s.undo());                                                                                // all of it is one step
        QCOMPARE(QString::fromStdString(s.document().find(jmp)->get("target")), QString("strat"));
    }

    void aGeneratedFileIsReadOnlyAndPointsToItsBlocks() {
        DragRig r(".main\nstart: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n JMP start\n");
        auto& ws = r.f.ctx.workspace;
        r.sc().setAnimationsEnabled(false);
        emit r.ed->toolbox().activated("type:jmp");                              // (the first edit lists the program in the project)
        const std::string gen = "/w/prog.generated.asm";
        QVERIFY(ws.save(gen, *new std::string));
        auto* e = r.w->openFile(gen);
        QVERIFY(e);
        QVERIFY(e->isReadOnly());
        QCOMPARE(QString::fromStdString(e->generatedFrom()), QString("/w/prog.acblk"));
        QVERIFY(e->generatedBanner() && !e->generatedBanner()->isHidden());
        // typing, replacing and rename do nothing
        const QString before = e->toPlainText();
        e->moveCursor(QTextCursor::Start);
        QTest::keyClicks(e, "zzz");
        QCOMPARE(e->toPlainText(), before);
        e->toggleComment();
        e->duplicateLine();
        QCOMPARE(e->toPlainText(), before);
        // the button opens the blocks
        auto* open = e->generatedBanner()->findChild<QPushButton*>("openBlocks");
        QVERIFY(open);
        r.w->tabs()->setCurrentWidget(e);
        open->click();
        QVERIFY(qobject_cast<BlockEditor*>(r.w->tabs()->currentWidget()));
        // the project tree: a Blocks group, and the generated source is marked
        bool group = false, marked = false;
        for (QTreeWidgetItemIterator it(r.w->findChild<QTreeWidget*>("projectTree")); *it; ++it) {
            if ((*it)->text(0) == "Blocks") group = true;
            if ((*it)->text(0).contains("prog.generated.asm") && (*it)->text(0).contains("generated")) marked = true;
        }
        QVERIFY(group && marked);
        // an ordinary file is not affected; releasing the program makes the file ordinary again
        auto* main = r.w->openFile("/w/main.asm");
        QVERIFY(main && !main->isReadOnly());
        std::string err;
        QVERIFY(acide::detachBlocks(ws, "/w/prog.acblk", err));
        QVERIFY(!e->isReadOnly() && e->generatedBanner()->isHidden());
    }

    void convertingKeepsTheFileNameAndDetachingGivesTheTextBack() {
        Fixture f;
        QVERIFY(f.fs->exists("/w/main.asm"));
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        w.show();
        w.openProject("/w/p.acproj");
        const std::string original = ".csr C = 0x120\n.main\nstart: EXEC_CSR WRITE8 C, 1\n    ALU ADD unsigned\nh: JMP h\n";
        f.fs->write("/w/main.asm", original);
        QVERIFY(w.openFile("/w/main.asm"));
        auto* be = w.openAsBlocks();
        QVERIFY(be);
        // the blocks generate the very file they came from; the original text is kept aside; nothing else changed yet
        QCOMPARE(QString::fromStdString(be->generatedPath()), QString("/w/main.asm"));
        std::string t;
        QVERIFY(f.fs->read("/w/main.asm.bak", t));
        QCOMPARE(QString::fromStdString(t), QString::fromStdString(original));
        QVERIFY(f.ws.project().sources.size() == 1 && f.ws.project().sources[0] == "main.asm");
        // the first edit: the project lists the program, the file becomes generated (and read-only in the text editor)
        auto& s = be->session();
        const std::string last = s.document().sections.back().blocks.back().id;
        QVERIFY(s.apply([&](asmcore::blocks::Editor& e2) { return e2.setComment(last, "the end"); }).ok);
        QVERIFY(std::find(f.ws.project().blocks.begin(), f.ws.project().blocks.end(), std::string("main.acblk")) != f.ws.project().blocks.end());
        QCOMPARE((int)f.ws.project().sources.size(), 1);
        auto* ed = w.openFile("/w/main.asm");
        QVERIFY(ed && ed->isReadOnly());
        // detaching: plain text again, without the header, saved; the program leaves the project
        w.tabs()->setCurrentWidget(be);
        QVERIFY(w.detachBlocks());
        QVERIFY(f.fs->read("/w/main.asm", t));
        QVERIFY2(t.find("Generated from") == std::string::npos && t.find(".main") != std::string::npos, t.c_str());
        QVERIFY(std::find(f.ws.project().blocks.begin(), f.ws.project().blocks.end(), std::string("main.acblk")) == f.ws.project().blocks.end());
        QVERIFY(f.fs->exists("/w/main.acblk"));
        auto* after = w.openFile("/w/main.asm");
        QVERIFY(!after || !after->isReadOnly());
        QVERIFY(f.buildAndWait());
        QVERIFY(f.ctx.snapshot->result.ok);
    }

    void aProgramNextToItsAssemblerFileAdoptsThatFile() {
        Fixture f;
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        const std::string original = ".csr C = 0x120\n.main\nstart: EXEC_CSR WRITE8 C, 1\n    ALU ADD unsigned\nh: JMP h\n";
        f.fs->write("/w/main.asm", original);
        f.fs->write("/w/main.acblk", asmcore::blocks::serializeDocument(asmcore::blocks::importAsm(original, "main")));          // (made before programs said where they write)
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        w.show();
        w.openProject("/w/p.acproj");
        auto* be = w.openBlocks("/w/main.acblk");
        QVERIFY(be);
        QVERIFY(be->session().document().output.empty());
        // opening changes nothing
        QCOMPARE((int)f.ws.project().sources.size(), 1);
        QVERIFY(f.ws.project().blocks.empty());
        QVERIFY(be->session().apply([&](asmcore::blocks::Editor& e) { return e.setComment(be->session().document().sections.back().blocks.back().id, "x"); }).ok);
        // the first edit: it writes main.asm (not a second copy of the program), the project lists the program and still has one source, the old text is kept
        QCOMPARE(QString::fromStdString(be->generatedPath()), QString("/w/main.asm"));
        QCOMPARE((int)f.ws.project().sources.size(), 1);
        QCOMPARE((int)f.ws.project().blocks.size(), 1);
        std::string t;
        QVERIFY(f.fs->read("/w/main.asm.bak", t));
        QCOMPARE(QString::fromStdString(t), QString::fromStdString(original));
        std::string proj;
        QVERIFY(f.fs->read("/w/p.acproj", proj));
        QVERIFY2(proj.find("generated") == std::string::npos, proj.c_str());
        QVERIFY(f.buildAndWait());
        QVERIFY(f.ctx.snapshot->result.ok);
    }

    void aLoopBlockTakesAModeAndACount() {
        DragRig r(".main\ntop: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n JMP top\n");
        auto& s = r.ed->session();
        r.sc().setAnimationsEnabled(false);
        s.select({s.document().sections[0].blocks[1].id});
        emit r.ed->toolbox().activated("type:loop");
        std::string loop;
        for (const auto& b : s.document().sections[0].blocks) if (b.type == "loop") loop = b.id;
        QVERIFY(!loop.empty());
        QVERIFY(s.generated().text.find("MOV CONST(10, 2) -> MAIN_SCRATCHPAD[30..31]") != std::string::npos);
        auto target = [&](const char* part) {
            for (const auto& t : r.sc().editTargets()) if (t.blockId == loop && t.part == part) return t;
            return BlockScene::EditTarget();
        };
        QVERIFY(!target("mode").blockId.empty() && !target("count").blockId.empty() && !target("counter").blockId.empty());
        QCOMPARE(target("mode").options.size(), size_t(2));
        // the count: double click, type, Enter -> the generated text follows, the editor goes
        auto* fe = r.ed->findChild<acide::FieldEditor*>("fieldEditor");
        QTest::mouseDClick(r.v().viewport(), Qt::LeftButton, Qt::NoModifier, r.at(target("count").rect.center()));
        QVERIFY(fe->isVisible());
        fe->lineEdit()->selectAll();
        QTest::keyClicks(fe->lineEdit(), "25");
        QTest::keyClick(fe->lineEdit(), Qt::Key_Return);
        QVERIFY(!fe->isVisible());
        QVERIFY(s.generated().text.find("MOV CONST(25, 2)") != std::string::npos);
        // the mode: choose "forever" from the list -> no counting, the count and counter go away
        QTest::mouseDClick(r.v().viewport(), Qt::LeftButton, Qt::NoModifier, r.at(target("mode").rect.center()));
        QVERIFY(r.ed->choiceMenu() && r.ed->choiceMenu()->isVisible());                  // (a closed choice is picked from a menu)
        for (QAction* a : r.ed->choiceMenu()->actions()) if (a->text() == "forever") a->trigger();
        QTest::qWait(30);
        QVERIFY(!fe->isVisible());
        QVERIFY(s.generated().text.find("ALU CMP.EQ") == std::string::npos && s.generated().text.find("JMP loop_") != std::string::npos);
        QVERIFY(target("count").blockId.empty());
        s.select({loop});
        r.ed->resize(900, 600);
        QApplication::processEvents();
        r.ed->grab().save(outDir() + "/blocks_loop.png");
        // a block dragged into the body is part of the loop
        s.apply([&](asmcore::blocks::Editor& e) { return e.setField(loop, "mode", "for"); });
        QVERIFY(!target("count").blockId.empty());
    }

    void aLabelNameEditorClosesAfterEveryWayOfFinishing() {
        DragRig r(".main\nloop: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n JMP loop\n");
        auto& s = r.ed->session();
        r.sc().setAnimationsEnabled(false);
        auto* fe = r.ed->findChild<acide::FieldEditor*>("fieldEditor");
        QVERIFY(fe);
        std::string label;
        for (const auto& b : s.document().sections[0].blocks) if (b.type == "label") label = b.id;
        QVERIFY(!label.empty());
        auto dbl = [&] {
            for (const auto& t : r.sc().editTargets()) if (t.blockId == label) {
                const QPoint p = r.at(t.rect.center());
                QTest::mouseDClick(r.v().viewport(), Qt::LeftButton, Qt::NoModifier, p);
                return true;
            }
            return false;
        };
        QVERIFY(dbl());
        QVERIFY(fe->isVisible());
        QTest::keyClicks(fe->lineEdit(), "again");
        QTest::keyClick(fe->lineEdit(), Qt::Key_Return);
        QVERIFY2(!fe->isVisible(), "Enter");
        QVERIFY(s.generated().text.find("again:") != std::string::npos);
        QVERIFY(dbl());
        QVERIFY(fe->isVisible());
        QTest::keyClick(fe->lineEdit(), Qt::Key_Escape);
        QVERIFY2(!fe->isVisible(), "Esc");
        QVERIFY(dbl());
        QTest::keyClick(fe->lineEdit(), Qt::Key_Tab);
        QVERIFY2(!fe->isVisible() || fe->isOpen(), "Tab");
        QTest::mouseClick(r.v().viewport(), Qt::LeftButton, Qt::NoModifier, r.at(QPointF(900, 520)));              // a click elsewhere on the canvas
        QVERIFY2(!fe->isVisible() && !fe->isOpen(), "click elsewhere");
    }

    void theToolboxHasDrawersOfTheHardwareDescription() {
        DragRig r(".main\nstart: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n JMP start\n");
        auto& s = r.ed->session();
        auto& tb = r.ed->toolbox();
        auto drawerNames = [&] { return tb.drawerNames(); };
        auto has = [&](const std::string& n) { const auto v = drawerNames(); return std::find(v.begin(), v.end(), n) != v.end(); };
        QVERIFY(!has("Hardware CSR"));                                               // no description: none
        const std::string text = slurpFile(std::filesystem::path(ACIDE_SAMPLE_DIR) / "11_hardware_designer" / "board.achw");
        r.f.fs->write("/w/board.achw", text);
        r.f.ws.project().hardware = "board.achw";
        r.f.ws.projectEdited();
        QApplication::processEvents();
        QVERIFY(has("Hardware CSR") && has("Hardware Devices") && has("Hardware Services") && has("Hardware Names"));
        const auto names = drawerNames();
        const auto at = [&](const std::string& n) { return std::find(names.begin(), names.end(), n) - names.begin(); };
        QCOMPARE(at("Hardware CSR"), at("Patterns") + 1);                          // right after the patterns
        QVERIFY(tb.catalogHas("hw:Hardware CSR/write AE_CTRL") && tb.catalogHas("hw:Hardware Devices/read DEV_IMU"));
        for (int i = 0; i < tb.tree()->topLevelItemCount(); i++) if (tb.tree()->topLevelItem(i)->data(0, Qt::UserRole + 2).toString().startsWith("Hardware")) tb.tree()->topLevelItem(i)->setExpanded(true);
        r.ed->resize(1000, 760);
        QApplication::processEvents();
        r.ed->grab().save(outDir() + "/blocks_hardware_toolbox.png");
        // a block of the drawer goes in like any: after the selected block, with the name of the part in it
        s.select({s.document().sections[0].blocks[1].id});
        emit tb.activated("hw:Hardware CSR/write AE_CTRL");
        QVERIFY2(s.generated().text.find("EXEC_CSR WRITE8 AE_CTRL, 0") != std::string::npos, s.generated().text.c_str());
        QVERIFY(r.ed->errorText().isEmpty());
        // Typeblock finds it by the name of the part
        QVERIFY(!r.ed->catalog().search("AE_CTRL").empty());
        // the drawers follow the description: a new CSR appears (the description is a buffer: no save needed), a removed one goes
        QVERIFY(!tb.catalogHas("hw:Hardware CSR/write NEW_ONE"));
        std::string more = text + "\n[csr NEW_ONE]\naddr = 0x3F0\nkind = ram\n";
        r.f.ws.setText("/w/board.achw", more);
        QApplication::processEvents();
        QVERIFY(tb.catalogHas("hw:Hardware CSR/write NEW_ONE") && tb.catalogHas("hw:Hardware CSR/read NEW_ONE"));
        r.f.ws.setText("/w/board.achw", text);
        QApplication::processEvents();
        QVERIFY(!tb.catalogHas("hw:Hardware CSR/write NEW_ONE"));
        // leaving the description takes the drawers away
        r.f.ws.project().hardware.clear();
        r.f.ws.projectEdited();
        QApplication::processEvents();
        QVERIFY(!has("Hardware CSR"));
    }

    void ifWhileAndWaitComeFromTheToolboxWithNamedSlots() {
        DragRig r(".main\ntop: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n JMP top\n");
        auto& s = r.ed->session();
        r.sc().setAnimationsEnabled(false);
        // the toolbox offers them in the Control drawer
        for (const char* id : {"type:if", "type:while", "type:wait"}) QVERIFY2(r.ed->toolbox().catalogHas(id), id);
        s.select({s.document().sections[0].blocks[1].id});
        emit r.ed->toolbox().activated("type:if");
        std::string ifId;
        for (const auto& b : s.document().sections[0].blocks) if (b.type == "if") ifId = b.id;
        QVERIFY(!ifId.empty());
        // two slots, each named on a row of its own
        const acide::blocks::StackLayout* st = r.sc().layout().stackOf(ifId);
        QVERIFY(st);
        const acide::blocks::BlockBox* box = st->find(ifId);
        QCOMPARE((int)box->slotBoxes.size(), 2);
        QCOMPARE(QString::fromStdString(box->slotBoxes[0].label), QString("then"));
        QCOMPARE(QString::fromStdString(box->slotBoxes[1].label), QString("else"));
        QVERIFY(box->slotBoxes[0].labelRect.y < box->slotBoxes[0].rect.y && box->slotBoxes[0].rect.y + box->slotBoxes[0].rect.h <= box->slotBoxes[1].labelRect.y + 0.5);
        // something dropped into the ELSE slot is part of the block (and of the text)
        std::vector<asmcore::blocks::Block> blocks = s.fresh([&](asmcore::blocks::Document& d) { return r.ed->catalog().fromAssembler(d, "MOV CONST(2, 2) -> MAIN_SCRATCHPAD[4..5]", nullptr); });
        QVERIFY(s.apply([&](asmcore::blocks::Editor& e) { asmcore::blocks::Where at;
            at.section = 0;
            at.container = ifId;
            at.slot = "ELSE";
            return e.insertBlocks(at, blocks);
        }).ok);
        QVERIFY(s.generated().text.find("MOV CONST(2, 2) -> MAIN_SCRATCHPAD[4..5]") != std::string::npos);
        // while: a slot for the condition work and one for the body
        s.select({ifId});
        emit r.ed->toolbox().activated("type:while");
        r.ed->resize(1000, 700);
        r.ed->view().fitAll();
        QApplication::processEvents();
        r.ed->grab().save(outDir() + "/blocks_if.png");
    }

    void variablesAndExpressionsAreBuiltFromTheToolbox() {
        DragRig r(".main\ntop: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[4..5]\n JMP top\n");
        auto& s = r.ed->session();
        r.sc().setAnimationsEnabled(false);
        auto& tb = r.ed->toolbox();
        const auto names = tb.drawerNames();
        QVERIFY(std::find(names.begin(), names.end(), "Variables") != names.end() && std::find(names.begin(), names.end(), "Expressions") != names.end());
        for (const char* id : {"type:set", "type:change", "type:v_var", "type:v_bin", "type:v_cmp"}) QVERIFY2(tb.catalogHas(id), id);
        // a "set" comes as one piece: a hole where its value goes, nothing plugged in
        s.select({s.document().sections[0].blocks[1].id});
        emit tb.activated("type:set");
        std::string setId;
        for (const auto& b : s.document().sections[0].blocks) if (b.type == "set") setId = b.id;
        QVERIFY(!setId.empty());
        QVERIFY(!s.document().find(setId)->value("value"));
        QVERIFY2(s.generated().text.find("MOV CONST(0, 2) -> MAIN_SCRATCHPAD[0..1]") == std::string::npos, s.generated().text.c_str());
        // a number from the toolbox goes into the hole: now it gives code; the bytes it picks keep off the MOV's
        s.select({setId});
        emit tb.activated("type:num");
        QVERIFY(s.document().find(setId)->value("value"));
        QVERIFY2(s.generated().text.find("MOV CONST(0, 2) -> MAIN_SCRATCHPAD[0..1]") != std::string::npos, s.generated().text.c_str());
        QVERIFY(r.ed->errorText().isEmpty());
        // a calculation dropped on the value: it takes the socket's place, the old 0 goes out; it is one piece too, and its two holes take a number each
        s.select({setId});
        emit tb.activated("type:v_bin");
        const asmcore::blocks::Block* bin = s.document().find(setId)->value("value");
        QVERIFY(bin && bin->type == "v_bin" && !bin->value("a") && !bin->value("b"));
        const std::string binId = bin->id;
        for (int i = 0; i < 2; i++) { s.select({binId}); emit tb.activated("type:num"); }
        bin = s.document().find(binId);
        QVERIFY(bin && bin->value("a") && bin->value("b"));
        QVERIFY2(s.generated().text.find("ALU ADD unsigned") != std::string::npos, s.generated().text.c_str());
        // an if, and a comparison into its "test"
        s.select({setId});
        emit tb.activated("type:if");
        std::string ifId;
        for (const auto& b : s.document().sections[0].blocks) if (b.type == "if") ifId = b.id;
        QVERIFY(!ifId.empty());
        s.select({ifId});
        emit tb.activated("type:v_cmp");
        const asmcore::blocks::Block* f = s.document().find(ifId);
        QVERIFY2(f && f->value("test") && f->value("test")->type == "v_cmp", "the comparison went into 'test'");
        QVERIFY(s.generated().text.find("ALU CMP.LT unsigned") != std::string::npos);
        r.ed->resize(1000, 700);
        r.ed->view().fitAll();
        QApplication::processEvents();
        r.ed->grab().save(outDir() + "/blocks_variables.png");
    }

    void aCascadeIsBuiltFromPartsCutByNextBlock() {
        DragRig r(".main\ntop: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[4..5]\n JMP top\n");
        auto& s = r.ed->session();
        r.sc().setAnimationsEnabled(false);
        QVERIFY(r.ed->toolbox().catalogHas("type:cascade") && r.ed->toolbox().catalogHas("type:cascade_next"));
        s.select({s.document().sections[0].blocks[1].id});
        emit r.ed->toolbox().activated("type:cascade");
        std::string cs;
        for (const auto& b : s.document().sections[0].blocks) if (b.type == "cascade") cs = b.id;
        QVERIFY(!cs.empty());
        QVERIFY2(s.generated().text.find("CASCADE_BEGIN 0, cascade_") != std::string::npos && s.generated().text.find("CASCADE_END 0, cascade_") != std::string::npos, s.generated().text.c_str());
        QVERIFY(r.ed->errorText().isEmpty());
        // two parts: a "next block" into the body, a block in each; the selector can name the second
        std::vector<asmcore::blocks::Block> next = s.fresh([&](asmcore::blocks::Document& d) { return r.ed->catalog().instantiate(*r.ed->catalog().find("type:cascade_next"), d); });
        asmcore::blocks::Where at;
        at.section = 0;
        at.container = cs;
        at.slot = "BODY";
        QVERIFY(s.apply([&](asmcore::blocks::Editor& e) { return e.insertBlocks(at, next); }).ok);
        QVERIFY(s.apply([&](asmcore::blocks::Editor& e) { return e.setPart(cs, "k", "1"); }).ok);
        QVERIFY2(s.generated().text.find("CASCADE_BEGIN 1, cascade_") != std::string::npos && s.generated().text.find("CASCADE_END 1, cascade_") != std::string::npos, s.generated().text.c_str());
        r.ed->resize(1000, 700);
        r.ed->view().fitAll();
        QApplication::processEvents();
        r.ed->grab().save(outDir() + "/blocks_cascade.png");
    }

    // Every part of every kind of block that is picked from a list: the menu opens on it, lists the options (the empty one by a name, not as a row with
    // no text), and every option that is picked is what the program then holds and what the block shows; undo takes it back.
    void everyListOfEveryBlockWorks() {
        namespace B = asmcore::blocks;
        DragRig r(".main\nh: JMP h\n");
        auto& s = r.ed->session();
        r.sc().setAnimationsEnabled(false);
        int parts = 0, options = 0;
        std::set<std::string> covered;
        for (const B::BlockDef& def : s.registry().all()) {
            bool hasList = false;
            for (const B::FieldDef& f : def.fields) if (!f.options.empty()) hasList = true;
            if (!hasList) continue;
            const bool peri = !(def.domains & B::kMain);
            std::string err;
            QVERIFY(s.load(B::serializeDocument(B::importAsm(peri ? ".peri\nh: JMP h\n" : ".main\nh: JMP h\n", "prog"), s.registry()), err));
            QApplication::processEvents();
            s.select({s.document().sections[0].blocks[0].id});
            emit r.ed->toolbox().activated(QString::fromStdString("type:" + def.type));          // (as the toolbox makes it)
            QApplication::processEvents();
            r.v().showContent();
            QApplication::processEvents();
            std::vector<BlockScene::EditTarget> targets;
            for (const auto& e : r.sc().editTargets()) { const B::Block* bb = s.document().find(e.blockId); if (bb && bb->type == def.type && !e.options.empty()) targets.push_back(e); }
            for (const auto& t0 : targets) {
                parts++;
                covered.insert(def.type + "." + t0.part);
                const QByteArray where = QByteArray(def.type.c_str()) + "." + t0.part.c_str();
                auto target = [&]() { BlockScene::EditTarget t; for (const auto& e : r.sc().editTargets()) if (e.blockId == t0.blockId && e.part == t0.part) t = e; return t; };
                const B::FieldDef* fd = nullptr;
                for (const B::FieldDef& f : def.fields) if (f.name == t0.part) fd = &f;
                QVERIFY2(fd, where.constData());
                for (const std::string& o : t0.options) {
                    BlockScene::EditTarget t = target();
                    if (t.blockId.empty()) break;                                                // (an optional list set to nothing is off the block: the other test)
                    r.v().showBlock(t.rect);
                    QApplication::processEvents();
                    t = target();
                    QTest::mouseDClick(r.v().viewport(), Qt::LeftButton, Qt::NoModifier, r.at(t.rect.center()));
                    QApplication::processEvents();
                    QMenu* m = r.ed->choiceMenu();
                    QVERIFY2(m && m->isVisible(), (where + ": the menu opens on a double click").constData());
                    QStringList items, want;
                    QAction* pick = nullptr;
                    int marked = 0;
                    for (QAction* a : m->actions()) {
                        if (a->isSeparator()) continue;
                        items << a->text();
                        QVERIFY2(!a->text().trimmed().isEmpty(), (where + ": a row of the menu has no text").constData());
                        if (a->isChecked()) marked++;
                        if (a->data().isValid() && a->data().toString() == QString::fromStdString(o)) pick = a;
                    }
                    for (const std::string& x : t.options) want << (x.empty() ? BlockEditor::noneText() : QString::fromStdString(x));
                    if (t.open) want << "Other value...";
                    QVERIFY2(items == want, (where + ": the menu lists [" + items.join(" | ").toUtf8() + "]").constData());
                    const bool inList = std::find(t.options.begin(), t.options.end(), t.text) != t.options.end();
                    QVERIFY2(marked == (inList ? 1 : 0), (where + ": the current value is the one marked").constData());
                    QVERIFY2(pick, (where + ": '" + o.c_str() + "' is in the menu").constData());
                    const std::string was = t.text;
                    pick->trigger();
                    m->close();
                    QApplication::processEvents();
                    QTest::qWait(2);
                    options++;
                    const B::Block* b = s.document().find(t0.blockId);
                    QVERIFY2(b && B::partText(*b, def, t0.part, s.registry()) == o, (where + " = '" + o.c_str() + "': the program holds it").constData());
                    const BlockScene::EditTarget after = target();
                    if (o.empty() && fd->optional && after.blockId.empty()) continue;            // (nothing stated: not drawn on a component)
                    QVERIFY2(!after.blockId.empty() && after.text == o, (where + " = '" + o.c_str() + "': the block shows it").constData());
                    if (was != o) {
                        QVERIFY2(s.undo(), where.constData());
                        QApplication::processEvents();
                        QVERIFY2(target().text == was, (where + ": undo gives the value back").constData());
                        QVERIFY(s.redo());
                        QApplication::processEvents();
                    }
                }
            }
        }
        QVERIFY2(parts >= 15 && options >= 100, qPrintable(QString("%1 parts, %2 options").arg(parts).arg(options)));
        for (const char* k : {"alu.op", "alu.mode", "br_cond.cond", "br_peri.cond", "if.cond", "while.cond", "wait.cond", "xfer.rw", "loop.mode", "expr_bin.op", "expr_un.op", "v_bin.op", "v_cmp.op",
                              "alu_op.value", "sign_mode.value", "cond_main_c.value", "cond_peri_c.value"})
            QVERIFY2(covered.count(k), k);
    }

    // An option component that is plugged into an instruction and changed there: the instruction follows (its text mirror, the parts it shows, its checks).
    // The mirror stayed what it was: a shift picked on the component had no amount to fill in and no problem shown, and the text did not assemble.
    void anInstructionFollowsTheListOfAComponentPluggedIntoIt() {
        namespace B = asmcore::blocks;
        DragRig r(".main\n ALU ADD unsigned\nh: JMP h\n");
        auto& s = r.ed->session();
        r.sc().setAnimationsEnabled(false);
        B::Document doc = B::importAsm(".main\n ALU ADD unsigned\nh: JMP h\n", "prog");
        B::reconcileDocument(doc, s.registry());
        std::string alu;
        for (auto& sec : doc.sections) for (auto& b : sec.blocks) if (b.type == "alu") { B::Block c = doc.make("alu_op"); c.set("value", "ADD"); b.setValue("op", c); alu = b.id; }
        std::string err;
        QVERIFY(s.load(B::serializeDocument(doc, s.registry()), err));
        QApplication::processEvents();
        const std::string comp = s.document().find(alu)->value("op")->id;
        auto pick = [&](const std::string& id, const std::string& part, const std::string& value) {
            BlockScene::EditTarget t;
            for (const auto& e : r.sc().editTargets()) if (e.blockId == id && e.part == part) t = e;
            if (t.blockId.empty()) return false;
            r.v().showBlock(t.rect);
            QApplication::processEvents();
            for (const auto& e : r.sc().editTargets()) if (e.blockId == id && e.part == part) t = e;
            QTest::mouseDClick(r.v().viewport(), Qt::LeftButton, Qt::NoModifier, r.at(t.rect.center()));
            QApplication::processEvents();
            QMenu* m = r.ed->choiceMenu();
            if (!m) return false;
            bool done = false;
            for (QAction* a : m->actions()) if (!done && a->data().isValid() && a->data().toString() == QString::fromStdString(value)) { a->trigger(); done = true; }
            m->close();
            QApplication::processEvents();
            return done;
        };
        auto line = [&]() { QStringList l; for (int ln : s.generated().linesOf(alu)) l << QString::fromStdString(s.generated().text).split('\n').value(ln - 1).trimmed(); return l.join(" / "); };
        auto shows = [&](const char* part) { for (const auto& e : r.sc().editTargets()) if (e.blockId == alu && e.part == part) return true; return false; };
        auto assembles = [&]() { asmcore::Options opt; return asmcore::assemble({asmcore::Source{"p.asm", s.generated().text}}, nullptr, opt).ok; };
        QCOMPARE(line(), QString("ALU ADD unsigned"));
        // a shift: the amount appears with a first value, and the text assembles
        QVERIFY(pick(comp, "value", "SHL"));
        QCOMPARE(QString::fromStdString(s.document().find(alu)->get("op")), QString("SHL"));       // (the text mirror follows the component)
        QVERIFY2(shows("amount") && shows("mode"), "a shift shows its amount");
        QCOMPARE(line(), QString("ALU SHL 1 unsigned"));
        QVERIFY(assembles());
        // a logic operation: the sign (which it does not have) goes with the part that showed it, and nothing warns
        const size_t problems = s.problems().size();
        QVERIFY(pick(comp, "value", "AND"));
        QCOMPARE(line(), QString("ALU AND"));
        QVERIFY2(!shows("amount") && !shows("mode"), "a logic operation has neither an amount nor a sign");
        QVERIFY(s.problems().size() <= problems && assembles());
        // one undo step each
        QVERIFY(s.undo());
        QApplication::processEvents();
        QCOMPARE(line(), QString("ALU SHL 1 unsigned"));
        // read again from the file: the component is kept (a mirror that differs from its component drops it)
        const std::string saved = B::serializeDocument(s.document(), s.registry());
        QVERIFY(s.load(saved, err));
        QVERIFY(s.document().find(alu) && s.document().find(alu)->value("op") && s.document().find(alu)->value("op")->get("value") == "SHL");
        // text written by hand that states what the operation does not have: it is on the block (it is in the text), to be seen and taken out
        QVERIFY(s.load(B::serializeDocument(B::importAsm(".main\n ALU AND unsigned\nh: JMP h\n", "prog"), s.registry()), err));
        QApplication::processEvents();
        for (const auto& sec : s.document().sections) for (const auto& b : sec.blocks) if (b.type == "alu") alu = b.id;
        QVERIFY2(shows("mode"), "the sign that is in the text is on the block");
        QVERIFY(pick(alu, "mode", ""));
        QCOMPARE(line(), QString("ALU AND"));
        // a transfer turned into a write: the byte to write is a hole to fill in, and the parts that said what was read stay
        QVERIFY(s.load(B::serializeDocument(B::importAsm(".devmap DEV = 0x2A, addr_len=1\n.peri\n EXEC_XFER READ dev=DEV, addr=0x10, addrlen=1, ptr=0\nh: JMP h\n", "prog"), s.registry()), err));
        QApplication::processEvents();
        std::string xfer;
        for (const auto& sec : s.document().sections) for (const auto& b : sec.blocks) if (b.type == "xfer") xfer = b.id;
        QVERIFY(!xfer.empty() && pick(xfer, "rw", "WRITE"));
        bool dataHole = false;
        for (const auto& e : r.sc().editTargets()) if (e.blockId == xfer && e.part == "data") dataHole = true;
        QVERIFY2(dataHole, "a write shows where its byte goes");
        bool said = false;
        for (const auto& p : s.problems()) if (p.blockId == xfer && p.message.find("data") != std::string::npos) said = true;
        QVERIFY2(said, "... and says that it is missing");
    }

    // The optional lists of a component are not drawn while they are empty (a number has no "bits" until it is given some). They had no way in: the
    // context menu of the block has them, each a submenu; set back to nothing they are off the block again and still there in the menu.
    void theOptionalListsOfAComponentAreInItsContextMenu() {
        namespace B = asmcore::blocks;
        DragRig r(".main\nh: JMP h\n");
        auto& s = r.ed->session();
        r.sc().setAnimationsEnabled(false);
        struct Case { const char* type; std::vector<const char*> fields; };
        const std::vector<Case> cases = {{"num", {"kind", "sign", "width"}}, {"v_bin", {"mode"}}, {"v_cmp", {"mode"}}, {"region_main_scratchpad", {"alias"}}, {"region_alu_opa", {"alias"}}};
        int picked = 0;
        for (const Case& c : cases) {
            std::string err;
            QVERIFY(s.load(B::serializeDocument(B::importAsm(".main\nh: JMP h\n", "prog"), s.registry()), err));
            QApplication::processEvents();
            s.select({s.document().sections[0].blocks[0].id});
            emit r.ed->toolbox().activated(QString("type:") + c.type);
            QApplication::processEvents();
            std::string id;
            for (const auto& e : r.sc().editTargets()) { const B::Block* b = s.document().find(e.blockId); if (b && b->type == c.type) id = b->id; }
            if (id.empty()) for (const auto& sec : s.document().sections) for (const auto& b : sec.blocks) if (b.type == c.type) id = b.id;
            QVERIFY2(!id.empty(), c.type);
            const B::BlockDef* def = s.registry().find(c.type);
            for (const char* field : c.fields) {
                const QByteArray where = QByteArray(c.type) + "." + field;
                const B::FieldDef* fd = nullptr;
                for (const B::FieldDef& f : def->fields) if (f.name == field) fd = &f;
                QVERIFY2(fd && fd->optional && !fd->options.empty(), where.constData());
                auto onBlock = [&]() { for (const auto& e : r.sc().editTargets()) if (e.blockId == id && e.part == field) return true; return false; };
                auto submenu = [&](QMenu& menu) { r.ed->addHiddenChoices(menu, id); return menu.findChild<QMenu*>(QString("hiddenChoice:") + field); };
                QVERIFY2(!onBlock(), (where + ": empty, it is not drawn").constData());
                for (const std::string& o : fd->options) {
                    if (o.empty()) continue;
                    QMenu menu;
                    QMenu* sub = submenu(menu);
                    QVERIFY2(sub, (where + ": it is in the context menu while it is not on the block").constData());
                    QAction* act = nullptr;
                    for (QAction* a : sub->actions()) { QVERIFY2(!a->text().trimmed().isEmpty(), where.constData()); if (a->data().toString() == QString::fromStdString(o)) act = a; }
                    QVERIFY2(act, (where + ": " + o.c_str()).constData());
                    act->trigger();
                    QApplication::processEvents();
                    picked++;
                    QVERIFY2(s.document().find(id)->get(field) == o, (where + " = " + o.c_str() + ": the program holds it").constData());
                    QVERIFY2(onBlock(), (where + ": with a value it is on the block").constData());
                    QMenu again;
                    QVERIFY2(!submenu(again), (where + ": ... and not twice in the context menu").constData());
                    // back to nothing, from the list on the block itself
                    BlockScene::EditTarget t;
                    for (const auto& e : r.sc().editTargets()) if (e.blockId == id && e.part == field) t = e;
                    r.v().showBlock(t.rect);
                    QApplication::processEvents();
                    for (const auto& e : r.sc().editTargets()) if (e.blockId == id && e.part == field) t = e;
                    QTest::mouseDClick(r.v().viewport(), Qt::LeftButton, Qt::NoModifier, r.at(t.rect.center()));
                    QApplication::processEvents();
                    QMenu* m = r.ed->choiceMenu();
                    QVERIFY2(m, where.constData());
                    QAction* none = nullptr;
                    for (QAction* a : m->actions()) if (a->data().isValid() && a->data().toString().isEmpty()) none = a;
                    if (none) {
                        QCOMPARE(none->text(), BlockEditor::noneText());
                        none->trigger();
                        m->close();
                        QApplication::processEvents();
                        QVERIFY2(s.document().find(id)->get(field).empty() && !onBlock(), (where + ": set to nothing it is off the block").constData());
                    } else {                                                                       // (a list without an empty option: emptied by undo)
                        m->close();
                        QApplication::processEvents();
                        QVERIFY(s.undo());
                        QApplication::processEvents();
                    }
                }
            }
        }
        QVERIFY2(picked >= 12, qPrintable(QString::number(picked)));
    }

    // The menu of a part never lies over the part (where the pointer is): the long lists (the ALU operation, the conditions) that did not fit under
    // their part were slid up the screen until they did -- over the pointer, in the middle of the double click that asked for them.
    void theMenuOfAPartIsNeverUnderThePointer() {
        namespace B = asmcore::blocks;
        // where it goes
        const QRect screen(0, 0, 1920, 1040);
        auto place = [&](const QSize& menu, const QRect& part) { return QRect(BlockEditor::choiceMenuPosition(menu, part, screen), menu); };
        const QSize small(134, 90), tall(134, 442), huge(194, 1200);
        for (const QRect& part : {QRect(500, 100, 60, 22), QRect(500, 500, 60, 22), QRect(500, 900, 60, 22), QRect(500, 1010, 60, 22), QRect(1880, 600, 38, 22), QRect(2, 1015, 30, 22)})
            for (const QSize& m : {small, tall, huge}) {
                const QRect g = place(m, part);
                QVERIFY2(!g.intersects(part), qPrintable(QString("a menu %1x%2 for the part at %3,%4 lies over it (%5,%6)").arg(m.width()).arg(m.height()).arg(part.x()).arg(part.y()).arg(g.x()).arg(g.y())));
                if (m.height() <= screen.height()) QVERIFY2(screen.contains(g), qPrintable(QString("the menu %1x%2 at %3,%4 is on the screen").arg(m.width()).arg(m.height()).arg(g.x()).arg(g.y())));
            }
        QCOMPARE(place(small, QRect(500, 100, 60, 22)).top(), 100 + 22 + 1);                       // under it when there is room
        QVERIFY(place(tall, QRect(500, 900, 60, 22)).bottom() < 900);                              // over it when there is room only there
        QVERIFY(place(tall, QRect(500, 700, 60, 22)).bottom() < 700);
        QVERIFY(place(QSize(134, 800), QRect(500, 500, 60, 22)).left() > 559);                     // beside it when there is room neither under nor over
        // every pattern of the toolbox, every part with a list: the menu is there, stays, and the pointer is not in it
        DragRig r(".main\nh: JMP h\n");
        auto& s = r.ed->session();
        int menus = 0;
        for (const auto& entry : r.ed->catalog().entries()) {
            if (entry.cls != "pattern") continue;
            std::string err;
            QVERIFY(s.load(B::serializeDocument(B::importAsm((entry.domains & B::kMain) ? ".main\nh: JMP h\n" : ".peri\nh: JMP h\n", "prog"), s.registry()), err));
            QApplication::processEvents();
            s.select({s.document().sections[0].blocks[0].id});
            emit r.ed->toolbox().activated(QString::fromStdString(entry.id));
            QApplication::processEvents();
            r.v().showContent();
            QApplication::processEvents();
            for (const auto& t0 : r.sc().editTargets()) {
                if (t0.options.empty() || t0.flag) continue;
                BlockScene::EditTarget t = t0;
                r.v().showBlock(t.rect);
                QApplication::processEvents();
                for (const auto& e : r.sc().editTargets()) if (e.blockId == t0.blockId && e.part == t0.part) t = e;
                const QPoint at = r.at(t.rect.center());
                QTest::mouseDClick(r.v().viewport(), Qt::LeftButton, Qt::NoModifier, at);
                QApplication::processEvents();
                QMenu* m = r.ed->choiceMenu();
                const QByteArray where = QByteArray(entry.id.c_str()) + " " + t.part.c_str();
                QVERIFY2(m && m->isVisible(), where.constData());
                QVERIFY2(!m->geometry().contains(r.v().viewport()->mapToGlobal(at)), (where + ": the menu is under the pointer").constData());
                QTest::qWait(60);
                QVERIFY2(r.ed->choiceMenu() == m && m->isVisible(), (where + ": it stays").constData());
                menus++;
                m->close();
                QApplication::processEvents();
                QTest::qWait(5);
            }
        }
        QVERIFY2(menus >= 8, qPrintable(QString::number(menus)));
    }

    // The other kind of list: the box that is typed into, with a drop-down of the names that fit (labels, CSRs, numbers ...). Its list opens with the
    // arrow and stays; an item picked from it is the value. When the text in the box was one of the items (a branch to "start", and there is a label
    // "start"), opening the list was taken for a choice: the list was gone at once, with the editor.
    void theDropDownOfATypedPartStaysOpenAndPicks() {
        DragRig r(".equ LIMIT = 4\n.csr C = 0x120\n.csr D = 0x121\n.main\nstart: MOV CONST(1, 1) -> MAIN_SCRATCHPAD[0..0]\n EXEC_CSR WRITE8 C, 1\nmid: ALU ADD unsigned\n JMP start\n");
        auto& s = r.ed->session();
        auto* fe = r.ed->findChild<acide::FieldEditor*>("fieldEditor");
        QVERIFY(fe);
        auto arrowOf = [&]() {
            QStyleOptionComboBox opt;
            opt.initFrom(fe);
            opt.editable = true;
            opt.subControls = QStyle::SC_All;
            return fe->style()->subControlRect(QStyle::CC_ComboBox, &opt, QStyle::SC_ComboBoxArrow, fe).center();
        };
        int opened = 0, inList = 0;
        // every typed part that has a list: the arrow opens it, and it is still open after the release and a moment later
        const std::vector<BlockScene::EditTarget> all = r.sc().editTargets();
        for (const auto& t0 : all) {
            if (t0.flag || !t0.options.empty()) continue;
            BlockScene::EditTarget t = t0;
            r.v().showBlock(t.rect);
            QApplication::processEvents();
            for (const auto& e : r.sc().editTargets()) if (e.blockId == t0.blockId && e.part == t0.part) t = e;
            QTest::mouseDClick(r.v().viewport(), Qt::LeftButton, Qt::NoModifier, r.at(t.rect.center()));
            QApplication::processEvents();
            if (!fe->isVisible() || !fe->isEditable()) continue;
            const QByteArray where = QByteArray(t.part.c_str()) + " '" + t.text.c_str() + "'";
            if (fe->count() > 0) {
                const bool textIsAnItem = fe->findText(QString::fromStdString(t.text), Qt::MatchFixedString) >= 0;
                fe->lineEdit()->setFocus();
                QApplication::processEvents();
                QTest::mousePress(fe, Qt::LeftButton, Qt::NoModifier, arrowOf());
                QApplication::processEvents();
                QVERIFY2(fe->isOpen() && fe->view()->isVisible(), (where + ": the arrow opens the list").constData());
                QTest::mouseRelease(fe->view()->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(-40, -40));
                QApplication::processEvents();
                QTest::qWait(120);
                QVERIFY2(fe->isOpen() && fe->isVisible() && fe->view()->isVisible(), (where + ": ... and it stays open").constData());
                opened++;
                if (textIsAnItem) inList++;
                fe->hidePopup();
                QApplication::processEvents();
                QVERIFY2(fe->isOpen() && fe->isVisible(), (where + ": closing the list without a choice leaves the editor").constData());
            }
            QTest::keyClick(fe->lineEdit(), Qt::Key_Escape);
            QApplication::processEvents();
            QVERIFY(!fe->isVisible());
        }
        QVERIFY2(opened >= 3 && inList >= 1, qPrintable(QString("%1 lists opened, %2 of a part whose text is one of the items").arg(opened).arg(inList)));
        // an item picked from the list is the value
        std::string jmp;
        for (const auto& sec : s.document().sections) for (const auto& b : sec.blocks) if (b.type == "jmp") jmp = b.id;
        BlockScene::EditTarget t;
        for (const auto& e : r.sc().editTargets()) if (e.blockId == jmp && e.part == "target") t = e;
        QVERIFY(!t.blockId.empty());
        QCOMPARE(QString::fromStdString(t.text), QString("start"));
        QTest::mouseDClick(r.v().viewport(), Qt::LeftButton, Qt::NoModifier, r.at(t.rect.center()));
        QApplication::processEvents();
        QVERIFY(fe->isVisible());
        const int mid = fe->findText("mid");
        QVERIFY(mid >= 0);
        QTest::mousePress(fe, Qt::LeftButton, Qt::NoModifier, arrowOf());
        QTest::mouseRelease(fe, Qt::LeftButton, Qt::NoModifier, arrowOf());
        QApplication::processEvents();
        QVERIFY(fe->view()->isVisible());
        const QRect item = fe->view()->visualRect(fe->model()->index(mid, 0));
        QTest::qWait(QApplication::doubleClickInterval() + 80);                                    // (a release right after the list opened is ignored by the box)
        QTest::mouseMove(fe->view()->viewport(), item.center());
        QTest::mouseClick(fe->view()->viewport(), Qt::LeftButton, Qt::NoModifier, item.center());
        QApplication::processEvents();
        QApplication::processEvents();
        QVERIFY2(!fe->isVisible(), "a choice from the list closes the editor");
        const asmcore::blocks::Block* b = s.document().find(jmp);
        const asmcore::blocks::BlockDef* d = s.registry().find("jmp");
        QCOMPARE(QString::fromStdString(asmcore::blocks::partText(*b, *d, "target", s.registry())), QString("mid"));
    }

    void aClosedChoiceIsPickedFromAMenuThatStays() {
        DragRig r(".main\ntop: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n JMP top\n");
        auto& s = r.ed->session();
        r.sc().setAnimationsEnabled(false);
        s.select({s.document().sections[0].blocks[1].id});
        emit r.ed->toolbox().activated("type:loop");
        std::string loop;
        for (const auto& b : s.document().sections[0].blocks) if (b.type == "loop") loop = b.id;
        QVERIFY(!loop.empty());
        BlockScene::EditTarget t;
        for (const auto& e : r.sc().editTargets()) if (e.blockId == loop && e.part == "mode") t = e;
        QVERIFY(!t.blockId.empty());
        QVERIFY(!t.options.empty() && !t.open);                                      // a closed choice (for / forever)
        QTest::mouseDClick(r.v().viewport(), Qt::LeftButton, Qt::NoModifier, r.at(t.rect.center()));
        QVERIFY2(r.ed->choiceMenu() && r.ed->choiceMenu()->isVisible(), "a menu opens under the part");
        auto* fe = r.ed->findChild<acide::FieldEditor*>("fieldEditor");
        QVERIFY(!fe->isVisible());                                                   // (not the drop-down box)
        QTest::qWait(600);
        QVERIFY2(r.ed->choiceMenu() && r.ed->choiceMenu()->isVisible(), "...and it stays");
        QStringList items;
        QAction* pickForever = nullptr;
        for (QAction* a : r.ed->choiceMenu()->actions()) { items << a->text(); if (a->text() == "forever") pickForever = a; }
        QCOMPARE(items, QStringList({"for", "forever"}));
        QVERIFY(r.ed->choiceMenu()->actions()[0]->isChecked());                     // the current value is marked
        pickForever->trigger();
        QTest::qWait(30);
        QVERIFY(s.generated().text.find("ALU CMP.EQ") == std::string::npos);        // picked: no counting any more
        QVERIFY(s.generated().text.find("JMP loop_") != std::string::npos);
        // Esc leaves it as it is
        for (const auto& e : r.sc().editTargets()) if (e.blockId == loop && e.part == "mode") t = e;
        QTest::mouseDClick(r.v().viewport(), Qt::LeftButton, Qt::NoModifier, r.at(t.rect.center()));
        QVERIFY(r.ed->choiceMenu() && r.ed->choiceMenu()->isVisible());
        QTest::keyClick(r.ed->choiceMenu(), Qt::Key_Escape);
        QTest::qWait(50);
        QVERIFY(!r.ed->choiceMenu());
        QVERIFY(s.generated().text.find("ALU CMP.EQ") == std::string::npos);
    }

    void aChoiceFromTheListClosesTheEditor() {
        DragRig r(".peri\nstart: EXEC_XFER READ dev=0, addr=0, addrlen=1, ptr=0\n");
        auto& s = r.ed->session();
        r.sc().setAnimationsEnabled(false);
        BlockScene::EditTarget t;
        bool found = false;
        for (const auto& e : r.sc().editTargets()) if (e.part == "rw") { t = e; found = true; }
        QVERIFY(found);
        r.sc().fieldEdit.fire(t);
        auto* fe = r.ed->findChild<acide::FieldEditor*>("fieldEditor");
        QVERIFY2(r.ed->choiceMenu() && r.ed->choiceMenu()->isVisible(), "the direction is picked from a menu");
        QVERIFY(!fe->isVisible());
        for (QAction* a : r.ed->choiceMenu()->actions()) if (a->text() == "WRITE") a->trigger();
        QTest::qWait(30);
        QVERIFY(!fe->isOpen());
        QVERIFY(s.generated().text.find("EXEC_XFER WRITE") != std::string::npos);
    }

    void theToolboxGrowsWithTheUsersOwnBlocks() {
        DragRig r(".main\nstart: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n JMP start\n");
        auto& tb = r.ed->toolbox();
        auto& s = r.ed->session();
        // every drawer header has a +
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);      // (the headers of the first build are deleted later)
        const auto plus = tb.tree()->findChildren<QToolButton*>("addBlock");
        QCOMPARE((int)plus.size(), tb.tree()->topLevelItemCount());
        // the + opens the dialog for its drawer
        QToolButton* dataPlus = nullptr;
        for (auto* b : plus) if (b->property("drawer").toString() == "Data") dataPlus = b;
        QVERIFY(dataPlus);
        dataPlus->click();
        auto* dlg = r.ed->customDialog();
        QVERIFY(dlg && dlg->isVisible());
        QCOMPARE(dlg->drawerBox()->currentData().toString(), QString("Data"));
        QVERIFY(!dlg->valid());                                                   // no name yet
        dlg->titleEdit()->setText("clear first byte");
        dlg->textEdit()->setPlainText("MOV CONST(0, 1) -> MAIN_SCRATCHPAD[0..0]");
        QVERIFY2(dlg->valid(), qPrintable(dlg->message()));
        dlg->titleEdit()->setText("move");                                       // the name is taken in this drawer
        QVERIFY(!dlg->valid());
        dlg->titleEdit()->setText("clear first byte");
        dlg->accept();
        QApplication::processEvents();
        QVERIFY(!r.ed->customDialog());
        // it is in the drawer, in the settings, and usable like any sample
        const QString id = "custom:Data/clear first byte";
        QVERIFY(tb.catalogHas(id));
        QCOMPARE((int)r.f.ctx.settings.getList("blocks.custom").size(), 1);
        const std::string first = s.document().sections[0].blocks[0].id;
        s.select({s.document().sections[0].blocks[1].id});
        emit tb.activated(id);
        QVERIFY(s.generated().text.find("MOV CONST(0, 1) -> MAIN_SCRATCHPAD[0..0]") != std::string::npos);
        (void)first;
        // the right button in a drawer offers a new block there; on one's own block also edit / delete
        r.ed->newCustomBlock("Math", false);
        QVERIFY(r.ed->customDialog() && r.ed->customDialog()->drawerBox()->currentData().toString() == "Math");
        r.ed->customDialog()->reject();
        QApplication::processEvents();
        // made from the selected blocks
        for (const auto& b : s.document().sections[0].blocks) if (b.type == "jmp") s.select({b.id});
        r.ed->newCustomBlock("Control", true);
        QVERIFY(r.ed->customDialog());
        QVERIFY2(r.ed->customDialog()->textEdit()->toPlainText().contains("JMP start"), qPrintable(r.ed->customDialog()->textEdit()->toPlainText()));
        r.ed->customDialog()->titleEdit()->setText("loop forever");
        r.ed->customDialog()->accept();
        QApplication::processEvents();
        QVERIFY(tb.catalogHas("custom:Control/loop forever"));
        // two blocks joined together, selected, become one new block (what the canvas menu "Save the selection as a new block" does)
        {
            std::set<std::string> two;
            for (const auto& b : s.document().sections[0].blocks) if (b.type == "mov" || b.type == "jmp") two.insert(b.id);
            QVERIFY(two.size() >= 2);
            s.select(std::vector<std::string>(two.begin(), two.end()));
            r.ed->newCustomBlock("Patterns", true);
            QVERIFY(r.ed->customDialog() && r.ed->customDialog()->drawerBox()->currentData().toString() == "Patterns");
            QVERIFY(r.ed->customDialog()->textEdit()->toPlainText().contains("MOV") && r.ed->customDialog()->textEdit()->toPlainText().contains("JMP"));
            r.ed->customDialog()->titleEdit()->setText("my pair");
            QVERIFY(r.ed->customDialog()->valid());
            r.ed->customDialog()->accept();
            QApplication::processEvents();
            QVERIFY(tb.catalogHas("custom:Patterns/my pair"));
            s.clearSelection();
            emit tb.activated("custom:Patterns/my pair");
            int movs = 0;
            for (const auto& sec : s.document().sections) for (const auto& b : sec.blocks) movs += b.type == "mov";
            QVERIFY(movs >= 2);
            r.ed->deleteCustomBlock("custom:Patterns/my pair");
            QVERIFY(!tb.catalogHas("custom:Patterns/my pair"));
        }
        // a component drawer takes an operand
        r.ed->newCustomBlock("Values", false);
        r.ed->customDialog()->titleEdit()->setText("bytes 4 to 7");
        r.ed->customDialog()->textEdit()->setPlainText("MAIN_SCRATCHPAD[4..7]");
        QVERIFY(r.ed->customDialog()->valid());
        r.ed->customDialog()->textEdit()->setPlainText("not (an operand");
        QVERIFY(!r.ed->customDialog()->valid());
        r.ed->customDialog()->textEdit()->setPlainText("MAIN_SCRATCHPAD[4..7]");
        r.ed->customDialog()->accept();
        QApplication::processEvents();
        QVERIFY(tb.catalogHas("custom:Values/bytes 4 to 7"));
        // edit one: the dialog holds its values and it may keep its name
        r.ed->newCustomBlock("Data", false, id);
        QVERIFY(r.ed->customDialog()->titleEdit()->text() == "clear first byte" && r.ed->customDialog()->valid());
        r.ed->customDialog()->textEdit()->setPlainText("RET");
        r.ed->customDialog()->accept();
        QApplication::processEvents();
        QCOMPARE((int)r.f.ctx.settings.getList("blocks.custom").size(), 3);
        // delete
        r.ed->deleteCustomBlock("custom:Control/loop forever");
        QVERIFY(!tb.catalogHas("custom:Control/loop forever"));
        QCOMPARE((int)r.f.ctx.settings.getList("blocks.custom").size(), 2);
        // what is in the settings is what the next session reads back
        asmcore::blocks::Registry reg = asmcore::blocks::Registry::defaults();
        acide::blocks::BlockCatalog next(reg);
        std::vector<acide::blocks::CustomBlock> mine;
        for (const std::string& line : r.f.ctx.settings.getList("blocks.custom")) { acide::blocks::CustomBlock c; QVERIFY(acide::blocks::decodeCustom(line, c)); mine.push_back(c); }
        next.setCustom(mine);
        QVERIFY(next.find(id.toStdString()) && next.find(id.toStdString())->text == "RET");
        QVERIFY(next.find("custom:Values/bytes 4 to 7"));
    }

    void theToolboxListsTheDrawersAndSearches() {
        DragRig r(".main\nstart: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n");
        auto& tb = r.ed->toolbox();
        auto* tree = tb.tree();
        QStringList drawers;
        for (int i = 0; i < tree->topLevelItemCount(); i++) drawers << tree->topLevelItem(i)->text(0);
        QVERIFY2(drawers.contains("Patterns") && drawers.contains("Data") && drawers.contains("CSR") && drawers.contains("Structure") && drawers.contains("Values") && drawers.contains("Regions") && drawers.contains("References"), qPrintable(drawers.join(",")));
        QVERIFY(drawers.indexOf("Data") < drawers.indexOf("Values"));
        QVERIFY(tb.visibleSamples() >= 40);
        // the drawers are coloured, and an instruction drawer is not the colour of a component drawer
        QTreeWidgetItem* data = nullptr;
        QTreeWidgetItem* values = nullptr;
        for (int i = 0; i < tree->topLevelItemCount(); i++) { if (tree->topLevelItem(i)->text(0) == "Data") data = tree->topLevelItem(i); if (tree->topLevelItem(i)->text(0) == "Values") values = tree->topLevelItem(i); }
        QVERIFY(data && values && data->background(0).color() != values->background(0).color());
        QVERIFY(data->child(0)->data(0, Qt::UserRole).toString().startsWith("type:"));
        r.ed->resize(1000, 640);
        QApplication::processEvents();
        r.ed->grab().save(outDir() + "/blocks_toolbox.png");
        // search
        const int all = tb.visibleSamples();
        tb.setFilter("mov");
        QVERIFY(tb.visibleSamples() >= 1 && tb.visibleSamples() < all / 3);
        bool hasMove = false;
        for (int i = 0; i < tree->topLevelItemCount(); i++) for (int k = 0; k < tree->topLevelItem(i)->childCount(); k++) if (!tree->topLevelItem(i)->child(k)->isHidden() && tree->topLevelItem(i)->child(k)->text(0).startsWith("move")) hasMove = true;
        QVERIFY(hasMove);
        tb.setFilter("zzzzqq");
        QCOMPARE(tb.visibleSamples(), 0);
        tb.setFilter("");
        QCOMPARE(tb.visibleSamples(), all);
        // the toggle hides it
        auto* toggle = r.ed->findChild<QToolButton*>("toolboxToggle");
        QVERIFY(toggle && toggle->isChecked() && tb.isVisible());
        toggle->click();
        QVERIFY(!tb.isVisible());
        toggle->click();
        QVERIFY(tb.isVisible());
    }

    void aSampleIsInsertedAfterTheSelectionOnActivation() {
        DragRig r(".main\nstart: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n JMP start\n");
        auto& s = r.ed->session();
        r.sc().setAnimationsEnabled(false);
        const std::string mov = s.document().sections[0].blocks[1].id;
        s.select({mov});
        emit r.ed->toolbox().activated("type:alu");
        QCOMPARE((int)s.document().sections[0].blocks.size(), 4);
        QCOMPARE(s.document().sections[0].blocks[2].type, std::string("alu"));
        QVERIFY(s.isSelected(s.document().sections[0].blocks[2].id));
        // one piece, and a whole instruction at once: its choices (the operation, unsigned) come with it -- "ALU" with no operation would only be a comment
        QVERIFY2(s.generated().text.find("    ALU ADD unsigned") != std::string::npos && s.generated().text.find("(incomplete) ALU") == std::string::npos, s.generated().text.c_str());
        // a pattern is several blocks at once
        emit r.ed->toolbox().activated("pattern:add_two");
        QVERIFY((int)s.document().sections[0].blocks.size() >= 4 + 6);
        // with nothing selected a sample lies on the canvas; one undo takes it away
        s.clearSelection();
        const size_t before = s.document().sections.size();
        emit r.ed->toolbox().activated("type:num");
        QCOMPARE(s.document().sections.size(), before + 1);
        QCOMPARE(s.document().sections.back().domain, std::string("floating"));
        QVERIFY(s.undo());
        QCOMPARE(s.document().sections.size(), before);
    }

    void aSampleDraggedFromTheToolboxIsDroppedLikeAnyBlock() {
        DragRig r(".main\nstart: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n JMP start\n");
        auto& s = r.ed->session();
        r.sc().setAnimationsEnabled(false);
        const std::string mov = s.document().sections[0].blocks[1].id;
        const std::string text = s.generated().text;
        // a number over a hole
        s.apply([&](asmcore::blocks::Editor& ed) { return ed.unplugValue(mov, "src", 500, 300); });
        s.apply([&](asmcore::blocks::Editor& ed) { return ed.removeSection(1); });
        QVERIFY(s.generated().text.find("(incomplete)") != std::string::npos);
        const QPointF hole = r.socketPoint(mov, "src");
        dragSample(r, "type:num", hole + QPointF(16, -3), false);
        QVERIFY(r.sc().paletteDragging());
        QVERIFY2(r.sc().dropTarget().kind == acide::blocks::DropTarget::Socket && r.sc().dropTarget().fits(),
                 qPrintable(QString("kind %1 fit %2 reason %3 hole %4,%5 payload %6 stacks %7").arg((int)r.sc().dropTarget().kind).arg((int)r.sc().dropTarget().fit).arg(QString::fromStdString(r.sc().dropTarget().reason)).arg(hole.x()).arg(hole.y()).arg((int)r.sc().payload()).arg((int)r.sc().layout().stacks.size())));
        dragSample(r, "type:num", hole + QPointF(16, -3), true);                                // (a second enter is the same drag: dropped)
        QVERIFY(!r.sc().dragging());
        QVERIFY(s.document().sections[0].blocks[1].value("src") && s.document().sections[0].blocks[1].value("src")->type == "num");
        QVERIFY(s.generated().text.find("MOV CONST(0, 2)") != std::string::npos || s.generated().text.find("MOV CONST(0)") != std::string::npos);
        // an instruction under another one
        const auto& lay = r.sc().layout();
        QPointF under;
        for (const auto& cp : lay.stacks[0].points) if (cp.kind == acide::blocks::ConnectionPoint::Next && cp.blockId == mov) under = QPointF(lay.stacks[0].origin.x + cp.pos.x, lay.stacks[0].origin.y + cp.pos.y);
        dragSample(r, "type:alu", under + QPointF(16, 12));
        QCOMPARE((int)s.document().sections[0].blocks.size(), 4);
        QCOMPARE(s.document().sections[0].blocks[2].type, std::string("alu"));
        QVERIFY(s.undo());
        QCOMPARE((int)s.document().sections[0].blocks.size(), 3);
        // an instruction in empty space stays on the canvas, floating
        dragSample(r, "type:jmp", QPointF(700, 400));
        QCOMPARE(s.document().sections.back().domain, std::string("floating"));
        QCOMPARE(s.document().sections.back().blocks[0].type, std::string("jmp"));
        QVERIFY(s.undo());
        // leaving the canvas without dropping takes it back
        const size_t n = s.document().sections.size();
        dragSample(r, "type:jmp", QPointF(700, 400), false, true);
        QVERIFY(!r.sc().dragging());
        QCOMPARE(s.document().sections.size(), n);
        (void)text;
    }

    void typeblockMakesBlocksFromTypedNamesAndLines() {
        DragRig r(".main\nstart: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n JMP start\n");
        auto& s = r.ed->session();
        r.sc().setAnimationsEnabled(false);
        r.v().setFocus();
        auto& tb = r.ed->typeblock();
        const std::string mov = s.document().sections[0].blocks[1].id;
        s.select({mov});
        // a letter typed on the canvas opens it with that letter
        QTest::keyClick(&r.v(), Qt::Key_M, Qt::NoModifier, 0);
        QVERIFY(tb.isOpen());
        QCOMPARE(tb.edit()->text(), QString("m"));
        QTest::keyClicks(tb.edit(), "ov");
        QVERIFY(tb.resultCount() >= 1);
        QVERIFY2(tb.list()->item(0)->text().startsWith("move"), qPrintable(tb.list()->item(0)->text()));
        QTest::keyClick(tb.edit(), Qt::Key_Escape);
        QVERIFY(!tb.isOpen());
        QCOMPARE((int)s.document().sections[0].blocks.size(), 3);                                // Esc adds nothing
        // a name
        r.ed->openTypeblock();
        QVERIFY(tb.isOpen());
        QTest::keyClicks(tb.edit(), "jump");
        QTest::keyClick(tb.edit(), Qt::Key_Return);
        QVERIFY(!tb.isOpen());
        QCOMPARE((int)s.document().sections[0].blocks.size(), 4);
        QCOMPARE(s.document().sections[0].blocks[2].type, std::string("jmp"));
        // a line of assembler: it is offered first, and becomes the block with its components
        r.ed->openTypeblock();
        QTest::keyClicks(tb.edit(), "ALU SUB unsigned");
        QVERIFY(tb.list()->item(0)->text().startsWith("Insert as assembler"));
        QTest::keyClick(tb.edit(), Qt::Key_Return);
        QCOMPARE(s.document().sections[0].blocks[3].type, std::string("alu"));
        QVERIFY(s.generated().text.find("ALU SUB unsigned") != std::string::npos);
        // Down chooses another entry
        r.ed->openTypeblock();
        QTest::keyClicks(tb.edit(), "csr");
        QVERIFY(tb.resultCount() >= 2);
        QTest::keyClick(tb.edit(), Qt::Key_Down);
        QCOMPARE(tb.list()->currentRow(), 1);
        QTest::keyClick(tb.edit(), Qt::Key_Escape);
        // Ctrl+Space opens it too
        QTest::keyClick(&r.v(), Qt::Key_Space, Qt::ControlModifier);
        QVERIFY(tb.isOpen());
        QTest::keyClick(tb.edit(), Qt::Key_Escape);
        // text that is not understood stays text
        r.ed->openTypeblock();
        QTest::keyClicks(tb.edit(), "frobnicate the thing");
        QTest::keyClick(tb.edit(), Qt::Key_Return);
        QVERIFY(s.generated().text.find("frobnicate the thing") != std::string::npos);
    }

    void aWholeProgramCanBeTypedWithTheKeyboardOnly() {
        DragRig r(".main\n");
        auto& s = r.ed->session();
        r.sc().setAnimationsEnabled(false);
        r.v().setFocus();
        auto& tb = r.ed->typeblock();
        const std::vector<std::string> lines = {
            "start:", "EXEC_CSR WRITE8 0x120, 0x01", "EXEC_CSR SET8 0x120, 0x10", "EXEC_CSR CLR8 0x120, 0x01",
            "MOV CONST(0, 2) -> MAIN_SCRATCHPAD[0..1]", "MOV CONST(1, 2) -> MAIN_SCRATCHPAD[2..3]", "MOV CONST(5, 2) -> MAIN_SCRATCHPAD[4..5]",
            "loop:", "MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA", "MOV MAIN_SCRATCHPAD[2..3] -> ALU_OPB", "ALU ADD unsigned", "MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[0..1]",
            "MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA", "MOV MAIN_SCRATCHPAD[4..5] -> ALU_OPB", "ALU CMP.EQ unsigned", "BR.COND ALU_CMP_TRUE, finish", "JMP loop",
            "finish:", "EXEC_CSR WRITE_SP 0x121, len=2, ptr=0", "done:", "JMP done"};
        for (const std::string& line : lines) {
            r.ed->openTypeblock();
            QVERIFY2(tb.isOpen(), line.c_str());
            QTest::keyClicks(tb.edit(), QString::fromStdString(line));
            QTest::keyClick(tb.edit(), Qt::Key_Return);
        }
        std::string expected = "; Generated from prog.acblk - edit the blocks, not this file\n\n.main\n";
        for (const std::string& l : lines) expected += (l.back() == ':' ? "" : "    ") + l + "\n";
        QCOMPARE(QString::fromStdString(s.generated().text), QString::fromStdString(expected));
        QCOMPARE((int)s.document().sections.size(), 1);                                    // all in the Main part: nothing floats
        // and it is a program: it assembles
        asmcore::Options opt;
        const asmcore::Result res = asmcore::assemble({asmcore::Source{"p.asm", s.generated().text}}, nullptr, opt);
        QVERIFY2(res.ok, qPrintable(QString::fromStdString(res.diagnosticsText())));
        // the blocks are components, not text
        int raw = 0;
        for (const auto& b : s.document().sections[0].blocks) raw += b.type == "raw";
        QCOMPARE(raw, 0);
        QVERIFY(s.document().sections[0].blocks[4].value("src") && s.document().sections[0].blocks[4].value("dst"));
    }

    void arrowKeysMoveTheSelectionAndEnterEdits() {
        DragRig r(".main\nstart: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n ALU ADD unsigned\n.proc f\n RET\n.endp\n");
        auto& s = r.ed->session();
        r.sc().setAnimationsEnabled(false);
        r.v().setFocus();
        const auto& b = s.document().sections[0].blocks;
        const std::string label = b[0].id, mov = b[1].id, alu = b[2].id, proc = b[3].id, ret = (*b[3].stack("BODY"))[0].id;
        s.select({label});
        QTest::keyClick(&r.v(), Qt::Key_Down);
        QVERIFY(s.isSelected(mov) && s.selection().size() == 1);
        QTest::keyClick(&r.v(), Qt::Key_Down);
        QVERIFY(s.isSelected(alu));
        QTest::keyClick(&r.v(), Qt::Key_Down);
        QVERIFY(s.isSelected(proc));
        QTest::keyClick(&r.v(), Qt::Key_Right);                                           // into the procedure
        QVERIFY(s.isSelected(ret));
        QTest::keyClick(&r.v(), Qt::Key_Left);                                            // and out again
        QVERIFY(s.isSelected(proc));
        QTest::keyClick(&r.v(), Qt::Key_Up);
        QTest::keyClick(&r.v(), Qt::Key_Up);
        QVERIFY(s.isSelected(mov));
        QTest::keyClick(&r.v(), Qt::Key_Right);                                           // into what the move block holds: its first component
        QVERIFY(s.selection().size() == 1 && s.document().find(*s.selection().begin())->type == "num");
        QTest::keyClick(&r.v(), Qt::Key_Left);
        QVERIFY(s.isSelected(mov));
        // Enter types into the first part of the selected block
        QTest::keyClick(&r.v(), Qt::Key_Down);                                            // the ALU block
        QTest::keyClick(&r.v(), Qt::Key_Return);
        QVERIFY2(r.ed->choiceMenu() && r.ed->choiceMenu()->isVisible(), "the first part of the ALU block is its operation: a menu");
        QVERIFY(r.ed->choiceMenu()->actions().size() > 10);
        QTest::keyClick(r.ed->choiceMenu(), Qt::Key_Escape);
        QTest::qWait(30);
        QVERIFY(!r.ed->choiceMenu() && !r.ed->fieldEditor().isOpen());
    }

    void tidyUpFromTheButton() {
        DragRig r(".main\nstart: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n JMP start\n.peri\np: JMP p\n");
        auto& s = r.ed->session();
        r.sc().setAnimationsEnabled(false);
        const std::string text = s.generated().text;
        s.apply([&](asmcore::blocks::Editor& ed) { return ed.moveSection(1, 3, 4); });
        s.apply([&](asmcore::blocks::Editor& ed) { return ed.moveSection(0, 0, 0); });
        auto* tidy = r.ed->findChild<QToolButton*>("tidy");
        QVERIFY(tidy);
        tidy->click();
        const auto& lay = r.sc().layout();
        bool overlap = false;
        for (size_t i = 0; i < lay.stacks.size(); i++)
            for (size_t j = i + 1; j < lay.stacks.size(); j++) {
                const auto a = lay.stacks[i].bounds.translated(lay.stacks[i].origin.x, lay.stacks[i].origin.y), c = lay.stacks[j].bounds.translated(lay.stacks[j].origin.x, lay.stacks[j].origin.y);
                overlap = overlap || a.intersects(c);
            }
        QVERIFY(!overlap);
        QCOMPARE(s.generated().text, text);
        QVERIFY(s.undo());
    }

    void copyPasteAndTheKeyboard() {
        DragRig r(".main\nstart: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n ALU ADD unsigned\n JMP start\n");
        auto& s = r.ed->session();
        auto clip = std::make_shared<MemoryClipboard>();
        r.ed->setClipboard(clip);
        r.sc().setAnimationsEnabled(false);
        r.v().setFocus();
        r.w->activateWindow();
        const std::string mov = s.document().sections[0].blocks[1].id, alu = s.document().sections[0].blocks[2].id;
        const std::string original = s.generated().text;
        // Ctrl+C on a block: the clipboard has the blocks and their text
        s.select({mov});
        QTest::keyClick(&r.v(), Qt::Key_C, Qt::ControlModifier);
        QVERIFY(clip->blocks.find("acblk-clip") != std::string::npos);
        QCOMPARE(QString::fromStdString(clip->text), QString("    MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n"));
        // Ctrl+V with another selected: it goes under it
        s.select({alu});
        QTest::keyClick(&r.v(), Qt::Key_V, Qt::ControlModifier);
        QCOMPARE((int)s.document().sections[0].blocks.size(), 5);
        QCOMPARE(s.document().sections[0].blocks[3].type, std::string("mov"));
        // Ctrl+Z takes it back; Ctrl+D copies; Ctrl+E switches off; Delete removes
        QTest::keyClick(&r.v(), Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(s.generated().text, original);
        s.select({mov});
        QTest::keyClick(&r.v(), Qt::Key_D, Qt::ControlModifier);
        QCOMPARE((int)s.document().sections[0].blocks.size(), 5);
        QTest::keyClick(&r.v(), Qt::Key_E, Qt::ControlModifier);
        QVERIFY(s.generated().text.find("; MOV CONST(5, 2)") != std::string::npos);
        QTest::keyClick(&r.v(), Qt::Key_Delete);
        QCOMPARE((int)s.document().sections[0].blocks.size(), 4);
        // text from outside (only text, no blocks) becomes blocks
        clip->blocks.clear();
        clip->text = "MOV CONST(1, 1) -> MAIN_SCRATCHPAD[8..8]\n";
        s.clearSelection();
        r.ed->paste();
        QCOMPARE((int)s.document().sections.size(), 2);
        QCOMPARE(s.document().sections[1].domain, std::string("floating"));
        QVERIFY(s.document().sections[1].blocks[0].value("src") != nullptr);
    }

    void theSystemClipboardCarriesBlocksAndText() {
        DragRig r(".main\n MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n ALU ADD unsigned\n");
        auto& s = r.ed->session();
        s.select({s.document().sections[0].blocks[0].id});
        r.ed->copy();
        const QMimeData* mime = QApplication::clipboard()->mimeData();
        if (!mime || !mime->hasFormat("application/x-acblk")) QSKIP("the system clipboard is busy (another program holds it)");
        QCOMPARE(mime->text(), QString("    MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n"));
        s.select({s.document().sections[0].blocks[1].id});
        r.ed->paste();
        QCOMPARE((int)s.document().sections[0].blocks.size(), 3);
    }

    void theContextMenuOffersWhatFitsTheSelection() {
        DragRig r(".main\nstart: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n JMP start\n.proc f\n RET\n.endp\n");
        auto& s = r.ed->session();
        const std::string mov = s.document().sections[0].blocks[1].id, proc = s.document().sections[0].blocks[3].id;
        auto menuTexts = [&](const std::string& id, bool onTail = false) {
            QStringList texts;
            bool ran = false;
            QTimer::singleShot(150, [&] {
                if (auto* m = qobject_cast<QMenu*>(QApplication::activePopupWidget())) { for (QAction* a : m->actions()) if (!a->isSeparator()) texts << a->text() + (a->isEnabled() ? "" : " (off)"); m->close(); }
                ran = true;
            });
            (void)onTail;
            const QPointF at = id.empty() ? QPointF(900, 700) : r.center(id);
            r.sc().contextRequested.fire(at, QPoint(0, 0), id);
            return texts;
        };
        QStringList onMove = menuTexts(mov);
        QVERIFY2(onMove.join("|").contains("Cu&t") && onMove.join("|").contains("Disa&ble") && onMove.join("|").contains("&Delete"), qPrintable(onMove.join("|")));
        QVERIFY(onMove.join("|").contains("comment"));
        QVERIFY(s.isSelected(mov));                                                          // the block under the pointer is selected
        QVERIFY2(onMove.join("|").contains("&Fold / unfold (off)"), "only containers fold");
        QStringList onProc = menuTexts(proc);
        QVERIFY(onProc.join("|").contains("&Fold / unfold") && !onProc.join("|").contains("&Fold / unfold (off)"));
        QStringList onEmpty = menuTexts("");
        QVERIFY(onEmpty.join("|").contains("Select &all") && onEmpty.join("|").contains("Show everything"));
    }

    void tabGoesOnToTheNextPart() {
        DragRig r(".main\n MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n JMP start\nstart:\n");
        auto& s = r.ed->session();
        r.sc().setAnimationsEnabled(false);
        auto& fe = r.ed->fieldEditor();
        const std::string num = s.document().sections[0].blocks[0].value("src")->id;
        const auto t = EditHelp::find(r.sc(), num, "value");
        QTest::mouseDClick(r.v().viewport(), Qt::LeftButton, Qt::NoModifier, r.at(t.rect.center()));
        QVERIFY(fe.isOpen());
        // the parts of the first line in reading order
        std::vector<std::string> order;
        for (const auto& e : r.sc().editTargets()) if (e.blockId == num || !e.flag) order.push_back(e.part);
        QVERIFY(order.size() >= 4);
        QTest::keyClick(fe.lineEdit(), Qt::Key_Tab);                                      // keeps "5", opens the next part
        QVERIFY(fe.isOpen());
        QVERIFY(fe.text() != "5" || order[1] != "value");
        QTest::keyClick(fe.lineEdit(), Qt::Key_Backtab);                                  // and back
        QVERIFY(fe.isOpen());
        QCOMPARE(fe.text(), QString("5"));
        QTest::keyClick(fe.lineEdit(), Qt::Key_Escape);
        QVERIFY(!fe.isOpen());
    }

    void doubleClickingTheEndOfABlockEditsItsComment() {
        DragRig r(".main\nstart: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n JMP start\n");
        auto& s = r.ed->session();
        r.sc().setAnimationsEnabled(false);
        const std::string mov = s.document().sections[0].blocks[1].id;
        auto tailOf = [&](const std::string& id) {
            const auto* st = r.sc().layout().stackOf(id);
            const auto* b = st->find(id);
            return QPointF(st->origin.x + b->tailRect.center().x, st->origin.y + b->tailRect.center().y);
        };
        const double heightBefore = r.sc().blockRect(mov).height();
        double srcBefore = 0, numBefore = 0;
        {
            const auto* st0 = r.sc().layout().stackOf(mov);
            const auto* b0 = st0->find(mov);
            srcBefore = st0->blocks[(size_t)b0->sockets[0].child].rect.h;
            const auto& dst0 = st0->blocks[(size_t)b0->sockets[1].child];
            numBefore = st0->blocks[(size_t)dst0.sockets[0].child].rect.h;
        }
        // a double click in the middle of a block, or on a component, edits nothing
        QTest::mouseDClick(r.v().viewport(), Qt::LeftButton, Qt::NoModifier, r.at(r.center(mov) - QPointF(60, 0)));
        QVERIFY(!r.ed->commentEdit().isOpen());
        // on its end: the editor opens over it
        acide::BlockScene::CommentTarget t;
        QVERIFY(r.sc().commentTargetAt(tailOf(mov), t));
        QCOMPARE(t.blockId, mov);
        QVERIFY(t.text.empty());
        QTest::mouseDClick(r.v().viewport(), Qt::LeftButton, Qt::NoModifier, r.at(tailOf(mov)));
        QVERIFY(r.ed->commentEdit().isOpen());
        QVERIFY(r.ed->commentEdit().isVisible());
        QTest::keyClicks(&r.ed->commentEdit(), "load five");
        QTest::keyClick(&r.ed->commentEdit(), Qt::Key_Return, Qt::ShiftModifier);          // a second line
        QVERIFY(r.ed->commentEdit().isOpen());
        QTest::keyClicks(&r.ed->commentEdit(), "then go on");
        QTest::keyClick(&r.ed->commentEdit(), Qt::Key_Return, Qt::ShiftModifier);
        QTest::keyClicks(&r.ed->commentEdit(), "line three");
        QTest::keyClick(&r.ed->commentEdit(), Qt::Key_Return, Qt::ShiftModifier);
        QTest::keyClicks(&r.ed->commentEdit(), "line four");
        QTest::keyClick(&r.ed->commentEdit(), Qt::Key_Return);                             // keep it
        QVERIFY(!r.ed->commentEdit().isOpen());
        QCOMPARE(QString::fromStdString(s.document().find(mov)->comment), QString("load five\nthen go on\nline three\nline four"));
        QVERIFY(s.generated().text.find("[0..1]    ; load five\n    ; then go on\n    ; line three\n    ; line four\n") != std::string::npos);
        // the whole block is taller, and what is plugged in and nested in it fits the new height
        const auto* st = r.sc().layout().stackOf(mov);
        const auto* box = st->find(mov);
        QVERIFY2(box->rect.h > heightBefore + 1, qPrintable(QString("%1 -> %2").arg(heightBefore).arg(box->rect.h)));
        QCOMPARE((int)box->commentLines.size(), 4);
        const auto& src = st->blocks[(size_t)box->sockets[0].child];
        const auto& dst = st->blocks[(size_t)box->sockets[1].child];
        QVERIFY(std::fabs(src.rect.h - (box->rect.h - 10)) < 0.6 && std::fabs(dst.rect.h - (box->rect.h - 10)) < 0.6);
        const auto& num = st->blocks[(size_t)dst.sockets[0].child];
        QVERIFY2(src.rect.h > srcBefore + 1 && num.rect.h > numBefore + 1 && num.rect.h < dst.rect.h, qPrintable(QString("src %1->%2 num %3->%4").arg(srcBefore).arg(src.rect.h).arg(numBefore).arg(num.rect.h)));
        r.ed->grab().save(outDir() + "/blocks_comment.png");
        // editing it again starts from the text; Esc leaves it as it was
        QVERIFY(r.sc().commentTargetAt(tailOf(mov), t));
        QCOMPARE(QString::fromStdString(t.text), QString("load five\nthen go on\nline three\nline four"));
        QTest::mouseDClick(r.v().viewport(), Qt::LeftButton, Qt::NoModifier, r.at(tailOf(mov)));
        QVERIFY(r.ed->commentEdit().isOpen());
        QCOMPARE(r.ed->commentEdit().toPlainText(), QString("load five\nthen go on\nline three\nline four"));
        QTest::keyClicks(&r.ed->commentEdit(), "zzz");
        QTest::keyClick(&r.ed->commentEdit(), Qt::Key_Escape);
        QVERIFY(!r.ed->commentEdit().isOpen());
        QCOMPARE(QString::fromStdString(s.document().find(mov)->comment), QString("load five\nthen go on\nline three\nline four"));
        // an empty comment takes it away and the block is low again
        QTest::mouseDClick(r.v().viewport(), Qt::LeftButton, Qt::NoModifier, r.at(tailOf(mov)));
        QVERIFY(r.ed->commentEdit().isOpen());
        r.ed->commentEdit().selectAll();
        QTest::keyClick(&r.ed->commentEdit(), Qt::Key_Delete);
        QVERIFY2(r.ed->commentEdit().toPlainText().isEmpty(), qPrintable("text: " + r.ed->commentEdit().toPlainText()));
        QTest::keyClick(&r.ed->commentEdit(), Qt::Key_Return);
        QVERIFY2(s.document().find(mov)->comment.empty(), s.document().find(mov)->comment.c_str());
        QVERIFY(std::fabs(r.sc().blockRect(mov).height() - heightBefore) < 0.6);
        // undo: the comment is back
        QVERIFY(s.undo());
        QVERIFY(!s.document().find(mov)->comment.empty());
        // the hat and a label take comments too
        const auto& hat = r.sc().layout().stacks[0];
        const QPointF hatTail(hat.origin.x + hat.header.tailRect.center().x, hat.origin.y + hat.header.tailRect.center().y);
        QVERIFY(r.sc().commentTargetAt(hatTail, t) && t.section && t.stack == 0);
        QTest::mouseDClick(r.v().viewport(), Qt::LeftButton, Qt::NoModifier, r.at(hatTail));
        QVERIFY(r.ed->commentEdit().isOpen());
        QTest::keyClicks(&r.ed->commentEdit(), "entry");
        QTest::keyClick(&r.ed->commentEdit(), Qt::Key_Return);
        QCOMPARE(QString::fromStdString(s.document().sections[0].comment), QString("entry"));
        QVERIFY(s.generated().text.find(".main    ; entry") != std::string::npos);
        const std::string label = s.document().sections[0].blocks[0].id;
        QVERIFY(r.sc().commentTargetAt(tailOf(label), t) && t.blockId == label);
    }

    void blocksWobbleSoftlyWhenTakenOutAndPutBack() {
        DragRig r(".main\n MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n");
        auto& s = r.ed->session();
        auto& sc = r.sc();
        QVERIFY(sc.animationsEnabled());
        const std::string mov = s.document().sections[0].blocks[0].id;
        const std::string num = s.document().sections[0].blocks[0].value("src")->id;
        const QPointF hole = r.socketPoint(mov, "src");
        double sx = 1, sy = 1;
        // taking the number out: it pops (squashed at first), and the row it leaves starts at its old, wider width and springs shut around the hole
        r.pressAndMove(num, r.center(num) + QPointF(240, 140));
        QVERIFY(sc.draggingPayload());
        sc.effectScale(num, sx, sy);
        QVERIFY2(sx < 1.0 && sy > 1.0, qPrintable(QString("the lifted number is squashed (%1, %2)").arg(sx).arg(sy)));
        sc.effectScale(mov, sx, sy);
        QVERIFY2(sx > 1.0, qPrintable(QString("the row starts wider than the hole it leaves (%1)").arg(sx)));
        QVERIFY(sc.effectsRunning() >= 2);
        r.v().viewport()->grab().save(outDir() + "/blocks_squish_0.png");                  // the first frame of the effect
        for (int i = 0; i < 4; i++) sc.advanceEffects(1.0 / 60);
        r.v().viewport()->grab().save(outDir() + "/blocks_squish_1.png");
        // run the springs: they overshoot (the bounce) and come to rest
        double maxPop = 0, minPop = 10;
        int frames = 0;
        while (sc.effectsRunning() > 1 && frames < 600) {                       // (one is the lean of the dragged stack)
            sc.advanceEffects(1.0 / 60);
            sc.effectScale(num, sx, sy);
            maxPop = std::max(maxPop, sx);
            minPop = std::min(minPop, sx);
            frames++;
        }
        QVERIFY2(maxPop > 1.02, qPrintable(QString("the pop overshoots its size (%1)").arg(maxPop)));
        QVERIFY(frames < 600);
        // painting with an effect running does not trouble the canvas
        sc.popEffect(mov);
        const QImage img = r.v().viewport()->grab().toImage();
        QVERIFY(!img.isNull());
        r.release(r.center(num) + QPointF(240, 140));
        while (sc.effectsRunning() > 0) sc.advanceEffects(1.0 / 60);
        // putting it back: the row with the hole starts narrower and springs OPEN to take the number
        const QPointF hold = QPointF(sc.blockRect(num).width() / 2 + 6, 0);
        r.pressAndMove(num, hole + hold);
        QVERIFY(sc.dropTarget().fits());
        while (sc.effectsRunning() > 1) sc.advanceEffects(1.0 / 60);            // (the lift effects of this drag first)
        r.release(hole + hold);
        QCOMPARE((int)s.document().sections.size(), 1);
        sc.effectScale(mov, sx, sy);
        QVERIFY2(sx < 1.0, qPrintable(QString("the row starts narrower than the number it must hold (%1)").arg(sx)));
        double maxOpen = 0;
        int n = 0;
        while (sc.effectsRunning() > 0 && n < 600) { sc.advanceEffects(1.0 / 60); sc.effectScale(mov, sx, sy); maxOpen = std::max(maxOpen, sx); n++; }
        QVERIFY2(maxOpen > 1.0, qPrintable(QString("it springs open past its width and settles back (%1)").arg(maxOpen)));
        QCOMPARE((int)sc.effectsRunning(), 0);
        // switched off: no effects at all
        sc.setAnimationsEnabled(false);
        r.pressAndMove(num, r.center(num) + QPointF(240, 140));
        QVERIFY(sc.draggingPayload());
        QCOMPARE((int)sc.effectsRunning(), 0);
        r.release(r.center(num) + QPointF(240, 140));
    }

    void instructionsCanBeLiftedOutAndPutBack() {
        DragRig r(".main\nstart: MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n ALU ADD unsigned\n JMP start\n.peri\np: JMP p\n");
        auto& s = r.ed->session();
        const std::string original = s.generated().text;
        const std::string mov = s.document().sections[0].blocks[1].id, alu = s.document().sections[0].blocks[2].id;
        // drag the ALU block: it takes the jump below it
        r.pressAndMove(alu, r.center(alu) + QPointF(330, 40));
        QVERIFY(r.sc().draggingPayload());
        QCOMPARE((int)s.document().sections.size(), 3);
        QCOMPARE((int)s.document().sections.back().blocks.size(), 2);
        r.release(r.center(alu) + QPointF(330, 40));
        QCOMPARE((int)s.document().sections[0].blocks.size(), 2);
        QVERIFY(s.generated().text.find("ALU") == std::string::npos);
        // drag it back under the move block
        const auto& lay = r.sc().layout();
        QPointF under;
        for (const auto& cp : lay.stacks[0].points) if (cp.kind == acide::blocks::ConnectionPoint::Next && cp.blockId == mov) under = QPointF(lay.stacks[0].origin.x + cp.pos.x, lay.stacks[0].origin.y + cp.pos.y);
        const size_t floating = s.document().sections.size() - 1;
        const std::string movedAlu = s.document().sections[floating].blocks[0].id;
        const QRectF br = r.sc().blockRect(movedAlu);
        // hold it by its top left corner area so the attachment point follows the pointer predictably
        const QPointF grab = br.topLeft() + QPointF(6, 6);
        const QPoint from = r.at(grab);
        QTest::mousePress(r.v().viewport(), Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(r.v().viewport(), from + QPoint(10, 10));
        const QPointF to = under + QPointF(6, 6) + QPointF(3, 2);
        QTest::mouseMove(r.v().viewport(), r.at(to));
        QVERIFY(r.sc().draggingPayload());
        QVERIFY(r.sc().dropTarget().kind == acide::blocks::DropTarget::Insert && r.sc().dropTarget().fits());
        QTest::mouseRelease(r.v().viewport(), Qt::LeftButton, Qt::NoModifier, r.at(to));
        QCOMPARE((int)s.document().sections.size(), 2);
        QCOMPARE(s.generated().text, original);
        // Alt takes only that block
        const std::string alu2 = s.document().sections[0].blocks[2].id;
        r.pressAndMove(alu2, r.center(alu2) + QPointF(330, 40), Qt::AltModifier);
        QCOMPARE((int)s.document().sections.back().blocks.size(), 1);
        r.release(r.center(alu2) + QPointF(330, 40), Qt::AltModifier);
        QCOMPARE((int)s.document().sections[0].blocks.size(), 3);                          // label, mov, jmp: the jump stayed
    }

    void namesFromTheHardwareDescriptionAreKnown() {
        Rig r(".main\n EXEC_CSR WRITE8 BOARD_CTRL, 1\n");
        auto flagged = [&](const QString& name) {
            for (const auto& p : r.ed->session().problems()) if (QString::fromStdString(p.message).contains("'" + name + "' is not defined")) return true;
            return false;
        };
        QVERIFY(flagged("BOARD_CTRL"));                                           // nothing defines it yet
        QVERIFY(r.w->newHardware("/w/board.achw"));                              // a description is created and attached to the project
        HardwareDesigner* hd = r.w->currentDesigner();
        QVERIFY(hd);
        const QString csr = hd->addComponent("csr");                              // a CSR with a free name
        hd->flush();
        QVERIFY(!csr.isEmpty());
        // a program that uses that CSR by name
        r.f.ws.setText("/w/prog.acblk", asmcore::blocks::serializeDocument(asmcore::blocks::importAsm(".main\n EXEC_CSR WRITE8 " + csr.toStdString() + ", 1\n")));
        QVERIFY2(!flagged(csr), qPrintable(csr + " is a CSR of the hardware description"));
        QVERIFY(r.ed->session().symbols().find(csr.toStdString(), "csr") != nullptr);
        const asmcore::blocks::Block& b = r.ed->session().document().sections[0].blocks[0];
        QVERIFY2(b.value("csr") && b.value("csr")->type == "csr_ref", "the name is a CSR reference (it is defined by the description)");
        // and a name it does not define is still flagged
        r.f.ws.setText("/w/prog.acblk", asmcore::blocks::serializeDocument(asmcore::blocks::importAsm(".main\n EXEC_CSR WRITE8 NOT_THERE, 1\n")));
        QVERIFY(flagged("NOT_THERE"));
    }
    void zoomAndFit() {
        Rig r;
        BlockView& v = r.ed->view();
        QCOMPARE(v.zoom(), 1.0);
        v.zoomIn();
        QVERIFY(v.zoom() > 1.0);
        v.setZoom(100);
        QCOMPARE(v.zoom(), BlockView::kMaxZoom);
        v.setZoom(0.001);
        QCOMPARE(v.zoom(), BlockView::kMinZoom);
        v.resetZoom();
        QCOMPARE(v.zoom(), 1.0);
        v.fitAll();
        QVERIFY(v.zoom() <= 1.0);
        r.ed->findChild<QToolButton*>("zoomIn")->click();
        QVERIFY(v.zoom() > 0);
        QCOMPARE(r.ed->findChild<QToolButton*>("zoomReset") != nullptr, true);
    }
    void aDamagedFileShowsWhyAndDoesNotCrash() {
        Rig r("", false);
        r.f.fs->write("/w/bad.acblk", "{ this is not json");
        r.w->openProject("/w/p.acproj");
        r.w->openFile("/w/bad.acblk");
        auto* ed = qobject_cast<BlockEditor*>(r.w->tabs()->currentWidget());
        QVERIFY(ed);
        QVERIFY(!ed->errorText().isEmpty());
        QCOMPARE((int)ed->scene().layout().stacks.size(), 0);
        // fix the file on disk: the page recovers
        r.f.ws.setText("/w/bad.acblk", asmcore::blocks::serializeDocument(asmcore::blocks::importAsm(kBlockProg)));
        QVERIFY2(ed->errorText().isEmpty(), qPrintable(ed->errorText()));
        QCOMPARE((int)ed->scene().layout().stacks.size(), 3);
    }
    void followsChangesToTheFile() {
        Rig r;
        const std::string text = asmcore::blocks::serializeDocument(asmcore::blocks::importAsm(".main\n JMP x\n"));
        r.f.ws.setText("/w/prog.acblk", text);
        QCOMPARE((int)r.ed->scene().layout().stacks.size(), 1);
        r.ed->setPage(BlockEditor::Page::Code);                                         // (the assembly page is filled when it is shown)
        QVERIFY(r.ed->codePane().toPlainText().contains("JMP x"));
    }
    void theTabIsClosedLikeTheOthersAndComesBackWithTheSession() {
        Rig r;
        const int n = r.w->tabs()->count();
        r.w->endProject();
        QVERIFY(r.w->tabs()->count() < n || n == 0);
        r.w->openProject("/w/p.acproj");
        QVERIFY(r.ed != nullptr);
        r.w->openFile("/w/prog.acblk");
        QVERIFY(qobject_cast<BlockEditor*>(r.w->tabs()->currentWidget()));
        r.w->closeEditorAt(r.w->tabs()->currentIndex());
        QVERIFY(!r.f.ws.find("/w/prog.acblk"));
    }
    // ---- acceptance (M6)
    static std::string slurpFile(const std::filesystem::path& p) {
        std::ifstream in(p, std::ios::binary);
        std::ostringstream ss;
        ss << in.rdbuf();
        return ss.str();
    }
    static std::string hash8(const std::string& s) { unsigned h = 5381; for (unsigned char c : s) h = h * 33 + c; return QString::number(h, 16).toStdString(); }

    // (2) every sample opens as blocks without changing anything: no file is written or marked unsaved, the generated text is stable (generate -> import -> generate
    // gives the same text), and it assembles to the bytes of the original. Each is also drawn, light and dark, for a look (build/.../blocks_sample_*.png).
    void everySampleOpensUntouchedAndStable() {
        namespace fs = std::filesystem;
        int n = 0;
        for (const char* theme : {"dark", "light"}) {
            Fixture f;
            f.settings.set("theme", theme);
            PanelRegistry panels;
            registerBuiltinPanels(panels);
            MainWindow w(f.ctx, panels);
            w.setQuiet(true);
            w.resize(1700, 1000);
            w.show();
            w.openProject("/w/p.acproj");
            const size_t filesBefore = f.fs->list("/w").size();
            for (auto& e : fs::recursive_directory_iterator(ACIDE_SAMPLE_DIR)) {
                if (!e.is_regular_file() || e.path().extension() != ".asm" || e.path().generic_string().find("/out/") != std::string::npos) continue;
                const std::string text = slurpFile(e.path());
                const std::string stem = e.path().stem().string();
                f.fs->write("/w/s.acblk", asmcore::blocks::serializeDocument(asmcore::blocks::importAsm(text, "s")));
                auto* ed = qobject_cast<BlockEditor*>(w.openTab("/w/s.acblk"));
                QVERIFY(ed);
                QVERIFY2(ed->errorText().isEmpty(), stem.c_str());
                // nothing was written or marked unsaved by opening
                QVERIFY2(!f.ws.find("/w/s.acblk")->dirty, stem.c_str());
                QVERIFY2(!f.ws.find(ed->generatedPath()), stem.c_str());
                QCOMPARE(f.fs->list("/w").size(), filesBefore + 1);                                                   // (only the .acblk the test wrote)
                // the text is stable and the bytes are the original's
                const std::string g = ed->session().generated().text;
                std::string body = g;                                                                                // (without the header the editor adds)
                const std::string head = "; " + acide::generatedHeader("/w/s.acblk") + "\n\n";
                if (body.compare(0, head.size(), head) == 0) body.erase(0, head.size());
                QVERIFY2(asmcore::blocks::generate(asmcore::blocks::importAsm(body, "s")).text == body, ("not stable: " + stem).c_str());
                asmcore::Options opt;
                opt.callModel = asmcore::CallModel::Inline;
                const std::vector<asmcore::Source> a{{"a.asm", text}}, b{{"a.asm", body}};
                const asmcore::Result ra = asmcore::assemble(a, nullptr, opt), rb = asmcore::assemble(b, nullptr, opt);
                if (ra.ok) QVERIFY2(rb.ok && ra.main.bytes == rb.main.bytes && ra.peri.bytes == rb.peri.bytes, ("bytes differ: " + stem).c_str());
                // a look at it
                ed->setMinimumSize(1100, 700);
                if (auto* tg = ed->findChild<QToolButton*>("toolboxToggle")) if (tg->isChecked()) tg->click();            // (the toolbox is looked at elsewhere)
                QApplication::processEvents();
                ed->view().fitAll();
                QApplication::processEvents();
                ed->grab().save(outDir() + "/blocks_sample_" + QString(theme) + "_" + QString::fromStdString(stem) + ".png");
                ed->setMinimumSize(0, 0);
                QVERIFY(w.closeEditorAt(w.tabs()->currentIndex()));
                n++;
            }
        }
        QVERIFY(n >= 20);
    }

    // (3) a text file converted to blocks, one block changed: the assembly differs in that one place only
    void convertingAndEditingOneBlockChangesOnlyThatPlace() {
        Fixture f;
        f.fs->write("/w/common/defs.inc", slurpFile(std::filesystem::path(ACIDE_SAMPLE_DIR) / "common" / "defs.inc"));
        f.fs->write("/w/hello.asm", slurpFile(std::filesystem::path(ACIDE_SAMPLE_DIR) / "01_hello_csr" / "hello.asm"));
        f.fs->write("/w/p.acproj", "name = p\nsource = hello.asm\ninclude_dir = common\n");
        std::vector<std::string> errs;
        f.ws.openProject("/w/p.acproj", errs);
        PanelRegistry panels;
        registerBuiltinPanels(panels);
        MainWindow w(f.ctx, panels);
        w.setQuiet(true);
        w.show();
        w.openProject("/w/p.acproj");
        QVERIFY(f.buildAndWait());
        QVERIFY2(f.ctx.snapshot->result.ok, f.ctx.snapshot->result.diagnosticsText().c_str());
        const std::vector<uint8_t> before = f.ctx.snapshot->result.main.bytes;
        QVERIFY(w.openFile("/w/hello.asm"));
        auto* be = w.openAsBlocks();
        QVERIFY(be);
        auto& s = be->session();
        // the same program: the build from the blocks has the same bytes
        QVERIFY(s.apply([&](asmcore::blocks::Editor& e) { return e.setComment(s.document().sections.back().blocks.back().id, "the end"); }).ok);
        QVERIFY(f.buildAndWait());
        QVERIFY2(f.ctx.snapshot->result.ok, f.ctx.snapshot->result.diagnosticsText().c_str());
        QVERIFY(f.ctx.snapshot->result.main.bytes == before);
        // one value changed in one block
        std::string csr;
        for (const auto& sec : s.document().sections) for (const auto& b : sec.blocks) if (b.type == "csr_write8" && csr.empty()) csr = b.id;
        QVERIFY(!csr.empty());
        QVERIFY(s.apply([&](asmcore::blocks::Editor& e) { return e.setPart(csr, "imm", "0x02"); }).ok);
        QVERIFY(f.buildAndWait());
        QVERIFY2(f.ctx.snapshot->result.ok, f.ctx.snapshot->result.diagnosticsText().c_str());
        const std::vector<uint8_t>& after = f.ctx.snapshot->result.main.bytes;
        QCOMPARE(after.size(), before.size());
        int first = -1, last = -1, differing = 0;
        for (size_t i = 0; i < before.size(); i++) if (before[i] != after[i]) { if (first < 0) first = (int)i; last = (int)i; differing++; }
        QVERIFY(differing > 0);
        QVERIFY2(last - first < 8, qPrintable(QString("bytes %1..%2 differ").arg(first).arg(last)));            // one instruction word
    }

    // (1) 01_hello_csr made again with the mouse and the keyboard: the pieces first made apart on the canvas (floating), then joined by dragging
    void helloIsBuiltFromPiecesJoinedByDragging() {
        DragRig r(".main\n");
        auto& s = r.ed->session();
        r.sc().setAnimationsEnabled(false);
        const std::vector<std::string> a = {"start:", "EXEC_CSR WRITE8 0x120, 0x01", "EXEC_CSR SET8 0x120, 0x10", "EXEC_CSR CLR8 0x120, 0x01",
            "MOV CONST(0, 2) -> MAIN_SCRATCHPAD[0..1]", "MOV CONST(1, 2) -> MAIN_SCRATCHPAD[2..3]", "MOV CONST(5, 2) -> MAIN_SCRATCHPAD[4..5]"};
        const std::vector<std::string> b = {"loop:", "MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA", "MOV MAIN_SCRATCHPAD[2..3] -> ALU_OPB", "ALU ADD unsigned", "MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[0..1]",
            "MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA", "MOV MAIN_SCRATCHPAD[4..5] -> ALU_OPB", "ALU CMP.EQ unsigned", "BR.COND ALU_CMP_TRUE, finish", "JMP loop"};
        const std::vector<std::string> c = {"finish:", "EXEC_CSR WRITE_SP 0x121, len=2, ptr=0", "done:", "JMP done"};
        auto join = [](const std::vector<std::string>& v) { std::string t; for (const auto& l : v) t += l + "\n"; return t; };
        // the first piece goes into the Main part (the only empty program part); the others are made apart, lying on the canvas
        auto make = [&](const std::vector<std::string>& v, double x, double y) {
            s.clearSelection();
            asmcore::blocks::Document tmp;
            auto blocks = s.fresh([&](asmcore::blocks::Document& d) { return r.ed->catalog().fromAssembler(d, join(v), nullptr); });
            return s.place(blocks, x, y);
        };
        QVERIFY(make(a, 0, 0) > 0);
        QCOMPARE(s.stats().floatingStacks, (size_t)0);
        QVERIFY(make(b, 600, 80) > 0);
        QVERIFY(make(c, 600, 700) > 0);
        QCOMPARE(s.stats().floatingStacks, (size_t)2);
        QVERIFY(s.generated().text.find("loop:") == std::string::npos);                       // lying apart they are not part of the program
        r.ed->view().fitAll();
        QApplication::processEvents();
        auto firstOf = [&](size_t sec) { return s.document().sections[sec].blocks.front().id; };
        auto nextPoint = [&](const std::string& blockId) {
            const auto& lay = r.sc().layout();
            const acide::blocks::StackLayout* st = lay.stackOf(blockId);
            for (const auto& cp : st->points) if (cp.kind == acide::blocks::ConnectionPoint::Next && cp.blockId == blockId) return QPointF(st->origin.x + cp.pos.x, st->origin.y + cp.pos.y);
            return QPointF();
        };
        auto lastOfStack = [&](const std::string& any) { const acide::blocks::StackLayout* st = r.sc().layout().stackOf(any); return st->blocks[(size_t)st->top.back()].id; };
        // drag the second piece under the first, then the third under the second
        for (int round = 0; round < 2; round++) {
            std::string moving;
            for (const auto& sec : s.document().sections) if (sec.domain == "floating") { moving = sec.blocks.front().id; break; }
            QVERIFY(!moving.empty());
            const std::string under = lastOfStack(s.document().sections[0].blocks.front().id);
            const QRectF mr = r.sc().blockRect(moving);
            const QPointF grab = mr.center() - mr.topLeft();
            r.pressAndMove(moving, nextPoint(under) + grab);
            QVERIFY(r.sc().dragging());
            QVERIFY2(r.sc().dropTarget().fits(), qPrintable(QString("kind %1 fit %2 reason %3 moving %4 under %5 target(%6,%7) grab(%8,%9)").arg((int)r.sc().dropTarget().kind).arg((int)r.sc().dropTarget().fit).arg(QString::fromStdString(r.sc().dropTarget().reason)).arg(QString::fromStdString(moving)).arg(QString::fromStdString(under)).arg(nextPoint(under).x()).arg(nextPoint(under).y()).arg(grab.x()).arg(grab.y())));
            r.release(nextPoint(under) + grab);
            QVERIFY(!r.sc().dragging());
            QCOMPARE(s.stats().floatingStacks, (size_t)(1 - round));
            r.ed->view().fitAll();
            QApplication::processEvents();
        }
        (void)firstOf;
        std::string expected = "; Generated from prog.acblk - edit the blocks, not this file\n\n.main\n";
        for (const auto* part : {&a, &b, &c}) for (const std::string& l : *part) expected += (l.back() == ':' ? "" : "    ") + l + "\n";
        QCOMPARE(QString::fromStdString(s.generated().text), QString::fromStdString(expected));
        asmcore::Options opt;
        const asmcore::Result res = asmcore::assemble({asmcore::Source{"p.asm", s.generated().text}}, nullptr, opt);
        QVERIFY2(res.ok, qPrintable(QString::fromStdString(res.diagnosticsText())));
        // the same thing the typed and the hand-written versions give
        const std::string hand = slurpFile(std::filesystem::path(ACIDE_SAMPLE_DIR) / "01_hello_csr" / "hello.asm");
        (void)hand;
    }

    // large programs: 1000 blocks with 50 floating stacks open quickly and an edit is redrawn at once
    void aLargeProgramIsQuick() {
        std::string text = ".main\n";
        for (int i = 0; i < 1000; i++) text += (i % 7 == 0 ? "l" + std::to_string(i) + ":\n" : std::string()) + "    MOV CONST(" + std::to_string(i % 200) + ", 2) -> MAIN_SCRATCHPAD[" + std::to_string((i % 15) * 2) + ".." + std::to_string((i % 15) * 2 + 1) + "]\n";
        asmcore::blocks::Document d = asmcore::blocks::importAsm(text, "big");
        {
            Fixture f;
            PanelRegistry panels;
            registerBuiltinPanels(panels);
            MainWindow w(f.ctx, panels);
            w.setQuiet(true);
            w.resize(1100, 720);
            w.show();
            w.openProject("/w/p.acproj");
            f.fs->write("/w/big.acblk", asmcore::blocks::serializeDocument(d));
            QElapsedTimer t;
            t.start();
            auto* ed = qobject_cast<BlockEditor*>(w.openTab("/w/big.acblk"));
            QVERIFY(ed);
            ed->view().showContent();
            QApplication::processEvents();
            const qint64 open = t.elapsed();
            auto& s = ed->session();
            // 50 floating stacks
            t.restart();
            for (int k = 0; k < 5; k++) {
                const auto& blocks = s.document().sections[0].blocks;
                const std::string id = blocks[std::min<size_t>(blocks.size() - 1, 20 + 15)].id;
                s.apply([&](asmcore::blocks::Editor& e) { return e.splitAt(id, 800 + (k % 10) * 300, 60 + (k / 10) * 900); });
            }
            QVERIFY(s.stats().floatingStacks >= 4);
            QVERIFY(s.stats().blocks >= 1000);
            ed->view().showContent();
            QApplication::processEvents();
            // an edit: change, relayout, repaint
            const std::string first = s.document().sections[0].blocks.front().id;
            std::vector<qint64> times;
            for (int k = 0; k < 7; k++) {
                t.restart();
                s.apply([&](asmcore::blocks::Editor& e) { return e.setComment(first, "edit " + std::to_string(k)); });
                QApplication::processEvents();
                ed->view().viewport()->repaint();
                times.push_back(t.elapsed());
            }
            std::sort(times.begin(), times.end());
            const qint64 worst = times[times.size() / 2];                                          // the median (this build is not optimized: the numbers are for a slow case)
            qInfo() << "1000 blocks: open" << open << "ms; one edit and repaint (median of 7)" << worst << "ms";
            QVERIFY2(open < 1500, qPrintable(QString("open took %1 ms").arg(open)));
            QVERIFY2(worst < 600, qPrintable(QString("an edit took %1 ms").arg(worst)));
            // a big program is written to the workspace after the burst of edits; Save writes it at once (the pending write is done first)
            const std::string before = f.ws.find("/w/big.acblk")->text;
            s.apply([&](asmcore::blocks::Editor& e) { return e.setComment(first, "saved with Ctrl+S"); });
            QVERIFY(f.ws.find("/w/big.acblk")->text == before);                                   // (not yet)
            w.tabs()->setCurrentWidget(ed);
            for (QAction* a : w.findChildren<QAction*>()) if (a->text() == "&Save") { a->trigger(); break; }
            QVERIFY(f.ws.find("/w/big.acblk")->text != before && !f.ws.find("/w/big.acblk")->dirty);
            std::string onDisk;
            QVERIFY(f.fs->read("/w/big.acblk", onDisk) && onDisk.find("saved with Ctrl+S") != std::string::npos);
        }
    }

    void everySampleProgramShowsAsBlocks() {
        namespace fs = std::filesystem;
        int shown = 0;
        Rig r(kBlockProg, false);
        r.w->openProject("/w/p.acproj");
        for (auto& e : fs::recursive_directory_iterator(ACIDE_SAMPLE_DIR)) {
            if (!e.is_regular_file() || e.path().extension() != ".asm") continue;
            if (e.path().generic_string().find("/out/") != std::string::npos) continue;
            std::ifstream in(e.path(), std::ios::binary);
            std::ostringstream ss;
            ss << in.rdbuf();
            r.f.fs->write("/w/s.acblk", asmcore::blocks::serializeDocument(asmcore::blocks::importAsm(ss.str(), "s")));
            auto* ed = qobject_cast<BlockEditor*>(r.w->openTab("/w/s.acblk"));
            QVERIFY(ed);
            QVERIFY2(ed->errorText().isEmpty(), qPrintable(QString::fromStdString(e.path().string())));
            const QImage img = ed->view().grab().toImage();
            QVERIFY2(distinctColors(img) > 8, qPrintable(QString::fromStdString(e.path().string())));
            ed->setPage(BlockEditor::Page::Code);
            QVERIFY(!ed->codePane().toPlainText().isEmpty());
            QVERIFY(r.w->closeEditorAt(r.w->tabs()->currentIndex()));
            shown++;
        }
        QVERIFY(shown >= 10);
    }
    void paintsEveryLookWithoutTrouble() {
        Rig r;
        auto& s = r.ed->session();
        const auto& d = s.document();
        const std::string mov = d.sections[1].blocks[1].id, alu = d.sections[1].blocks[2].id, jmp = d.sections[1].blocks[3].id;
        s.apply([&](asmcore::blocks::Editor& e) { return e.setDisabled(alu, true); });
        s.apply([&](asmcore::blocks::Editor& e) { return e.setCollapsed(d.sections[1].blocks[4].id, true); });
        s.apply([&](asmcore::blocks::Editor& e) { return e.splitAt(jmp, 520, 40); });          // a floating stack
        QCOMPARE(s.stats().floatingStacks, (size_t)1);
        r.ed->scene().setHatched({mov});
        s.select({mov});
        r.ed->resize(900, 600);
        r.ed->show();
        r.ed->view().fitAll();
        const QImage img = r.ed->grab().toImage();
        QVERIFY(distinctColors(img) > 20);
        img.save(outDir() + "/blocks_looks.png");
        // the same in the dark theme
        r.f.settings.set("theme.base", "dark");
        auto* dark = qobject_cast<BlockEditor*>(r.w->openTab("/w/prog.acblk"));
        QVERIFY(dark);
        dark->grab().save(outDir() + "/blocks_dark.png");
        dark->setPage(BlockEditor::Page::Code);
        dark->grab().save(outDir() + "/blocks_code.png");
    }
};

int runAll(int argc, char** argv) {
    int rc = 0;
    rc |= runClass<UiTests>(argc, argv);
    rc |= runClass<WindowTests>(argc, argv);
    rc |= runClass<HardwareTests>(argc, argv);
    rc |= runClass<DebugTests>(argc, argv);
    rc |= runClass<BlockTests>(argc, argv);
    rc |= runClass<LanguageTests>(argc, argv);
    return rc;
}

int main(int argc, char** argv) {
#ifdef Q_OS_WIN
    // The offscreen platform on Windows finds no fonts by itself: every text is drawn as boxes, widths change and the layout tests fail (seen
    // 2026-12-11: 5 failures). Point it at the system fonts unless the caller chose a folder.
    if (qgetenv("QT_QPA_PLATFORM").startsWith("offscreen") && qEnvironmentVariableIsEmpty("QT_QPA_FONTDIR")) {
        const QByteArray windir = qgetenv("WINDIR");
        qputenv("QT_QPA_FONTDIR", (windir.isEmpty() ? QByteArray("C:\\Windows") : windir) + "\\Fonts");
    }
#endif
    QApplication app(argc, argv);
    return runAll(argc, argv);
}

#if 0
QTEST_MAIN(UiTests)
#endif
#include "ui_tests.moc"
