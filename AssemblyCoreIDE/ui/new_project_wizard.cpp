// File > New Project... (IDE_PLAN A5): the wizard around services/new_project.h. The pages are plain QWizardPages filled here (no moc in this
// class); the decisions -- is the name valid, may the folder be used, which files are copied -- all belong to the service, so the wizard only
// shows its answers. Errors are shown on the page, never in a message box, so the tests can drive the wizard without dialogs.
#include "new_project_wizard.h"

#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>
#include <QWizardPage>

#include "app_context.h"
#include "fs.h"
#include "new_project.h"
#include "resource_dirs.h"
#include "text_util.h"

namespace acide {

namespace {

enum Role { kStarterId = Qt::UserRole };

// The service describes its templates in English; the UI shows them in the user's language. An id missing here keeps the service's text.
struct TemplateText { const char* id; const char* title; const char* description; };
const TemplateText kTemplateTexts[] = {
    { "minimal", QT_TRANSLATE_NOOP("NewProjectWizard", "Minimal program"),
      QT_TRANSLATE_NOOP("NewProjectWizard", "Main only: a few CSR writes, an ALU loop and a halt. The smallest project that builds.") },
    { "peri_main", QT_TRANSLATE_NOOP("NewProjectWizard", "Peri reads, Main uses"),
      QT_TRANSLATE_NOOP("NewProjectWizard", "Peri reads a sensor and publishes the value; Main picks it up and acts on it.") },
    { "events", QT_TRANSLATE_NOOP("NewProjectWizard", "Events and handlers"),
      QT_TRANSLATE_NOOP("NewProjectWizard", "A .vector table, a safe branch, an event handler and BR.ERET back to the program.") },
};

QString starterTitle(const ProjectStarter& s) {
    if (!s.sample)
        for (const TemplateText& t : kTemplateTexts) if (s.id == t.id) return NewProjectWizard::tr(t.title);
    return fromStd(s.title);
}
QString starterDescription(const ProjectStarter& s) {
    if (!s.sample)
        for (const TemplateText& t : kTemplateTexts) if (s.id == t.id) return NewProjectWizard::tr(t.description);
    return fromStd(s.description);
}

// A folder path typed or picked on Windows may hold '\'; inside the IDE paths use '/'.
std::string cleanPath(const QString& p) { return toStd(QDir::fromNativeSeparators(p.trimmed())); }

}  // namespace

struct NewProjectWizard::Impl {
    explicit Impl(AppContext& c) : ctx(c) {}
    AppContext& ctx;
    std::vector<ProjectStarter> starters;          // templates first, then the samples; the list items keep the id
    int starterPageId = -1, namePageId = -1, summaryPageId = -1;
    QTreeWidget* list = nullptr;
    QLabel* description = nullptr;
    QLineEdit* name = nullptr;
    QLineEdit* location = nullptr;
    QLabel* locationHint = nullptr;
    QLabel* preview = nullptr;
    QLabel* planError = nullptr;
    QLabel* summaryHead = nullptr;
    QPlainTextEdit* summaryFiles = nullptr;
    QLabel* createError = nullptr;
    bool nameEdited = false;                       // once the user typed a name, choosing another starter no longer replaces it
    NewProjectPlan plan;                           // from page 2, written on Finish
    bool planned = false;
    QString created;

    const ProjectStarter* current() const {
        QTreeWidgetItem* it = list ? list->currentItem() : nullptr;
        if (!it) return nullptr;
        const QString id = it->data(0, kStarterId).toString();
        if (id.isEmpty()) return nullptr;
        for (const ProjectStarter& s : starters) if (fromStd(s.id) == id) return &s;
        return nullptr;
    }
    void updatePreview() {
        if (!name || !location) return;              // still being built
        const QString n = name->text().trimmed(), l = location->text().trimmed();
        locationHint->setVisible(l.isEmpty());
        preview->setText(n.isEmpty() || l.isEmpty() ? QString() : NewProjectWizard::tr("The project folder will be: %1").arg(fromStd(joinPath(cleanPath(l), toStd(n)))));
        planError->clear();
        planError->setVisible(false);
    }
};

NewProjectWizard::NewProjectWizard(AppContext& ctx, QWidget* parent, const QString& preselect) : QWizard(parent), d_(new Impl(ctx)) {
    setObjectName("newProjectWizard");
    setWindowTitle(tr("New Project"));
    setWizardStyle(QWizard::ClassicStyle);         // the macOS style looks different from the other systems; this one is the same everywhere
    setButtonText(QWizard::FinishButton, tr("Create"));
    IFileSystem& fs = *ctx.workspace.fileSystem();

    // ---- page 1: where to start ----
    auto* p1 = new QWizardPage;
    p1->setObjectName("starterPage");
    p1->setTitle(tr("Start from"));
    p1->setSubTitle(tr("Choose a template or a copy of one of the sample projects."));
    d_->list = new QTreeWidget(p1);
    d_->list->setObjectName("starterList");
    d_->list->setHeaderHidden(true);
    d_->list->setRootIsDecorated(false);
    d_->description = new QLabel(p1);
    d_->description->setObjectName("starterDescription");
    d_->description->setWordWrap(true);
    d_->description->setTextInteractionFlags(Qt::TextSelectableByMouse);
    d_->description->setMinimumHeight(d_->description->fontMetrics().height() * 3);
    d_->description->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    auto* l1 = new QVBoxLayout(p1);
    l1->addWidget(d_->list, 1);
    l1->addWidget(d_->description);

    auto addGroup = [this](const QString& title) {
        auto* g = new QTreeWidgetItem(d_->list, QStringList(title));
        g->setFlags(Qt::ItemIsEnabled);            // a heading: not selectable, so the selection is always a starter
        QFont f = g->font(0);
        f.setBold(true);
        g->setFont(0, f);
        g->setExpanded(true);
        return g;
    };
    auto addStarter = [this](QTreeWidgetItem* g, const ProjectStarter& s) {
        auto* it = new QTreeWidgetItem(g, QStringList(starterTitle(s)));
        it->setData(0, kStarterId, fromStd(s.id));
        it->setToolTip(0, starterDescription(s));
        d_->starters.push_back(s);
    };
    QTreeWidgetItem* templates = addGroup(tr("Templates"));
    for (const ProjectStarter& s : projectTemplates()) addStarter(templates, s);
    QTreeWidgetItem* samples = addGroup(tr("Sample projects"));
    // The tests (and a user who keeps the samples elsewhere) name the folder in the settings; otherwise it is the one beside the IDE.
    std::string sampleRoot = ctx.settings.get("paths.samples");
    if (sampleRoot.empty()) sampleRoot = toStd(QDir::fromNativeSeparators(sampleDir()));
    std::vector<ProjectStarter> found;
    if (!sampleRoot.empty()) found = listSamples(fs, sampleRoot);
    for (const ProjectStarter& s : found) addStarter(samples, s);
    if (found.empty()) {
        auto* none = new QTreeWidgetItem(samples, QStringList(tr("The sample projects were not found next to the IDE.")));
        none->setFlags(Qt::NoItemFlags);           // shown, but neither selectable nor enabled
    }
    templates->setExpanded(true);
    samples->setExpanded(true);
    d_->list->setItemsExpandable(false);
    connect(d_->list, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem*, QTreeWidgetItem*) {
        const ProjectStarter* s = d_->current();
        d_->description->setText(s ? starterDescription(*s) : QString());
        if (s && !d_->nameEdited && d_->name) d_->name->setText(fromStd(s->id));
    });
    connect(d_->list, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* it, int) {
        if (it && !it->data(0, kStarterId).toString().isEmpty() && currentId() == d_->starterPageId) next();
    });
    d_->starterPageId = addPage(p1);

    // ---- page 2: name and location ----
    auto* p2 = new QWizardPage;
    p2->setObjectName("namePage");
    p2->setTitle(tr("Name and location"));
    p2->setSubTitle(tr("The project gets a new folder with this name inside the location."));
    d_->name = new QLineEdit(p2);
    d_->name->setObjectName("projectName");
    d_->location = new QLineEdit(p2);
    d_->location->setObjectName("projectLocation");
    auto* browse = new QPushButton(tr("Browse..."), p2);
    browse->setObjectName("browseLocation");
    d_->locationHint = new QLabel(tr("Choose a folder for the project"), p2);
    d_->locationHint->setObjectName("locationHint");
    d_->preview = new QLabel(p2);
    d_->preview->setObjectName("projectFolderPreview");
    d_->preview->setWordWrap(true);
    d_->preview->setTextInteractionFlags(Qt::TextSelectableByMouse);
    d_->planError = new QLabel(p2);
    d_->planError->setObjectName("planError");
    d_->planError->setWordWrap(true);
    d_->planError->setStyleSheet("color: #c62828;");
    d_->planError->setVisible(false);
    auto* l2 = new QVBoxLayout(p2);
    l2->addWidget(new QLabel(tr("Project name:"), p2));
    l2->addWidget(d_->name);
    l2->addWidget(new QLabel(tr("Location:"), p2));
    auto* row = new QHBoxLayout;
    row->addWidget(d_->location, 1);
    row->addWidget(browse);
    l2->addLayout(row);
    l2->addWidget(d_->locationHint);
    l2->addSpacing(8);
    l2->addWidget(d_->preview);
    l2->addWidget(d_->planError);
    l2->addStretch(1);
    // The default location is beside the most recent project: where the user keeps projects. With none, the field stays empty on purpose --
    // a guessed home or system folder is how projects end up somewhere nobody looks for them.
    const std::vector<std::string> recent = ctx.settings.getList("recent.projects");
    if (!recent.empty()) {
        std::string above = dirName(dirName(toStd(QDir::fromNativeSeparators(fromStd(recent.front())))));
        if (above.size() == 2 && above[1] == ':') above += '/';        // a project right under a drive root: the drive itself
        d_->location->setText(fromStd(above));
    }
    connect(d_->name, &QLineEdit::textEdited, this, [this](const QString&) { d_->nameEdited = true; });
    connect(d_->name, &QLineEdit::textChanged, this, [this](const QString&) { d_->updatePreview(); });
    connect(d_->location, &QLineEdit::textChanged, this, [this](const QString&) { d_->updatePreview(); });
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString dir = QFileDialog::getExistingDirectory(this, tr("Project Location"), d_->location->text());
        if (!dir.isEmpty()) d_->location->setText(QDir::fromNativeSeparators(dir));
    });
    d_->namePageId = addPage(p2);

    // ---- page 3: summary ----
    auto* p3 = new QWizardPage;
    p3->setObjectName("summaryPage");
    p3->setTitle(tr("Summary"));
    p3->setSubTitle(tr("Create writes these files. Nothing is written before that."));
    d_->summaryHead = new QLabel(p3);
    d_->summaryHead->setObjectName("summaryHead");
    d_->summaryHead->setWordWrap(true);
    d_->summaryHead->setTextInteractionFlags(Qt::TextSelectableByMouse);
    d_->summaryFiles = new QPlainTextEdit(p3);
    d_->summaryFiles->setObjectName("summaryFiles");
    d_->summaryFiles->setReadOnly(true);
    d_->summaryFiles->setLineWrapMode(QPlainTextEdit::NoWrap);
    d_->createError = new QLabel(p3);
    d_->createError->setObjectName("createError");
    d_->createError->setWordWrap(true);
    d_->createError->setStyleSheet("color: #c62828;");
    d_->createError->setVisible(false);
    auto* l3 = new QVBoxLayout(p3);
    l3->addWidget(d_->summaryHead);
    l3->addWidget(d_->summaryFiles, 1);
    l3->addWidget(d_->createError);
    d_->summaryPageId = addPage(p3);

    if (preselect.isEmpty() || !select(preselect)) {
        for (QTreeWidgetItemIterator it(d_->list); *it; ++it)
            if (!(*it)->data(0, kStarterId).toString().isEmpty()) { d_->list->setCurrentItem(*it); break; }
    }
    d_->updatePreview();
    resize(640, 480);
}

NewProjectWizard::~NewProjectWizard() { delete d_; }

QString NewProjectWizard::createdProject() const { return d_->created; }

bool NewProjectWizard::select(const QString& starterId) {
    for (QTreeWidgetItemIterator it(d_->list); *it; ++it) {
        if ((*it)->data(0, kStarterId).toString() == starterId && !starterId.isEmpty()) {
            d_->list->setCurrentItem(*it);
            return true;
        }
    }
    return false;
}

void NewProjectWizard::setNameAndLocation(const QString& name, const QString& location) {
    d_->nameEdited = true;
    d_->name->setText(name);
    d_->location->setText(location);
}

bool NewProjectWizard::validateCurrentPage() {
    IFileSystem& fs = *d_->ctx.workspace.fileSystem();
    const int id = currentId();
    if (id == d_->starterPageId) {
        if (d_->current()) return true;
        d_->description->setText(tr("Choose a template or a sample project in the list first."));   // a group heading is not something to start from
        return false;
    }
    if (id == d_->namePageId) {
        const ProjectStarter* s = d_->current();
        if (!s) return false;
        NewProjectPlan plan;
        std::string error;
        if (!planNewProject(fs, *s, cleanPath(d_->location->text()), toStd(d_->name->text().trimmed()), plan, error)) {
            d_->planned = false;
            d_->planError->setText(fromStd(error));
            d_->planError->setVisible(true);
            return false;
        }
        d_->plan = plan;
        d_->planned = true;
        // The summary is filled here, not when the page shows, so it always matches the plan Finish will write.
        d_->summaryHead->setText(tr("Folder: %1\nProject file: %2\nFiles (%3):").arg(fromStd(plan.folder), fromStd(joinPath(plan.folder, plan.acproj))).arg((int)plan.files.size()));
        QStringList lines;
        for (const std::string& f : plan.files) lines << fromStd(f);
        d_->summaryFiles->setPlainText(lines.join('\n'));
        d_->createError->clear();
        d_->createError->setVisible(false);
        return true;
    }
    if (id == d_->summaryPageId) {
        // QWizard asks this page again on Finish (done) and on next(); the project is written once.
        if (!d_->created.isEmpty()) return true;
        const ProjectStarter* s = d_->current();
        if (!s || !d_->planned) return false;
        std::string error;
        if (!createNewProject(fs, *s, d_->plan, error)) {
            d_->createError->setText(fromStd(error));
            d_->createError->setVisible(true);
            return false;
        }
        d_->created = fromStd(joinPath(d_->plan.folder, d_->plan.acproj));     // the plan may name the file or its full path
        return true;
    }
    return QWizard::validateCurrentPage();
}

}  // namespace acide
