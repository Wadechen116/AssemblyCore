#pragma once
// Help > Adapter Diagnostics (Edge auto-detection P5, docs/EDGE_HW_VERIFICATION.md): the adapter report (services/hw_report.h) in a window,
// to read, copy or save as a .txt file for a verification record or a problem report. The window only shows text; the main window gathers
// the facts (MainWindow::adapterReport).
#include <functional>

#include <QString>

class QDialog;
class QWidget;

namespace acide {

// A non-modal window (objectName "hwDiagnostics"): a read-only text "hwDiagnosticsText" with `report()`, and [Refresh] "hwDiagRefresh"
// (calls `relist`, then shows `report()` again), [Copy] "hwDiagCopy" (to the clipboard), [Save...] "hwDiagSave" (a .txt file), [Close].
QDialog* makeHwDiagnostics(std::function<QString()> report, std::function<void()> relist, QWidget* parent);

// Tests: where [Save...] writes instead of asking with a file dialog (empty function = ask; the function returning "" = cancelled).
void setHwDiagnosticsSaveChooserForTests(std::function<QString()> chooser);

}  // namespace acide
