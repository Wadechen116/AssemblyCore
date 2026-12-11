#include "templates.h"

#include "new_project.h"

namespace acide {

// The text lives with the other templates (services/new_project.cpp): this is the "peri_main" one.
std::string newProgramText(const std::string& name) { return templateProgramText("peri_main", name); }

}  // namespace acide
