#include "CrashReporter.h"

#ifndef Q_OS_WIN
#include <execinfo.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <link.h>
#include <elf.h>
#include <ucontext.h>
#endif

#include <QDir>
#include <QDateTime>
#include <QDebug>

#ifndef Q_OS_WIN
namespace
{

// Everything the handler needs is built here, before the crash, so the handler
// itself only has to write bytes.
char  gReportPath[256];
char  gExePath[256];       // /proc/self/exe, resolved at install time
unsigned long gLoadBase  = 0;  // main object's load bias, for file offsets
unsigned long gTextStart = 0;  // mapped range of the executable, so the offset
unsigned long gTextEnd   = 0;  // annotation is only applied to its own frames
char  gHeader[512];
int   gHeaderLen   = 0;
bool  gInstalled   = false;
time_t gStartTime  = 0;

// Alternate stack, so a stack-overflow crash can still be reported. Fixed size:
// SIGSTKSZ is not a compile-time constant on current glibc.
const int kAltStackSize = 64 * 1024;
char  gAltStack[kAltStackSize];

const int kSignals[] = { SIGSEGV, SIGABRT, SIGBUS, SIGFPE, SIGILL };
const int kSignalCount = (int)(sizeof(kSignals)/sizeof(kSignals[0]));

/* What the kernel is telling us about the origin. si_code <= 0 means the signal
   was sent by a process rather than raised by the CPU, and in that case si_addr
   is not an address at all — the union member aliases si_pid. Reporting "fault
   address 0x1e1" for a kill() is how a hand-sent signal ends up looking like a
   wild pointer. */
const char *codeMeaning(int sig, int code)
{
    if(code <= 0) {
        switch(code) {
        case 0:  return "SI_USER (sent by kill)";
        case -1: return "SI_QUEUE (sent by sigqueue)";
        case -6: return "SI_TKILL (sent by tkill)";
        default: return "sent by another process";
        }
    }
    switch(sig) {
    case SIGSEGV: return code == 1 ? "SEGV_MAPERR (address not mapped)"
                                   : "SEGV_ACCERR (no permission for that access)";
    case SIGBUS:  return code == 1 ? "BUS_ADRALN (misaligned)"
                                   : "BUS_ADRERR (nonexistent physical address)";
    case SIGFPE:  return code == 1 ? "FPE_INTDIV (integer divide by zero)"
                                   : "FPE arithmetic error";
    case SIGILL:  return "ILL_ILLOPC (illegal opcode)";
    default:      return "raised by the CPU";
    }
}

const char *signalName(int sig)
{
    switch(sig) {
    case SIGSEGV: return "SIGSEGV (invalid memory access)";
    case SIGABRT: return "SIGABRT (abort/assert/uncaught exception)";
    case SIGBUS:  return "SIGBUS (bad memory alignment or access)";
    case SIGFPE:  return "SIGFPE (arithmetic error)";
    case SIGILL:  return "SIGILL (illegal instruction)";
    default:      return "unknown signal";
    }
}

// --- async-signal-safe output helpers -------------------------------------

void wr(int fd, const char *s)
{
    if(!s)return;
    ssize_t n = (ssize_t)strlen(s);
    while(n > 0) {
        ssize_t w = write(fd, s, (size_t)n);
        if(w <= 0)return;
        s += w; n -= w;
    }
}

// Unsigned decimal without snprintf.
void wrNum(int fd, unsigned long v)
{
    char b[32]; int i = (int)sizeof(b);
    b[--i] = '\0';
    if(v == 0) b[--i] = '0';
    while(v && i > 0) { b[--i] = (char)('0' + (v % 10)); v /= 10; }
    wr(fd, b + i);
}

void wrHex(int fd, unsigned long v)
{
    static const char *d = "0123456789abcdef";
    char b[32]; int i = (int)sizeof(b);
    b[--i] = '\0';
    if(v == 0) b[--i] = '0';
    while(v && i > 0) { b[--i] = d[v & 0xf]; v >>= 4; }
    wr(fd, "0x"); wr(fd, b + i);
}

// Copy a whole /proc file through, so the report keeps the mapping of the main
// binary — that is what turns a runtime address back into a file offset.
void wrProcFile(int fd, const char *path, const char *onlyContaining)
{
    int in = open(path, O_RDONLY);
    if(in < 0)return;
    char buf[1024];
    ssize_t n;
    // Line-at-a-time filtering, still only read()/write().
    char line[512]; int li = 0;
    while((n = read(in, buf, sizeof(buf))) > 0) {
        for(ssize_t i = 0; i < n; i++) {
            if(li < (int)sizeof(line) - 1) line[li++] = buf[i];
            if(buf[i] == '\n') {
                line[li] = '\0';
                if(!onlyContaining || strstr(line, onlyContaining))
                    wr(fd, line);
                li = 0;
            }
        }
    }
    close(in);
}

// --- the handler ----------------------------------------------------------

void handler(int sig, siginfo_t *info, void *ucontext)
{
    (void)ucontext;

    int fd = open(gReportPath, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if(fd < 0)
        fd = STDERR_FILENO;      // report something even if the path is gone

    wr(fd, "==== VarioQt crash ====\n");
    wr(fd, gHeader);             // version, build id, pid, start time

    wr(fd, "signal      : "); wr(fd, signalName(sig));
    wr(fd, " ["); wrNum(fd, (unsigned long)sig); wr(fd, "]\n");
    if(info) {
        wr(fd, "si_code     : "); wrNum(fd, (unsigned long)info->si_code);
        wr(fd, "  "); wr(fd, codeMeaning(sig, info->si_code)); wr(fd, "\n");

        if(info->si_code <= 0) {
            // Sent by a process: report who, and do not pretend si_addr is a
            // faulting address, because it is really si_pid.
            wr(fd, "sent by pid : "); wrNum(fd, (unsigned long)info->si_pid);
            wr(fd, "  uid "); wrNum(fd, (unsigned long)info->si_uid); wr(fd, "\n");
            wr(fd, "NOTE        : not a fault - this signal was sent to us\n");
        } else {
            wr(fd, "fault addr  : "); wrHex(fd, (unsigned long)info->si_addr); wr(fd, "\n");
        }
    }

    /* Registers at the moment of the fault, straight from the kernel's context.
       This does not depend on unwinding, so it survives the cases where the ARM
       unwinder cannot walk back through the signal trampoline: pc is the exact
       faulting instruction and lr its caller — usually enough to place the crash
       even when the frame list below stops at the handler. */
    if(ucontext) {
        const ucontext_t *uc = (const ucontext_t*)ucontext;
#if defined(__arm__)
        const unsigned long pc = (unsigned long)uc->uc_mcontext.arm_pc;
        const unsigned long lr = (unsigned long)uc->uc_mcontext.arm_lr;
        const unsigned long sp = (unsigned long)uc->uc_mcontext.arm_sp;
#elif defined(__x86_64__)
        const unsigned long pc = (unsigned long)uc->uc_mcontext.gregs[REG_RIP];
        const unsigned long lr = 0;
        const unsigned long sp = (unsigned long)uc->uc_mcontext.gregs[REG_RSP];
#else
        const unsigned long pc = 0, lr = 0, sp = 0;
#endif
        wr(fd, "\nfault pc    : "); wrHex(fd, pc);
        if(gTextEnd && pc >= gTextStart && pc < gTextEnd) { wr(fd, "   VarioQt+"); wrHex(fd, pc - gLoadBase); }
        wr(fd, "\nfault lr    : "); wrHex(fd, lr);
        if(gTextEnd && lr >= gTextStart && lr < gTextEnd) { wr(fd, "   VarioQt+"); wrHex(fd, lr - gLoadBase); }
        wr(fd, "\nfault sp    : "); wrHex(fd, sp); wr(fd, "\n");
    }
    wr(fd, "uptime_s    : "); wrNum(fd, (unsigned long)(time(NULL) - gStartTime)); wr(fd, "\n");

    // The load base: runtime address = base + file offset, so the addresses
    // below can be resolved later even against a PIE build.
    // Load base of the executable: runtime address = base + file offset, which
    // is what makes these addresses resolvable against a matching build later.
    wr(fd, "\nexecutable  : "); wr(fd, gExePath); wr(fd, "\n");
    wr(fd, "-- maps (main binary) --\n");
    wrProcFile(fd, "/proc/self/maps", gExePath[0] ? gExePath : "r-xp");

    wr(fd, "load base   : "); wrHex(fd, gLoadBase); wr(fd, "\n");

    /* Frames as runtime address AND as file offset. The offset is the useful
       one: "addr2line -e VarioQt <offset>" gives file:line straight away, so a
       report stays actionable without shipping the binary alongside it — the
       build id above says which build to point addr2line at. */
    wr(fd, "\n-- backtrace (addr / file offset) --\n");
    void *frames[64];
    int n = backtrace(frames, 64);
    for(int i = 0; i < n; i++) {
        const unsigned long a = (unsigned long)frames[i];
        wr(fd, "  #"); wrNum(fd, (unsigned long)i); wr(fd, "  ");
        wrHex(fd, a);
        if(gTextEnd && a >= gTextStart && a < gTextEnd) {
            wr(fd, "   VarioQt+"); wrHex(fd, a - gLoadBase);
        }
        wr(fd, "\n");
    }
    wr(fd, "\n-- symbols --\n");
    backtrace_symbols_fd(frames, n, fd);   // async-signal-safe, no malloc

    wr(fd, "==== end ====\n\n");

    if(fd != STDERR_FILENO) { fsync(fd); close(fd); }
    sync();

    // Back to the default disposition so the exit code and core dump are what
    // the init script expects (139 for SIGSEGV, and so on).
    signal(sig, SIG_DFL);
    raise(sig);
}

// Build id, read from the ELF note at startup (not in the handler).
int buildIdCallback(struct dl_phdr_info *info, size_t size, void *data)
{
    (void)size;
    char *out = (char*)data;
    if(info->dlpi_name && info->dlpi_name[0] != '\0')
        return 0;                                   // only the main executable

    // Mapped span of the executable: only frames inside it get a file offset.
    for(int i = 0; i < info->dlpi_phnum; i++) {
        const ElfW(Phdr) &ph = info->dlpi_phdr[i];
        if(ph.p_type != PT_LOAD)continue;
        const unsigned long lo = (unsigned long)(info->dlpi_addr + ph.p_vaddr);
        const unsigned long hi = lo + (unsigned long)ph.p_memsz;
        if(gTextStart == 0 || lo < gTextStart) gTextStart = lo;
        if(hi > gTextEnd) gTextEnd = hi;
    }

    for(int i = 0; i < info->dlpi_phnum; i++) {
        const ElfW(Phdr) &ph = info->dlpi_phdr[i];
        if(ph.p_type != PT_NOTE)continue;

        const char *p   = (const char*)(info->dlpi_addr + ph.p_vaddr);
        const char *end = p + ph.p_memsz;
        while(p + sizeof(ElfW(Nhdr)) <= end) {
            const ElfW(Nhdr) *nh = (const ElfW(Nhdr)*)p;
            const char *name = p + sizeof(ElfW(Nhdr));
            const char *desc = name + ((nh->n_namesz + 3) & ~3);
            gLoadBase = (unsigned long)info->dlpi_addr;
            if(nh->n_type == NT_GNU_BUILD_ID && nh->n_namesz == 4 &&
               memcmp(name, "GNU", 4) == 0) {
                static const char *d = "0123456789abcdef";
                unsigned len = nh->n_descsz > 20 ? 20 : nh->n_descsz;
                for(unsigned k = 0; k < len; k++) {
                    out[k*2]   = d[(unsigned char)desc[k] >> 4];
                    out[k*2+1] = d[(unsigned char)desc[k] & 0xf];
                }
                out[len*2] = '\0';
                return 1;
            }
            p = desc + ((nh->n_descsz + 3) & ~3);
        }
    }
    return 1;
}

} // namespace
#endif // !Q_OS_WIN

void CrashReporter::install(const QString &reportDir, const QString &appVersion)
{
#ifdef Q_OS_WIN
    Q_UNUSED(reportDir);
    Q_UNUSED(appVersion);
    return;
#else
    if(gInstalled)return;

    QDir().mkpath(reportDir);

    gStartTime = time(NULL);

    ssize_t elen = readlink("/proc/self/exe", gExePath, sizeof(gExePath) - 1);
    gExePath[elen > 0 ? elen : 0] = '\0';

    // One file per process: a process crashes once, and the name carries enough
    // to sort reports without the handler having to format anything.
    const QString path = reportDir + "/crash-"
            + QDateTime::currentDateTime().toString("yyyyMMdd-hhmmss")
            + "-" + QString::number((int)getpid()) + ".txt";
    strncpy(gReportPath, path.toUtf8().constData(), sizeof(gReportPath) - 1);
    gReportPath[sizeof(gReportPath) - 1] = '\0';

    char buildId[64] = "unknown";
    dl_iterate_phdr(buildIdCallback, buildId);

    const QString header =
            "version     : " + appVersion + "\n"
            "build id    : " + QString(buildId) + "\n"
            "pid         : " + QString::number((int)getpid()) + "\n"
            "started     : " + QDateTime::currentDateTime().toString(Qt::ISODate) + "\n"
            "crashed     : (see file mtime)\n";
    QByteArray h = header.toUtf8();
    gHeaderLen = qMin((int)h.size(), (int)sizeof(gHeader) - 1);
    memcpy(gHeader, h.constData(), (size_t)gHeaderLen);
    gHeader[gHeaderLen] = '\0';

    // Resolve the unwinder now: the first backtrace() call can allocate, which
    // must not happen inside the handler.
    void *warm[4];
    backtrace(warm, 4);

    stack_t ss;
    ss.ss_sp    = gAltStack;
    ss.ss_size  = sizeof(gAltStack);
    ss.ss_flags = 0;
    sigaltstack(&ss, NULL);

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = handler;
    sa.sa_flags     = SA_SIGINFO | SA_ONSTACK | SA_RESETHAND;
    sigemptyset(&sa.sa_mask);
    for(int i = 0; i < kSignalCount; i++)
        sigaction(kSignals[i], &sa, NULL);

    gInstalled = true;
    qDebug() << "CrashReporter: reports ->" << gReportPath << "build id" << buildId;
#endif
}
