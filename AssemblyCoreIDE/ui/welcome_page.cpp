// The Welcome page (IDE_PLAN A5): what a new colleague sees first -- New Project / Open Project, the recent projects, the sample projects with
// their descriptions, the documents that ship with the IDE, and "Show this page at startup" (setting welcome.show).
// The folders: settings paths.samples / paths.docs when set (tests, unusual installs), else sampleDir() / docsDir().
#include <QCheckBox>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

#include "app_context.h"
#include "fs.h"
#include "new_project.h"
#include "resource_dirs.h"
#include "settings_catalog.h"
#include "text_util.h"
#include "welcome_page.h"

namespace acide {

namespace {

enum Role { kKey = Qt::UserRole, kSecond };      // kKey: the path / sample id an item opens; kSecond: the grey line under the title

// A list item in two parts: the title (bold) and under it a second line (folder, description) in the palette's secondary text colour,
// word-wrapped to the width of the list.
class TwoLineDelegate : public QStyledItemDelegate {
public:
    explicit TwoLineDelegate(QListWidget* list) : QStyledItemDelegate(list), list_(list) {}

    void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        QStyleOptionViewItem o = option;
        initStyleOption(&o, index);
        const QString title = o.text, second = index.data(kSecond).toString();
        o.text.clear();
        o.icon = QIcon();
        const QWidget* w = o.widget;
        if (w) w->style()->drawControl(QStyle::CE_ItemViewItem, &o, p, w);
        const bool selected = o.state & QStyle::State_Selected;
        const QPalette& pal = o.palette;
        const QRect r = o.rect.adjusted(kPad, kPad, -kPad, -kPad);
        p->save();
        QFont bold = o.font;
        bold.setBold(true);
        const QFontMetrics bm(bold);
        p->setFont(bold);
        p->setPen(pal.color(selected ? QPalette::HighlightedText : QPalette::Text));
        p->drawText(QRect(r.left(), r.top(), r.width(), bm.height()), Qt::AlignLeft | Qt::AlignVCenter, bm.elidedText(title, Qt::ElideRight, r.width()));
        if (!second.isEmpty()) {
            p->setFont(o.font);
            p->setPen(pal.color(selected ? QPalette::HighlightedText : QPalette::PlaceholderText));
            p->drawText(QRect(r.left(), r.top() + bm.height() + 2, r.width(), r.height() - bm.height() - 2), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, second);
        }
        p->restore();
    }

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        QFont bold = option.font;
        bold.setBold(true);
        int width = list_->viewport()->width() - 2 * kPad;
        if (width < 120) width = 120;
        int h = QFontMetrics(bold).height();
        const QString second = index.data(kSecond).toString();
        if (!second.isEmpty()) h += 2 + QFontMetrics(option.font).boundingRect(QRect(0, 0, width, 100000), Qt::TextWordWrap, second).height();
        return QSize(width, h + 2 * kPad);
    }

private:
    static constexpr int kPad = 6;
    QListWidget* list_;
};

class WelcomePage : public QScrollArea {
    Q_DECLARE_TR_FUNCTIONS(WelcomePage)
public:
    WelcomePage(AppContext& ctx, const WelcomeActions& actions, QWidget* parent) : QScrollArea(parent), ctx_(ctx), actions_(actions) {
        setObjectName("welcomePage");
        setWidgetResizable(true);
        setFrameShape(QFrame::NoFrame);
        auto* body = new QWidget;
        auto* lay = new QVBoxLayout(body);
        lay->setContentsMargins(24, 20, 24, 20);
        lay->setSpacing(8);

        auto* title = new QLabel("AssemblyCoreIDE");
        QFont tf = title->font();
        tf.setPointSizeF(tf.pointSizeF() * 1.8);
        tf.setBold(true);
        title->setFont(tf);
        lay->addWidget(title);
        auto* what = new QLabel(tr("Write, assemble, simulate and debug programs for the Main and Peri sequencers, and build their EEPROM image."));
        what->setWordWrap(true);
        lay->addWidget(what);

        addStart(lay);
        addRecent(lay);
        addSamples(lay);
        addDocuments(lay);

        lay->addStretch(1);
        auto* show = new QCheckBox(tr("Show this page at startup"));
        show->setObjectName("welcomeShowAtStart");
        show->setChecked(settingBool(ctx_.settings, "welcome.show"));
        connect(show, &QCheckBox::toggled, this, [this](bool on) { ctx_.settings.setBool("welcome.show", on); });
        lay->addWidget(show);

        setWidget(body);
    }

private:
    void addStart(QVBoxLayout* lay) {
        lay->addWidget(heading(tr("Start")));
        auto* row = new QHBoxLayout;
        auto* bNew = new QPushButton(tr("New Project..."));
        bNew->setObjectName("welcomeNew");
        connect(bNew, &QPushButton::clicked, this, [this] { if (actions_.newProject) actions_.newProject(); });
        auto* bOpen = new QPushButton(tr("Open Project..."));
        bOpen->setObjectName("welcomeOpen");
        connect(bOpen, &QPushButton::clicked, this, [this] { if (actions_.openProject) actions_.openProject(); });
        row->addWidget(bNew);
        row->addWidget(bOpen);
        row->addStretch(1);
        lay->addLayout(row);
    }

    void addRecent(QVBoxLayout* lay) {
        lay->addWidget(heading(tr("Recent projects")));
        const std::vector<std::string> recent = ctx_.settings.getList("recent.projects");
        if (recent.empty()) { lay->addWidget(greyLine(tr("No recent projects yet"))); return; }
        auto* list = makeList("welcomeRecent");
        for (const std::string& p : recent) {
            const QString path = fromStd(p);
            const QFileInfo fi(path);
            auto* it = new QListWidgetItem(fi.fileName(), list);
            it->setData(kKey, path);
            it->setData(kSecond, QDir::toNativeSeparators(fi.path()));
            it->setToolTip(QDir::toNativeSeparators(path));
        }
        connect(list, &QListWidget::itemActivated, this, [this](QListWidgetItem* it) {
            if (it && actions_.openRecent) actions_.openRecent(it->data(kKey).toString());
        });
        lay->addWidget(list);
        lay->addWidget(greyLine(tr("Double-click a project to open it.")));
    }

    void addSamples(QVBoxLayout* lay) {
        lay->addWidget(heading(tr("Sample projects")));
        const QString dir = folder("paths.samples", sampleDir());
        if (dir.isEmpty() || !fs().isDir(toStd(dir))) {
            lay->addWidget(greyLine(tr("The sample projects were not found next to the IDE (a folder named \"sample\").")));
            return;
        }
        const std::vector<ProjectStarter> found = listSamples(fs(), toStd(dir));
        if (found.empty()) { lay->addWidget(greyLine(tr("No sample projects in %1").arg(QDir::toNativeSeparators(dir)))); return; }
        auto* list = makeList("welcomeSamples");
        for (const ProjectStarter& s : found) {
            auto* it = new QListWidgetItem(fromStd(s.title.empty() ? s.id : s.title), list);
            it->setData(kKey, fromStd(s.id));
            it->setData(kSecond, fromStd(s.description));
            it->setToolTip(fromStd(s.description.empty() ? s.id : s.description));
        }
        connect(list, &QListWidget::itemActivated, this, [this](QListWidgetItem* it) {
            if (it && actions_.fromSample) actions_.fromSample(it->data(kKey).toString());
        });
        lay->addWidget(list);
        lay->addWidget(greyLine(tr("Double-click a sample to start a new project from a copy of it (the sample itself is never changed).")));
    }

    // One flat link-like button per document that exists (objectName "welcomeDoc", property "docPath" = its absolute path).
    void addDocuments(QVBoxLayout* lay) {
        lay->addWidget(heading(tr("Documents")));
        auto* box = new QWidget;
        box->setObjectName("welcomeDocs");
        auto* boxLay = new QVBoxLayout(box);
        boxLay->setContentsMargins(0, 0, 0, 0);
        boxLay->setSpacing(2);
        const QString dir = folder("paths.docs", docsDir());
        int n = 0;
        if (!dir.isEmpty()) {
            const struct { const char* file; QString title; } docs[] = {
                {"QUICK_START.md", tr("Quick start")},
                {"ASM_SYNTAX.md", tr("Assembly syntax")},
                {"UPGRADE_FROM_V24.md", tr("Upgrading from spec v24")},
                {"COMMON_ERRORS.md", tr("Common errors and fixes")},
                {"SPEC_V24_VS_V31.md", tr("Spec v24 vs v31")},
            };
            for (const auto& d : docs) {
                const QString path = QDir(dir).filePath(QString::fromLatin1(d.file));
                if (!fs().exists(toStd(path))) continue;
                auto* b = new QPushButton(d.title);
                b->setObjectName("welcomeDoc");
                b->setProperty("docPath", path);
                b->setFlat(true);
                b->setCursor(Qt::PointingHandCursor);
                b->setToolTip(QDir::toNativeSeparators(path));
                b->setStyleSheet("QPushButton { text-align: left; color: palette(link); text-decoration: underline; border: none; padding: 2px; }");
                connect(b, &QPushButton::clicked, this, [this, path] { if (actions_.openDocument) actions_.openDocument(path); });
                boxLay->addWidget(b, 0, Qt::AlignLeft);
                n++;
            }
        }
        if (n == 0) boxLay->addWidget(greyLine(tr("The documents were not found next to the IDE (a folder named \"docs\").")));
        lay->addWidget(box);
    }

    IFileSystem& fs() { return *ctx_.workspace.fileSystem(); }

    QString folder(const char* key, const QString& fallback) const {
        const std::string over = ctx_.settings.get(key);
        return over.empty() ? fallback : fromStd(over);
    }

    static QLabel* heading(const QString& text) {
        auto* l = new QLabel(text);
        QFont f = l->font();
        f.setPointSizeF(f.pointSizeF() * 1.2);
        f.setBold(true);
        l->setFont(f);
        l->setContentsMargins(0, 10, 0, 0);
        return l;
    }
    static QLabel* greyLine(const QString& text) {
        auto* l = new QLabel(text);
        l->setWordWrap(true);
        l->setForegroundRole(QPalette::PlaceholderText);
        return l;
    }
    static QListWidget* makeList(const char* name) {
        auto* list = new QListWidget;
        list->setObjectName(name);
        list->setItemDelegate(new TwoLineDelegate(list));
        list->setResizeMode(QListView::Adjust);
        list->setWordWrap(true);
        list->setUniformItemSizes(false);
        list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        list->setMinimumHeight(120);
        list->setMaximumHeight(320);
        return list;
    }

    AppContext& ctx_;
    WelcomeActions actions_;
};

}  // namespace

QWidget* makeWelcomePage(AppContext& ctx, const WelcomeActions& actions, QWidget* parent) {
    return new WelcomePage(ctx, actions, parent);
}

}  // namespace acide
