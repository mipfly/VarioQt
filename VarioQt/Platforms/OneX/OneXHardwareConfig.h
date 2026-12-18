#ifndef ONEXHARDWARECONFIG_H
#define ONEXHARDWARECONFIG_H

#include "Hardware/DisplayPanel.h"

#include <sys/types.h>

/* /etc/onex/hardware.conf, the sole authority for the physical panel of a
   OneX unit (the contract of onex-usb-pkg and onex-usb-service): a regular
   file, not a symlink, owned by root, not group/world-writable, at most
   4096 bytes, of KEY=VALUE lines (blank lines and # comments allowed, CRLF
   accepted), every key at most once, exactly one PANEL=mono|rbw and
   RECOVERY_ENABLED, when present, 0 or 1. Anything else invalidates the
   whole file. The file is read, never executed or sourced, and settings.ini
   is never consulted. */
namespace OneX {

enum class HardwareConfigStatus {
    Valid,
    Missing,       // no such file
    Unreadable,    // open/stat/read failed
    Unsafe,        // symlink, not a regular file, wrong owner or writable by group/others
    Oversized,     // more than MaxHardwareConfigBytes
    Malformed,     // a line that is not KEY=VALUE with a valid key and value
    Duplicate,     // a key given more than once
    InvalidValue,  // PANEL not mono/rbw or RECOVERY_ENABLED not 0/1
    MissingPanel   // no PANEL line
};

struct HardwareConfig {
    HardwareConfigStatus status = HardwareConfigStatus::Missing;
    DisplayPanelType panel = DisplayPanelType::Mono; // meaningful only when valid()
    int line = 0;                                    // offending line (parse errors), else 0
    bool valid() const { return status == HardwareConfigStatus::Valid; }
};

static const char *const HardwareConfigPath = "/etc/onex/hardware.conf";
static const long MaxHardwareConfigBytes = 4096;
/* Exit status of a OneX process refused for an invalid hardware.conf, before
   any LCD access (EX_CONFIG, sysexits.h): for the supervisor's admission. */
static const int HardwareConfigExitCode = 78;

/* Capability declaration read by the supervisor before it admits an executable
   (plain text search, never by running it): this build takes the panel only
   from hardware.conf and refuses an invalid one with HardwareConfigExitCode.
   The text is a line of its own between newlines; change the version only
   with the supervisor admission contract. */
extern const char PanelContractCapability[];

HardwareConfig parseHardwareConfig(const char *data, long size);
HardwareConfig readHardwareConfig(const char *path, uid_t requiredOwner);
const char *describe(HardwareConfigStatus status);
// Returns config when valid; otherwise reports it for path and exits as below.
const HardwareConfig &requireValid(const HardwareConfig &config, const char *path);

/* The unit's configuration, read once from HardwareConfigPath (owner root)
   and fixed for the life of the process. A missing file (old system images
   never had one) means PANEL=mono. Returns it only when valid;
   otherwise writes one diagnostic line to stderr and ends the process with
   HardwareConfigExitCode, so no caller ever sees an invalid panel. */
const HardwareConfig &requireHardwareConfig();

} // namespace OneX

#endif
