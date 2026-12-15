// Help > Adapter Diagnostics: see hw_diagnostics.h.
#include "hw_diagnostics.h"

#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace acide {

namespace {
std::function<QString()>& saveChooser() {
    static std::function<QString()> f;
    return f;
}

class HwDiagnostics : public QDialog {
    Q_DECLARE_TR_FUNCTIONS(HwDiagnostics)
public:
    HwDiagnostics(std::function<QString()> report, std::function<void()> relist, QWidget* parent)
        : QDialog(parent), report_(std::move(report)), relist_(std::move(relist)) {
        setObjectName("hwDiagnostics");
        setAttribute(Qt::WA_DeleteOnClose);
        setWindowTitle(tr("Adapter Diagnostics"));
        auto* v = new QVBoxLayout(this);
        auto* note = new QLabel(tr("What this PC sees of its USB-I2C adapters. Copy or save it and attach it to a verification record or a "
                                   "problem report (the report is in English)."));
        note->setWordWrap(true);
        v->addWidget(note);
        text_ = new QPlainTextEdit;
        text_->setObjectName("hwDiagnosticsText");
        text_->setReadOnly(true);
        text_->setLineWrapMode(QPlainTextEdit::NoWrap);
        text_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        v->addWidget(text_, 1);
        auto* box = new QDialogButtonBox;
        auto* refresh = box->addButton(tr("&Refresh"), QDialogButtonBox::ActionRole);
        refresh->setObjectName("hwDiagRefresh");
        refresh->setToolTip(tr("Look for adapters again and remake the report"));
        auto* copy = box->addButton(tr("&Copy"), QDialogButtonBox::ActionRole);
        copy->setObjectName("hwDiagCopy");
        copy->setToolTip(tr("Copy the report to the clipboard"));
        auto* save = box->addButton(tr("&Save..."), QDialogButtonBox::ActionRole);
        save->setObjectName("hwDiagSave");
        save->setToolTip(tr("Save the report as a text file"));
        QPushButton* close = box->addButton(QDialogButtonBox::Close);
        close->setObjectName("hwDiagClose");
        v->addWidget(box);
        connect(refresh, &QPushButton::clicked, this, [this] {
            if (relist_) relist_();
            rebuild();
        });
        connect(copy, &QPushButton::clicked, this, [this] { QApplication::clipboard()->setText(text_->toPlainText()); });
        connect(save, &QPushButton::clicked, this, [this] { saveReport(); });
        connect(box, &QDialogButtonBox::rejected, this, &QDialog::close);
        resize(820, 560);
        rebuild();
    }

private:
    void rebuild() { text_->setPlainText(report_ ? report_() : QString()); }
    void saveReport() {
        QString path;
        if (saveChooser()) path = saveChooser()();
        else
            path = QFileDialog::getSaveFileName(this, tr("Save the Adapter Report"), QDir::home().filePath("adapter_report.txt"),
                                                tr("Text files (*.txt);;All files (*)"));
        if (path.isEmpty()) return;
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate) || f.write(text_->toPlainText().toUtf8()) < 0) {
            QMessageBox::warning(this, tr("Adapter Diagnostics"), tr("Cannot write %1: %2").arg(QDir::toNativeSeparators(path), f.errorString()));
            return;
        }
    }

    std::function<QString()> report_;
    std::function<void()> relist_;
    QPlainTextEdit* text_ = nullptr;
};
}  // namespace

QDialog* makeHwDiagnostics(std::function<QString()> report, std::function<void()> relist, QWidget* parent) {
    return new HwDiagnostics(std::move(report), std::move(relist), parent);
}

void setHwDiagnosticsSaveChooserForTests(std::function<QString()> chooser) { saveChooser() = std::move(chooser); }

}  // namespace acide
