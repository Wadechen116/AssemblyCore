#include "hardware_designer.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QCoreApplication>
#include <QFileDialog>
#include <QMessageBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTableWidget>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>

#include <QGroupBox>
#include <QScrollArea>

#include "asmcore/profile_info.h"
#include "asmcore/sim.h"
#include "adapter_texts.h"
#include "hardware_link.h"
#include "live_relay.h"
#include "resource_dirs.h"

namespace acide {

namespace {

QString q(const std::string& s) { return QString::fromStdString(s); }
std::string s(const QString& t) { return t.toStdString(); }

bool parseNumber(const QString& text, long long& out) {
    QString t = text.trimmed();
    if (t.isEmpty()) return false;
    bool ok = false;
    long long v = 0;
    if (t.startsWith("0x") || t.startsWith("0X")) v = t.mid(2).toLongLong(&ok, 16);
    else if (t.startsWith("0b") || t.startsWith("0B")) v = t.mid(2).toLongLong(&ok, 2);
    else v = t.toLongLong(&ok, 10);
    if (ok) out = v;
    return ok;
}
QString hex(long long v, int digits) { return "0x" + QString::number(v, 16).toUpper().rightJustified(digits, '0'); }

QStringList actionNames() {
    QStringList l;
    const asmcore::sim::Extensions ext = asmcore::sim::Extensions::defaults();          // keep it alive: actions() refers into it
    for (auto& kv : ext.actions()) l << q(kv.first);
    l.sort();
    return l;
}
QStringList deviceKinds() {
    QStringList l;
    const asmcore::sim::Extensions ext = asmcore::sim::Extensions::defaults();
    for (auto& kv : ext.devices()) l << q(kv.first);
    l.sort();
    return l;
}

const char* const kRoleNames[] = {"", "timer_start", "timer_clear", "poll_arm", "poll_clear"};
// The row types of a device's table, per kind (docs/SIM.md section 4 scripted, 4b virtual). Other kinds get the scripted list; a type a
// list does not have is still shown (and kept) as it is.
const char* const kDevKeyTypes[] = {"reg", "regseq", "block", "default", "nack", "write_nack", "extra_cycles"};
const char* const kVirtualKeyTypes[] = {"init", "readonly", "w1c", "default", "autoinc", "field", "gen", "seed", "measure", "fault", "extra_cycles"};
QStringList devKeyTypes(const std::string& kind) {
    QStringList l;
    if (kind == "virtual") for (const char* k : kVirtualKeyTypes) l << k;
    else for (const char* k : kDevKeyTypes) l << k;
    return l;
}
// The types whose key carries a second word (the "Register / name" column): an address, a field name or a fault kind.
// The formats of a sensor field (docs/SIM.md 4b).
const char* const kFieldFormats[] = {"u8", "s8", "u16be", "s16be", "u16le", "s16le", "u24be", "s24be", "u24le", "s24le", "u32be", "s32be", "u32le", "s32le"};
bool keyHasAddress(const QString& type) {
    return type == "reg" || type == "regseq" || type == "block" || type == "init" || type == "readonly" || type == "w1c" || type == "field" || type == "gen" || type == "fault";
}

}  // namespace

HardwareDesigner::HardwareDesigner(AppContext& ctx, const std::string& achwPath, QWidget* parent) : QWidget(parent), ctx_(ctx), path_(achwPath) {
    setObjectName("hardwareDesigner");
    build();
    std::vector<std::string> errs;
    loaded_ = loadHardware(ctx_.workspace, path_, hw_, errs);
    if (!loaded_) {
        QString m = tr("This hardware description cannot be read:") + "\n";
        for (auto& e : errs) m += q(e) + "\n";
        banner_->setText(m);
        banner_->show();
        tree_->setEnabled(false);
    } else {
        banner_->hide();
        fillTree(Sel());
        refresh();
    }
    timer_.setSingleShot(true);
    timer_.setInterval(150);
    connect(&timer_, &QTimer::timeout, this, &HardwareDesigner::refresh);
    connection_ = ctx_.workspace.documentChanged.connect([this](const std::string& p) {
        if (p == path_ && !applying_) reloadFromWorkspace();
        else if (!profLoading_ && !profilePath().empty() && p == profilePath()) reloadProfile();
    });
}

HardwareDesigner::~HardwareDesigner() { ctx_.workspace.documentChanged.disconnect(connection_); }

// ---- building the window ---------------------------------------------------------------------------------------------------------
void HardwareDesigner::build() {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    banner_ = new QLabel;
    banner_->setWordWrap(true);
    banner_->setStyleSheet("background:#fff3cd;color:#664d03;padding:6px;");
    outer->addWidget(banner_);
    auto* split = new QSplitter(Qt::Vertical);
    outer->addWidget(split, 1);
    auto* top = new QSplitter(Qt::Horizontal);
    split->addWidget(top);

    // left: the components
    auto* left = new QWidget;
    auto* ll = new QVBoxLayout(left);
    ll->setContentsMargins(4, 4, 4, 4);
    auto* bar = new QHBoxLayout;
    auto* add = new QToolButton;
    add->setObjectName("hwAdd");
    add->setText(tr("Add"));
    add->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(add);
    menu->addAction(tr("CSR register"), this, [this] { addComponent("csr"); });
    menu->addAction(tr("I2C device"), this, [this] { addComponent("device"); });
    menu->addAction(tr("Sensor definition"), this, [this] { addComponent("sensor"); });
    menu->addAction(tr("Sensor definition from file..."), this, [this] { importSensorAsk(); });
    menu->addAction(tr("Service"), this, [this] { addComponent("service"); });
    menu->addAction(tr("Constant"), this, [this] { addComponent("const"); });
    menu->addAction(tr("Named value (.equ)"), this, [this] { addComponent("equ"); });
    menu->addAction(tr("Environment section"), this, [this] { addComponent("env"); });
    add->setMenu(menu);
    removeBtn_ = new QPushButton(tr("Remove"));
    removeBtn_->setObjectName("hwRemove");
    connect(removeBtn_, &QPushButton::clicked, this, [this] { removeCurrent(); });
    bar->addWidget(add);
    bar->addWidget(removeBtn_);
    bar->addStretch(1);
    ll->addLayout(bar);
    tree_ = new QTreeWidget;
    tree_->setObjectName("hwTree");
    tree_->setHeaderHidden(true);
    tree_->setMinimumWidth(220);
    ll->addWidget(tree_, 1);
    top->addWidget(left);
    connect(tree_, &QTreeWidget::currentItemChanged, this, [this] { onSelectionChanged(); });

    // right: the property form of the selected component
    pages_ = new QStackedWidget;
    pageGeneral_ = pages_->addWidget(buildGeneral());
    pageEqu_ = pages_->addWidget(buildEqu());
    pageConst_ = pages_->addWidget(buildConst());
    pageCsr_ = pages_->addWidget(buildCsr());
    pageDevice_ = pages_->addWidget(buildDevice());
    pageService_ = pages_->addWidget(buildService());
    pageSensor_ = pages_->addWidget(buildSensor());
    pageEnv_ = pages_->addWidget(buildEnv());
    pageSources_ = pages_->addWidget(buildSources());
    pageRaw_ = pages_->addWidget(buildRaw());
    pageProfile_ = pages_->addWidget(buildProfile());
    pageGroup_ = pages_->addWidget(buildGroup());
    top->addWidget(pages_);
    top->setStretchFactor(1, 1);

    // bottom: problems and the generated files
    bottom_ = new QTabWidget;
    bottom_->setObjectName("hwBottom");
    auto* pw = new QWidget;
    auto* pl = new QVBoxLayout(pw);
    pl->setContentsMargins(2, 2, 2, 2);
    summary_ = new QLabel;
    summary_->setObjectName("hwSummary");
    pl->addWidget(summary_);
    problemsTable_ = new QTableWidget(0, 3);
    problemsTable_->setObjectName("hwProblems");
    problemsTable_->setHorizontalHeaderLabels({tr("Kind"), tr("Where"), tr("Problem")});
    problemsTable_->horizontalHeader()->setStretchLastSection(true);
    problemsTable_->verticalHeader()->hide();
    problemsTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    problemsTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    connect(problemsTable_, &QTableWidget::cellDoubleClicked, this, [this](int row, int) { showProblemTarget(row); });
    pl->addWidget(problemsTable_, 1);
    bottom_->addTab(pw, tr("Problems"));
    auto view = [&](QPlainTextEdit*& edit, const QString& name, const char* objectName) {
        edit = new QPlainTextEdit;
        edit->setObjectName(objectName);
        edit->setReadOnly(true);
        edit->setLineWrapMode(QPlainTextEdit::NoWrap);
        QFont f("Consolas");
        f.setStyleHint(QFont::Monospace);
        edit->setFont(f);
        bottom_->addTab(edit, name);
    };
    view(incView_, tr("Generated definitions (.inc)"), "hwInc");
    view(envView_, tr("Generated environment"), "hwEnv");
    split->addWidget(bottom_);
    split->setStretchFactor(0, 3);
    split->setStretchFactor(1, 1);
}

QWidget* HardwareDesigner::buildGroup() {
    auto* w = new QWidget;
    auto* l = new QVBoxLayout(w);
    auto* t = new QLabel(tr("Select a component on the left, or use Add.\n\n"
                            "The hardware description is the single place where the board is defined: CSR registers and what their bits do, I2C devices, "
                            "service payload contracts and constants. The assembler definitions and the simulator environment are generated from it, so "
                            "they can never disagree."));
    t->setWordWrap(true);
    t->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    l->addWidget(t);
    l->addStretch(1);
    return w;
}

QWidget* HardwareDesigner::buildGeneral() {
    auto* w = new QWidget;
    auto* f = new QFormLayout(w);
    gName_ = new QLineEdit;
    gDesc_ = new QLineEdit;
    gInc_ = new QLineEdit;
    gInc_->setPlaceholderText(tr("(default: next to the description, NAME.gen.inc)"));
    gEnv_ = new QLineEdit;
    gEnv_->setPlaceholderText(tr("(default: next to the description, NAME.gen.env.cfg)"));
    gName_->setObjectName("hwGName");
    f->addRow(tr("Name"), gName_);
    f->addRow(tr("Description"), gDesc_);
    f->addRow(tr("Definitions file"), gInc_);
    f->addRow(tr("Environment file"), gEnv_);
    auto* help = new QLabel(tr("The generated files are written to these names (relative to this description). Pointing them at the files a project already "
                               "uses lets the project adopt the designer without changing any source."));
    help->setWordWrap(true);
    f->addRow(help);
    auto edit = [this](auto fn) { return [this, fn](const QString& t) { if (loading_) return; fn(t); edited(); }; };
    connect(gName_, &QLineEdit::textEdited, this, edit([this](const QString& t) { hw_.name = s(t); }));
    connect(gDesc_, &QLineEdit::textEdited, this, edit([this](const QString& t) { hw_.description = s(t); }));
    connect(gInc_, &QLineEdit::textEdited, this, edit([this](const QString& t) { hw_.includeFile = s(t.trimmed()); }));
    connect(gEnv_, &QLineEdit::textEdited, this, edit([this](const QString& t) { hw_.envFile = s(t.trimmed()); }));
    return w;
}

QWidget* HardwareDesigner::buildEqu() {
    auto* w = new QWidget;
    auto* f = new QFormLayout(w);
    eName_ = new QLineEdit;
    eName_->setObjectName("hwEName");
    eValue_ = new QLineEdit;
    eDesc_ = new QLineEdit;
    f->addRow(tr("Name"), eName_);
    f->addRow(tr("Value (expression)"), eValue_);
    f->addRow(tr("Description"), eDesc_);
    auto bind = [this](QLineEdit* e, auto fn) {
        connect(e, &QLineEdit::textEdited, this, [this, fn](const QString& t) {
            if (loading_) return;
            Sel c = current();
            if (c.kind != Kind::Equ || c.index < 0) return;
            fn(hw_.equs[c.index], t);
            edited();
        });
    };
    bind(eName_, [](asmcore::HwEqu& x, const QString& t) { x.name = s(t.trimmed()); });
    bind(eValue_, [](asmcore::HwEqu& x, const QString& t) { x.value = s(t.trimmed()); });
    bind(eDesc_, [](asmcore::HwEqu& x, const QString& t) { x.description = s(t); });
    return w;
}

QWidget* HardwareDesigner::buildConst() {
    auto* w = new QWidget;
    auto* f = new QFormLayout(w);
    kName_ = new QLineEdit;
    kName_->setObjectName("hwKName");
    kWidth_ = new QComboBox;
    kWidth_->addItem(tr("1 byte (db)"), 1);
    kWidth_->addItem(tr("2 bytes (dw)"), 2);
    kValues_ = new QLineEdit;
    kValues_->setPlaceholderText(tr("comma separated, e.g. 300, 25"));
    kDesc_ = new QLineEdit;
    f->addRow(tr("Name"), kName_);
    f->addRow(tr("Width"), kWidth_);
    f->addRow(tr("Values"), kValues_);
    f->addRow(tr("Description"), kDesc_);
    auto help = new QLabel(tr("Constants live in MAIN_CONST_POOL (256 bytes). A program refers to one with MAIN_CONST_POOL[@NAME]."));
    help->setWordWrap(true);
    f->addRow(help);
    auto cur = [this]() -> asmcore::HwConst* { Sel c = current(); return c.kind == Kind::Const && c.index >= 0 ? &hw_.consts[c.index] : nullptr; };
    connect(kName_, &QLineEdit::textEdited, this, [this, cur](const QString& t) { if (loading_ || !cur()) return; cur()->name = s(t.trimmed()); edited(); });
    connect(kDesc_, &QLineEdit::textEdited, this, [this, cur](const QString& t) { if (loading_ || !cur()) return; cur()->description = s(t); edited(); });
    connect(kValues_, &QLineEdit::textEdited, this, [this, cur](const QString& t) {
        if (loading_ || !cur()) return;
        cur()->values.clear();
        for (const QString& p : t.split(',', Qt::SkipEmptyParts)) cur()->values.push_back(s(p.trimmed()));
        edited();
    });
    connect(kWidth_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, cur](int) { if (loading_ || !cur()) return; cur()->width = kWidth_->currentData().toInt(); edited(); });
    return w;
}

QWidget* HardwareDesigner::buildCsr() {
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    auto* f = new QFormLayout;
    cForm_ = f;
    v->addLayout(f);
    cName_ = new QLineEdit;
    cName_->setObjectName("hwCName");
    cAddr_ = new QLineEdit;
    cAddr_->setObjectName("hwCAddr");
    cAddr_->setPlaceholderText("0x000 .. 0xFFF");
    cKind_ = new QComboBox;
    cKind_->setObjectName("hwCKind");
    cKind_->addItem(tr("ram - a plain 8-bit register"), "ram");
    cKind_->addItem(tr("value - reads / writes a simulator signal"), "value");
    cKind_->addItem(tr("action - writing 1 to a bit does something"), "action");
    cKind_->addItem(tr("status - read-only bits from expressions"), "status");
    cKind_->addItem(tr("const - read-only constant"), "const");
    cDesc_ = new QLineEdit;
    cSim_ = new QCheckBox(tr("The simulator has this register (untick for a name only the assembler uses, e.g. the second byte of a 2-byte value)"));
    f->addRow(tr("Name"), cName_);
    f->addRow(tr("Address"), cAddr_);
    f->addRow(tr("Kind"), cKind_);
    f->addRow(tr("Description"), cDesc_);
    f->addRow(QString(), cSim_);
    cReset_ = new QSpinBox;
    cReset_->setRange(0, 255);
    cResetRow_ = cReset_;
    f->addRow(tr("Reset value"), cReset_);
    cBind_ = new QComboBox;
    cBind_->setEditable(true);
    cBind_->addItems({"", "timer_period", "poll_mask"});
    cBindRow_ = cBind_;
    f->addRow(tr("Signal (bind)"), cBind_);
    cBytes_ = new QSpinBox;
    cBytes_->setRange(1, 4);
    cBytesRow_ = cBytes_;
    f->addRow(tr("Bytes of the signal"), cBytes_);
    cConst_ = new QLineEdit;
    cConstRow_ = cConst_;
    f->addRow(tr("Constant"), cConst_);
    cBitsHelp_ = new QLabel;
    cBitsHelp_->setWordWrap(true);
    v->addWidget(cBitsHelp_);
    cBits_ = new QTableWidget(8, 3);
    cBits_->setObjectName("hwBits");
    cBits_->setHorizontalHeaderLabels({tr("Bit"), tr("Simulator: action / expression"), tr("Assembler role (.csrbit)")});
    cBits_->verticalHeader()->hide();
    cBits_->horizontalHeader()->setStretchLastSection(true);
    cBits_->setColumnWidth(0, 40);
    cBits_->setColumnWidth(1, 300);
    cBits_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    const QStringList actions = actionNames();
    for (int b = 0; b < 8; b++) {
        auto* num = new QTableWidgetItem(QString::number(b));
        num->setFlags(Qt::ItemIsEnabled);
        cBits_->setItem(b, 0, num);
        auto* act = new QComboBox;
        act->setEditable(true);
        act->addItem(QString());
        act->addItems(actions);
        cBits_->setCellWidget(b, 1, act);
        auto* role = new QComboBox;
        for (const char* r : kRoleNames) role->addItem(r[0] ? q(r) : tr("(none)"), q(r));
        cBits_->setCellWidget(b, 2, role);
        connect(act, &QComboBox::editTextChanged, this, [this, b](const QString& t) {
            if (loading_) return;
            Sel c = current();
            if (c.kind != Kind::Csr || c.index < 0) return;
            hw_.csrs[c.index].bit[b] = s(t.trimmed());
            edited();
        });
        connect(role, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, b, role](int) {
            if (loading_) return;
            Sel c = current();
            if (c.kind != Kind::Csr || c.index < 0) return;
            hw_.csrs[c.index].role[b] = s(role->currentData().toString());
            edited();
        });
    }
    v->addWidget(cBits_, 1);
    auto cur = [this]() -> asmcore::HwCsr* { Sel c = current(); return c.kind == Kind::Csr && c.index >= 0 ? &hw_.csrs[c.index] : nullptr; };
    connect(cName_, &QLineEdit::textEdited, this, [this, cur](const QString& t) { if (loading_ || !cur()) return; cur()->name = s(t.trimmed()); edited(); });
    connect(cDesc_, &QLineEdit::textEdited, this, [this, cur](const QString& t) { if (loading_ || !cur()) return; cur()->description = s(t); edited(); });
    connect(cAddr_, &QLineEdit::textEdited, this, [this, cur](const QString& t) {
        if (loading_ || !cur()) return;
        long long a;
        cur()->addr = parseNumber(t, a) ? (int)a : -1;
        edited();
    });
    connect(cKind_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, cur](int) {
        if (loading_ || !cur()) return;
        cur()->kind = s(cKind_->currentData().toString());
        load(current());                                   // rows and the bit column depend on the kind
        edited();
    });
    connect(cSim_, &QCheckBox::toggled, this, [this, cur](bool on) { if (loading_ || !cur()) return; cur()->simulated = on; edited(); });
    connect(cReset_, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, cur](int x) { if (loading_ || !cur()) return; cur()->reset = x; edited(); });
    connect(cBytes_, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, cur](int x) { if (loading_ || !cur()) return; cur()->bytes = x; edited(); });
    connect(cBind_, &QComboBox::editTextChanged, this, [this, cur](const QString& t) { if (loading_ || !cur()) return; cur()->bind = s(t.trimmed()); edited(); });
    connect(cConst_, &QLineEdit::textEdited, this, [this, cur](const QString& t) { if (loading_ || !cur()) return; long long a = 0; parseNumber(t, a); cur()->constVal = a; edited(); });
    return w;
}

QWidget* HardwareDesigner::buildDevice() {
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    auto* f = new QFormLayout;
    v->addLayout(f);
    dName_ = new QLineEdit;
    dName_->setObjectName("hwDName");
    dSymbol_ = new QLineEdit;
    dSymbol_->setPlaceholderText(tr("(default DEV_<NAME>)"));
    dAddr_ = new QLineEdit;
    dAddr_->setObjectName("hwDAddr");
    dAddr_->setPlaceholderText("0x00 .. 0x7F");
    dIndex_ = new QComboBox;
    dIndex_->addItem(tr("(not in the DeviceMap)"), -1);
    for (int i = 0; i < 8; i++) dIndex_->addItem(tr("DeviceMap entry %1").arg(i), i);
    dKind_ = new QComboBox;
    dKind_->setObjectName("hwDKind");
    dKind_->addItems(deviceKinds());
    dSim_ = new QCheckBox(tr("Simulate this device (untick: the DeviceMap entry exists for the assembler, the simulator answers NACK)"));
    dDesc_ = new QLineEdit;
    f->addRow(tr("Name"), dName_);
    f->addRow(tr("DeviceMap name (EXEC_XFER dev=...)"), dSymbol_);
    f->addRow(tr("I2C address (7 bit)"), dAddr_);
    f->addRow(tr("DeviceMap"), dIndex_);
    f->addRow(tr("Kind"), dKind_);
    dSensor_ = new QComboBox;
    dSensor_->setObjectName("hwDSensor");
    dSensor_->setToolTip(tr("The sensor this device is. A virtual device takes its fields, generators and identity register from the definition (rows of its own "
                            "win); every device gets register names DEVICE_FIELD in the generated definitions."));
    f->addRow(tr("Sensor definition"), dSensor_);
    f->addRow(QString(), dSim_);
    f->addRow(tr("Description"), dDesc_);
    auto* help = new QLabel(tr("What the device returns (the simulator's scripted device):\n"
                               "reg  A = v1, v2, ...  reads of register A return these in turn, then stay on the last\n"
                               "regseq A = ...  the same, but cycling\n"
                               "block A = b0 b1 b2 ...  consecutive registers from A\n"
                               "default, nack, write_nack, extra_cycles: whole-device behaviour"));
    help->setWordWrap(true);
    v->addWidget(help);
    auto* vhelp = new QLabel(tr("Virtual I2C module (made-up values; docs/SIM.md section 4b):\n"
                                "init A = b0 b1 ...  register contents; readonly A / w1c A = bit mask\n"
                                "field NAME = A s16be scale=0.01 unit=C  where a value sits and how it is coded\n"
                                "gen NAME = fixed | ramp | sine | noise | random | table ... (terms joined with +)\n"
                                "measure = continuous period=N | on_write A delay=N, with ready=A:bit\n"
                                "fault nack_every / stuck / jump; seed, autoinc, default, extra_cycles"));
    vhelp->setObjectName("hwVirtualHelp");
    vhelp->setWordWrap(true);
    v->addWidget(vhelp);
    dHelp_ = help;
    dVirtualHelp_ = vhelp;
    dRegs_ = new QTableWidget(0, 3);
    dRegs_->setObjectName("hwRegs");
    dRegs_->setHorizontalHeaderLabels({tr("Type"), tr("Register / name"), tr("Values")});
    dRegs_->horizontalHeader()->setStretchLastSection(true);
    dRegs_->setColumnWidth(0, 130);
    dRegs_->setColumnWidth(1, 90);
    dRegs_->verticalHeader()->hide();
    v->addWidget(dRegs_, 1);
    auto* bar = new QHBoxLayout;
    auto* addReg = new QPushButton(tr("Add row"));
    addReg->setObjectName("hwRegAdd");
    auto* delReg = new QPushButton(tr("Remove row"));
    bar->addWidget(addReg);
    bar->addWidget(delReg);
    bar->addStretch(1);
    v->addLayout(bar);
    auto cur = [this]() -> asmcore::HwDevice* { Sel c = current(); return c.kind == Kind::Device && c.index >= 0 ? &hw_.devices[c.index] : nullptr; };
    // table -> keys
    auto store = [this, cur] {
        if (loading_ || !cur()) return;
        cur()->keys.clear();
        for (int r = 0; r < dRegs_->rowCount(); r++) {
            auto* type = qobject_cast<QComboBox*>(dRegs_->cellWidget(r, 0));
            if (!type) continue;
            const QString t = type->currentText();
            QString key = t;
            if (keyHasAddress(t)) key += " " + (dRegs_->item(r, 1) ? dRegs_->item(r, 1)->text().trimmed() : QString());
            cur()->keys.push_back({s(key), s(dRegs_->item(r, 2) ? dRegs_->item(r, 2)->text().trimmed() : QString())});
        }
        edited();
    };
    auto addRow = [this, store, cur](const QString& type, const QString& addr, const QString& values) {
        const int r = dRegs_->rowCount();
        dRegs_->insertRow(r);
        auto* c = new QComboBox;
        c->addItems(devKeyTypes(cur() ? cur()->kind : std::string("scripted")));
        if (c->findText(type) < 0) c->addItem(type);    // not a type of this kind: kept as it is, never silently changed
        c->setCurrentText(type);
        dRegs_->setCellWidget(r, 0, c);
        auto* a = new QTableWidgetItem(addr);
        if (!keyHasAddress(type)) a->setFlags(Qt::NoItemFlags);
        dRegs_->setItem(r, 1, a);
        dRegs_->setItem(r, 2, new QTableWidgetItem(values));
        connect(c, &QComboBox::currentTextChanged, this, [this, c, store](const QString& t) {
            for (int row = 0; row < dRegs_->rowCount(); row++)                      // rows move when others are removed: find this one
                if (dRegs_->cellWidget(row, 0) == c)
                    if (auto* a2 = dRegs_->item(row, 1)) a2->setFlags(keyHasAddress(t) ? (Qt::ItemIsEnabled | Qt::ItemIsEditable | Qt::ItemIsSelectable) : Qt::NoItemFlags);
            store();
        });
    };
    connect(dRegs_, &QTableWidget::itemChanged, this, [store](QTableWidgetItem*) { store(); });
    connect(addReg, &QPushButton::clicked, this, [this, addRow, store, cur] {
        if (loading_) return;
        if (cur() && cur()->kind == "virtual") addRow("init", "0x00", "0x00");
        else addRow("reg", "0x00", "0x00");
        store();
    });
    connect(delReg, &QPushButton::clicked, this, [this, store] { if (loading_) return; int r = dRegs_->currentRow(); if (r >= 0) { dRegs_->removeRow(r); store(); } });
    connect(dName_, &QLineEdit::textEdited, this, [this, cur](const QString& t) {
        if (loading_ || !cur()) return;
        const std::string old = cur()->name;
        cur()->name = s(t.trimmed());
        for (asmcore::HwDataSource& d : hw_.dataSources) if (d.device == old) d.device = cur()->name;     // (its data source follows the name)
        edited();
    });
    connect(dSymbol_, &QLineEdit::textEdited, this, [this, cur](const QString& t) { if (loading_ || !cur()) return; cur()->symbol = s(t.trimmed()); edited(); });
    connect(dDesc_, &QLineEdit::textEdited, this, [this, cur](const QString& t) { if (loading_ || !cur()) return; cur()->description = s(t); edited(); });
    connect(dAddr_, &QLineEdit::textEdited, this, [this, cur](const QString& t) { if (loading_ || !cur()) return; long long a; cur()->addr = parseNumber(t, a) ? (int)a : -1; edited(); });
    connect(dIndex_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, cur](int) { if (loading_ || !cur()) return; cur()->index = dIndex_->currentData().toInt(); edited(); });
    connect(dKind_, &QComboBox::currentTextChanged, this, [this, cur](const QString& t) {
        if (loading_ || !cur()) return;
        cur()->kind = s(t);
        edited();
        load(current());                                  // the row types and the help follow the kind
    });
    connect(dSim_, &QCheckBox::toggled, this, [this, cur](bool on) { if (loading_ || !cur()) return; cur()->simulated = on; edited(); });
    connect(dSensor_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, cur](int) {
        if (loading_ || !cur()) return;
        cur()->sensor = s(dSensor_->currentData().toString());
        if (const asmcore::HwSensor* sn = hw_.findSensor(cur()->sensor))         // the definition's default address
            if (sn->addr >= 0) { cur()->addr = sn->addr; dAddr_->setText(hex(sn->addr, 2)); }
        edited();
    });
    addRowFn_ = addRow;                                  // load() fills the table with it
    return w;
}

QWidget* HardwareDesigner::buildSensor() {
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    auto* f = new QFormLayout;
    v->addLayout(f);
    snName_ = new QLineEdit;
    snName_->setObjectName("hwSnName");
    snType_ = new QComboBox;
    snType_->setObjectName("hwSnType");
    snType_->setEditable(true);
    snType_->addItems({tr("Gyroscope"), tr("Accelerometer"), tr("Temperature"), tr("Humidity"), tr("Pressure"), tr("Light"), tr("Distance"), tr("Magnetometer")});
    snUnit_ = new QLineEdit;
    snUnit_->setObjectName("hwSnUnit");
    snUnit_->setPlaceholderText(tr("e.g. dps, degC, %RH (no spaces)"));
    snAddr_ = new QLineEdit;
    snAddr_->setObjectName("hwSnAddr");
    snAddr_->setPlaceholderText(tr("0x00 .. 0x7F (optional)"));
    snIdReg_ = new QLineEdit;
    snIdReg_->setObjectName("hwSnIdReg");
    snIdReg_->setPlaceholderText(tr("register (optional)"));
    snIdValue_ = new QLineEdit;
    snIdValue_->setObjectName("hwSnIdValue");
    snIdValue_->setPlaceholderText(tr("value it reads"));
    auto* idRow = new QHBoxLayout;
    idRow->addWidget(snIdReg_);
    idRow->addWidget(new QLabel(":"));
    idRow->addWidget(snIdValue_);
    snDesc_ = new QLineEdit;
    f->addRow(tr("Name"), snName_);
    f->addRow(tr("Type"), snType_);
    f->addRow(tr("Output unit"), snUnit_);
    f->addRow(tr("Default I2C address"), snAddr_);
    f->addRow(tr("Identity register (WHO_AM_I)"), idRow);
    f->addRow(tr("Description"), snDesc_);
    auto* help = new QLabel(tr("A sensor you define (there is no built-in list; lib/sensors has examples). Fields: where each value sits, how it is coded and its unit "
                               "(empty = the output unit); the value = raw x scale + offset. The default generator is what a virtual I2C module made from this "
                               "definition produces (docs/SIM.md section 4b). A device that names this definition gets register names DEVICE_FIELD."));
    help->setWordWrap(true);
    v->addWidget(help);
    snFields_ = new QTableWidget(0, 7);
    snFields_->setObjectName("hwSnFields");
    snFields_->setHorizontalHeaderLabels({tr("Field"), tr("Register"), tr("Format"), tr("Scale"), tr("Offset"), tr("Unit"), tr("Default generator")});
    snFields_->horizontalHeader()->setStretchLastSection(true);
    snFields_->verticalHeader()->hide();
    v->addWidget(snFields_, 1);
    auto* bar = new QHBoxLayout;
    auto* addF = new QPushButton(tr("Add field"));
    addF->setObjectName("hwSnFieldAdd");
    auto* delF = new QPushButton(tr("Remove field"));
    auto* exp = new QPushButton(tr("Export to lib/sensors..."));
    exp->setObjectName("hwSnExport");
    exp->setToolTip(tr("Writes NAME.achw (this definition) and NAME.inc (its register names) into a folder, by default lib/sensors"));
    bar->addWidget(addF);
    bar->addWidget(delF);
    bar->addStretch(1);
    bar->addWidget(exp);
    v->addLayout(bar);
    auto* kl = new QLabel(tr("Other keys for the virtual I2C module, one per line (measure = ..., init A = ..., readonly A = ..., w1c A = ..., default, autoinc, seed):"));
    kl->setWordWrap(true);
    v->addWidget(kl);
    snKeys_ = new QPlainTextEdit;
    snKeys_->setObjectName("hwSnKeys");
    snKeys_->setMaximumHeight(80);
    v->addWidget(snKeys_);

    auto cur = [this]() -> asmcore::HwSensor* { Sel c = current(); return c.kind == Kind::Sensor && c.index >= 0 ? &hw_.sensors[c.index] : nullptr; };
    auto text = [this](int r, int col) { return snFields_->item(r, col) ? snFields_->item(r, col)->text().trimmed() : QString(); };
    auto store = [this, cur, text] {
        if (loading_ || !cur()) return;
        cur()->fields.clear();
        for (int r = 0; r < snFields_->rowCount(); r++) {
            asmcore::HwSensorField fl;
            fl.name = s(text(r, 0));
            long long a = 0;
            fl.reg = parseNumber(text(r, 1), a) ? (int)a : -1;
            if (auto* c = qobject_cast<QComboBox*>(snFields_->cellWidget(r, 2))) fl.format = s(c->currentText());
            fl.scale = s(text(r, 3));
            fl.offset = s(text(r, 4));
            fl.unit = s(text(r, 5));
            fl.gen = s(text(r, 6));
            cur()->fields.push_back(fl);
        }
        edited();
    };
    connect(snFields_, &QTableWidget::itemChanged, this, [store](QTableWidgetItem*) { store(); });
    connect(addF, &QPushButton::clicked, this, [this, cur] {
        if (loading_ || !cur()) return;
        asmcore::HwSensorField fl;
        fl.name = "value" + std::to_string(cur()->fields.size() + 1);
        fl.format = "u16be";
        cur()->fields.push_back(fl);
        loadSensorFields(*cur());
        edited();
    });
    connect(delF, &QPushButton::clicked, this, [this, cur] {
        const int r = snFields_->currentRow();
        if (loading_ || !cur() || r < 0 || r >= (int)cur()->fields.size()) return;
        cur()->fields.erase(cur()->fields.begin() + r);
        loadSensorFields(*cur());
        edited();
    });
    connect(exp, &QPushButton::clicked, this, [this] { exportSensorAsk(); });
    connect(snName_, &QLineEdit::textEdited, this, [this, cur](const QString& t) {
        if (loading_ || !cur()) return;
        const std::string old = cur()->name, now = s(t.trimmed());
        for (auto& d : hw_.devices) if (d.sensor == old) d.sensor = now;        // the devices that name it follow
        cur()->name = now;
        edited();
    });
    connect(snType_, &QComboBox::editTextChanged, this, [this, cur](const QString& t) { if (loading_ || !cur()) return; cur()->type = s(t.trimmed()); edited(); });
    connect(snUnit_, &QLineEdit::textEdited, this, [this, cur](const QString& t) { if (loading_ || !cur()) return; cur()->unit = s(t.trimmed()); edited(); });
    connect(snDesc_, &QLineEdit::textEdited, this, [this, cur](const QString& t) { if (loading_ || !cur()) return; cur()->description = s(t); edited(); });
    connect(snAddr_, &QLineEdit::textEdited, this, [this, cur](const QString& t) { if (loading_ || !cur()) return; long long a; cur()->addr = parseNumber(t, a) ? (int)a : -1; edited(); });
    auto idEdit = [this, cur] {
        if (loading_ || !cur()) return;
        long long r = 0, v2 = 0;
        const bool hasReg = parseNumber(snIdReg_->text(), r);
        cur()->idReg = hasReg ? (int)r : -1;
        cur()->idValue = hasReg ? (parseNumber(snIdValue_->text(), v2) ? (int)v2 : 0) : -1;
        edited();
    };
    connect(snIdReg_, &QLineEdit::textEdited, this, idEdit);
    connect(snIdValue_, &QLineEdit::textEdited, this, idEdit);
    connect(snKeys_, &QPlainTextEdit::textChanged, this, [this, cur] {
        if (loading_ || !cur()) return;
        cur()->keys.clear();
        for (const QString& line : snKeys_->toPlainText().split('\n')) {
            const int eq = line.indexOf('=');
            if (eq < 0) continue;
            cur()->keys.push_back({s(line.left(eq).trimmed().toLower()), s(line.mid(eq + 1).trimmed())});
        }
        edited();
    });
    return w;
}

void HardwareDesigner::loadSensorFields(const asmcore::HwSensor& sn) {
    const bool was = loading_;
    loading_ = true;
    snFields_->blockSignals(true);
    snFields_->setRowCount(0);
    for (const asmcore::HwSensorField& fl : sn.fields) {
        const int r = snFields_->rowCount();
        snFields_->insertRow(r);
        snFields_->setItem(r, 0, new QTableWidgetItem(q(fl.name)));
        snFields_->setItem(r, 1, new QTableWidgetItem(fl.reg >= 0 ? hex(fl.reg, fl.reg > 0xFF ? 4 : 2) : QString()));
        auto* c = new QComboBox;
        for (const char* x : kFieldFormats) c->addItem(x);
        if (c->findText(q(fl.format)) < 0) c->addItem(q(fl.format));          // kept as it is; the problems list says what is wrong
        c->setCurrentText(q(fl.format));
        snFields_->setCellWidget(r, 2, c);
        connect(c, &QComboBox::currentTextChanged, this, [this, c](const QString& t) {
            Sel cs = current();
            if (loading_ || cs.kind != Kind::Sensor || cs.index < 0) return;
            for (int row = 0; row < snFields_->rowCount(); row++)
                if (snFields_->cellWidget(row, 2) == c && row < (int)hw_.sensors[cs.index].fields.size()) hw_.sensors[cs.index].fields[row].format = s(t);
            edited();
        });
        snFields_->setItem(r, 3, new QTableWidgetItem(q(fl.scale)));
        snFields_->setItem(r, 4, new QTableWidgetItem(q(fl.offset)));
        snFields_->setItem(r, 5, new QTableWidgetItem(q(fl.unit)));
        snFields_->setItem(r, 6, new QTableWidgetItem(q(fl.gen)));
    }
    snFields_->resizeColumnsToContents();
    snFields_->blockSignals(false);
    loading_ = was;
}

QString HardwareDesigner::sensorLibrary() const {
    const QString home = installHome();                      // ACIDE_HOME first (resource_dirs.h), then up from the program
    if (!home.isEmpty()) {
        const std::string atHome = findSensorLibrary(*ctx_.workspace.fileSystem(), s(home));
        if (!atHome.empty()) return q(atHome);
    }
    return q(findSensorLibrary(*ctx_.workspace.fileSystem(), s(QCoreApplication::applicationDirPath())));
}

bool HardwareDesigner::importSensorFile(const QString& path, QStringList* replaced, QString* error) {
    if (!loaded_) return false;
    std::vector<asmcore::HwSensor> in;
    std::vector<std::string> errs;
    if (!readSensorFile(*ctx_.workspace.fileSystem(), s(path), in, errs)) {
        if (error) *error = q(errs.empty() ? std::string() : errs[0]);
        return false;
    }
    const std::vector<std::string> rep = mergeSensors(hw_, in);
    if (replaced) for (auto& n : rep) *replaced << q(n);
    int idx = 0;
    for (size_t i = 0; i < hw_.sensors.size(); i++) if (hw_.sensors[i].name == in.back().name) idx = (int)i;
    fillTree({Kind::Sensor, idx});
    refresh();
    return true;
}

bool HardwareDesigner::exportSensorTo(const QString& name, const QString& dir, QString* error) {
    const asmcore::HwSensor* sn = hw_.findSensor(s(name));
    if (!sn) { if (error) *error = tr("There is no sensor definition called %1").arg(name); return false; }
    std::string e;
    if (!exportSensor(*ctx_.workspace.fileSystem(), s(dir), *sn, e)) { if (error) *error = q(e); return false; }
    return true;
}

void HardwareDesigner::importSensorAsk() {
    if (!loaded_) return;
    const QString path = QFileDialog::getOpenFileName(this, tr("Import sensor definition"), sensorLibrary(), tr("Hardware description (*.achw)"));
    if (path.isEmpty()) return;
    std::vector<asmcore::HwSensor> in;
    std::vector<std::string> errs;
    if (!readSensorFile(*ctx_.workspace.fileSystem(), s(path), in, errs)) {
        QMessageBox::warning(this, tr("Import sensor definition"), q(errs.empty() ? std::string() : errs[0]));
        return;
    }
    QStringList clash;
    for (auto& x : in) if (hw_.findSensor(x.name)) clash << q(x.name);
    if (!clash.isEmpty() && QMessageBox::question(this, tr("Import sensor definition"),
                                                  tr("This description already has %1. Replace it with the imported definition?").arg(clash.join(", "))) != QMessageBox::Yes)
        return;
    QString err;
    if (!importSensorFile(path, nullptr, &err)) QMessageBox::warning(this, tr("Import sensor definition"), err);
}

void HardwareDesigner::exportSensorAsk() {
    Sel c = current();
    if (c.kind != Kind::Sensor || c.index < 0) return;
    const QString name = q(hw_.sensors[c.index].name);
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Export sensor definition"), sensorLibrary());
    if (dir.isEmpty()) return;
    if (QFileInfo::exists(dir + "/" + name + ".achw") &&
        QMessageBox::question(this, tr("Export sensor definition"), tr("%1.achw already exists in this folder. Replace it?").arg(name)) != QMessageBox::Yes)
        return;
    QString err;
    if (!exportSensorTo(name, dir, &err)) QMessageBox::warning(this, tr("Export sensor definition"), err);
}

QWidget* HardwareDesigner::buildService() {
    auto* w = new QWidget;
    auto* f = new QFormLayout(w);
    sName_ = new QLineEdit;
    sName_->setObjectName("hwSName");
    sId_ = new QSpinBox;
    sId_->setObjectName("hwSId");
    sId_->setRange(0, 255);
    sLen_ = new QSpinBox;
    sLen_->setRange(0, 64);
    sLen_->setSpecialValueText(tr("not declared"));
    sWire_ = new QComboBox;
    sWire_->addItem(tr("not declared"), "?");
    sWire_->addItem(tr("big - high byte first (as the sensor sends it)"), "B");
    sWire_->addItem(tr("little - low byte first"), "L");
    sDesc_ = new QLineEdit;
    f->addRow(tr("Name"), sName_);
    f->addRow(tr("Service id (1..15)"), sId_);
    f->addRow(tr("Payload bytes"), sLen_);
    f->addRow(tr("Byte order on the wire"), sWire_);
    f->addRow(tr("Description"), sDesc_);
    auto* help = new QLabel(tr("The contract between Peri and Main for one result: which id identifies it, how many bytes it carries and in which order a multi-byte value "
                               "arrives. With it the assembler checks the publish and consume lengths and warns when a high-byte-first value goes into the ALU unswapped."));
    help->setWordWrap(true);
    f->addRow(help);
    auto cur = [this]() -> asmcore::HwService* { Sel c = current(); return c.kind == Kind::Service && c.index >= 0 ? &hw_.services[c.index] : nullptr; };
    connect(sName_, &QLineEdit::textEdited, this, [this, cur](const QString& t) { if (loading_ || !cur()) return; cur()->name = s(t.trimmed()); edited(); });
    connect(sDesc_, &QLineEdit::textEdited, this, [this, cur](const QString& t) { if (loading_ || !cur()) return; cur()->description = s(t); edited(); });
    connect(sId_, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, cur](int x) { if (loading_ || !cur()) return; cur()->id = x; edited(); });
    connect(sLen_, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, cur](int x) { if (loading_ || !cur()) return; cur()->len = x == 0 ? -1 : x; edited(); });
    connect(sWire_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, cur](int) { if (loading_ || !cur()) return; cur()->wire = sWire_->currentData().toString().at(0).toLatin1(); edited(); });
    return w;
}

// ---- device data sources (docs/EDGE_SENSORS.md 10.3.1, W-9b / W-9g) ------------------------------------------------------------------
QWidget* HardwareDesigner::buildSources() {
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    auto* help = new QLabel(tr("Where the simulation gets each device's answers. 'Simulator model' is the device as described (scripted or virtual I2C module). "
                               "'Live' sends Peri's transactions to a real sensor through a connection (a CH341 USB-to-I2C adapter, Windows). "
                               "'Replay' answers from a recording (.rec) of an earlier session, in order. "
                               "This only changes how the IDE simulates: the generated files do not use it (asmsim replays with --replay). Which adapter (index) "
                               "a connection uses is a setting of this PC, not of the project."));
    help->setWordWrap(true);
    v->addWidget(help);
    v->addWidget(new QLabel("<b>" + tr("Connections (adapters)") + "</b>"));
    srcConns_ = new QTableWidget(0, 6);
    srcConns_->setObjectName("hwConnections");
    srcConns_->setHorizontalHeaderLabels({tr("Name"), tr("Type"), tr("Adapter (this PC)"), tr("I2C kHz"), tr("Description"), tr("State")});
    if (ctx_.adapters) {                                                  // the adapter list changes as adapters are plugged in and pulled out
        watchConns_.reset(new ConnectionBag());
        watchConns_->add(ctx_.adapters->changed, [this] { refreshAdapterCells(); });
    }
    srcConns_->horizontalHeader()->setStretchLastSection(true);
    srcConns_->verticalHeader()->setVisible(false);
    srcConns_->setSelectionBehavior(QAbstractItemView::SelectRows);
    srcConns_->setSelectionMode(QAbstractItemView::SingleSelection);
    v->addWidget(srcConns_, 1);
    auto* cb = new QHBoxLayout;
    auto* addC = new QPushButton(tr("Add connection"));
    addC->setObjectName("hwAddConnection");
    auto* delC = new QPushButton(tr("Remove connection"));
    delC->setObjectName("hwRemoveConnection");
    auto* test = new QPushButton(tr("Test connection"));
    test->setObjectName("hwTestConnection");
    test->setToolTip(tr("Opens the adapter and reads the identity register (WHO_AM_I) of the first device on this connection, or register 0x00"));
    auto* scan = new QPushButton(tr("Scan the bus"));
    scan->setObjectName("hwScanBus");
    scan->setToolTip(tr("Tries every address 0x08..0x77 of the selected connection and reads the identity register of each sensor definition; "
                        "only register pointers are written"));
    cb->addWidget(addC);
    cb->addWidget(delC);
    cb->addWidget(test);
    cb->addWidget(scan);
    cb->addStretch(1);
    v->addLayout(cb);
    srcTest_ = new QLabel;
    srcTest_->setObjectName("hwTestResult");
    srcTest_->setWordWrap(true);
    srcTest_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    v->addWidget(srcTest_);
    srcScan_ = new QTableWidget(0, 4);
    srcScan_->setObjectName("hwScanResults");
    srcScan_->setHorizontalHeaderLabels({tr("Address"), tr("Read"), tr("Looks like"), tr("Use for device")});
    srcScan_->horizontalHeader()->setStretchLastSection(true);
    srcScan_->verticalHeader()->setVisible(false);
    srcScan_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    srcScan_->setVisible(false);
    v->addWidget(srcScan_, 1);
    connect(scan, &QPushButton::clicked, this, [this] { scanConnection(std::max(0, srcConns_->currentRow())); });
    auto* nack = new QLabel(tr("A CH341 cannot see a NACK: a sensor that is not connected reads 0xFF and the NACK path of Peri cannot be tested with it "
                               "(use the virtual module's fault injection for that). Set the module to I2C mode and 3.3 V for a 3.3 V sensor."));
    nack->setWordWrap(true);
    nack->setStyleSheet("color:#9a6700;");
    v->addWidget(nack);
    v->addWidget(new QLabel("<b>" + tr("Devices and their data source") + "</b>"));
    srcDevs_ = new QTableWidget(0, 5);
    srcDevs_->setObjectName("hwSources");
    srcDevs_->setHorizontalHeaderLabels({tr("Device"), tr("Source"), tr("Connection / recording"), tr("Address on the real bus"), tr("When the run differs")});
    srcDevs_->horizontalHeaderItem(4)->setToolTip(tr("What happens when the program sends a transaction the recording does not have next (a replay, or a live device "
                                                     "after going back): stop with an error, go on with the simulator model, or (live) ask the real sensor again"));
    srcDevs_->horizontalHeader()->setStretchLastSection(true);
    srcDevs_->verticalHeader()->setVisible(false);
    v->addWidget(srcDevs_, 1);
    auto* record = new QCheckBox(tr("Record what the real sensors answer (a .rec file in the output folder, written every time the simulation stops)"));
    record->setObjectName("hwRecordLive");
    record->setToolTip(tr("A setting of this PC. Going back in a live session never asks the sensor again for what it already answered, recorded on disk or not."));
    record->setChecked(ctx_.debugger.recordLive());
    connect(record, &QCheckBox::toggled, this, [this](bool on) { ctx_.debugger.setRecordLive(on); });
    v->addWidget(record);

    connect(addC, &QPushButton::clicked, this, [this] { addConnection(); });
    connect(delC, &QPushButton::clicked, this, [this] {
        const int r = srcConns_->currentRow();
        if (r < 0 || r >= (int)hw_.connections.size()) return;
        const std::string n = hw_.connections[r].name;
        hw_.connections.erase(hw_.connections.begin() + r);
        hw_.dataSources.erase(std::remove_if(hw_.dataSources.begin(), hw_.dataSources.end(), [&](const asmcore::HwDataSource& d) { return d.connection == n; }), hw_.dataSources.end());
        edited();
        loadSources();
    });
    connect(test, &QPushButton::clicked, this, [this] { testConnection(std::max(0, srcConns_->currentRow())); });
    connect(srcConns_, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* it) {
        if (loading_ || !it || it->row() >= (int)hw_.connections.size()) return;
        asmcore::HwConnection& c = hw_.connections[it->row()];
        if (it->column() == 0) {
            const std::string old = c.name;
            c.name = s(it->text().trimmed());
            for (asmcore::HwDataSource& d : hw_.dataSources) if (d.connection == old) d.connection = c.name;
            const adapters::AdapterPick was = ctx_.debugger.livePick(old);
            if (was.index != 0 || !was.serial.empty()) ctx_.debugger.setLivePick(c.name, was);
            edited();
            QTimer::singleShot(0, this, [this] { loadSourceDevices(); });
        } else if (it->column() == 4) {
            c.description = s(it->text());
            edited();
        }
    });
    connect(srcDevs_, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* it) {
        if (loading_ || !it || it->column() != 3) return;
        const std::string dev = s(srcDevs_->item(it->row(), 0) ? srcDevs_->item(it->row(), 0)->text() : QString());
        for (asmcore::HwDataSource& d : hw_.dataSources) {
            if (d.device != dev || d.source != "live") continue;
            const QString t = it->text().trimmed();
            bool ok = false;
            const int a = t.startsWith("0x", Qt::CaseInsensitive) ? t.mid(2).toInt(&ok, 16) : t.toInt(&ok);
            d.addr = t.isEmpty() || !ok ? -1 : a;
            edited();
        }
    });
    return w;
}

void HardwareDesigner::loadSources() {
    const bool was = loading_;
    loading_ = true;
    srcConns_->setRowCount((int)hw_.connections.size());
    for (size_t i = 0; i < hw_.connections.size(); i++) {
        const asmcore::HwConnection& c = hw_.connections[i];
        const int row = (int)i;
        srcConns_->setItem(row, 0, new QTableWidgetItem(q(c.name)));
        auto* type = new QComboBox;
        for (const asmcore::HwConnectionType& t : asmcore::hwConnectionTypes()) type->addItem(q(t.name));
        if (type->findText(q(c.type)) < 0) type->addItem(q(c.type));
        type->setCurrentText(q(c.type));
        srcConns_->setCellWidget(row, 1, type);
        connect(type, &QComboBox::currentTextChanged, this, [this, row](const QString& t) {
            if (loading_ || row >= (int)hw_.connections.size()) return;
            hw_.connections[row].type = s(t);
            edited();
            QTimer::singleShot(0, this, [this] { loadSources(); });       // its adapters and speeds are the new type's
        });
        auto* speed = new QComboBox;
        const asmcore::HwConnectionType* ct = asmcore::findHwConnectionType(c.type);
        for (int k : ct ? ct->speeds : std::vector<int>{20, 100, 400, 750}) speed->addItem(QString::number(k), k);
        if (speed->findData(c.speed) < 0) speed->addItem(QString::number(c.speed), c.speed);
        speed->setCurrentIndex(speed->findData(c.speed));
        srcConns_->setCellWidget(row, 3, speed);
        connect(speed, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, row, speed](int) {
            if (loading_ || row >= (int)hw_.connections.size()) return;
            hw_.connections[row].speed = speed->currentData().toInt();
            edited();
        });
        srcConns_->setItem(row, 4, new QTableWidgetItem(q(c.description)));
    }
    refreshAdapterCells();
    srcConns_->resizeColumnsToContents();
    loading_ = was;
    loadSourceDevices();
}

// Column 2: the adapters of the connection's type plugged into this PC (by serial number when they have one: the connection then finds that
// adapter wherever it is plugged in), the serial number it is bound to when that adapter is not plugged in, and the indexes. Column 5: the
// state of the adapter it uses. Both are local (IDE settings live.serial.* / live.index.*), not in the project.
void HardwareDesigner::refreshAdapterCells() {
    if (!srcConns_) return;
    const bool was = loading_;
    loading_ = true;
    for (int row = 0; row < (int)hw_.connections.size() && row < srcConns_->rowCount(); row++) {
        const asmcore::HwConnection& c = hw_.connections[(size_t)row];
        const adapters::AdapterPick pick = ctx_.debugger.livePick(c.name);
        const asmcore::HwConnectionType* ct = asmcore::findHwConnectionType(c.type);
        auto* box = new QComboBox;
        box->setObjectName("hwAdapterChoice");
        box->setToolTip(tr("Which adapter of this type on this PC. One with a serial number is found by it wherever it is plugged in; otherwise by "
                           "its index (0 = the first one plugged in). Kept in the IDE settings, not in the project."));
        std::vector<bool> indexListed((size_t)(ct ? ct->maxIndex : 3) + 1, false);
        bool serialListed = false;
        if (ctx_.adapters) {
            for (const adapters::AdapterStatus& st : ctx_.adapters->adaptersOf(c.type)) {
                const adapters::AdapterInfo& a = st.info;
                box->addItem(adapterName(a) + "  -  " + adapterStateText(st), QStringList{QString::number(a.id.index), q(a.id.serial)});
                if (a.id.serial.empty() && a.id.index >= 0 && a.id.index < (int)indexListed.size()) indexListed[(size_t)a.id.index] = true;
                if (!pick.serial.empty() && a.id.serial == pick.serial) serialListed = true;
            }
        }
        if (!pick.serial.empty() && !serialListed)
            box->addItem(tr("%1 (not plugged in)").arg(q(pick.serial)), QStringList{QString::number(pick.index), q(pick.serial)});
        for (int i = 0; i < (int)indexListed.size(); i++)
            if (!indexListed[(size_t)i]) box->addItem(tr("#%1 (by index)").arg(i), QStringList{QString::number(i), QString()});
        int cur = -1;
        for (int k = 0; k < box->count(); k++) {
            const QStringList d = box->itemData(k).toStringList();
            if (d.size() == 2 && d[1] == q(pick.serial) && (!pick.serial.empty() || d[0].toInt() == pick.index)) { cur = k; break; }
        }
        if (cur < 0) {                                                    // an index beyond the type's range (another type before)
            box->addItem(tr("#%1 (by index)").arg(pick.index), QStringList{QString::number(pick.index), QString()});
            cur = box->count() - 1;
        }
        box->setCurrentIndex(cur);
        srcConns_->setCellWidget(row, 2, box);
        connect(box, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, row, box](int) {
            if (loading_ || row >= (int)hw_.connections.size()) return;
            const QStringList d = box->currentData().toStringList();
            if (d.size() != 2) return;
            ctx_.debugger.setLivePick(hw_.connections[(size_t)row].name, adapters::AdapterPick(d[0].toInt(), s(d[1])));
            QTimer::singleShot(0, this, [this] { refreshAdapterCells(); });
        });
        QString state = "-";
        if (ctx_.adapters && ctx_.adapters->scanned()) {
            const auto pr = ctx_.adapters->problems().find(c.type);
            if (const adapters::AdapterStatus* st = ctx_.adapters->find(pick.idOf(c.type))) state = adapterStateText(*st);
            else if (pr != ctx_.adapters->problems().end()) state = tr("cannot be listed: %1").arg(q(pr->second));
            else state = tr("not plugged in");
        }
        auto* it = new QTableWidgetItem(state);
        it->setFlags(it->flags() & ~Qt::ItemIsEditable);
        srcConns_->setItem(row, 5, it);
    }
    loading_ = was;
}

QString HardwareDesigner::adapterRef(const asmcore::HwConnection& c) const {
    const adapters::AdapterPick p = ctx_.debugger.livePick(c.name);
    const asmcore::HwConnectionType* ct = asmcore::findHwConnectionType(c.type);
    const QString title = ct ? q(ct->title) : q(c.type).toUpper();
    return p.serial.empty() ? title + " #" + QString::number(p.index) : title + " " + q(p.serial);
}

void HardwareDesigner::loadSourceDevices() {
    const bool was = loading_;
    loading_ = true;
    std::vector<const asmcore::HwDevice*> devs;
    for (const asmcore::HwDevice& d : hw_.devices) if (d.simulated) devs.push_back(&d);       // (H-a: every device of the description that is simulated)
    srcDevs_->setRowCount((int)devs.size());
    for (size_t i = 0; i < devs.size(); i++) {
        const asmcore::HwDevice& d = *devs[i];
        const int row = (int)i;
        const std::string name = d.name;
        const asmcore::HwDataSource* ds = hw_.findDataSource(name);
        auto* n = new QTableWidgetItem(q(name));
        n->setFlags(n->flags() & ~Qt::ItemIsEditable);
        n->setToolTip(tr("%1 at %2, kind %3").arg(q(name)).arg(hex(d.addr, 2)).arg(q(d.kind)));
        srcDevs_->setItem(row, 0, n);
        const bool live = ds && ds->source == "live", replay = ds && ds->source == "replay";
        auto* src = new QComboBox;
        src->setObjectName(q("hwSource_" + name));
        src->addItem(d.kind == "virtual" ? tr("simulator (virtual I2C module)") : tr("simulator (scripted model)"), QString());
        src->addItem(tr("live (real sensor)"), QString("live"));
        src->addItem(tr("replay (a recording)"), QString("replay"));
        src->setCurrentIndex(live ? 1 : replay ? 2 : 0);
        srcDevs_->setCellWidget(row, 1, src);
        if (replay) {                                                            // the recording: a file next to the description (relative path)
            auto* box = new QWidget;
            auto* h = new QHBoxLayout(box);
            h->setContentsMargins(0, 0, 0, 0);
            auto* file = new QLineEdit(q(ds->file));
            file->setObjectName(q("hwReplayFile_" + name));
            file->setPlaceholderText(tr("recording (.rec)"));
            file->setToolTip(tr("Relative to the hardware description's folder"));
            auto* pick = new QToolButton;
            pick->setText("...");
            pick->setToolTip(tr("Choose a recording"));
            h->addWidget(file, 1);
            h->addWidget(pick);
            srcDevs_->setCellWidget(row, 2, box);
            connect(file, &QLineEdit::editingFinished, this, [this, name, file] {
                if (loading_) return;
                for (asmcore::HwDataSource& x : hw_.dataSources) if (x.device == name && x.file != s(file->text().trimmed())) { x.file = s(file->text().trimmed()); edited(); }
            });
            connect(pick, &QToolButton::clicked, this, [this, file] {
                const QString dir = QFileInfo(q(path_)).absolutePath();
                const QString f = QFileDialog::getOpenFileName(this, tr("Choose a recording"), dir, tr("Recordings (*.rec);;All files (*)"));
                if (f.isEmpty()) return;
                file->setText(QDir(dir).relativeFilePath(f));
                emit file->editingFinished();
            });
        } else {
            auto* conn = new QComboBox;
            for (const asmcore::HwConnection& c : hw_.connections) conn->addItem(q(c.name));
            if (live && conn->findText(q(ds->connection)) < 0) conn->addItem(q(ds->connection));
            if (live) conn->setCurrentText(q(ds->connection));
            conn->setEnabled(live);
            srcDevs_->setCellWidget(row, 2, conn);
            connect(conn, &QComboBox::currentTextChanged, this, [this, name](const QString& t) {
                if (loading_) return;
                for (asmcore::HwDataSource& x : hw_.dataSources) if (x.device == name) x.connection = s(t);
                edited();
            });
        }
        auto* addr = new QTableWidgetItem(live && ds->addr >= 0 ? hex(ds->addr, 2) : QString());
        addr->setToolTip(tr("Empty: the device's own address (%1). Set it when the real sensor sits at another address.").arg(hex(d.addr, 2)));
        if (!live) addr->setFlags(addr->flags() & ~Qt::ItemIsEditable);
        srcDevs_->setItem(row, 3, addr);
        auto* mis = new QComboBox;
        mis->setObjectName(q("hwOnMismatch_" + name));
        mis->addItem(tr("stop with an error"), QString("stop"));
        mis->addItem(tr("go on with the simulator model"), QString("virtual"));
        if (live) mis->addItem(tr("ask the real sensor again"), QString("live"));
        const int mi = ds ? mis->findData(q(ds->onMismatch.empty() ? std::string("stop") : ds->onMismatch)) : 0;
        mis->setCurrentIndex(mi < 0 ? 0 : mi);
        mis->setEnabled(ds != nullptr);
        srcDevs_->setCellWidget(row, 4, mis);
        connect(mis, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, name, mis](int) {
            if (loading_) return;
            const std::string v = s(mis->currentData().toString());
            for (asmcore::HwDataSource& x : hw_.dataSources) if (x.device == name) x.onMismatch = v == "stop" ? std::string() : v;
            edited();
        });
        connect(src, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, name, src](int) {
            if (loading_) return;
            const QString kind = src->currentData().toString();
            hw_.dataSources.erase(std::remove_if(hw_.dataSources.begin(), hw_.dataSources.end(), [&](const asmcore::HwDataSource& x) { return x.device == name; }), hw_.dataSources.end());
            if (kind == "live") {
                if (hw_.connections.empty()) addConnection();                     // (the first live device brings a connection with it)
                asmcore::HwDataSource x;
                x.device = name;
                x.connection = hw_.connections.front().name;
                hw_.dataSources.push_back(x);
            } else if (kind == "replay") {
                asmcore::HwDataSource x;
                x.device = name;
                x.source = "replay";
                hw_.dataSources.push_back(x);
            }
            edited();
            QTimer::singleShot(0, this, [this] { loadSources(); });
        });
    }
    srcDevs_->resizeColumnsToContents();
    loading_ = was;
}

QString HardwareDesigner::addConnection() {
    QString base = "bench";
    QString n = base;
    for (int k = 2;; k++) {
        bool used = false;
        for (const asmcore::HwConnection& c : hw_.connections) if (q(c.name) == n) used = true;
        if (!used) break;
        n = base + QString::number(k);
    }
    asmcore::HwConnection c;
    c.name = s(n);
    hw_.connections.push_back(c);
    edited();
    if (current().kind == Kind::Sources) loadSources();
    return n;
}

QString HardwareDesigner::testConnection(int row) {
    if (row < 0 || row >= (int)hw_.connections.size()) { srcTest_->setText(tr("Add a connection first.")); return srcTest_->text(); }
    const asmcore::HwConnection c = hw_.connections[row];
    int addr = -1, reg = 0x00, expect = -1;
    QString what;
    for (const asmcore::HwDataSource& d : hw_.dataSources) {
        if (d.connection != c.name) continue;
        const asmcore::HwDevice* dev = nullptr;
        for (const asmcore::HwDevice& x : hw_.devices) if (x.name == d.device) dev = &x;
        if (!dev) continue;
        addr = d.addr >= 0 ? d.addr : dev->addr;
        what = q(d.device);
        if (const asmcore::HwSensor* sn = dev->sensor.empty() ? nullptr : hw_.findSensor(dev->sensor)) {
            if (sn->idReg >= 0 && sn->idReg <= 0xFF) { reg = sn->idReg; expect = sn->idValue; }
        }
        break;
    }
    if (addr < 0) { srcTest_->setText(tr("No device uses connection %1 yet: set a device's source to live first.").arg(q(c.name))); return srcTest_->text(); }
    std::vector<uint8_t> out;
    const std::string err = testLinkRead(c, ctx_.debugger.livePick(c.name), addr, reg, 1, out);
    QString t;
    if (!err.empty()) t = tr("Connection %1 (%2): %3").arg(q(c.name), adapterRef(c), q(err));
    else {
        const int got = out.empty() ? -1 : out[0];
        t = tr("Connection %1 (%2): %3 at %4, register %5 reads %6").arg(q(c.name), adapterRef(c), what, hex(addr, 2), hex(reg, 2), hex(got, 2));
        if (expect >= 0) t += got == expect ? tr(" (the expected identity: OK)") : tr(" (expected %1)").arg(hex(expect, 2));
        if (got == 0xFF) t += tr(" -- 0xFF: probably nothing answers at that address (a CH341 cannot see a NACK)");
    }
    srcTest_->setText(t);
    ctx_.log.fire(t);
    return t;
}

QString HardwareDesigner::lastTestResult() const { return srcTest_ ? srcTest_->text() : QString(); }

QString HardwareDesigner::scanConnection(int row) {
    if (row < 0 || row >= (int)hw_.connections.size()) { srcTest_->setText(tr("Add a connection first.")); return srcTest_->text(); }
    const asmcore::HwConnection c = hw_.connections[row];
    std::vector<ScanHit> hits;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const std::string err = acide::scanConnection(c, ctx_.debugger.livePick(c.name), scanProbesOf(hw_), hits, [](int) { QCoreApplication::processEvents(); return true; });
    QApplication::restoreOverrideCursor();
    QString t;
    if (!err.empty()) t = tr("Scan of connection %1 (%2) failed: %3").arg(q(c.name), adapterRef(c), q(err));
    else {
        t = tr("Connection %1 (%2): %n address(es) answered", "", (int)hits.size()).arg(q(c.name), adapterRef(c));
        const asmcore::HwConnectionType* ct = asmcore::findHwConnectionType(c.type);
        if (ct && !ct->reportsNack)
            t += tr(" -- a CH341 cannot see a NACK: an address counts when registers 0x00/0x01 do not both read 0xFF, or when a sensor's identity "
                    "matches; a device whose registers read 0xFF there is missed");
    }
    srcTest_->setText(t);
    ctx_.log.fire(t);
    {                                                                    // for Help > Adapter Diagnostics
        HwReport::Scan rec;
        const adapters::AdapterPick pk = ctx_.debugger.livePick(c.name);
        rec.adapter.id = pk.idOf(c.type);
        rec.adapter.label = adapterRef(c).toStdString();
        const asmcore::HwConnectionType* ct = asmcore::findHwConnectionType(c.type);
        rec.adapter.reportsNack = !ct || ct->reportsNack;
        if (ctx_.adapters)
            for (const adapters::AdapterStatus& a : ctx_.adapters->adapters())
                if (a.state != adapters::AdapterState::Unplugged && adapters::sameAdapter(rec.adapter.id, a.info.id)) rec.adapter = a.info;
        rec.khz = c.speed;
        rec.error = err;
        rec.hits = hits;
        rec.when = hwReportNow();
        ctx_.busScanned.fire(rec);
    }
    scanHits_ = hits;
    scanConn_ = err.empty() ? c.name : std::string();
    showScan();
    return t;
}

void HardwareDesigner::showScan() {
    if (!srcScan_) return;
    const bool was = loading_;
    loading_ = true;
    srcScan_->setVisible(!scanConn_.empty());
    srcScan_->setRowCount((int)scanHits_.size());
    std::vector<const asmcore::HwDevice*> devs;
    for (const asmcore::HwDevice& d : hw_.devices) if (d.simulated) devs.push_back(&d);
    for (size_t i = 0; i < scanHits_.size(); i++) {
        const ScanHit& h = scanHits_[i];
        const int row = (int)i;
        srcScan_->setItem(row, 0, new QTableWidgetItem(hex(h.addr, 2)));
        QString rd;
        for (uint8_t b : h.bytes) rd += (rd.isEmpty() ? "" : " ") + hex(b, 2);
        if (h.byAck) rd = rd.isEmpty() ? tr("ACK") : tr("ACK, %1").arg(rd);
        srcScan_->setItem(row, 1, new QTableWidgetItem(rd.isEmpty() ? QString("-") : rd));
        QStringList like;
        for (const std::string& m : h.matches) like << tr("%1 (identity matches)").arg(q(m));
        for (const asmcore::HwDevice* d : devs) if (d->addr == h.addr) like << tr("the address of device %1").arg(q(d->name));
        srcScan_->setItem(row, 2, new QTableWidgetItem(like.isEmpty() ? tr("unknown") : like.join(", ")));
        auto* use = new QComboBox;
        use->setObjectName(QString("hwScanUse_%1").arg(h.addr, 2, 16, QChar('0')));
        use->addItem("-", QString());
        int current = 0;
        for (const asmcore::HwDevice* d : devs) {
            use->addItem(q(d->name), q(d->name));
            const asmcore::HwDataSource* ds = hw_.findDataSource(d->name);
            if (ds && ds->source == "live" && ds->connection == scanConn_ && (ds->addr >= 0 ? ds->addr : d->addr) == h.addr) current = use->count() - 1;
        }
        use->setCurrentIndex(current);
        srcScan_->setCellWidget(row, 3, use);
        const int addr = h.addr;
        connect(use, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, use, addr](int) {
            if (loading_) return;
            const std::string dev = s(use->currentData().toString());
            if (!dev.empty()) assignScanned(addr, dev);
        });
    }
    srcScan_->resizeColumnsToContents();
    loading_ = was;
}

bool HardwareDesigner::assignScanned(int addr, const std::string& device) {
    if (scanConn_.empty() || !hw_.findConnection(scanConn_)) return false;
    const asmcore::HwDevice* dev = nullptr;
    for (const asmcore::HwDevice& d : hw_.devices) if (d.name == device && d.simulated) dev = &d;
    if (!dev) return false;
    hw_.dataSources.erase(std::remove_if(hw_.dataSources.begin(), hw_.dataSources.end(), [&](const asmcore::HwDataSource& x) { return x.device == device; }), hw_.dataSources.end());
    asmcore::HwDataSource x;
    x.device = device;
    x.connection = scanConn_;
    x.addr = addr == dev->addr ? -1 : addr;
    hw_.dataSources.push_back(x);
    edited();
    ctx_.log.fire(tr("Device %1 now answers from %2 on connection %3").arg(q(device)).arg(hex(addr, 2)).arg(q(scanConn_)));
    QTimer::singleShot(0, this, [this] { loadSources(); showScan(); });
    return true;
}

QWidget* HardwareDesigner::buildEnv() {
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    auto* f = new QFormLayout;
    v->addLayout(f);
    vKind_ = new QComboBox;
    vKind_->addItems({"sim", "timing", "latency", "bus", "signal", "condition", "inject"});
    vName_ = new QLineEdit;
    vName_->setPlaceholderText(tr("(e.g. a signal name, or 'main 0xE' for a condition)"));
    f->addRow(tr("Section"), vKind_);
    f->addRow(tr("Name"), vName_);
    auto* help = new QLabel(tr("Simulator environment settings (docs/SIM.md): one 'key = value' per line.\n"
                               "sim: tie_order, unmapped_csr, fault_stops    timing: frame_cycles, vblank_start, vblank_len ...    inject: 'at 5000 = nack dev=0 count=1'"));
    help->setWordWrap(true);
    v->addWidget(help);
    vText_ = new QPlainTextEdit;
    vText_->setObjectName("hwEnvText");
    QFont mono("Consolas");
    mono.setStyleHint(QFont::Monospace);
    vText_->setFont(mono);
    v->addWidget(vText_, 1);
    auto cur = [this]() -> asmcore::HwSection* { Sel c = current(); return c.kind == Kind::Env && c.index >= 0 ? &hw_.env[c.index] : nullptr; };
    connect(vKind_, &QComboBox::currentTextChanged, this, [this, cur](const QString& t) { if (loading_ || !cur()) return; cur()->kind = s(t); edited(); });
    connect(vName_, &QLineEdit::textEdited, this, [this, cur](const QString& t) { if (loading_ || !cur()) return; cur()->name = s(t.trimmed()); edited(); });
    connect(vText_, &QPlainTextEdit::textChanged, this, [this, cur] {
        if (loading_ || !cur()) return;
        cur()->kv.clear();
        for (const QString& line : vText_->toPlainText().split('\n')) {
            QString l = line.trimmed();
            if (l.isEmpty() || l.startsWith(';')) continue;
            int eq = l.indexOf('=');
            if (eq < 0) continue;
            cur()->kv.push_back({s(l.left(eq).trimmed().toLower()), s(l.mid(eq + 1).trimmed())});
        }
        edited();
    });
    return w;
}

QWidget* HardwareDesigner::buildRaw() {
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    auto* help = new QLabel(tr("Assembler lines the designer does not model (for example .include). They are written to the generated definitions file as they are, one per line."));
    help->setWordWrap(true);
    v->addWidget(help);
    rText_ = new QPlainTextEdit;
    rText_->setObjectName("hwRaw");
    QFont mono("Consolas");
    mono.setStyleHint(QFont::Monospace);
    rText_->setFont(mono);
    v->addWidget(rText_, 1);
    connect(rText_, &QPlainTextEdit::textChanged, this, [this] {
        if (loading_) return;
        hw_.rawInc.clear();
        for (const QString& line : rText_->toPlainText().split('\n')) if (!line.trimmed().isEmpty()) hw_.rawInc.push_back(s(line.trimmed()));
        edited();
    });
    return w;
}

// ---- the target profile --------------------------------------------------------------------------------------------------------------
std::string HardwareDesigner::profilePath() const {
    const Project& p = ctx_.workspace.project();
    return ctx_.workspace.hasProject() && !p.profile.empty() ? p.absolute(p.profile) : std::string();
}

QWidget* HardwareDesigner::buildProfile() {
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    profBanner_ = new QLabel;
    profBanner_->setObjectName("profBanner");
    profBanner_->setWordWrap(true);
    v->addWidget(profBanner_);
    profCreate_ = new QPushButton(tr("Create a profile file for this project"));
    profCreate_->setObjectName("profCreate");
    v->addWidget(profCreate_);
    connect(profCreate_, &QPushButton::clicked, this, [this] {
        if (!ctx_.workspace.hasProject()) return;
        Project& p = ctx_.workspace.project();
        const std::string path = p.baseDir() + "/" + p.name + ".profile";
        std::string err;
        if (ctx_.workspace.fileSystem()->exists(path)) {                    // an existing file is adopted as it is
            p.profile = path.substr(p.baseDir().size() + 1);
            ctx_.workspace.projectEdited();
            ctx_.workspace.saveProject(err);
        } else if (!createProfile(ctx_.workspace, path, err)) {
            profBanner_->setText(tr("Cannot create the profile: %1").arg(q(err)));
            return;
        }
        reloadProfile();
    });
    profSummary_ = new QLabel;
    profSummary_->setObjectName("profSummary");
    profSummary_->setWordWrap(true);
    v->addWidget(profSummary_);
    profTabs_ = new QTabWidget;
    profTabs_->setObjectName("profTabs");
    v->addWidget(profTabs_, 1);
    // one tab per group, generated from the key table
    for (const asmcore::ProfileGroup& g : asmcore::profileGroups()) {
        std::vector<const asmcore::ProfileKeyInfo*> keys;
        for (const asmcore::ProfileKeyInfo& k : asmcore::profileKeys()) if (k.group == g.name) keys.push_back(&k);
        if (keys.empty()) continue;
        auto* page = new QWidget;
        auto* pl = new QVBoxLayout(page);
        if (g.confirmable) {
            auto* why = new QLabel(q(g.why));
            why->setWordWrap(true);
            why->setStyleSheet("color:#664d03;background:#fff8e1;padding:4px;");
            pl->addWidget(why);
            auto* cb = new QCheckBox(tr("These values are confirmed against the hardware"));
            cb->setObjectName(q("profConfirm_" + g.name));
            profConfirm_[g.name] = cb;
            pl->addWidget(cb);
            connect(cb, &QCheckBox::toggled, this, [this, name = q(g.name)](bool on) { if (!profLoading_) confirmGroup(name, on); });
        }
        auto* scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        auto* inner = new QWidget;
        auto* f = new QFormLayout(inner);
        for (const asmcore::ProfileKeyInfo* k : keys) {
            QWidget* editor = nullptr;
            const QString key = q(k->name);
            if (k->type == asmcore::ProfileKeyInfo::Bool) {
                auto* cb = new QCheckBox;
                connect(cb, &QCheckBox::toggled, this, [this, key](bool on) { if (!profLoading_) profileEdited(key, on ? "true" : "false"); });
                editor = cb;
            } else if (k->type == asmcore::ProfileKeyInfo::Text) {
                auto* le = new QLineEdit;
                connect(le, &QLineEdit::textEdited, this, [this, key](const QString& t) { if (!profLoading_) profileEdited(key, t.trimmed()); });
                editor = le;
            } else {
                auto* sb = new QSpinBox;
                sb->setRange((int)std::max<long long>(k->lo, -1000000000LL), (int)std::min<long long>(k->hi, 2000000000LL));
                if (k->lo == -1) sb->setSpecialValueText(tr("-1  (width of one entry)"));
                connect(sb, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, key](int x) { if (!profLoading_) profileEdited(key, QString::number(x)); });
                editor = sb;
            }
            editor->setObjectName(q("prof_" + k->name));
            editor->setToolTip(q(k->description) + "  [" + tr("default") + " " + q(k->defaultText) + "]");
            profEditors_[k->name] = editor;
            auto* cell = new QWidget;
            auto* cl = new QVBoxLayout(cell);
            cl->setContentsMargins(0, 0, 0, 4);
            cl->addWidget(editor);
            auto* d = new QLabel(q(k->description));
            d->setWordWrap(true);
            d->setStyleSheet("color:#666;");
            cl->addWidget(d);
            f->addRow(q(k->name), cell);
        }
        scroll->setWidget(inner);
        pl->addWidget(scroll, 1);
        profTabs_->addTab(page, q(g.title));
    }
    return w;
}

void HardwareDesigner::reloadProfile() {
    std::string text, path;
    const bool have = loadProjectProfile(ctx_.workspace, text, path);
    profCreate_->setVisible(!have);
    profTabs_->setEnabled(have);
    profLoading_ = true;
    asmcore::Profile p;
    std::vector<std::string> errs;
    if (!have) {
        profBanner_->setText(tr("This project has no profile file: the built-in planning defaults are used for everything. Create one to change a value or to record what has been confirmed."));
        profBanner_->setStyleSheet("background:#fff3cd;color:#664d03;padding:6px;");
        profBanner_->show();
    } else if (!p.load(text, errs)) {
        QString m = tr("The profile has errors; the form shows the values it can read:") + "\n";
        for (auto& e : errs) m += q(e) + "\n";
        profBanner_->setText(m);
        profBanner_->setStyleSheet("background:#fdecea;color:#611a15;padding:6px;");
        profBanner_->show();
    } else {
        profBanner_->setText(tr("Editing %1. Changes apply at once (unsaved until Save All) and keep the comments of the file.").arg(q(path)));
        profBanner_->setStyleSheet("");
        profBanner_->show();
    }
    for (const asmcore::ProfileKeyInfo& k : asmcore::profileKeys()) {
        QWidget* e = profEditors_[k.name];
        if (!e) continue;
        bool found = false;
        std::string raw = have ? asmcore::profileGetKey(text, k.name, found) : std::string();
        if (!found) raw = k.defaultText;
        if (auto* cb = qobject_cast<QCheckBox*>(e)) { const QString r = q(raw).toLower(); cb->setChecked(r == "true" || r == "yes" || r == "on" || r == "1"); }
        else if (auto* le = qobject_cast<QLineEdit*>(e)) le->setText(q(raw));
        else if (auto* sb = qobject_cast<QSpinBox*>(e)) { long long vv = 0; parseNumber(q(raw), vv); sb->setValue((int)vv); }
    }
    for (auto& kv : profConfirm_) kv.second->setChecked(p.confirmed.count(kv.first) != 0);
    const auto gaps = asmcore::profileGaps(p);
    profSummary_->setText(gaps.empty() ? tr("Every group that needs the hardware owner's confirmation is confirmed.")
                                       : tr("%1 group(s) are still planning values nobody has confirmed against the hardware: %2. Results (images, timing, WCET) are planning-only until then.")
                                             .arg(gaps.size()).arg([&] { QStringList l; for (auto& g : gaps) l << q(g.title); return l.join(", "); }()));
    for (int i = 0; i < profTabs_->count(); i++) {
        // mark the tabs of unconfirmed groups
        const auto& groups = asmcore::profileGroups();
        int shown = 0;
        for (const asmcore::ProfileGroup& g : groups) {
            bool any = false;
            for (const asmcore::ProfileKeyInfo& k : asmcore::profileKeys()) if (k.group == g.name) any = true;
            if (!any) continue;
            if (shown++ != i) continue;
            const bool gap = g.confirmable && !p.confirmed.count(g.name);
            profTabs_->setTabText(i, q(g.title) + (gap ? QString::fromUtf8("  \xE2\x9A\xA0") : QString()));
        }
    }
    profLoading_ = false;
}

void HardwareDesigner::profileEdited(const QString& key, const QString& value) {
    std::string text, path;
    if (!loadProjectProfile(ctx_.workspace, text, path)) return;
    profLoading_ = true;                                                    // our own edit must not reload the form under the cursor
    ctx_.workspace.setText(path, asmcore::profileUpdateKey(text, key.toStdString(), value.toStdString()));
    profLoading_ = false;
    std::string t2;
    std::string p2;
    loadProjectProfile(ctx_.workspace, t2, p2);
    asmcore::Profile chk;
    std::vector<std::string> errs;
    if (!chk.load(t2, errs)) {
        QString m = tr("The profile has errors:") + "\n";
        for (auto& e : errs) m += q(e) + "\n";
        profBanner_->setText(m);
        profBanner_->setStyleSheet("background:#fdecea;color:#611a15;padding:6px;");
    } else {
        profBanner_->setText(tr("Editing %1. Changes apply at once (unsaved until Save All) and keep the comments of the file.").arg(q(path)));
        profBanner_->setStyleSheet("");
    }
}

void HardwareDesigner::confirmGroup(const QString& group, bool on) {
    std::string text, path;
    if (!loadProjectProfile(ctx_.workspace, text, path)) return;
    asmcore::Profile p;
    std::vector<std::string> ignore;
    p.load(text, ignore);
    std::set<std::string> c = p.confirmed;
    if (on) c.insert(group.toStdString()); else c.erase(group.toStdString());
    std::string value;
    for (const std::string& g : c) value += (value.empty() ? "" : ", ") + g;
    profLoading_ = true;
    ctx_.workspace.setText(path, value.empty() ? asmcore::profileRemoveKey(text, "confirmed") : asmcore::profileUpdateKey(text, "confirmed", value));
    profLoading_ = false;
    reloadProfile();
}

// ---- the tree --------------------------------------------------------------------------------------------------------------------
namespace {
constexpr int kKindRole = Qt::UserRole, kIndexRole = Qt::UserRole + 1;
}

QString HardwareDesigner::labelFor(Kind k, int i) const {
    switch (k) {
        case Kind::Equ: return q(hw_.equs[i].name) + "  =  " + q(hw_.equs[i].value);
        case Kind::Const: return q(hw_.consts[i].name);
        case Kind::Csr: {
            const asmcore::HwCsr& c = hw_.csrs[i];
            return q(c.name) + "  " + (c.addr >= 0 ? hex(c.addr, 3) : QString("?")) + "  (" + q(c.kind) + ")";
        }
        case Kind::Device: {
            const asmcore::HwDevice& d = hw_.devices[i];
            return q(d.name) + "  " + hex(d.addr, 2) + (d.index >= 0 ? tr("  - DeviceMap %1").arg(d.index) : QString());
        }
        case Kind::Service: return q(hw_.services[i].name) + tr("  id %1").arg(hw_.services[i].id);
        case Kind::Sensor: return q(hw_.sensors[i].name) + (hw_.sensors[i].type.empty() ? QString() : "  (" + q(hw_.sensors[i].type) + ")");
        case Kind::Env: return q(hw_.env[i].kind) + (hw_.env[i].name.empty() ? QString() : " " + q(hw_.env[i].name));
        default: return QString();
    }
}

void HardwareDesigner::fillTree(const Sel& keep) {
    const bool was = loading_;
    loading_ = true;
    tree_->clear();
    auto group = [&](const QString& text) {
        auto* it = new QTreeWidgetItem(tree_, QStringList(text));
        it->setData(0, kKindRole, (int)Kind::None);
        QFont f = it->font(0);
        f.setBold(true);
        it->setFont(0, f);
        it->setExpanded(true);
        return it;
    };
    auto leaf = [&](QTreeWidgetItem* parent, Kind k, int i) {
        auto* it = new QTreeWidgetItem(parent, QStringList(labelFor(k, i)));
        it->setData(0, kKindRole, (int)k);
        it->setData(0, kIndexRole, i);
        return it;
    };
    auto* general = new QTreeWidgetItem(tree_, QStringList(tr("Board") + ": " + q(hw_.name)));
    general->setData(0, kKindRole, (int)Kind::General);
    QFont bf = general->font(0);
    bf.setBold(true);
    general->setFont(0, bf);
    QTreeWidgetItem* gc = group(tr("Constants"));
    for (size_t i = 0; i < hw_.equs.size(); i++) leaf(gc, Kind::Equ, (int)i);
    for (size_t i = 0; i < hw_.consts.size(); i++) leaf(gc, Kind::Const, (int)i);
    QTreeWidgetItem* gr = group(tr("CSR registers"));
    for (size_t i = 0; i < hw_.csrs.size(); i++) leaf(gr, Kind::Csr, (int)i);
    QTreeWidgetItem* gd = group(tr("I2C devices"));
    for (size_t i = 0; i < hw_.devices.size(); i++) leaf(gd, Kind::Device, (int)i);
    QTreeWidgetItem* gn = group(tr("Sensor definitions"));
    for (size_t i = 0; i < hw_.sensors.size(); i++) leaf(gn, Kind::Sensor, (int)i);
    QTreeWidgetItem* gs = group(tr("Services"));
    for (size_t i = 0; i < hw_.services.size(); i++) leaf(gs, Kind::Service, (int)i);
    QTreeWidgetItem* ge = group(tr("Simulator environment"));
    for (size_t i = 0; i < hw_.env.size(); i++) leaf(ge, Kind::Env, (int)i);
    auto* src = new QTreeWidgetItem(tree_, QStringList(tr("Device data sources")));
    src->setData(0, kKindRole, (int)Kind::Sources);
    QFont sf = src->font(0);
    sf.setBold(true);
    src->setFont(0, sf);
    auto* prof = new QTreeWidgetItem(tree_, QStringList(tr("Target profile")));
    prof->setData(0, kKindRole, (int)Kind::Profile);
    QFont pf = prof->font(0);
    pf.setBold(true);
    prof->setFont(0, pf);
    auto* raw = new QTreeWidgetItem(tree_, QStringList(tr("Assembler lines") + QString(" (%1)").arg(hw_.rawInc.size())));
    raw->setData(0, kKindRole, (int)Kind::Raw);
    loading_ = was;
    // restore the selection
    QTreeWidgetItem* target = general;
    if (keep.kind != Kind::None) {
        QTreeWidgetItemIterator it(tree_);
        while (*it) {
            if ((*it)->data(0, kKindRole).toInt() == (int)keep.kind && (keep.index < 0 || (*it)->data(0, kIndexRole).toInt() == keep.index)) { target = *it; break; }
            ++it;
        }
    }
    tree_->setCurrentItem(target);
    onSelectionChanged();
}

HardwareDesigner::Sel HardwareDesigner::current() const {
    Sel s;
    QTreeWidgetItem* it = tree_->currentItem();
    if (!it) return s;
    s.kind = (Kind)it->data(0, kKindRole).toInt();
    s.index = it->data(0, kIndexRole).isValid() ? it->data(0, kIndexRole).toInt() : -1;
    return s;
}

void HardwareDesigner::onSelectionChanged() {
    Sel c = current();
    removeBtn_->setEnabled(c.kind != Kind::None && c.kind != Kind::General && c.kind != Kind::Raw && c.kind != Kind::Profile && c.kind != Kind::Sources);
    load(c);
}

void HardwareDesigner::updateCurrentLabel() {
    Sel c = current();
    QTreeWidgetItem* it = tree_->currentItem();
    if (!it) return;
    if (c.kind == Kind::General) it->setText(0, tr("Board") + ": " + q(hw_.name));
    else if (c.kind == Kind::Raw) it->setText(0, tr("Assembler lines") + QString(" (%1)").arg(hw_.rawInc.size()));
    else if (c.index >= 0) it->setText(0, labelFor(c.kind, c.index));
}

// ---- model -> form -----------------------------------------------------------------------------------------------------------------
void HardwareDesigner::load(const Sel& c) {
    loading_ = true;
    switch (c.kind) {
        case Kind::General:
            gName_->setText(q(hw_.name));
            gDesc_->setText(q(hw_.description));
            gInc_->setText(q(hw_.includeFile));
            gEnv_->setText(q(hw_.envFile));
            pages_->setCurrentIndex(pageGeneral_);
            break;
        case Kind::Equ:
            eName_->setText(q(hw_.equs[c.index].name));
            eValue_->setText(q(hw_.equs[c.index].value));
            eDesc_->setText(q(hw_.equs[c.index].description));
            pages_->setCurrentIndex(pageEqu_);
            break;
        case Kind::Const: {
            const asmcore::HwConst& k = hw_.consts[c.index];
            kName_->setText(q(k.name));
            kWidth_->setCurrentIndex(k.width == 2 ? 1 : 0);
            QString v;
            for (size_t i = 0; i < k.values.size(); i++) v += (i ? ", " : "") + q(k.values[i]);
            kValues_->setText(v);
            kDesc_->setText(q(k.description));
            pages_->setCurrentIndex(pageConst_);
            break;
        }
        case Kind::Csr: {
            const asmcore::HwCsr& k = hw_.csrs[c.index];
            cName_->setText(q(k.name));
            cAddr_->setText(k.addr >= 0 ? hex(k.addr, 3) : QString());
            cKind_->setCurrentIndex(std::max(0, cKind_->findData(q(k.kind))));
            cDesc_->setText(q(k.description));
            cSim_->setChecked(k.simulated);
            cReset_->setValue(k.reset);
            cBind_->setEditText(q(k.bind));
            cBytes_->setValue(k.bytes);
            cConst_->setText(hex(k.constVal, 2));
            const bool action = k.kind == "action", status = k.kind == "status";
            cForm_->setRowVisible(cResetRow_, k.kind == "ram");
            cForm_->setRowVisible(cBindRow_, k.kind == "value");
            cForm_->setRowVisible(cBytesRow_, k.kind == "value");
            cForm_->setRowVisible(cConstRow_, k.kind == "const");
            cBitsHelp_->setText(action ? tr("Bits: the action the simulator performs when software writes 1 to the bit (e.g. timer_start, poll_arm, done_set; set:SIGNAL / clr:SIGNAL for any signal). "
                                            "The assembler role makes the flow checks (W515, W516) know what the bit means.")
                                       : status ? tr("Bits: an expression; the bit reads as 1 when it is true (e.g. poll.ready). The assembler role is not used for read-only bits.")
                                                : tr("Bits: only action and status registers give bits a meaning in the simulator. The assembler role (timer_start, timer_clear, poll_arm, poll_clear) "
                                                     "still tells the flow checks what a bit means."));
            for (int b = 0; b < 8; b++) {
                auto* act = qobject_cast<QComboBox*>(cBits_->cellWidget(b, 1));
                auto* role = qobject_cast<QComboBox*>(cBits_->cellWidget(b, 2));
                act->setEditText(q(k.bit[b]));
                act->setEnabled(action || status);
                role->setCurrentIndex(std::max(0, role->findData(q(k.role[b]))));
            }
            pages_->setCurrentIndex(pageCsr_);
            break;
        }
        case Kind::Device: {
            const asmcore::HwDevice& d = hw_.devices[c.index];
            dName_->setText(q(d.name));
            dSymbol_->setText(q(d.symbol));
            dAddr_->setText(hex(d.addr, 2));
            dIndex_->setCurrentIndex(std::max(0, dIndex_->findData(d.index)));
            dKind_->setCurrentText(q(d.kind));
            dSim_->setChecked(d.simulated);
            dDesc_->setText(q(d.description));
            dSensor_->clear();
            dSensor_->addItem(tr("(none)"), QString());
            for (auto& sn : hw_.sensors) dSensor_->addItem(q(sn.name) + (sn.type.empty() ? QString() : "  (" + q(sn.type) + ")"), q(sn.name));
            if (!d.sensor.empty() && dSensor_->findData(q(d.sensor)) < 0) dSensor_->addItem(q(d.sensor) + tr("  (not defined)"), q(d.sensor));
            dSensor_->setCurrentIndex(std::max(0, dSensor_->findData(q(d.sensor))));
            dRegs_->blockSignals(true);
            dRegs_->setRowCount(0);
            for (auto& kv : d.keys) {
                const QString key = q(kv.first);
                const int sp = key.indexOf(' ');
                const QString type = sp < 0 ? key : key.left(sp);
                addRowFn_(type, sp < 0 ? QString() : key.mid(sp + 1), q(kv.second));
            }
            dRegs_->blockSignals(false);
            dHelp_->setVisible(d.kind != "virtual");
            dVirtualHelp_->setVisible(d.kind == "virtual");
            pages_->setCurrentIndex(pageDevice_);
            break;
        }
        case Kind::Sensor: {
            const asmcore::HwSensor& sn = hw_.sensors[c.index];
            snName_->setText(q(sn.name));
            snType_->setEditText(q(sn.type));
            snUnit_->setText(q(sn.unit));
            snAddr_->setText(sn.addr >= 0 ? hex(sn.addr, 2) : QString());
            snIdReg_->setText(sn.idReg >= 0 ? hex(sn.idReg, sn.idReg > 0xFF ? 4 : 2) : QString());
            snIdValue_->setText(sn.idReg >= 0 && sn.idValue >= 0 ? hex(sn.idValue, 2) : QString());
            snDesc_->setText(q(sn.description));
            loadSensorFields(sn);
            QString keys;
            for (auto& kv : sn.keys) keys += q(kv.first) + " = " + q(kv.second) + "\n";
            snKeys_->setPlainText(keys);
            pages_->setCurrentIndex(pageSensor_);
            break;
        }
        case Kind::Service: {
            const asmcore::HwService& sv = hw_.services[c.index];
            sName_->setText(q(sv.name));
            sId_->setValue(sv.id);
            sLen_->setValue(sv.len < 0 ? 0 : sv.len);
            sWire_->setCurrentIndex(sv.wire == 'B' ? 1 : sv.wire == 'L' ? 2 : 0);
            sDesc_->setText(q(sv.description));
            pages_->setCurrentIndex(pageService_);
            break;
        }
        case Kind::Env: {
            const asmcore::HwSection& e = hw_.env[c.index];
            vKind_->setCurrentText(q(e.kind));
            vName_->setText(q(e.name));
            QString t;
            for (auto& kv : e.kv) t += q(kv.first) + " = " + q(kv.second) + "\n";
            vText_->setPlainText(t);
            pages_->setCurrentIndex(pageEnv_);
            break;
        }
        case Kind::Raw: {
            QString t;
            for (auto& l : hw_.rawInc) t += q(l) + "\n";
            rText_->setPlainText(t);
            pages_->setCurrentIndex(pageRaw_);
            break;
        }
        case Kind::Profile: reloadProfile(); pages_->setCurrentIndex(pageProfile_); break;
        case Kind::Sources: loadSources(); pages_->setCurrentIndex(pageSources_); break;
        default: pages_->setCurrentIndex(pageGroup_); break;
    }
    loading_ = false;
}

// ---- form -> model, validation, generated files ----------------------------------------------------------------------------------------
void HardwareDesigner::edited() {
    if (loading_) return;
    updateCurrentLabel();
    timer_.start();
}

void HardwareDesigner::flush() {
    if (timer_.isActive()) { timer_.stop(); refresh(); }
}

void HardwareDesigner::refresh() {
    if (!loaded_) return;
    problems_ = asmcore::validateHardware(hw_);
    bool anyError = false;
    for (auto& p : problems_) anyError |= p.error;
    if (!anyError) for (auto& p : asmcore::checkHardwareWithTools(hw_)) problems_.push_back(p);
    int errors = 0, warnings = 0;
    problemsTable_->setRowCount((int)problems_.size());
    for (size_t i = 0; i < problems_.size(); i++) {
        const asmcore::HwProblem& p = problems_[i];
        (p.error ? errors : warnings)++;
        auto* k = new QTableWidgetItem(p.error ? tr("Error") : tr("Warning"));
        k->setForeground(p.error ? QColor("#b00020") : QColor("#9a6700"));
        problemsTable_->setItem((int)i, 0, k);
        problemsTable_->setItem((int)i, 1, new QTableWidgetItem(q(p.where)));
        problemsTable_->setItem((int)i, 2, new QTableWidgetItem(q(p.message)));
    }
    problemsTable_->resizeColumnToContents(0);
    problemsTable_->resizeColumnToContents(1);
    summary_->setText(errors ? tr("%1 error(s), %2 warning(s): the generated files may not work until the errors are fixed").arg(errors).arg(warnings)
                             : warnings ? tr("No errors, %1 warning(s)").arg(warnings) : tr("No problems"));
    bottom_->setTabText(0, errors || warnings ? tr("Problems (%1)").arg(errors + warnings) : tr("Problems"));
    const std::string src = QFileInfo(q(path_)).fileName().toStdString();
    incView_->setPlainText(q(asmcore::generateInc(hw_, src)));
    envView_->setPlainText(q(asmcore::generateEnv(hw_, src)));
    applying_ = true;
    applyHardware(ctx_.workspace, path_, hw_);
    applying_ = false;
}

void HardwareDesigner::reloadFromWorkspace() {
    std::vector<std::string> errs;
    asmcore::Hardware fresh;
    if (!loadHardware(ctx_.workspace, path_, fresh, errs)) {
        banner_->setText(tr("This hardware description cannot be read:") + "\n" + q(errs.empty() ? std::string() : errs[0]));
        banner_->show();
        return;
    }
    banner_->hide();
    loaded_ = true;
    hw_ = fresh;
    fillTree(current());
    refresh();
}

// ---- adding and removing ---------------------------------------------------------------------------------------------------------------
QString HardwareDesigner::uniqueName(const QString& base) const {
    auto used = [&](const QString& n) {
        const std::string x = n.toStdString();
        for (auto& e : hw_.equs) if (e.name == x) return true;
        for (auto& e : hw_.consts) if (e.name == x) return true;
        for (auto& e : hw_.csrs) if (e.name == x) return true;
        for (auto& e : hw_.devices) if (e.name == x || e.symbol == x) return true;
        for (auto& e : hw_.services) if (e.name == x) return true;
        for (auto& e : hw_.sensors) if (e.name == x) return true;
        return false;
    };
    if (!used(base)) return base;
    for (int i = 2;; i++) if (!used(base + "_" + QString::number(i))) return base + "_" + QString::number(i);
}

QString HardwareDesigner::addComponent(const QString& kind) {
    if (!loaded_) return QString();
    Sel select;
    QString name;
    if (kind == "csr") {
        asmcore::HwCsr c;
        name = uniqueName("NEW_CSR");
        c.name = s(name);
        int addr = 0x010;
        for (bool again = true; again;) {
            again = false;
            for (auto& o : hw_.csrs) if (o.addr == addr || (o.kind == "value" && addr >= o.addr && addr < o.addr + o.bytes)) { addr++; again = true; }
        }
        c.addr = addr;
        hw_.csrs.push_back(c);
        select = {Kind::Csr, (int)hw_.csrs.size() - 1};
    } else if (kind == "device") {
        asmcore::HwDevice d;
        name = uniqueName("new_device");
        d.name = s(name);
        int addr = 0x50;
        for (bool again = true; again;) { again = false; for (auto& o : hw_.devices) if (o.addr == addr) { addr++; again = true; } }
        d.addr = addr;
        std::vector<bool> used(8, false);
        for (auto& o : hw_.devices) if (o.index >= 0 && o.index < 8) used[o.index] = true;
        for (int i = 0; i < 8; i++) if (!used[i]) { d.index = i; break; }
        d.symbol = "DEV_" + QString::fromStdString(d.name).toUpper().toStdString();
        hw_.devices.push_back(d);
        select = {Kind::Device, (int)hw_.devices.size() - 1};
    } else if (kind == "sensor") {
        asmcore::HwSensor sn;
        name = uniqueName("NEW_SENSOR");
        sn.name = s(name);
        sn.type = s(tr("Temperature"));
        asmcore::HwSensorField fl;
        fl.name = "value";
        fl.format = "u16be";
        sn.fields.push_back(fl);
        hw_.sensors.push_back(sn);
        select = {Kind::Sensor, (int)hw_.sensors.size() - 1};
    } else if (kind == "service") {
        asmcore::HwService sv;
        name = uniqueName("NEW_SERVICE");
        sv.name = s(name);
        std::vector<bool> used(16, false);
        for (auto& o : hw_.services) if (o.id >= 0 && o.id < 16) used[o.id] = true;
        for (int i = 1; i < 16; i++) if (!used[i]) { sv.id = i; break; }
        hw_.services.push_back(sv);
        select = {Kind::Service, (int)hw_.services.size() - 1};
    } else if (kind == "const") {
        asmcore::HwConst k;
        name = uniqueName("NEW_CONST");
        k.name = s(name);
        k.values = {"0"};
        hw_.consts.push_back(k);
        select = {Kind::Const, (int)hw_.consts.size() - 1};
    } else if (kind == "equ") {
        asmcore::HwEqu e;
        name = uniqueName("NEW_VALUE");
        e.name = s(name);
        e.value = "0";
        hw_.equs.push_back(e);
        select = {Kind::Equ, (int)hw_.equs.size() - 1};
    } else if (kind == "env") {
        asmcore::HwSection e;
        e.kind = "sim";
        hw_.env.push_back(e);
        name = "sim";
        select = {Kind::Env, (int)hw_.env.size() - 1};
    } else {
        return QString();
    }
    fillTree(select);
    refresh();
    return name;
}

void HardwareDesigner::removeCurrent() {
    Sel c = current();
    if (c.index < 0) return;
    auto erase = [&](auto& v) { if (c.index < (int)v.size()) v.erase(v.begin() + c.index); };
    switch (c.kind) {
        case Kind::Equ: erase(hw_.equs); break;
        case Kind::Const: erase(hw_.consts); break;
        case Kind::Csr: erase(hw_.csrs); break;
        case Kind::Device: {                                        // its data source goes with it (H-a)
            if (c.index < (int)hw_.devices.size()) {
                const std::string n = hw_.devices[c.index].name;
                hw_.dataSources.erase(std::remove_if(hw_.dataSources.begin(), hw_.dataSources.end(), [&](const asmcore::HwDataSource& d) { return d.device == n; }), hw_.dataSources.end());
            }
            erase(hw_.devices);
            break;
        }
        case Kind::Service: erase(hw_.services); break;
        case Kind::Sensor: erase(hw_.sensors); break;
        case Kind::Env: erase(hw_.env); break;
        default: return;
    }
    fillTree(Sel());
    refresh();
}

bool HardwareDesigner::select(const QString& kind, const QString& name) {
    Kind k = Kind::None;
    int idx = -1;
    if (kind == "sources" || kind == "connection" || kind == "datasource") {
        QTreeWidgetItemIterator it(tree_);
        while (*it) {
            if ((*it)->data(0, kKindRole).toInt() == (int)Kind::Sources) { tree_->setCurrentItem(*it); return true; }
            ++it;
        }
        return false;
    }
    const std::string n = name.toStdString();
    auto find = [&](auto& v) { for (size_t i = 0; i < v.size(); i++) if (v[i].name == n) return (int)i; return -1; };
    if (kind == "csr") { k = Kind::Csr; idx = find(hw_.csrs); }
    else if (kind == "device") { k = Kind::Device; idx = find(hw_.devices); }
    else if (kind == "service") { k = Kind::Service; idx = find(hw_.services); }
    else if (kind == "sensor") { k = Kind::Sensor; idx = find(hw_.sensors); }
    else if (kind == "const") { k = Kind::Const; idx = find(hw_.consts); }
    else if (kind == "equ") { k = Kind::Equ; idx = find(hw_.equs); }
    if (idx < 0) return false;
    QTreeWidgetItemIterator it(tree_);
    while (*it) {
        if ((*it)->data(0, kKindRole).toInt() == (int)k && (*it)->data(0, kIndexRole).toInt() == idx) { tree_->setCurrentItem(*it); return true; }
        ++it;
    }
    return false;
}

void HardwareDesigner::showProblemTarget(int row) {
    if (row < 0 || row >= (int)problems_.size()) return;
    const QString where = q(problems_[row].where);
    const int sp = where.indexOf(' ');
    if (sp < 0) return;
    QString name = where.mid(sp + 1);
    const int paren = name.indexOf(" (");
    if (paren >= 0) name = name.left(paren);
    const int bit = name.indexOf(" bit ");
    if (bit >= 0) name = name.left(bit);
    const int field = name.indexOf(" field ");
    if (field >= 0) name = name.left(field);
    select(where.left(sp), name);
}

}  // namespace acide
