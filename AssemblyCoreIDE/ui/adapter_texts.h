#pragma once
// How the USB-I2C adapters plugged into this PC are named and described on screen (status bar, Hardware Designer, output panel):
// docs/EDGE_SENSORS.md 10.18. Shared by main_window.cpp and hardware_designer.cpp.
#include <QCoreApplication>
#include <QString>
#include <QStringList>

#include "adapters/adapter_watch.h"

namespace acide {

// "CH347 #0 (A1B2C3)": the adapter's label, with its serial number when it has one and the label does not already show it.
inline QString adapterName(const adapters::AdapterInfo& a) {
    QString s = QString::fromStdString(a.label);
    if (!a.id.serial.empty() && a.label.find(a.id.serial) == std::string::npos) s += " (" + QString::fromStdString(a.id.serial) + ")";
    return s;
}

// "debugging, test read" from the lease book's holders "debug, test".
inline QString adapterHolders(const std::string& holders) {
    QStringList out;
    for (const QString& h : QString::fromStdString(holders).split(", ", Qt::SkipEmptyParts)) {
        if (h == "debug") out << QCoreApplication::translate("AdapterTexts", "debugging");
        else if (h == "test") out << QCoreApplication::translate("AdapterTexts", "test read");
        else if (h == "scan") out << QCoreApplication::translate("AdapterTexts", "bus scan");
        else out << h;
    }
    return out.join(", ");
}

inline QString adapterStateText(const adapters::AdapterStatus& s) {
    switch (s.state) {
        case adapters::AdapterState::Free: return QCoreApplication::translate("AdapterTexts", "plugged in");
        case adapters::AdapterState::InUse: return QCoreApplication::translate("AdapterTexts", "in use (%1)").arg(adapterHolders(s.holders));
        case adapters::AdapterState::Unplugged: return QCoreApplication::translate("AdapterTexts", "pulled out while in use (%1)").arg(adapterHolders(s.holders));
    }
    return QString();
}

}  // namespace acide
