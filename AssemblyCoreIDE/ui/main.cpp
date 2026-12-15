#include <QApplication>
#include <QDir>
#include <QStandardPaths>

#include "app_shell.h"
#include "i18n.h"
#include "qt_dispatcher.h"
#include "settings_catalog.h"
#include "text_util.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

using namespace acide;

int main(int argc, char** argv) {
#ifdef _WIN32
    // The USB-I2C vendor DLLs are loaded by bare name (LoadLibraryW("CH341DLLA64.DLL") in the AutoDetectDevice library, which is used as
    // released and not changed): take the current folder out of the DLL search so a file planted there is never loaded in their place.
    // They come from the IDE's own folder (shipped next to it) or the system's.
    ::SetDllDirectoryW(L"");
#endif
    QApplication app(argc, argv);
    QApplication::setApplicationName("AssemblyCoreIDE");
    QApplication::setOrganizationName("AssemblyCore");

    auto fs = std::make_shared<RealFileSystem>();
    Settings settings;
    const std::string settingsPath = toStd(QDir::fromNativeSeparators(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation))) + "/settings.ini";
    settings.load(*fs, settingsPath);

    auto dispatcher = std::make_shared<QtDispatcher>();
    auto language = std::make_shared<const asmcore::lang::Language>(asmcore::lang::Language::defaults());
    Workspace workspace(fs);
    BuildService build(dispatcher, language);
    SimSession simulator(dispatcher);
    AppContext* ctxPtr = nullptr;                                  // the debugger asks for the newest build; the context exists a moment later
    // The USB-I2C adapters plugged into this PC (docs/EDGE_SENSORS.md 10.18): made before the debugger, which listens to it, and gone after it.
    adapters::AdapterWatch adapterWatch(adapters::LinkRegistry::instance(), dispatcher, adapters::makeBuiltInHotplug());
    Debugger debugger(simulator, workspace, &settings, [&ctxPtr]() -> SnapshotPtr { return ctxPtr ? ctxPtr->snapshot : nullptr; });
    AppContext ctx(workspace, build, settings, debugger, language);
    ctxPtr = &ctx;
    ctx.adapters = &adapterWatch;
    debugger.setAdapterWatch(&adapterWatch);
    auto followHotplug = [&] {                                     // setting live.hotplug: follow plug-ins, or list once and on request
        std::string why;
        if (settingBool(settings, "live.hotplug")) adapterWatch.start(why);
        else { adapterWatch.stop(); adapterWatch.rescan(); }
    };
    followHotplug();
    ConnectionBag watchConns;
    watchConns.add(settings.changed, [&](const std::string& key) { if (key == "live.hotplug") followHotplug(); });

    PanelRegistry panels;
    registerBuiltinPanels(panels);

    installLanguage(resolveLanguage(settingValue(settings, "ui.language")));

    int rc;
    {
        AppShell shell(ctx, panels);
        shell.show();
        if (argc > 1 && shell.window()) shell.window()->openProject(QString::fromLocal8Bit(argv[1]));
        if (shell.window() && !workspace.hasProject() && settingBool(settings, "welcome.show")) shell.window()->showWelcomePage();   // A5
        rc = app.exec();
    }
    settings.save(*fs, settingsPath);
    return rc;
}
