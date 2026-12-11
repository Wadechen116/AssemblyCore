#pragma once
// New Project wizard, service side (IDE_PLAN A5 / V31_MIGRATION U6): the templates a project can start from, the sample projects that ship
// with the IDE, and making the new project's folder. Pure C++17, no Qt.
#include <string>
#include <vector>

namespace acide {

class IFileSystem;

// Something a new project can start from: a built-in template, or one of the sample projects (copied, never changed).
struct ProjectStarter {
    std::string id;            // template: "minimal" / "peri_main" / "events";  sample: the .acproj file name without extension, e.g. "01_hello_csr"
    std::string title;         // short, English (the UI translates the template titles; sample titles are shown as they are)
    std::string description;   // one or two sentences
    bool sample = false;
    std::string acproj;        // sample: the absolute path of its .acproj
    std::string folder;        // sample: the absolute folder it is copied from
};

// The three built-in templates, in this order: "minimal" (Main only: CSR writes, an ALU loop, halt), "peri_main" (Peri reads a sensor and
// publishes, Main picks it up: the program newProgramText() makes), "events" (.vector, a safe branch, a handler, BR.ERET).
std::vector<ProjectStarter> projectTemplates();
// The program text of a template ("" for an unknown id). Every template assembles with no errors and no warnings.
std::string templateProgramText(const std::string& id, const std::string& projectName);

// The sample projects under `sampleDir` (<sampleDir>/<folder>/<name>.acproj; a folder may hold several, e.g. 07_errors), sorted by id.
// description: the first paragraph of the folder's README.md after its heading (markdown marks removed), "" when there is none.
std::vector<ProjectStarter> listSamples(IFileSystem& fs, const std::string& sampleDir);

// What creating the project will do. folder = <location>/<name>; acproj = the project file in it (template: <name>.acproj;
// sample: the sample's .acproj file name); files = every file that will be written (absolute), for the wizard's summary page.
struct NewProjectPlan {
    std::string folder;
    std::string acproj;
    std::vector<std::string> files;
};
// false with `error` (English, one sentence) when: name is empty or not a valid folder name (letters, digits, '_', '-', '.'; not starting
// with '.'), location is empty, or <location>/<name> exists and is not empty.
bool planNewProject(IFileSystem& fs, const ProjectStarter& s, const std::string& location, const std::string& name, NewProjectPlan& plan, std::string& error);
// Writes the plan. Template: the .acproj (name, source = main.asm) and main.asm. Sample: every file of the sample folder, sub-folders included,
// EXCEPT build output folders (names starting with "out"), *.bak files and the .acide folder. Both: makes <folder>/.acide/drafts (crash recovery).
bool createNewProject(IFileSystem& fs, const ProjectStarter& s, const NewProjectPlan& plan, std::string& error);

}  // namespace acide
