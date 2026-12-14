// Tools > Settings (IDE_PLAN A7, v31 U8). The dialog renders services/settings_catalog.h: what an option means, its default, its range and
// its risky value all come from the catalog, so a new setting needs no code here. Nothing is written before apply(); errors are shown on the
// dialog (settingsError), never in a message box, so the tests can drive it without dialogs (only the risky-value confirmation asks, and
// tests replace it with setConfirm).
//
// The catalog's texts (labels, help, warnings, units, choice labels) are English data. They are shown through
// QCoreApplication::translate("SettingsCatalog", text) so they can be translated later without lupdate seeing them here (a translator adds
// the "SettingsCatalog" context by hand or with a small extraction script over the catalog).
#include "settings_dialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <map>

#include "app_context.h"
#include "settings.h"
#include "settings_catalog.h"
#include "text_util.h"

namespace acide {

namespace {

const char* const kLanguageKey = "ui.language";

struct PageDef { const char* name; const char* title; };
const PageDef kPages[] = {
    { "general", QT_TRANSLATE_NOOP("SettingsDialog", "General") },
    { "editor", QT_TRANSLATE_NOOP("SettingsDialog", "Editor and blocks") },
    { "debug", QT_TRANSLATE_NOOP("SettingsDialog", "Simulation and debugging") },
    { "project", QT_TRANSLATE_NOOP("SettingsDialog", "Current project") },
};
const int kPageCount = int(sizeof(kPages) / sizeof(kPages[0]));

int pageIndex(const QString& name) {
    for (int i = 0; i < kPageCount; i++) if (name == kPages[i].name) return i;
    return -1;
}

// Catalog text (English data) in the user's language; see the note at the top.
QString catalogText(const std::string& text) {
    if (text.empty()) return QString();
    return QCoreApplication::translate("SettingsCatalog", text.c_str());
}

const char* const kGreyStyle = "color: palette(mid);";
const char* const kRedStyle = "color: #c62828;";

// One option of the dialog: a catalogued setting or an option of the open project.
struct Row {
    std::string key;
    bool project = false;
    std::string page;
    SettingType type = SettingType::Text;
    std::string defaultValue;
    std::vector<SettingChoice> choices;
    std::string label, help, warning, riskyValue;
    const SettingInfo* info = nullptr;   // settings only
    SettingInfo check;                   // what checkSettingValue / settingWarning get (the catalog entry, or one made for a project option)
    std::string stored;                  // the value as it is now (normalised), to find what changed
    QWidget* control = nullptr;
    QLabel* warningLabel = nullptr;

    QString shownLabel() const { const QString l = catalogText(label); return l.isEmpty() ? fromStd(key) : l; }
};

std::string joinList(const std::vector<std::string>& v) {
    std::string out;
    for (const std::string& s : v) { if (!out.empty()) out += ", "; out += s; }
    return out;
}
std::vector<std::string> splitList(const std::string& text) {
    std::vector<std::string> out;
    std::string cur;
    auto flush = [&] { if (!cur.empty()) out.push_back(cur); cur.clear(); };
    for (char c : text) {
        if (c == ',' || c == ';' || c == ' ' || c == '\t' || c == '\n' || c == '\r') flush();
        else cur += c;
    }
    flush();
    return out;
}

// The project's value of an option, in the form the .acproj stores it. False for a key this dialog does not know.
bool projectValue(const Project& p, const std::string& key, std::string& out) {
    if (key == "call_model") out = p.callModel == asmcore::CallModel::SoftRet ? "softret" : "inline";
    else if (key == "dataflow") out = p.dataflow == asmcore::DataflowMode::Off ? "off" : p.dataflow == asmcore::DataflowMode::Error ? "error" : "warn";
    else if (key == "werror") out = p.werror ? "1" : "0";
    else if (key == "suppress") out = joinList(p.suppress);   // the .acproj lists one per line; here: "a, b"
    else if (key == "output_dir") out = p.outputDir;
    else return false;
    return true;
}
void setProjectValue(Project& p, const std::string& key, const std::string& v) {
    if (key == "call_model") p.callModel = v == "softret" ? asmcore::CallModel::SoftRet : asmcore::CallModel::Inline;
    else if (key == "dataflow") p.dataflow = v == "off" ? asmcore::DataflowMode::Off : v == "error" ? asmcore::DataflowMode::Error : asmcore::DataflowMode::Warn;
    else if (key == "werror") p.werror = v == "1" || v == "true" || v == "yes";
    else if (key == "suppress") p.suppress = splitList(v);
    else if (key == "output_dir") p.outputDir = v;
}

}  // namespace

struct SettingsDialog::Impl {
    explicit Impl(AppContext& c) : ctx(c) {}
    AppContext& ctx;
    std::vector<Row> rows;               // filled before the widgets are made; never resized afterwards (the slots keep indexes)
    QListWidget* pageList = nullptr;
    QStackedWidget* stack = nullptr;
    QLabel* error = nullptr;
    QString requestedLanguage;
    std::function<bool(const QString&, const QString&)> confirm;

    std::string normalisedSetting(const Row& r) const {
        switch (r.type) {
        case SettingType::Bool: return settingBool(ctx.settings, r.key) ? "1" : "0";
        case SettingType::Int: return std::to_string(settingInt(ctx.settings, r.key));
        default: return settingValue(ctx.settings, r.key);
        }
    }

    std::string value(const Row& r) const {
        switch (r.type) {
        case SettingType::Bool: return static_cast<QCheckBox*>(r.control)->isChecked() ? "1" : "0";
        case SettingType::Int: return std::to_string(static_cast<QSpinBox*>(r.control)->value());
        case SettingType::Choice: return toStd(static_cast<QComboBox*>(r.control)->currentData().toString());
        case SettingType::Text: return toStd(static_cast<QLineEdit*>(r.control)->text());
        }
        return std::string();
    }

    void setValue(Row& r, const std::string& v) {
        switch (r.type) {
        case SettingType::Bool:
            static_cast<QCheckBox*>(r.control)->setChecked(v == "1" || v == "true" || v == "yes");
            break;
        case SettingType::Int: {
            bool ok = false;
            const int n = fromStd(v).trimmed().toInt(&ok);
            static_cast<QSpinBox*>(r.control)->setValue(ok ? n : fromStd(r.defaultValue).toInt());   // the spin box keeps it in range
            break;
        }
        case SettingType::Choice: {
            auto* box = static_cast<QComboBox*>(r.control);
            int i = box->findData(fromStd(v));
            if (i < 0) i = box->findData(fromStd(r.defaultValue));   // a stored value that is no longer a choice: the default (written on apply)
            if (i >= 0) box->setCurrentIndex(i);
            break;
        }
        case SettingType::Text:
            static_cast<QLineEdit*>(r.control)->setText(fromStd(v));
            break;
        }
    }

    // The catalog decides (settingWarning); a project option, or a catalog that leaves it to the table, falls back to riskyValue.
    std::string warningFor(const Row& r, const std::string& v) const {
        std::string w = settingWarning(r.check, v);
        if (w.empty() && !r.riskyValue.empty() && v == r.riskyValue) w = r.warning;
        return w;
    }

    void updateWarning(Row& r) {
        if (!r.warningLabel) return;
        const std::string w = warningFor(r, value(r));
        r.warningLabel->setText(catalogText(w));
        r.warningLabel->setVisible(!w.empty());
    }

    QString defaultText(const Row& r) const {
        switch (r.type) {
        case SettingType::Bool:
            return r.defaultValue == "1" ? SettingsDialog::tr("on") : SettingsDialog::tr("off");
        case SettingType::Int:
            return fromStd(r.defaultValue) + (r.info && !r.info->unit.empty() ? " " + catalogText(r.info->unit) : QString());
        case SettingType::Choice:
            for (const SettingChoice& c : r.choices) if (c.value == r.defaultValue) return catalogText(c.label);
            return fromStd(r.defaultValue);
        case SettingType::Text:
            return r.defaultValue.empty() ? SettingsDialog::tr("(empty)") : fromStd(r.defaultValue);
        }
        return QString();
    }
};

SettingsDialog::SettingsDialog(AppContext& ctx, QWidget* parent, const QString& page) : QDialog(parent), d_(new Impl(ctx)) {
    setObjectName("settingsDialog");
    setWindowTitle(tr("Settings"));
    d_->confirm = [this](const QString& title, const QString& text) {
        return QMessageBox::warning(this, title, text, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
    };

    // The rows: the settings in catalog order, then the options of the open project.
    for (const SettingInfo& info : settingCatalog()) {
        Row r;
        r.key = info.key;
        r.page = pageIndex(fromStd(info.page)) >= 0 && info.page != "project" ? info.page : "general";   // an unknown page: General
        r.type = info.type;
        r.defaultValue = info.defaultValue;
        r.choices = info.choices;
        r.label = info.label;
        r.help = info.help;
        r.warning = info.warning;
        r.riskyValue = info.riskyValue;
        r.info = &info;
        r.check = info;
        r.stored = d_->normalisedSetting(r);
        d_->rows.push_back(std::move(r));
    }
    const bool haveProject = ctx.workspace.hasProject();
    if (haveProject) {
        for (const ProjectOption& o : projectOptions()) {
            std::string current;
            if (!projectValue(ctx.workspace.project(), o.key, current)) continue;   // an option this dialog cannot write: not shown
            Row r;
            r.key = o.key;
            r.project = true;
            r.page = "project";
            r.type = o.type;
            r.defaultValue = o.defaultValue;
            r.choices = o.choices;
            r.label = o.label;
            r.help = o.help;
            r.warning = o.warning;
            r.riskyValue = o.riskyValue;
            r.check.key = o.key;
            r.check.page = "project";
            r.check.type = o.type;
            r.check.defaultValue = o.defaultValue;
            r.check.choices = o.choices;
            r.check.label = o.label;
            r.check.help = o.help;
            r.check.warning = o.warning;
            r.check.riskyValue = o.riskyValue;
            r.stored = current;
            d_->rows.push_back(std::move(r));
        }
    }

    auto* outer = new QVBoxLayout(this);
    auto* body = new QHBoxLayout;
    outer->addLayout(body, 1);
    d_->pageList = new QListWidget(this);
    d_->pageList->setObjectName("settingsPages");
    d_->pageList->setMaximumWidth(220);
    body->addWidget(d_->pageList);
    d_->stack = new QStackedWidget(this);
    d_->stack->setObjectName("settingsStack");
    body->addWidget(d_->stack, 1);

    Impl* d = d_;
    for (int p = 0; p < kPageCount; p++) {
        const QString pageName = kPages[p].name;
        d_->pageList->addItem(tr(kPages[p].title));
        auto* scroll = new QScrollArea;
        scroll->setObjectName("page:" + pageName);
        scroll->setWidgetResizable(true);
        auto* content = new QWidget;
        auto* lay = new QVBoxLayout(content);

        if (pageName == "project" && !haveProject) {
            auto* note = new QLabel(tr("Open a project to change its options."));
            note->setObjectName("projectNoProject");
            note->setWordWrap(true);
            lay->addWidget(note);
            scroll->setEnabled(false);
        }
        for (size_t index = 0; index < d_->rows.size(); index++) {
            Row& r = d_->rows[index];
            if (fromStd(r.page) != pageName) continue;
            const QString label = r.shownLabel();
            if (r.type == SettingType::Bool) {
                r.control = new QCheckBox(label);
                lay->addWidget(r.control);
            } else {
                auto* line = new QHBoxLayout;
                line->addWidget(new QLabel(label + ":"));
                if (r.type == SettingType::Int) {
                    auto* s = new QSpinBox;
                    if (r.info && r.info->max > r.info->min) s->setRange(r.info->min, r.info->max);
                    else s->setRange(-1000000000, 1000000000);
                    if (r.info && !r.info->unit.empty()) s->setSuffix(" " + catalogText(r.info->unit));
                    r.control = s;
                } else if (r.type == SettingType::Choice) {
                    auto* b = new QComboBox;
                    for (const SettingChoice& c : r.choices) {
                        const QString t = catalogText(c.label);
                        b->addItem(t.isEmpty() ? fromStd(c.value) : t, fromStd(c.value));
                    }
                    r.control = b;
                } else {
                    r.control = new QLineEdit;
                }
                line->addWidget(r.control, 1);
                lay->addLayout(line);
            }
            const QString key = fromStd(r.key);
            const QString kind = r.project ? "project" : "setting";
            r.control->setObjectName(kind + ":" + key);

            if (!r.help.empty()) {
                auto* h = new QLabel(catalogText(r.help));
                h->setObjectName(kind + "Help:" + key);
                h->setWordWrap(true);
                h->setStyleSheet(kGreyStyle);
                lay->addWidget(h);
            }
            auto* def = new QLabel(tr("Default: %1").arg(d_->defaultText(r)));
            def->setObjectName(kind + "Default:" + key);
            def->setStyleSheet(kGreyStyle);
            lay->addWidget(def);
            if (r.info && r.info->restartNeeded) {
                auto* n = new QLabel(tr("Applies to tabs opened from now on."));
                n->setObjectName(kind + "Restart:" + key);
                n->setStyleSheet(kGreyStyle);
                lay->addWidget(n);
            }
            r.warningLabel = new QLabel;
            r.warningLabel->setObjectName(kind + "Warning:" + key);
            r.warningLabel->setWordWrap(true);
            r.warningLabel->setStyleSheet(kRedStyle);
            r.warningLabel->setVisible(false);
            lay->addWidget(r.warningLabel);
            lay->addSpacing(8);

            d_->setValue(r, r.stored);
            d_->updateWarning(r);
            auto changed = [d, index] { d->updateWarning(d->rows[index]); };
            if (auto* c = qobject_cast<QCheckBox*>(r.control)) connect(c, &QCheckBox::toggled, this, changed);
            else if (auto* s = qobject_cast<QSpinBox*>(r.control)) connect(s, QOverload<int>::of(&QSpinBox::valueChanged), this, changed);
            else if (auto* b = qobject_cast<QComboBox*>(r.control)) connect(b, QOverload<int>::of(&QComboBox::currentIndexChanged), this, changed);
            else if (auto* e = qobject_cast<QLineEdit*>(r.control)) connect(e, &QLineEdit::textChanged, this, changed);
        }
        lay->addStretch(1);
        if (pageName != "project" || haveProject) {
            auto* restore = new QPushButton(tr("Restore defaults"));
            restore->setObjectName("restoreDefaults:" + pageName);
            connect(restore, &QPushButton::clicked, this, [this, pageName] { restoreDefaults(pageName); });
            auto* line = new QHBoxLayout;
            line->addStretch(1);
            line->addWidget(restore);
            lay->addLayout(line);
        }
        scroll->setWidget(content);
        d_->stack->addWidget(scroll);
    }
    connect(d_->pageList, &QListWidget::currentRowChanged, d_->stack, &QStackedWidget::setCurrentIndex);

    d_->error = new QLabel;
    d_->error->setObjectName("settingsError");
    d_->error->setWordWrap(true);
    d_->error->setStyleSheet(kRedStyle);
    d_->error->setVisible(false);
    outer->addWidget(d_->error);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Apply, this);
    buttons->setObjectName("settingsButtons");
    connect(buttons, &QDialogButtonBox::accepted, this, &SettingsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &SettingsDialog::reject);
    connect(buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked, this, [this] { apply(); });
    outer->addWidget(buttons);

    if (!selectPage(page)) selectPage("general");
    resize(760, 560);
}

SettingsDialog::~SettingsDialog() { delete d_; }

bool SettingsDialog::apply() {
    Impl& d = *d_;
    d.error->clear();
    d.error->setVisible(false);
    const bool haveProject = d.ctx.workspace.hasProject();   // rows of a project closed meanwhile are left alone

    // 1. Every value must be valid.
    for (Row& r : d.rows) {
        if (r.project && !haveProject) continue;
        const std::string msg = checkSettingValue(r.check, d.value(r));
        if (msg.empty()) continue;
        d.error->setText(tr("%1: %2").arg(r.shownLabel(), catalogText(msg)));
        d.error->setVisible(true);
        selectPage(fromStd(r.page));
        r.control->setFocus();
        return false;
    }
    // 2. A risky value the user has just chosen is confirmed, one by one; one "no" writes nothing at all.
    for (Row& r : d.rows) {
        if (r.project && !haveProject) continue;
        const std::string v = d.value(r);
        if (v == r.stored) continue;
        const std::string w = d.warningFor(r, v);
        if (w.empty()) continue;
        selectPage(fromStd(r.page));
        if (!d.confirm || !d.confirm(tr("Confirm setting"), tr("%1\n\n%2\n\nUse this value?").arg(r.shownLabel(), catalogText(w)))) {
            d.error->setText(tr("Nothing was applied: \"%1\" was not confirmed.").arg(r.shownLabel()));
            d.error->setVisible(true);
            return false;
        }
    }
    // 3. Write what changed. ui.language is never written here: switching rebuilds the main window, so the caller does it after the dialog
    // has closed (requestedLanguage()).
    d.requestedLanguage.clear();
    bool projectChanged = false;
    for (Row& r : d.rows) {
        if (r.project && !haveProject) continue;
        const std::string v = d.value(r);
        if (v == r.stored) continue;
        if (r.project) {
            setProjectValue(d.ctx.workspace.project(), r.key, v);
            projectChanged = true;
            projectValue(d.ctx.workspace.project(), r.key, r.stored);
        } else if (r.key == kLanguageKey) {
            d.requestedLanguage = fromStd(v);   // r.stored stays: the setting holds the old language until the caller switches
        } else {
            d.ctx.settings.set(r.key, v);
            r.stored = d.normalisedSetting(r);
        }
    }
    if (projectChanged) d.ctx.workspace.projectEdited();
    return true;
}

void SettingsDialog::restoreDefaults(const QString& page) {
    for (Row& r : d_->rows) {
        if (fromStd(r.page) != page || !r.control) continue;
        d_->setValue(r, r.defaultValue);
        d_->updateWarning(r);
    }
}

bool SettingsDialog::selectPage(const QString& page) {
    const int i = pageIndex(page.isEmpty() ? QString("general") : page);
    if (i < 0) return false;
    d_->pageList->setCurrentRow(i);
    d_->stack->setCurrentIndex(i);
    return true;
}

QString SettingsDialog::currentPage() const {
    const int i = d_->stack->currentIndex();
    return i >= 0 && i < kPageCount ? QString(kPages[i].name) : QString();
}

QString SettingsDialog::requestedLanguage() const { return d_->requestedLanguage; }

void SettingsDialog::setConfirm(std::function<bool(const QString&, const QString&)> confirm) { d_->confirm = std::move(confirm); }

void SettingsDialog::accept() {
    if (apply()) QDialog::accept();
}

}  // namespace acide
