// The Project panel (IDE_PLAN A4): the project's files by group, and what can be done to them from the context menu -- new file, add existing
// files, remove from the project (the file stays), rename, move a source up / down (also by dragging: the sources are assembled in that order),
// set / change / clear the one-file groups, copy the path, open the folder. The project work itself is in services/project_edit.h.
#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QMenu>
#include <QMessageBox>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QUrl>
#include <QVBoxLayout>

#include "block_link.h"
#include "fs.h"
#include "panel_registry.h"
#include "project_edit.h"
#include "text_util.h"

namespace acide {

ProjectPanelDialogs& projectPanelDialogs() {
    static ProjectPanelDialogs d = [] {
        ProjectPanelDialogs x;
        x.openFiles = [](QWidget* w, const QString& title, const QString& dir, const QString& filter) { return QFileDialog::getOpenFileNames(w, title, dir, filter); };
        x.saveFile = [](QWidget* w, const QString& title, const QString& dir, const QString& filter) { return QFileDialog::getSaveFileName(w, title, dir, filter); };
        x.askText = [](QWidget* w, const QString& title, const QString& label, const QString& text) {
            bool ok = false;
            const QString t = QInputDialog::getText(w, title, label, QLineEdit::Normal, text, &ok);
            return ok ? t : QString();
        };
        x.confirm = [](QWidget* w, const QString& title, const QString& text) {
            return QMessageBox::question(w, title, text, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
        };
        x.inform = [](QWidget* w, const QString& title, const QString& text) { QMessageBox::information(w, title, text); };
        x.showMenu = [](QMenu* m, const QPoint& at) { m->exec(at); };
        return x;
    }();
    return d;
}

namespace {

enum Role { kPath = Qt::UserRole, kLabel, kKind, kGroup };
enum Kind { kRoot = 0, kGroupItem, kFile };

// Dragging a source onto another source moves it there (the assembly order); nothing else can be dragged or dropped.
class ProjectTree : public QTreeWidget {
public:
    std::function<void(QTreeWidgetItem* moved, QTreeWidgetItem* onto, bool below)> onDropSource;
protected:
    void dropEvent(QDropEvent* e) override {
        QTreeWidgetItem* moved = currentItem();
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        QTreeWidgetItem* onto = itemAt(e->position().toPoint());
#else
        QTreeWidgetItem* onto = itemAt(e->pos());
#endif
        const bool below = dropIndicatorPosition() == QAbstractItemView::BelowItem;
        e->setDropAction(Qt::IgnoreAction);                  // the project is changed and the tree filled again: no item moves by itself
        e->accept();
        if (moved && onto && moved != onto && onDropSource) onDropSource(moved, onto, below);
    }
};

class ProjectPanel : public QWidget {
    Q_DECLARE_TR_FUNCTIONS(ProjectPanel)
public:
    explicit ProjectPanel(AppContext& ctx) : ctx_(ctx) {
        setObjectName("projectPanel");
        auto* lay = new QVBoxLayout(this);
        lay->setContentsMargins(2, 2, 2, 2);
        tree_ = new ProjectTree;
        tree_->setHeaderHidden(true);
        tree_->setObjectName("projectTree");
        tree_->setContextMenuPolicy(Qt::CustomContextMenu);
        tree_->setDragEnabled(true);
        tree_->setAcceptDrops(true);
        tree_->setDropIndicatorShown(true);
        tree_->setDragDropMode(QAbstractItemView::InternalMove);
        lay->addWidget(tree_);
        connect(tree_, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem* it, int) {
            QString p = it->data(0, kPath).toString();
            if (!p.isEmpty()) { Location l; l.file = toStd(p); ctx_.goTo.fire(l); }
        });
        connect(tree_, &QTreeWidget::customContextMenuRequested, this, [this](const QPoint& at) {
            QTreeWidgetItem* it = tree_->itemAt(at);
            if (!it) return;
            QMenu* m = menuFor(it);
            projectPanelDialogs().showMenu(m, tree_->viewport()->mapToGlobal(at));
            m->deleteLater();
        });
        tree_->onDropSource = [this](QTreeWidgetItem* moved, QTreeWidgetItem* onto, bool below) {
            if (!isSource(moved) || !isSource(onto)) return;
            const int from = sourceIndex(moved), to0 = sourceIndex(onto);
            int to = below ? to0 + 1 : to0;
            if (from < to) to--;
            if (from >= 0 && to0 >= 0) moveSource(from, to);
        };
        conns_.add(ctx.workspace.projectChanged, [this] { fill(); });
        conns_.add(ctx.workspace.documentChanged, [this](const std::string&) { fillDirty(); });
        fill();
    }

private:
    static ProjectGroup groupOf(QTreeWidgetItem* it) { return (ProjectGroup)it->data(0, kGroup).toInt(); }
    static int kindOf(QTreeWidgetItem* it) { return it->data(0, kKind).toInt(); }
    static bool isSource(QTreeWidgetItem* it) { return it && kindOf(it) == kFile && groupOf(it) == ProjectGroup::Sources; }
    std::string pathOf(QTreeWidgetItem* it) const { return toStd(it->data(0, kPath).toString()); }

    int sourceIndex(QTreeWidgetItem* it) const {
        const Project& p = ctx_.workspace.project();
        for (size_t i = 0; i < p.sources.size(); i++) if (p.absolute(p.sources[i]) == pathOf(it)) return (int)i;
        return -1;
    }

    QString groupTitle(ProjectGroup g) const {
        switch (g) {
        case ProjectGroup::Sources: return tr("Sources");
        case ProjectGroup::Blocks: return tr("Blocks");
        case ProjectGroup::Scenarios: return tr("Scenarios");
        case ProjectGroup::Hardware: return tr("Hardware");
        case ProjectGroup::SimParams: return tr("Simulator parameters");
        case ProjectGroup::Profile: return tr("Profile");
        case ProjectGroup::Environment: return tr("Environment");
        }
        return QString();
    }

    QString filterOf(ProjectGroup g) const {
        QStringList pats;
        for (const std::string& e : projectGroupExtensions(g)) pats << "*" + fromStd(e);
        return tr("%1 (%2)").arg(groupTitle(g), pats.join(' ')) + ";;" + tr("All files (*)");
    }

    void fill() {
        tree_->clear();
        const Project& p = ctx_.workspace.project();
        if (!ctx_.workspace.hasProject()) return;
        auto* root = new QTreeWidgetItem(tree_, {fromStd(p.name)});
        root->setData(0, kKind, kRoot);
        root->setFlags(root->flags() & ~(Qt::ItemIsDragEnabled | Qt::ItemIsDropEnabled));
        root->setToolTip(0, tr("Right-click to add files to the project or to set its hardware description, parameters, profile and environment"));
        root->setExpanded(true);
        generated_ = generatedFiles(ctx_.workspace);
        for (ProjectGroup g : {ProjectGroup::Sources, ProjectGroup::Blocks, ProjectGroup::Scenarios, ProjectGroup::Hardware, ProjectGroup::SimParams,
                               ProjectGroup::Profile, ProjectGroup::Environment}) {
            const std::vector<std::string> v = projectGroupFiles(p, g);
            if (v.empty()) continue;
            auto* gi = new QTreeWidgetItem(root, {groupTitle(g)});
            gi->setData(0, kKind, kGroupItem);
            gi->setData(0, kGroup, (int)g);
            gi->setFlags(gi->flags() & ~(Qt::ItemIsDragEnabled | Qt::ItemIsDropEnabled));
            gi->setExpanded(true);
            for (const std::string& f : v) {
                const QString label = fromStd(f);
                auto* it = new QTreeWidgetItem(gi, {label});
                it->setData(0, kPath, fromStd(p.absolute(f)));
                it->setData(0, kLabel, label);
                it->setData(0, kKind, kFile);
                it->setData(0, kGroup, (int)g);
                Qt::ItemFlags fl = it->flags() & ~(Qt::ItemIsDragEnabled | Qt::ItemIsDropEnabled);
                if (g == ProjectGroup::Sources) fl |= Qt::ItemIsDragEnabled | Qt::ItemIsDropEnabled;
                it->setFlags(fl);
                if (g == ProjectGroup::Sources) it->setToolTip(0, tr("Sources are assembled in this order: drag one, or right-click > Move Up / Move Down"));
                auto gen = generated_.find(p.absolute(f));
                if (gen != generated_.end()) {                                                           // generated: not edited as text
                    QFont font = it->font(0);
                    font.setItalic(true);
                    it->setFont(0, font);
                    it->setToolTip(0, tr("Generated from %1 - edit the blocks, not this file").arg(QFileInfo(fromStd(gen->second)).fileName()));
                    it->setText(0, label + tr("  (generated)"));
                    it->setData(0, kLabel, label + tr("  (generated)"));
                }
            }
        }
        fillDirty();
    }

    void fillDirty() {
        // mark unsaved files with a bullet
        for (QTreeWidgetItemIterator it(tree_); *it; ++it) {
            QString path = (*it)->data(0, kPath).toString();
            if (path.isEmpty()) continue;
            Document* d = ctx_.workspace.find(toStd(path));
            QString rel = (*it)->data(0, kLabel).toString();
            (*it)->setText(0, d && d->dirty ? rel + QString::fromUtf8(" \xE2\x80\xA2") : rel);
        }
    }

    QAction* add(QMenu* m, const char* name, const QString& text, std::function<void()> fn, bool enabled = true, const QString& why = QString()) {
        QAction* a = m->addAction(text);
        a->setObjectName(name);
        a->setEnabled(enabled);
        if (!why.isEmpty()) a->setToolTip(why);
        connect(a, &QAction::triggered, this, [fn] { fn(); });
        return a;
    }

    QMenu* menuFor(QTreeWidgetItem* it) {
        auto* m = new QMenu(this);
        m->setObjectName("projectMenu");
        m->setToolTipsVisible(true);
        const int kind = kindOf(it);
        if (kind == kRoot) {
            add(m, "projNewSource", tr("New Source File..."), [this] { newFile(ProjectGroup::Sources); });
            add(m, "projAddSources", tr("Add Existing Source Files..."), [this] { addFiles(ProjectGroup::Sources); });
            add(m, "projNewScenario", tr("New Scenario..."), [this] { newFile(ProjectGroup::Scenarios); });
            add(m, "projAddScenarios", tr("Add Existing Scenarios..."), [this] { addFiles(ProjectGroup::Scenarios); });
            add(m, "projNewBlocks", tr("New Block Program..."), [this] { newFile(ProjectGroup::Blocks); });
            add(m, "projAddBlocks", tr("Add Existing Block Program..."), [this] { addFiles(ProjectGroup::Blocks); });
            m->addSeparator();
            add(m, "projSetHardware", tr("Set Hardware Description..."), [this] { addFiles(ProjectGroup::Hardware); });
            add(m, "projSetSimParams", tr("Set Simulator Parameters..."), [this] { addFiles(ProjectGroup::SimParams); });
            add(m, "projSetProfile", tr("Set Profile..."), [this] { addFiles(ProjectGroup::Profile); });
            add(m, "projSetEnvironment", tr("Set Environment..."), [this] { addFiles(ProjectGroup::Environment); });
            m->addSeparator();
            add(m, "projShowFolder", tr("Open Project Folder"), [this] { showFolder(ctx_.workspace.project().baseDir()); });
            return m;
        }
        const ProjectGroup g = groupOf(it);
        if (kind == kGroupItem) {
            if (isListGroup(g)) {
                add(m, "projNewFile", g == ProjectGroup::Blocks ? tr("New Block Program...") : g == ProjectGroup::Scenarios ? tr("New Scenario...") : tr("New Source File..."),
                    [this, g] { newFile(g); });
                add(m, "projAddFiles", g == ProjectGroup::Blocks ? tr("Add Existing Block Program...") : tr("Add Existing Files..."), [this, g] { addFiles(g); });
            } else {
                add(m, "projChange", tr("Change..."), [this, g] { addFiles(g); });
            }
            return m;
        }
        // a file
        const std::string path = pathOf(it);
        const bool gen = generated_.count(path) != 0;
        add(m, "projOpen", tr("Open"), [this, path] { Location l; l.file = path; ctx_.goTo.fire(l); });
        if (!isListGroup(g)) add(m, "projChange", tr("Change..."), [this, g] { addFiles(g); });
        m->addSeparator();
        const QString renameWhy = gen ? tr("Generated from a block program: rename the block program's output instead")
                                      : g == ProjectGroup::Blocks ? tr("The file a block program generates is named after it: rename it outside the IDE and add it again") : QString();
        add(m, "projRename", tr("Rename..."), [this, path] { rename(path); }, renameWhy.isEmpty(), renameWhy);
        add(m, "projRemove", g == ProjectGroup::Blocks ? tr("Remove from Project (Keep the Generated File as Text)") : tr("Remove from Project"),
            [this, g, path] { remove(g, path); }, !gen, gen ? tr("Generated from a block program: remove the block program instead") : QString());
        if (g == ProjectGroup::Sources) {
            const int i = sourceIndex(it), n = (int)ctx_.workspace.project().sources.size();
            m->addSeparator();
            add(m, "projMoveUp", tr("Move Up"), [this, i] { moveSource(i, i - 1); }, i > 0, tr("Sources are assembled in the order of the list"));
            add(m, "projMoveDown", tr("Move Down"), [this, i] { moveSource(i, i + 1); }, i >= 0 && i < n - 1, tr("Sources are assembled in the order of the list"));
        }
        m->addSeparator();
        add(m, "projCopyPath", tr("Copy Path"), [path] { QApplication::clipboard()->setText(QDir::toNativeSeparators(fromStd(path))); });
        add(m, "projShowFolder", tr("Open Containing Folder"), [this, path] { showFolder(dirName(path)); });
        return m;
    }

    bool commit(const QString& what) {
        std::string err;
        if (!ctx_.workspace.saveProject(err)) { projectPanelDialogs().inform(this, tr("Project"), tr("The project could not be saved: %1").arg(fromStd(err))); return false; }
        ctx_.workspace.projectEdited();
        if (!what.isEmpty()) ctx_.log.fire(what);
        return true;
    }

    void newFile(ProjectGroup g) {
        const Project& p = ctx_.workspace.project();
        QString f = projectPanelDialogs().saveFile(this, tr("New file in the project"), fromStd(p.baseDir()), filterOf(g));
        if (f.isEmpty()) return;
        const std::vector<std::string> exts = projectGroupExtensions(g);
        bool known = false;
        for (const std::string& e : exts) known |= f.endsWith(fromStd(e));
        if (!known) f += fromStd(exts.front());
        const std::string path = toStd(QDir::fromNativeSeparators(f));
        if (g == ProjectGroup::Blocks) { ctx_.newBlockProgram.fire(path); return; }        // the main window makes it and adds it (with its generated file)
        std::shared_ptr<IFileSystem> fs = ctx_.workspace.fileSystem();
        if (!fs->exists(path)) {
            ctx_.workspace.setText(path, "");
            std::string err;
            if (!ctx_.workspace.save(path, err)) { projectPanelDialogs().inform(this, tr("Project"), fromStd(err)); return; }
        }
        Project& pr = ctx_.workspace.project();
        if (addProjectFiles(pr, g, {path}) && !commit(tr("Added %1 to the project").arg(fromStd(relativeTo(pr.baseDir(), path))))) return;
        Location l;
        l.file = path;
        ctx_.goTo.fire(l);
    }

    void addFiles(ProjectGroup g) {
        Project& p = ctx_.workspace.project();
        const QString title = isListGroup(g) ? tr("Add files to the project: %1").arg(groupTitle(g)) : tr("Set the project's %1").arg(groupTitle(g).toLower());
        const QStringList picked = projectPanelDialogs().openFiles(this, title, fromStd(p.baseDir()), filterOf(g));
        if (picked.isEmpty()) return;
        std::vector<std::string> files;
        for (const QString& f : picked) files.push_back(toStd(QDir::fromNativeSeparators(f)));
        if (g == ProjectGroup::Blocks) { for (const std::string& f : files) ctx_.openBlockProgram.fire(f); return; }   // opened and attached by the main window
        if (!isListGroup(g)) files.resize(1);
        std::vector<std::string> skipped;
        const int n = addProjectFiles(p, g, files, &skipped);
        for (const std::string& s : skipped) ctx_.log.fire(tr("%1 is in the project already").arg(fromStd(relativeTo(p.baseDir(), s))));
        if (n) commit(tr("Project: %1 file(s) added to %2").arg(n).arg(groupTitle(g)));
    }

    void remove(ProjectGroup g, const std::string& path) {
        Project& p = ctx_.workspace.project();
        const QString name = fromStd(relativeTo(p.baseDir(), path));
        QString q = g == ProjectGroup::Blocks ? tr("Remove the block program %1 from the project? The file stays on disk, and the file it generated stays a source as plain text.").arg(name)
                                              : tr("Remove %1 from the project? The file stays on disk.").arg(name);
        const Document* d = ctx_.workspace.find(path);
        if (d && d->dirty) q += tr(" Its unsaved changes stay in the open tab.");
        if (!projectPanelDialogs().confirm(this, tr("Remove from project"), q)) return;
        if (g == ProjectGroup::Blocks) {
            std::string err;
            if (!detachBlocks(ctx_.workspace, path, err)) { projectPanelDialogs().inform(this, tr("Project"), fromStd(err)); return; }
            ctx_.log.fire(tr("Removed %1 from the project").arg(name));
            return;
        }
        if (removeProjectFile(p, g, path)) commit(tr("Removed %1 from the project").arg(name));
    }

    void rename(const std::string& from) {
        const QString oldName = fromStd(baseName(from));
        QString name = projectPanelDialogs().askText(this, tr("Rename"), tr("New name of %1 (same folder):").arg(oldName), oldName).trimmed();
        if (name.isEmpty() || name == oldName) return;
        if (name.contains('/') || name.contains('\\')) { projectPanelDialogs().inform(this, tr("Rename"), tr("Give a file name only: the file stays in its folder.")); return; }
        const QString ext = QFileInfo(oldName).suffix();
        if (QFileInfo(name).suffix().isEmpty() && !ext.isEmpty()) name += "." + ext;
        const std::string to = joinPath(dirName(from), toStd(name));
        std::string err;
        const bool ok = ctx_.renameFile ? ctx_.renameFile(from, to, err) : ctx_.workspace.renameFile(from, to, err);
        if (!ok) { projectPanelDialogs().inform(this, tr("Rename"), tr("%1 was not renamed: %2").arg(oldName, fromStd(err))); return; }
        ctx_.log.fire(tr("Renamed %1 to %2").arg(oldName, name));
        const std::vector<IncludeUse> uses = includeUses(ctx_.workspace, baseName(from));
        if (uses.empty()) return;
        for (const IncludeUse& u : uses)
            ctx_.log.fire(tr("%1:%2: still includes the old name: %3").arg(fromStd(u.file)).arg(u.line).arg(fromStd(u.text)));
        projectPanelDialogs().inform(this, tr("Rename"), tr("%n .include line(s) still name %1 and were not changed (listed in Output): change them to %2.", "", (int)uses.size()).arg(oldName, name));
    }

    void moveSource(int from, int to) {
        Project& p = ctx_.workspace.project();
        if (!moveProjectSource(p, from, to)) return;
        commit(QString());
    }

    void showFolder(const std::string& dir) { QDesktopServices::openUrl(QUrl::fromLocalFile(fromStd(dir))); }

    AppContext& ctx_;
    ProjectTree* tree_ = nullptr;
    std::map<std::string, std::string> generated_;
    ConnectionBag conns_;
};

}  // namespace

QWidget* makeProjectPanel(AppContext& c) { return new ProjectPanel(c); }

bool dropOnProjectTree(QTreeWidget* tree, QTreeWidgetItem* moved, QTreeWidgetItem* onto, bool below) {
    auto* t = dynamic_cast<ProjectTree*>(tree);
    if (!t || !t->onDropSource) return false;
    t->onDropSource(moved, onto, below);
    return true;
}

}  // namespace acide
