#pragma once
// The Welcome page (IDE_PLAN A5): a tab with New Project, Open Project, the recent projects, the sample projects (each with its description)
// and links to the documents. Shown at start when no project is open, unless the user unticked "Show at startup" (setting welcome.show).
#include <functional>

#include <QString>

class QWidget;

namespace acide {

struct AppContext;

struct WelcomeActions {
    std::function<void()> newProject;                          // the New Project wizard
    std::function<void()> openProject;                         // the Open Project dialog
    std::function<void(const QString& acproj)> openRecent;     // open this project
    std::function<void(const QString& sampleId)> fromSample;   // the wizard with this sample preselected
    std::function<void(const QString& path)> openDocument;     // a document of docsDir()
};

QWidget* makeWelcomePage(AppContext& ctx, const WelcomeActions& actions, QWidget* parent = nullptr);

}  // namespace acide
