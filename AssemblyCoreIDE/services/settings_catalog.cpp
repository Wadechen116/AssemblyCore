#include "settings_catalog.h"

#include <cerrno>
#include <cstdlib>

#include "settings.h"

// The English texts are marked for lupdate (the services do not use Qt: the macro only marks them); the settings dialog shows them through
// QCoreApplication::translate("SettingsCatalog", ...). lupdate reads this file too (ui/CMakeLists.txt, acide_update_translations).
#ifndef QT_TRANSLATE_NOOP
#define QT_TRANSLATE_NOOP(scope, text) text
#endif

namespace acide {

namespace {

SettingInfo boolSetting(const char* page, const char* key, bool def, const char* label, const char* help) {
    SettingInfo s;
    s.key = key; s.page = page; s.type = SettingType::Bool; s.defaultValue = def ? "1" : "0"; s.label = label; s.help = help;
    return s;
}
SettingInfo intSetting(const char* page, const char* key, int def, int mn, int mx, const char* unit, const char* label, const char* help) {
    SettingInfo s;
    s.key = key; s.page = page; s.type = SettingType::Int; s.defaultValue = std::to_string(def); s.min = mn; s.max = mx; s.unit = unit;
    s.label = label; s.help = help;
    return s;
}
SettingInfo choiceSetting(const char* page, const char* key, const char* def, std::vector<SettingChoice> choices, const char* label, const char* help) {
    SettingInfo s;
    s.key = key; s.page = page; s.type = SettingType::Choice; s.defaultValue = def; s.choices = std::move(choices); s.label = label; s.help = help;
    return s;
}

std::vector<SettingInfo> buildCatalog() {
    std::vector<SettingInfo> v;
    // --- general ---
    v.push_back(choiceSetting("general", "ui.language", "auto",
                              {{"auto", QT_TRANSLATE_NOOP("SettingsCatalog", "Automatic (system language)")}, {"en", QT_TRANSLATE_NOOP("SettingsCatalog", "English")}, {"zh_TW", QT_TRANSLATE_NOOP("SettingsCatalog", "Traditional Chinese")}},
                              QT_TRANSLATE_NOOP("SettingsCatalog", "Language"),
                              QT_TRANSLATE_NOOP("SettingsCatalog", "The language of menus and messages. Automatic follows the language of the system. Changing it rebuilds the main window.")));
    {
        SettingInfo s = choiceSetting("general", "theme", "dark", {{"dark", QT_TRANSLATE_NOOP("SettingsCatalog", "Dark")}, {"light", QT_TRANSLATE_NOOP("SettingsCatalog", "Light")}}, QT_TRANSLATE_NOOP("SettingsCatalog", "Colour theme"),
                                      QT_TRANSLATE_NOOP("SettingsCatalog", "Dark or light colours for the editors. It applies to tabs opened after the change; reopen a tab or restart to see it everywhere."));
        s.restartNeeded = true;
        v.push_back(s);
    }
    v.push_back(boolSetting("general", "welcome.show", true, QT_TRANSLATE_NOOP("SettingsCatalog", "Show the Welcome page at startup"),
                            QT_TRANSLATE_NOOP("SettingsCatalog", "Opens the Welcome page (recent projects, examples) when the IDE starts without a project. Turn it off if you do not use it.")));
    v.push_back(intSetting("general", "build.debounceMs", 300, 0, 5000, "ms", QT_TRANSLATE_NOOP("SettingsCatalog", "Build delay after typing"),
                           QT_TRANSLATE_NOOP("SettingsCatalog", "How long the IDE waits after your last key press before it builds again to show errors. Raise it if typing feels slow on a large program.")));
    {
        SettingInfo s = intSetting("general", "recovery.draftSeconds", 30, 0, 3600, "s", QT_TRANSLATE_NOOP("SettingsCatalog", "Save recovery drafts every"),
                                   QT_TRANSLATE_NOOP("SettingsCatalog", "How often unsaved changes are copied to a recovery draft, so they can be restored after a crash. 0 switches drafts off."));
        s.riskyValue = "0";
        s.warning = QT_TRANSLATE_NOOP("SettingsCatalog", "Recovery drafts are off: unsaved work cannot be recovered after a crash.");
        v.push_back(s);
    }
    // --- editor ---
    v.push_back(intSetting("editor", "blocks.zoom", 66, 25, 300, "%", QT_TRANSLATE_NOOP("SettingsCatalog", "Block canvas zoom"),
                           QT_TRANSLATE_NOOP("SettingsCatalog", "The zoom a block program opens with. Lower it to see more blocks at once, raise it for bigger text.")));
    v.push_back(boolSetting("editor", "blocks.animate", true, QT_TRANSLATE_NOOP("SettingsCatalog", "Animate blocks"),
                            QT_TRANSLATE_NOOP("SettingsCatalog", "The soft, bouncy effects when blocks snap together or move. Turn it off on a slow computer or if the movement distracts you.")));
    v.push_back(boolSetting("editor", "blocks.exec.values", true, QT_TRANSLATE_NOOP("SettingsCatalog", "Show values while running"),
                            QT_TRANSLATE_NOOP("SettingsCatalog", "While the program runs, each block shows what it just did (the values it read and wrote).")));
    v.push_back(boolSetting("editor", "blocks.exec.flash", true, QT_TRANSLATE_NOOP("SettingsCatalog", "Flash the running block"),
                            QT_TRANSLATE_NOOP("SettingsCatalog", "While the program runs, the block being executed flashes and the flow between blocks is drawn, so you can follow where the run goes.")));
    v.push_back(boolSetting("editor", "blocks.exec.heat", true, QT_TRANSLATE_NOOP("SettingsCatalog", "Heat map of block runs"),
                            QT_TRANSLATE_NOOP("SettingsCatalog", "Colours each block by how often it ran, so the busy parts of the program stand out.")));
    // --- debug ---
    v.push_back(choiceSetting("debug", "sim.fetch_default", "eeprom", {{"eeprom", QT_TRANSLATE_NOOP("SettingsCatalog", "From the EEPROM image")}, {"frontend", QT_TRANSLATE_NOOP("SettingsCatalog", "From the front end")}},
                              QT_TRANSLATE_NOOP("SettingsCatalog", "Where the simulator fetches code"),
                              QT_TRANSLATE_NOOP("SettingsCatalog", "The fetch model a new debug session starts with: decode the program from the EEPROM image (like the chip at boot) or feed it through the front end. A project's own simulator parameters still win.")));
    v.push_back(intSetting("debug", "debug.runCycles", 1000, 1, 2000000000, QT_TRANSLATE_NOOP("SettingsCatalog", "cycles"), QT_TRANSLATE_NOOP("SettingsCatalog", "Run for N cycles: default"),
                           QT_TRANSLATE_NOOP("SettingsCatalog", "The number of cycles Debug > Run for N cycles offers. It also remembers the last number you entered.")));
    v.push_back(boolSetting("debug", "execution.live", true, QT_TRANSLATE_NOOP("SettingsCatalog", "Live execution view"),
                            QT_TRANSLATE_NOOP("SettingsCatalog", "While debugging, the time line of the execution view follows the running simulator (the last instructions of both sequencers). The same switch as the live box on that view.")));
    v.push_back(boolSetting("debug", "simulator.timeline", true, QT_TRANSLATE_NOOP("SettingsCatalog", "Show the timeline"),
                            QT_TRANSLATE_NOOP("SettingsCatalog", "Shows the run controls, the cycle slider and the sequencers under the diagram of the Simulator page. Hidden, the diagram has the whole page.")));
    v.push_back(boolSetting("debug", "autodebug.auto", false, QT_TRANSLATE_NOOP("SettingsCatalog", "Auto debug after every build"),
                            QT_TRANSLATE_NOOP("SettingsCatalog", "Runs Auto debug (look only, nothing is changed) after every successful build. Turn it on to catch run-time mistakes early; it costs some time per build.")));
    v.push_back(intSetting("debug", "autodebug.cycles", 200000, 1000, 200000000, QT_TRANSLATE_NOOP("SettingsCatalog", "cycles"), QT_TRANSLATE_NOOP("SettingsCatalog", "Auto debug run length"),
                           QT_TRANSLATE_NOOP("SettingsCatalog", "How many cycles Auto debug runs the program for when it looks for mistakes. Raise it for programs that take long to reach the interesting part.")));
    v.push_back(choiceSetting("debug", "live.ch341_driver", "library",
                              {{"library", QT_TRANSLATE_NOOP("SettingsCatalog", "AutoDetectDevice library")}, {"sdk", QT_TRANSLATE_NOOP("SettingsCatalog", "WCH SDK (CH341DLLA64.DLL)")}},
                              QT_TRANSLATE_NOOP("SettingsCatalog", "CH341 driver"),
                              QT_TRANSLATE_NOOP("SettingsCatalog", "Which code talks to a CH341 for the real I2C devices: the AutoDetectDevice library (like the other USB-I2C adapters) or WCH's own SDK directly (the driver of earlier versions). Connections opened after the change use it. Only the Windows build has the library; elsewhere the SDK is used.")));
    v.push_back(choiceSetting("debug", "live.autodetect", "ask",
                              {{"ask", QT_TRANSLATE_NOOP("SettingsCatalog", "Ask first")}, {"auto", QT_TRANSLATE_NOOP("SettingsCatalog", "Scan without asking")},
                               {"off", QT_TRANSLATE_NOOP("SettingsCatalog", "Off")}},
                              QT_TRANSLATE_NOOP("SettingsCatalog", "Add sensors when an adapter is plugged in"),
                              QT_TRANSLATE_NOOP("SettingsCatalog", "When a USB-I2C adapter that no connection of the project uses is plugged in: offer to look for the sensors on its bus (a bar above the editors), look right away, or do nothing. The sensors found are added to the hardware description only after you confirm them. Not while debugging: the offer comes when the session ends.")));
    v.push_back(boolSetting("debug", "live.hotplug", true, QT_TRANSLATE_NOOP("SettingsCatalog", "Watch for USB-I2C adapters being plugged in"),
                            QT_TRANSLATE_NOOP("SettingsCatalog", "Keeps the list of USB-I2C adapters (status bar, Hardware Designer) up to date as they are plugged in and pulled out. Off: the list is refreshed only when you click the adapter count in the status bar. Needs the Windows build with the AutoDetectDevice library.")));
    return v;
}

std::vector<ProjectOption> buildProjectOptions() {
    std::vector<ProjectOption> v;
    {
        ProjectOption o;
        o.key = "call_model"; o.type = SettingType::Choice; o.defaultValue = "inline";
        o.choices = {{"inline", QT_TRANSLATE_NOOP("SettingsCatalog", "Inline")}, {"softret", QT_TRANSLATE_NOOP("SettingsCatalog", "Soft return")}};
        o.label = QT_TRANSLATE_NOOP("SettingsCatalog", "Call model");
        o.help = QT_TRANSLATE_NOOP("SettingsCatalog", "How CALL and RET are built: inline copies the subroutine at each call; soft return emits it once, the caller stores a return id and RET goes back by it (Main only). Soft return keeps the program smaller.");
        v.push_back(o);
    }
    {
        ProjectOption o;
        o.key = "dataflow"; o.type = SettingType::Choice; o.defaultValue = "warn";
        o.choices = {{"off", QT_TRANSLATE_NOOP("SettingsCatalog", "Off")}, {"warn", QT_TRANSLATE_NOOP("SettingsCatalog", "Warning")}, {"error", QT_TRANSLATE_NOOP("SettingsCatalog", "Error")}};
        o.label = QT_TRANSLATE_NOOP("SettingsCatalog", "Read-before-write check");
        o.help = QT_TRANSLATE_NOOP("SettingsCatalog", "Whether the assembler checks that a value is written before it is read: a warning, an error that stops the build, or no check.");
        o.riskyValue = "off";
        o.warning = QT_TRANSLATE_NOOP("SettingsCatalog", "The assembler no longer checks that values are written before they are read, so such mistakes are only found when running.");
        v.push_back(o);
    }
    {
        ProjectOption o;
        o.key = "werror"; o.type = SettingType::Bool; o.defaultValue = "0";
        o.label = QT_TRANSLATE_NOOP("SettingsCatalog", "Treat warnings as errors");
        o.help = QT_TRANSLATE_NOOP("SettingsCatalog", "A build with any warning fails. Turn it on when the program should build without warnings.");
        v.push_back(o);
    }
    {
        ProjectOption o;
        o.key = "suppress"; o.type = SettingType::Text; o.defaultValue = "";
        o.label = QT_TRANSLATE_NOOP("SettingsCatalog", "Hide warnings");
        o.help = QT_TRANSLATE_NOOP("SettingsCatalog", "Warning codes to hide, separated by spaces or commas. Suppressed warnings are no longer shown, so use it only for warnings you have checked.");
        v.push_back(o);
    }
    {
        ProjectOption o;
        o.key = "output_dir"; o.type = SettingType::Text; o.defaultValue = "out";
        o.label = QT_TRANSLATE_NOOP("SettingsCatalog", "Output folder");
        o.help = QT_TRANSLATE_NOOP("SettingsCatalog", "Where the build writes its files, relative to the project file.");
        v.push_back(o);
    }
    return v;
}

// A whole decimal int (sign allowed); false for anything else.
bool parseInt(const std::string& t, long long& out) {
    if (t.empty()) return false;
    errno = 0;
    char* end = nullptr;
    out = std::strtoll(t.c_str(), &end, 10);
    return errno == 0 && end && *end == '\0' && !(t[0] == ' ' || t[0] == '\t');
}

bool isTrue(const std::string& v) { return v == "1" || v == "true"; }
bool isFalse(const std::string& v) { return v == "0" || v == "false"; }

}  // namespace

const std::vector<SettingInfo>& settingCatalog() {
    static const std::vector<SettingInfo> v = buildCatalog();
    return v;
}

const SettingInfo* findSetting(const std::string& key) {
    for (const SettingInfo& s : settingCatalog()) if (s.key == key) return &s;
    return nullptr;
}

std::string settingDefault(const std::string& key) {
    const SettingInfo* s = findSetting(key);
    return s ? s->defaultValue : std::string();
}
int settingDefaultInt(const std::string& key) {
    long long n = 0;
    return parseInt(settingDefault(key), n) ? (int)n : 0;
}
bool settingDefaultBool(const std::string& key) { return isTrue(settingDefault(key)); }

// A stored value that is missing or not valid for the setting reads as the default.
std::string settingValue(const Settings& s, const std::string& key) {
    const SettingInfo* info = findSetting(key);
    if (!info) return s.get(key);
    if (!s.has(key)) return info->defaultValue;
    const std::string v = s.get(key);
    return checkSettingValue(*info, v).empty() ? v : info->defaultValue;
}
// Out of range is clamped into the range; not a number reads as the default.
int settingInt(const Settings& s, const std::string& key) {
    const SettingInfo* info = findSetting(key);
    if (!info) return s.getInt(key);
    long long n = 0;
    if (!s.has(key) || !parseInt(s.get(key), n)) return settingDefaultInt(key);
    if (info->type == SettingType::Int) {
        if (n < info->min) n = info->min;
        if (n > info->max) n = info->max;
    }
    return (int)n;
}
// "1"/"true" = on, "0"/"false" = off (Settings::setBool writes "1"/"0"); anything else reads as the default.
bool settingBool(const Settings& s, const std::string& key) {
    const SettingInfo* info = findSetting(key);
    if (!info) return s.getBool(key);
    if (!s.has(key)) return isTrue(info->defaultValue);
    const std::string v = s.get(key);
    if (isTrue(v)) return true;
    if (isFalse(v)) return false;
    return isTrue(info->defaultValue);
}

std::string checkSettingValue(const SettingInfo& info, const std::string& value) {
    switch (info.type) {
    case SettingType::Bool:
        if (isTrue(value) || isFalse(value)) return "";
        return "must be 1 (on) or 0 (off)";
    case SettingType::Int: {
        long long n = 0;
        if (!parseInt(value, n)) return "not a whole number";
        if (n < info.min || n > info.max)
            return "must be between " + std::to_string(info.min) + " and " + std::to_string(info.max) + (info.unit.empty() ? "" : " " + info.unit);
        return "";
    }
    case SettingType::Choice: {
        std::string list;
        for (const SettingChoice& c : info.choices) {
            if (c.value == value) return "";
            list += (list.empty() ? "" : ", ") + c.value;
        }
        return "must be one of: " + list;
    }
    case SettingType::Text:
        return "";
    }
    return "";
}

std::string settingWarning(const SettingInfo& info, const std::string& value) {
    return !info.warning.empty() && !info.riskyValue.empty() && value == info.riskyValue ? info.warning : std::string();
}

const std::vector<ProjectOption>& projectOptions() {
    static const std::vector<ProjectOption> v = buildProjectOptions();
    return v;
}

}  // namespace acide
