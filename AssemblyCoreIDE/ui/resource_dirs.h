#pragma once
// Where the IDE finds what ships next to it: the sample projects and the documents. A dist folder has them beside the executable
// (<exe dir>/sample, <exe dir>/docs); a development build finds them in the source tree, a few levels up.
#include <QString>

namespace acide {

QString sampleDir();      // "" when not found
QString docsDir();        // "" when not found

}  // namespace acide
