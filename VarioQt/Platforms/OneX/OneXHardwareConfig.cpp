#include "OneXHardwareConfig.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {

using OneX::HardwareConfig;
using OneX::HardwareConfigStatus;

bool isBlank(char c) { return c == ' ' || c == '\t'; }

bool equals(const char *begin, const char *end, const char *text)
{
    const size_t length = std::strlen(text);
    return size_t(end - begin) == length && std::memcmp(begin, text, length) == 0;
}

// [A-Z][A-Z0-9_]*, as onex-usb-pkg and onex-usb-service.
bool validKey(const char *begin, const char *end)
{
    if (begin == end || *begin < 'A' || *begin > 'Z')
        return false;
    for (const char *c = begin; c != end; ++c) {
        if (!((*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == '_'))
            return false;
    }
    return true;
}

// Printable ASCII without blanks or shell metacharacters, as onex-usb-service.
bool validValue(const char *begin, const char *end)
{
    if (begin == end)
        return false;
    for (const char *c = begin; c != end; ++c) {
        const unsigned char u = static_cast<unsigned char>(*c);
        if (u <= 0x20 || u >= 0x7f || u == '"' || u == '\'' || u == '`' || u == '$' || u == ';')
            return false;
    }
    return true;
}

HardwareConfig rejected(HardwareConfigStatus status, int line = 0)
{
    HardwareConfig config;
    config.status = status;
    config.line = line;
    return config;
}

} // namespace

namespace OneX {

HardwareConfig parseHardwareConfig(const char *data, long size)
{
    HardwareConfig config;
    bool havePanel = false;
    std::set<std::string> keys;
    const char *const end = data + size;
    int line = 0;
    for (const char *next = data; next < end;) {
        ++line;
        const char *begin = next;
        const char *eol = static_cast<const char *>(std::memchr(begin, '\n', size_t(end - begin)));
        const char *stop = eol ? eol : end;
        next = eol ? eol + 1 : end;
        if (stop > begin && stop[-1] == '\r')
            --stop;
        while (begin < stop && isBlank(*begin))
            ++begin;
        while (stop > begin && isBlank(stop[-1]))
            --stop;
        if (begin == stop || *begin == '#')
            continue;

        const char *eq = static_cast<const char *>(std::memchr(begin, '=', size_t(stop - begin)));
        if (!eq || !validKey(begin, eq) || !validValue(eq + 1, stop))
            return rejected(HardwareConfigStatus::Malformed, line);
        if (!keys.insert(std::string(begin, eq)).second)
            return rejected(HardwareConfigStatus::Duplicate, line);
        if (equals(begin, eq, "PANEL")) {
            if (equals(eq + 1, stop, "mono"))
                config.panel = DisplayPanelType::Mono;
            else if (equals(eq + 1, stop, "rbw"))
                config.panel = DisplayPanelType::Rbw;
            else
                return rejected(HardwareConfigStatus::InvalidValue, line);
            havePanel = true;
        } else if (equals(begin, eq, "RECOVERY_ENABLED")
                   && !equals(eq + 1, stop, "0") && !equals(eq + 1, stop, "1")) {
            return rejected(HardwareConfigStatus::InvalidValue, line);
        }
    }
    config.status = havePanel ? HardwareConfigStatus::Valid : HardwareConfigStatus::MissingPanel;
    return config;
}

HardwareConfig readHardwareConfig(const char *path, uid_t requiredOwner)
{
    // The final component is never followed; a FIFO cannot block the open.
    const int fd = ::open(path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) {
        return rejected(errno == ENOENT ? HardwareConfigStatus::Missing
                        : errno == ELOOP ? HardwareConfigStatus::Unsafe
                                         : HardwareConfigStatus::Unreadable);
    }
    char data[MaxHardwareConfigBytes + 1];
    long size = 0;
    HardwareConfigStatus status = HardwareConfigStatus::Valid;
    struct stat st;
    if (::fstat(fd, &st) != 0) {
        status = HardwareConfigStatus::Unreadable;
    } else if (!S_ISREG(st.st_mode) || st.st_uid != requiredOwner || (st.st_mode & 022) != 0) {
        status = HardwareConfigStatus::Unsafe;
    } else if (st.st_size > MaxHardwareConfigBytes) {
        status = HardwareConfigStatus::Oversized;
    } else {
        // Up to one byte past the limit, so a file that grew is still refused.
        while (size < long(sizeof(data))) {
            const ssize_t n = ::read(fd, data + size, sizeof(data) - size_t(size));
            if (n == 0)
                break;
            if (n < 0 && errno == EINTR)
                continue;
            if (n < 0) {
                status = HardwareConfigStatus::Unreadable;
                break;
            }
            size += n;
        }
        if (size > MaxHardwareConfigBytes)
            status = HardwareConfigStatus::Oversized;
    }
    ::close(fd);
    return status == HardwareConfigStatus::Valid ? parseHardwareConfig(data, size) : rejected(status);
}

const char *describe(HardwareConfigStatus status)
{
    switch (status) {
    case HardwareConfigStatus::Valid: return "valid";
    case HardwareConfigStatus::Missing: return "missing";
    case HardwareConfigStatus::Unreadable: return "unreadable";
    case HardwareConfigStatus::Unsafe: return "unsafe file (symlink, type, owner or permissions)";
    case HardwareConfigStatus::Oversized: return "larger than 4096 bytes";
    case HardwareConfigStatus::Malformed: return "malformed line";
    case HardwareConfigStatus::Duplicate: return "duplicate key";
    case HardwareConfigStatus::InvalidValue: return "invalid PANEL or RECOVERY_ENABLED value";
    case HardwareConfigStatus::MissingPanel: return "no PANEL";
    }
    return "invalid";
}

const char PanelContractCapability[] __attribute__((used)) =
    "\nONEX-CAPABILITY panel-hwconf=1\n";

const HardwareConfig &requireValid(const HardwareConfig &config, const char *path)
{
    if (!config.valid()) {
        if (config.line > 0)
            std::fprintf(stderr, "OneX: %s: %s at line %d; LCD not initialised, exit %d\n",
                         path, describe(config.status), config.line, HardwareConfigExitCode);
        else
            std::fprintf(stderr, "OneX: %s: %s; LCD not initialised, exit %d\n",
                         path, describe(config.status), HardwareConfigExitCode);
        std::fflush(stderr);
        std::_Exit(HardwareConfigExitCode);
    }
    return config;
}

const HardwareConfig &requireHardwareConfig()
{
    // Keeps the capability text in the linked executable under section GC.
    (void)*static_cast<const volatile char *>(PanelContractCapability);
    static const HardwareConfig config = [] {
        HardwareConfig c = readHardwareConfig(HardwareConfigPath, 0);
        /* No file at all: a unit still on the old system image, which never
           had one. It has the black/white panel; start with that, so the
           application -- and the system update it brings -- can run. An
           existing file that is invalid is still refused below. */
        if (c.status == HardwareConfigStatus::Missing) {
            std::fprintf(stderr, "OneX: %s missing; assuming PANEL=mono\n", HardwareConfigPath);
            std::fflush(stderr);
            c.status = HardwareConfigStatus::Valid;
            c.panel = DisplayPanelType::Mono;
            c.line = 0;
        }
        return c;
    }();
    return requireValid(config, HardwareConfigPath);
}

} // namespace OneX
