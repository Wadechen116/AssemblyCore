#pragma once
// Where the IDE finds what ships next to it: the sample projects and the documents. A dist folder has them beside the executable
// (<exe dir>/sample, <exe dir>/docs); a development build finds them in the source tree, a few levels up.
// The environment variable ACIDE_HOME names an install (or source) root that is searched first: for builds outside the source tree
// and for tests. Unset = the search above only.
#include <QString>

namespace acide {

QString sampleDir();      // "" when not found
QString docsDir();        // "" when not found
QString installHome();    // ACIDE_HOME (cleaned, '/' separators), "" when unset

}  // namespace acide
