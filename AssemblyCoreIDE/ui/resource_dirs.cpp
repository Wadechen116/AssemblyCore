// See resource_dirs.h.
#include "resource_dirs.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

namespace acide {

namespace {

QString find(const QString& name, const QString& marker) {
    QDir d(QCoreApplication::applicationDirPath());
    for (int up = 0; up < 5; up++) {
        const QString c = d.absoluteFilePath(name);
        if (QFileInfo(c + "/" + marker).exists()) return QDir::cleanPath(c);
        if (!d.cdUp()) break;
    }
    return QString();
}

}  // namespace

QString sampleDir() { return find("sample", "README.md"); }
QString docsDir() { return find("docs", "V24_UPGRADE.md"); }

}  // namespace acide
