#pragma once
// Tools > Settings (IDE_PLAN A7, v31 U8): every user setting of services/settings_catalog.h on three pages (General, Editor and blocks,
// Simulation and debugging) plus the options of the open project (Current project, written to the .acproj). Each option has its meaning
// under it and its default; risky values are explained in red and confirmed on OK / Apply. Cancel changes nothing.
#include <functional>

#include <QCoreApplication>
#include <QDialog>
#include <QString>

namespace acide {

struct AppContext;

class SettingsDialog : public QDialog {
    Q_DECLARE_TR_FUNCTIONS(SettingsDialog)
public:
    // `page`: "general", "editor", "debug" or "project" to open on ("" = general).
    SettingsDialog(AppContext& ctx, QWidget* parent = nullptr, const QString& page = QString());
    ~SettingsDialog() override;

    // Writes every changed value (settings, and the project's options when one is open). False (nothing written) when a value is not
    // valid or a risky value was not confirmed; the reason is shown on the page.
    bool apply();
    // Puts the values of one page ("general" ...) back to their defaults in the dialog (written on apply()).
    void restoreDefaults(const QString& page);
    bool selectPage(const QString& page);
    // ui.language is never written by apply(): switching the language rebuilds the main window (AppShell::setLanguage, which does nothing
    // when the setting already holds the value). apply() records the language chosen here when it differs from the current setting; the
    // caller switches to it after the dialog has closed. "" = unchanged.
    QString requestedLanguage() const;
    QString currentPage() const;

    // Asks before a risky value is written; default: a Yes/No message box. Tests replace it (title, text) -> yes.
    void setConfirm(std::function<bool(const QString&, const QString&)> confirm);

protected:
    void accept() override;   // apply(), then close when it succeeded

private:
    struct Impl;
    Impl* d_;
};

}  // namespace acide
