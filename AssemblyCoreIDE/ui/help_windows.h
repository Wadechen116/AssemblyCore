#pragma once
// Help menu windows (IDE_PLAN A5): the instruction quick reference (generated from the assembler's language table, so it follows the ISA)
// and the keyboard shortcuts (generated from the actions of the window, so it follows the menus).
class QWidget;

namespace acide {

struct AppContext;

QWidget* makeInstructionReference(AppContext& ctx, QWidget* parent);   // a non-modal window (objectName "instructionReference")
QWidget* makeShortcutTable(QWidget* mainWindow, QWidget* parent);      // a non-modal window (objectName "shortcutTable")

}  // namespace acide
