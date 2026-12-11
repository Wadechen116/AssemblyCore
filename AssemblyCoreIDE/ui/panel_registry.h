#pragma once
// Panels are plug-ins: a PanelSpec says how to make one, and the main window docks whatever is registered. Adding a panel means
// adding one spec; MainWindow does not change. A panel wires itself to the AppContext signals it cares about.
#include <functional>
#include <vector>

#include <Qt>
#include <QPoint>
#include <QString>
#include <QStringList>

#include "app_context.h"

class QWidget;
class QMenu;
class QTreeWidget;
class QTreeWidgetItem;

namespace acide {

struct PanelSpec {
    QString id;                                       // stable key (settings, "View" menu)
    const char* title = "";                           // the source text (QT_TRANSLATE_NOOP("QObject", ...)): translated when the dock is created,
                                                      // so the registry can outlive a change of language
    Qt::DockWidgetArea area = Qt::BottomDockWidgetArea;
    bool visible = true;                              // shown on first start
    std::function<QWidget*(AppContext&)> create;
};

class PanelRegistry {
public:
    void add(const PanelSpec& s) { specs_.push_back(s); }
    const std::vector<PanelSpec>& specs() const { return specs_; }
private:
    std::vector<PanelSpec> specs_;
};

// The panels that ship with the IDE.
void registerBuiltinPanels(PanelRegistry& r);     // also registers the debugging panels
void registerDebugPanels(PanelRegistry& r);
QWidget* makeBuildSummaryPanel(AppContext& c);    // the Build summary (build_summary_panel.cpp)
QWidget* makeProjectPanel(AppContext& c);         // the Project panel (project_panel.cpp)

// The questions the Project panel asks (A4); tests replace them. The defaults are the Qt dialogs.
struct ProjectPanelDialogs {
    std::function<QStringList(QWidget*, const QString& title, const QString& dir, const QString& filter)> openFiles;     // several files; empty = cancelled
    std::function<QString(QWidget*, const QString& title, const QString& dir, const QString& filter)> saveFile;          // "" = cancelled
    std::function<QString(QWidget*, const QString& title, const QString& label, const QString& text)> askText;           // "" = cancelled
    std::function<bool(QWidget*, const QString& title, const QString& text)> confirm;
    std::function<void(QWidget*, const QString& title, const QString& text)> inform;
    std::function<void(QMenu*, const QPoint& globalPos)> showMenu;                                                       // the context menu (exec)
};
ProjectPanelDialogs& projectPanelDialogs();
// What dropping `moved` on `onto` (above it, or below it) does in the Project panel's tree -- the handler of its drop event, for tests.
// false: `tree` is not the Project panel's.
bool dropOnProjectTree(QTreeWidget* tree, QTreeWidgetItem* moved, QTreeWidgetItem* onto, bool below);       // state, memory, signals, CSRs, watch, call stack, breakpoints, events (debug_panels.cpp)

}  // namespace acide
