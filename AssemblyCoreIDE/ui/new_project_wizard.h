#pragma once
// File > New Project... (IDE_PLAN A5): a three-page wizard. Page 1 chooses where to start (a template or a sample project), page 2 the name and
// the location, page 3 shows what will be written. Finishing creates the project (services/new_project.h); the caller opens it.
#include <QString>
#include <QCoreApplication>
#include <QWizard>

namespace acide {

struct AppContext;

class NewProjectWizard : public QWizard {
    Q_DECLARE_TR_FUNCTIONS(NewProjectWizard)
public:
    // preselect: a starter id to select on page 1 ("" = the first template), e.g. a sample chosen on the Welcome page.
    NewProjectWizard(AppContext& ctx, QWidget* parent = nullptr, const QString& preselect = QString());
    ~NewProjectWizard() override;
    // After the wizard was accepted: the .acproj that was created ("" if nothing was).
    QString createdProject() const;
    // For tests and the Welcome page: choose the starter and fill the fields without clicking (false: unknown id).
    bool select(const QString& starterId);
    void setNameAndLocation(const QString& name, const QString& location);
protected:
    bool validateCurrentPage() override;
private:
    struct Impl;
    Impl* d_;
};

}  // namespace acide
