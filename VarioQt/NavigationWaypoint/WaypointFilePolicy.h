#ifndef WAYPOINTFILEPOLICY_H
#define WAYPOINTFILEPOLICY_H
#include <QString>

// Static alias protection, not a security boundary against concurrent swaps.
namespace WaypointFilePolicy {
// One path interpretation shared by checks and operations. Absolute paths stay
// absolute; relative paths retain their components (including symlink/..).
QString targetPath(const QString &root, const QString &requestedName);
bool isProtectedTarget(const QString &root, const QString &requestedName);
}
#endif
