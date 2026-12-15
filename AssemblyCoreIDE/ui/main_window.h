#pragma once
// The application window: layout, menus, tabs, file/project commands and the build loop. Features live in panels and the editor; this
// class only connects them.
#include <map>
#include <memory>

#include <QAction>
#include <QComboBox>
#include <QLabel>
#include <QToolBar>
#include <QMessageBox>
#include <QMainWindow>
#include <QTabWidget>
#include <QTimer>

#include "drafts.h"
#include <functional>
#include <vector>

#include "app_context.h"
#include "edge_plan.h"
#include "edge_scan.h"
#include "code_editor.h"
#include "find_bar.h"
#include "hw_report.h"
#include "panel_registry.h"

class QPushButton;
class QFrame;
class QDialog;
namespace acide {

class HardwareDesigner;
class BlockEditor;
class DocumentTab;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(AppContext& ctx, PanelRegistry& panels, QWidget* parent = nullptr);
    ~MainWindow() override;

    bool openProject(const QString& file);
    bool newProject(const QString& file);
    // File > New Project... (A5): the wizard; `preselect` = a template or sample id to select. True when a project was made and opened.
    bool showNewProjectWizard(const QString& preselect = QString());
    // Tools > Settings... (A7): the settings dialog, opened on `page` ("general", "editor", "debug", "project"; "" = general).
    void showSettings(const QString& page = QString());
    // The Welcome page tab (A5): shown (or brought to the front) on request, at start without a project (setting welcome.show), and after
    // closing a project.
    void showWelcomePage();
    QWidget* welcomePage() const;
    // Tools > Upgrade from Spec v24 (A9): the project converted into `dir` (another folder); "" asks for the folder. Quiet (tests): no dialogs,
    // the result is logged and `openAfter` decides whether the upgraded copy is opened.
    bool upgradeFromV24(const QString& dir = QString(), bool openAfter = false);
    CodeEditor* openFile(const std::string& path);
    CodeEditor* currentEditor() const;
    HardwareDesigner* openHardware(const std::string& achwPath);       // the Hardware Designer tab of a description (created if needed)
    // ---- Edge auto-detection P4 (docs/EDGE_SENSORS.md 10.19): an adapter plugged in -> offer (bar above the editors) -> scan its bus ->
    // the plan in a dialog -> add to the hardware description
    void offerEdge(const adapters::AdapterInfo& a);                      // what the adapter list's `arrived` calls
    void startEdgeScan(const adapters::AdapterInfo& a);                  // [Scan and add devices]
    bool applyEdgePlanNow(const EdgePlan& plan, QString* error = nullptr);   // the dialog's [Add]: change, save and regenerate
    QFrame* edgeBar() const { return edgeBar_; }
    const EdgePlan* edgePlan() const { return edgePlan_.get(); }        // the plan of the last scan (null before one)
    QDialog* edgeDialog() const { return edgeDialog_; }
    // ---- Edge auto-detection P5 (docs/EDGE_HW_VERIFICATION.md): Help > Adapter Diagnostics
    HwReport adapterReport() const;                                      // the facts now: adapters, settings, the project's connections, the last scans
    QString adapterReportText() const;                                   // formatHwReport of adapterReport() (English)
    QDialog* showAdapterDiagnostics();                                   // the window (brought to the front when it is open)
    const std::vector<HwReport::Scan>& busScans() const { return busScans_; }   // the last bus scans (at most 5, oldest first)
    std::vector<asmcore::HwSensor> sensorLibraryDefinitions() const;    // the sensor definitions of lib/sensors (ACIDE_HOME first, then up from the program)
    HardwareDesigner* currentDesigner() const;
    bool detachBlocks();                                                // the block program of the current tab becomes plain text again (see the .cpp)
    BlockEditor* openAsBlocks();                                        // the current assembler file shown as blocks (creates NAME.acblk beside it)
    bool newBlocks(const QString& file);
    BlockEditor* openBlocks(const std::string& acblkPath);             // the block editor tab of a .acblk file
    QWidget* openTab(const std::string& path);
    // The simulator page (parameters, execution, the ISA Top diagram): one per window, shown if it is open. A .simparams file opened anywhere brings its values into it.
    // The readiness level of the newest build (L0 / L1 / L2), explained: what it allows, what must not be claimed, what is missing for the next
    // level. A window that stays open beside the work (not modal); it follows the builds.
    QWidget* showReadiness();
    static QString readinessLevelName(int level);     // "L0 structural" ..., translated
    QString readinessChipText() const;                // for tests: what the status bar says
    QWidget* openSimulator();                         // any non-text tab kind registered in TabRegistry (by extension)
    bool newHardware(const QString& achwPath);                         // File -> Hardware -> New: create, attach to the project, open
    bool adoptHardware(const QString& incPath, const QString& envPath, const QString& achwPath);
    bool closeProject();                  // closes the editors and stops debugging (the workspace keeps its project)
    void endProject();                    // File -> Close Project: save the session, close everything, leave no project open
    // Everything that must be saved before the window is replaced by another one (a language change): the session, the project, the layout.
    // False if the user cancelled.
    bool prepareForRebuild();
    void saveWindowState();
    void refreshLanguageMenu();                           // tick the item of the language setting
    void buildNow(bool writeOutputs);

    // for tests
    QTabWidget* tabs() const { return tabs_; }
    bool closeEditorAt(int index) { return closeEditor(index); }      // closes a tab (asks about unsaved changes)
    QDockWidget* dock(const QString& id) const { return docks_.value(id); }
    QString buildStatusText() const { return buildLabel_->text(); }
    bool checkedAction(const QString& group, const QString& text) const;
    bool checkedLanguage(const QString& code) const;       // is that item of the language menu ticked
    QAction* debugAction(const QString& name) const;      // "start" "pause" "stop" "restart" "into" "over" "out" "tocursor" "breakpoint"
    QString debugStatusText() const { return debugLabel_ ? debugLabel_->text() : QString(); }
    void startDebugging(bool thenRun) { startDebug(thenRun); }
    void flushBuildTimer();
    void setQuiet(bool q) { quiet_ = q; }                  // no modal dialogs (tests): warnings are logged and remembered
    void setQuietLiveAnswer(bool useVirtual) { quietLive_ = useVirtual; }     // what the live connection dialog answers when quiet (default: stop)
    const QStringList& warnings() const { return warnings_; }
    // Crash recovery: which drafts to restore when a project is opened (one answer per draft; the others are discarded). Default: a dialog.
    void setDraftChooser(std::function<std::vector<bool>(const std::vector<Draft>&)> f) { draftChooser_ = std::move(f); }
    void saveDraftsNow();                                  // what the draft timer does

protected:
    void closeEvent(QCloseEvent* e) override;
    bool event(QEvent* e) override;

private:
    void createActions();
    void createPanels(PanelRegistry& panels);
    void syncBuildMenu();
    void createLanguageMenu(QMenu* view);
    void warn(const QString& title, const QString& text);
    QMessageBox::StandardButton ask(const QString& title, const QString& text, QMessageBox::StandardButtons buttons, QMessageBox::StandardButton quietAnswer);
    // A live connection failed (docs/EDGE_SENSORS.md 10.6.1): use the virtual I2C module for its devices (true) or stop the simulation.
    bool askLiveFallback(LiveRelay& relay, const std::string& connection, const std::string& why, bool midRun);
    void scheduleBuild();
    void onSnapshot(SnapshotPtr s);
    bool closeEditor(int index);
    bool maybeSaveAll();
    void updateTitle();
    void updateRecentMenu();
    void restoreSession();
    void saveSession();
    void checkExternalChanges();
    void findInProject();
    // ---- debugging
    void createDebugActions();
    void startDebug(bool thenRun);
    void restartDebug();
    void updateDebugActions();
    void onStopped(const SimUpdate& u, const DebugLocation& where);
    AutoFixOutcome runAutoFixAt(bool apply, const std::string& file, int line, const std::string& code);      // one problem (the editor's right-button menu)
    AutoFixOutcome runAutoFix(bool apply);                   // Debug > Auto Debug: repair what has one sure repair (apply), or only say what it would repair
    void editEnvironmentFile();

    AppContext& ctx_;
    QTabWidget* tabs_;
    FindBar* find_;
    QTimer buildTimer_;
    QTimer draftTimer_;                                    // writes the drafts of unsaved files (recovery.draftSeconds, 0 = off)
    std::function<std::vector<bool>(const std::vector<Draft>&)> draftChooser_;
    void offerDrafts();
    void openHelpDocument(const QString& name);          // a file of the docs folder ("" = the folder) with the system's viewer
    QLabel *buildLabel_, *caretLabel_;
    QMap<QString, QDockWidget*> docks_;
    QMenu* recentMenu_ = nullptr;
    QAction* closeProjectAct_ = nullptr;
    std::map<std::string, CodeEditor*> editors_;
    std::map<std::string, QWidget*> docTabs_;                // the tabs made by TabRegistry, by path
    bool closeDocTab(int index);
    void refreshGeneratedMarks();
    void flushTabs();
    QAction* openHardwareAct_ = nullptr;
    QAction* blockFromAsmAct_ = nullptr;
    QAction* detachBlocksAct_ = nullptr;
    QAction *actStart_ = nullptr, *actPause_ = nullptr, *actStop_ = nullptr, *actRestart_ = nullptr, *actInto_ = nullptr, *actOver_ = nullptr,
            *actOut_ = nullptr, *actToCursor_ = nullptr, *actToggleBp_ = nullptr;
    QLabel* debugLabel_ = nullptr;
    QComboBox* speedBox_ = nullptr;                          // the simulator's speed in the debug tool bar (the parameter sim.speed)
    void setSimSpeed(int64_t cyclesPerSecond);               // 0 = full speed; refused (with a message) outside 0 .. 1e9
    void stepSimSpeed(int direction);                        // +1 faster, -1 slower: the next preset
    void syncSpeedBox();
    QPushButton* readinessChip_ = nullptr;                   // "L0" in the status bar: a click explains the level (showReadiness)
    QWidget* readinessWindow_ = nullptr;
    void refreshReadiness(const SnapshotPtr& s);
    void showEdgeBar(const QString& text, const QString& go, const QString& no);
    void edgeScanned(const adapters::AdapterInfo& a, const std::string& error, const std::vector<ScanHit>& hits);
    void showEdgePlan();
    void offerPendingEdge();                                    // after a debug session: the adapters plugged in during it
    QFrame* edgeBar_ = nullptr;
    QLabel* edgeText_ = nullptr;
    QPushButton *edgeGo_ = nullptr, *edgeNo_ = nullptr;
    std::unique_ptr<EdgeScan> edgeScan_;
    adapters::AdapterInfo edgeAdapter_;
    std::vector<adapters::AdapterInfo> edgePending_;           // plugged in while debugging (offered when it ends, user decision 4a)
    std::unique_ptr<EdgePlan> edgePlan_;
    QDialog* edgeDialog_ = nullptr;
    int edgeKhz_ = 0;                                          // the I2C clock of the running Edge scan
    std::vector<HwReport::Scan> busScans_;                     // AppContext::busScanned, the last 5
    QPushButton* adaptersChip_ = nullptr;                    // "USB-I2C: 2" in the status bar: the adapters plugged in; a click lists them again
    void refreshAdaptersChip();
    QPushButton* paramsChip_ = nullptr;                      // "Parameters: 3 changed" in the status bar: a click opens the simulator page
    QAction* quickParamsAct_ = nullptr;
    bool pendingStart_ = false;                            // a build is awaited before the debug session starts
    bool runAfterLoad_ = false;
    uint64_t explicitBuild_ = 0;
    bool askedExternal_ = false;
    bool quiet_ = false;
    bool quietLive_ = false;
    std::shared_ptr<bool> hooksAlive_ = std::make_shared<bool>(true);   // the AppContext / Debugger hooks this window set call into it while true
    QStringList warnings_;
    ConnectionBag conns_;
    int decoderA_ = 0, decoderB_ = 0;                     // the decoder's problems last said (so a new start says it again only when they change)
};

}  // namespace acide
