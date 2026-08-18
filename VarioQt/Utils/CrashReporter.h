#ifndef CRASHREPORTER_H
#define CRASHREPORTER_H

#include <QString>

/* Writes a self-contained crash report when the process dies on a fatal signal.

   "Self-contained" is the point: the report carries the resolved function names,
   the build id and the load base, so a crash can be read without keeping the
   binary from every deploy around to symbolise against. Function names come out
   of the dynamic symbol table (the .pro links with -rdynamic); the load base and
   build id are there so that, when file:line is wanted, addr2line can still be
   pointed at a matching build.

   Everything executed from the handler is async-signal-safe: open/read/write and
   backtrace_symbols_fd only. No malloc, no QString, no qDebug. The handler ends
   by re-raising the signal through the default disposition, so the exit code the
   init script sees (139 for SIGSEGV, and the core dump) is unchanged. */
namespace CrashReporter
{
    // Call once, as early in main() as possible.
    void install(const QString &reportDir, const QString &appVersion);
}

#endif // CRASHREPORTER_H
