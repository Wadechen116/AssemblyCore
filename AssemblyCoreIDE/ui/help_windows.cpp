// Help menu windows (IDE_PLAN A5). The instruction quick reference is made from the assembler's language table (asmcore::lang::Language),
// the same entries the editor's completion and hover use, so it follows the ISA; each row's tooltip is the editor's hover text for that word.
// The keyboard shortcuts are made from the actions under the main window, so they follow the menus.
#include <QAction>
#include <QCoreApplication>
#include <QHeaderView>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <map>
#include <set>
#include <tuple>

#include "app_context.h"
#include "help_windows.h"
#include "text_util.h"

namespace acide {

namespace {

namespace lang = asmcore::lang;

enum RefColumn { kName = 0, kSyntax, kDomain, kText, kSpec, kColumns };

// The same text services/editing.cpp hoverText() shows for a vocabulary word.
QString hoverOf(const lang::Entry& e) {
    std::string t = e.signature.empty() ? e.name : e.signature;
    if (!e.doc.empty()) t += "\n" + e.doc;
    if (!e.spec.empty()) t += "\n(spec " + e.spec + ")";
    return fromStd(t);
}

class InstructionReference : public QWidget {
    Q_DECLARE_TR_FUNCTIONS(InstructionReference)
public:
    InstructionReference(AppContext& ctx, QWidget* parent) : QWidget(parent, Qt::Window) {
        setObjectName("instructionReference");
        setAttribute(Qt::WA_DeleteOnClose);
        setWindowTitle(tr("Instruction Quick Reference"));
        auto* lay = new QVBoxLayout(this);
        filter_ = new QLineEdit;
        filter_->setObjectName("refFilter");
        filter_->setPlaceholderText(tr("Filter: a name or any word of the description"));
        filter_->setClearButtonEnabled(true);
        lay->addWidget(filter_);
        tree_ = new QTreeWidget;
        tree_->setObjectName("refTree");
        tree_->setColumnCount(kColumns);
        tree_->setHeaderLabels({tr("Name"), tr("Syntax"), tr("Domain"), tr("Description"), tr("Spec")});
        tree_->setRootIsDecorated(true);
        tree_->setAlternatingRowColors(true);
        tree_->setWordWrap(true);
        lay->addWidget(tree_);
        auto* note = new QLabel(tr("Generated from the assembler's language table. Spec = section of the MicroISA specification."));
        note->setWordWrap(true);
        note->setForegroundRole(QPalette::PlaceholderText);
        lay->addWidget(note);

        const lang::Language fallback = ctx.language ? lang::Language() : lang::Language::defaults();
        fill(ctx.language ? *ctx.language : fallback);
        connect(filter_, &QLineEdit::textChanged, this, [this](const QString& t) { applyFilter(t); });
        resize(900, 600);
    }

private:
    QString domainText(int d) const {
        if ((d & lang::kMain) && (d & lang::kPeri)) return tr("Main, Peri");
        if (d & lang::kMain) return tr("Main");
        if (d & lang::kPeri) return tr("Peri");
        return QString();
    }

    // The group a word is listed under: instructions by domain, sub-operations by their finer class, the rest by kind.
    QString groupOf(const lang::Entry& e) const {
        switch (e.kind) {
            case lang::Tok::Mnemonic:
                if ((e.domains & lang::kMain) && (e.domains & lang::kPeri)) return tr("Instructions (Main and Peri)");
                return (e.domains & lang::kPeri) ? tr("Peri instructions") : tr("Main instructions");
            case lang::Tok::SubOp:
                if (e.group == "alu") return tr("ALU operations");
                if (e.group == "alumod") return tr("ALU modifiers");
                if (e.group == "csr") return tr("CSR operations (EXEC_CSR)");
                if (e.group == "xfer") return tr("Transfer operations (EXEC_XFER)");
                if (e.group == "branchattr") return tr("Branch attributes");
                return tr("Other operations");
            case lang::Tok::Directive: return tr("Directives");
            case lang::Tok::Region: return tr("Data regions");
            case lang::Tok::Condition: return tr("Branch conditions");
            case lang::Tok::ArgName: return tr("Operand names (name=value)");
            default: return tr("Other");
        }
    }

    void fill(const lang::Language& L) {
        std::map<QString, QTreeWidgetItem*> groups;
        for (const lang::Entry& e : L.entries()) {
            const QString g = groupOf(e);
            QTreeWidgetItem*& top = groups[g];
            if (!top) {                                    // groups appear in the order of the table's first word of each
                top = new QTreeWidgetItem(tree_, QStringList{g});
                QFont f = top->font(0);
                f.setBold(true);
                top->setFont(0, f);
                top->setFirstColumnSpanned(true);
            }
            auto* it = new QTreeWidgetItem(top);
            it->setText(kName, fromStd(e.name));
            it->setText(kSyntax, fromStd(e.signature));
            it->setText(kDomain, domainText(e.domains));
            it->setText(kText, fromStd(e.doc));
            it->setText(kSpec, fromStd(e.spec));
            const QString tip = hoverOf(e);
            for (int c = 0; c < kColumns; c++) it->setToolTip(c, tip);
        }
        tree_->expandAll();
        for (int c = 0; c < kColumns; c++) if (c != kText) tree_->resizeColumnToContents(c);
    }

    void applyFilter(const QString& text) {
        const QString t = text.trimmed();
        for (int i = 0; i < tree_->topLevelItemCount(); i++) {
            QTreeWidgetItem* top = tree_->topLevelItem(i);
            int shown = 0;
            for (int j = 0; j < top->childCount(); j++) {
                QTreeWidgetItem* it = top->child(j);
                bool match = t.isEmpty();
                for (int c = 0; c < kColumns && !match; c++) match = it->text(c).contains(t, Qt::CaseInsensitive);
                it->setHidden(!match);
                if (match) shown++;
            }
            top->setHidden(shown == 0);
        }
    }

    QLineEdit* filter_ = nullptr;
    QTreeWidget* tree_ = nullptr;
};

// "&Open..." -> "Open" ("&&" stays a literal '&').
QString plainText(QString s) {
    s.replace("&&", QString(QChar(0x1)));
    s.remove('&');
    s.replace(QChar(0x1), '&');
    s = s.trimmed();
    if (s.endsWith("...")) s.chop(3);
    else if (s.endsWith(QChar(0x2026))) s.chop(1);
    return s.trimmed();
}

class ShortcutTable : public QWidget {
    Q_DECLARE_TR_FUNCTIONS(ShortcutTable)
public:
    ShortcutTable(QWidget* mainWindow, QWidget* parent) : QWidget(parent, Qt::Window) {
        setObjectName("shortcutTable");
        setAttribute(Qt::WA_DeleteOnClose);
        setWindowTitle(tr("Keyboard Shortcuts"));
        auto* lay = new QVBoxLayout(this);
        auto* list = new QTreeWidget;
        list->setObjectName("shortcutList");
        list->setColumnCount(3);
        list->setHeaderLabels({tr("Menu"), tr("Command"), tr("Shortcut")});
        list->setRootIsDecorated(false);
        list->setAlternatingRowColors(true);
        list->setSortingEnabled(false);
        lay->addWidget(list);

        std::set<std::tuple<QString, QString, QString>> rows;     // sorted by group, then command; no duplicates
        if (mainWindow) {
            for (QAction* a : mainWindow->findChildren<QAction*>()) {
                if (!a || a->isSeparator()) continue;
                QStringList keys;
                for (const QKeySequence& k : a->shortcuts()) if (!k.isEmpty()) keys << k.toString(QKeySequence::NativeText);
                if (keys.isEmpty()) continue;
                const QString command = plainText(a->text().isEmpty() ? a->iconText() : a->text());
                if (command.isEmpty()) continue;
                rows.insert(std::make_tuple(groupOf(a), command, keys.join(", ")));
            }
        }
        for (const auto& r : rows) new QTreeWidgetItem(list, QStringList{std::get<0>(r), std::get<1>(r), std::get<2>(r)});
        for (int c = 0; c < 3; c++) list->resizeColumnToContents(c);
        resize(560, 520);
    }

private:
    // The title of the menu the action is in (its parent, else a menu it was added to), else "Other".
    QString groupOf(QAction* a) const {
        const QMenu* m = qobject_cast<QMenu*>(a->parent());
        if (!m) {
            for (QObject* o : a->associatedObjects()) if ((m = qobject_cast<QMenu*>(o))) break;
        }
        if (m) {
            const QString t = plainText(m->title());
            if (!t.isEmpty()) return t;
        }
        return tr("Other");
    }
};

}  // namespace

QWidget* makeInstructionReference(AppContext& ctx, QWidget* parent) { return new InstructionReference(ctx, parent); }
QWidget* makeShortcutTable(QWidget* mainWindow, QWidget* parent) { return new ShortcutTable(mainWindow, parent); }

}  // namespace acide
