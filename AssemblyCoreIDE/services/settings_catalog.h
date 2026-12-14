#pragma once
// The user settings the IDE offers in Tools > Settings (IDE_PLAN A7, v31 U8): one table with the type, default, range, page and meaning of
// each. The code that reads a setting takes its default from here (settingDefault...), so a default is written once.
// Not in the table (state the IDE keeps, not choices of the user): window.*, recent.*, session.*, simparams.pinned*, isatop.*, blocks.custom*,
// blocks.toolbox, theme.<colour> overrides, paths.* (test hooks). Project options (.acproj) are not settings: see ProjectOption below.
#include <string>
#include <vector>

namespace acide {

class Settings;

enum class SettingType { Bool, Int, Choice, Text };

struct SettingChoice {
    std::string value;   // what is stored
    std::string label;   // English; the UI translates it
};

struct SettingInfo {
    std::string key;
    std::string page;            // "general", "editor", "debug"
    SettingType type = SettingType::Text;
    std::string defaultValue;    // as stored ("1"/"0" for Bool)
    int min = 0, max = 0;        // Int
    std::vector<SettingChoice> choices;   // Choice
    std::string label;           // English, short ("Show the Welcome page at startup")
    std::string help;            // English, one or two sentences: what it does and when to change it
    std::string unit;            // Int: "ms", "s", "%", "cycles" ("" = none)
    std::string warning;         // English; not empty = a risky value exists (see riskyValue)
    std::string riskyValue;      // the stored value that shows `warning` ("" = none)
    bool restartNeeded = false;  // takes effect for new tabs / after a restart (e.g. theme)
};

// Every setting of the dialog, in the order shown.
const std::vector<SettingInfo>& settingCatalog();
// nullptr when `key` is not in the table.
const SettingInfo* findSetting(const std::string& key);

// The default of a catalogued setting (the program's single source). A key that is not catalogued is a programming error: it returns "".
std::string settingDefault(const std::string& key);
int settingDefaultInt(const std::string& key);
bool settingDefaultBool(const std::string& key);

// Read a catalogued setting with its catalogued default.
std::string settingValue(const Settings& s, const std::string& key);
int settingInt(const Settings& s, const std::string& key);
bool settingBool(const Settings& s, const std::string& key);

// Checks a value for a setting: "" = fine, else an English message (out of range, not a number, not one of the choices).
std::string checkSettingValue(const SettingInfo& info, const std::string& value);
// The warning to show for `value` ("" = none).
std::string settingWarning(const SettingInfo& info, const std::string& value);

// Options of the open project (written to the .acproj), shown on the dialog's "Current project" page.
struct ProjectOption {
    std::string key;             // "call_model", "dataflow", "werror", "suppress", "output_dir"
    SettingType type = SettingType::Text;
    std::string defaultValue;
    std::vector<SettingChoice> choices;
    std::string label, help, warning, riskyValue;
};
const std::vector<ProjectOption>& projectOptions();

}  // namespace acide
