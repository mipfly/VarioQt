#ifndef ONEXLAUNCHPROVENANCE_H
#define ONEXLAUNCHPROVENANCE_H

namespace OneX {

enum class LaunchProvenance { InitialBootLaunch, Unknown };

// Initialized by the OneX bootstrap before the application services start.
LaunchProvenance launchProvenance();

} // namespace OneX

#endif
