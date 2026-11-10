#ifndef BUTTONINPUTTRACE_H
#define BUTTONINPUTTRACE_H
// F2-C diagnostic build only. No routing/state changes or telemetry payloads.
#ifdef VARIOQT_INPUT_TRACE
#include <QtGlobal>
#include <atomic>
#include <mutex>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cerrno>
#include <utility>
#include <fcntl.h>
#include <unistd.h>
namespace ButtonInputTrace {
constexpr unsigned MaxRows=1024;
constexpr unsigned RowBytes=320;
struct Context {
    int state=-1, armed=-1, held=-1, active=-1, result=-1, origin=-1;
    quint64 generation=0, activation=0, epoch=0, loop=0;
};
template<class Audio> Context context(const Audio &a) {
    Context c; c.origin=static_cast<int>(a.source.origin); c.generation=a.source.generation;
    c.activation=a.context.activation; c.epoch=a.context.epoch; c.loop=a.context.loop; return c;
}
inline qint64 monotonicMs() {
    timespec t{};
    return clock_gettime(CLOCK_MONOTONIC,&t)==0 ? qint64(t.tv_sec)*1000+t.tv_nsec/1000000 : -1;
}
struct Store {
    std::mutex mutex;
    std::atomic<unsigned> dropped{0};
    unsigned rows=0;
    int fd=-1;
    qint64 lastShort=-1;
    Store() {
        // Existing directory only, no symlink following or overwritten evidence.
        const char *dir=std::getenv("ONEX_BUTTON_TRACE_DIR");
        if (!dir) dir="/tmp";
        int d=open(dir,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
        timespec t{};
        if (d<0 || clock_gettime(CLOCK_MONOTONIC,&t)!=0) { if(d>=0) close(d); return; }
        char name[100];
        std::snprintf(name,sizeof(name),"onex-button-trace-%ld-%lld-%ld.log",
            static_cast<long>(getpid()),static_cast<long long>(t.tv_sec),t.tv_nsec);
        fd=openat(d,name,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
        close(d);
    }
    ~Store() { if (fd>=0) close(fd); }
};
inline Store &store() { static Store s; return s; }
inline void event(const char *stage,const char *adapter,const char *kind,int button,
                  int detail=0,Context c=Context()) {
    auto &s=store();
    std::unique_lock<std::mutex> lock(s.mutex,std::try_to_lock);
    if (!lock.owns_lock()) { ++s.dropped; return; }
    if (s.fd<0 || s.rows>=MaxRows) return;
    const qint64 now=monotonicMs();
    int duplicate=0;
    if (button==1 && kind[0]=='S' && kind[1]=='h' && stage[0]=='h') {
        duplicate=s.lastShort>=0 && now>=s.lastShort && now-s.lastShort<=250;
        s.lastShort=now; // candidate only: no deduplication or input suppression
    }
    char row[RowBytes];
    const int n=std::snprintf(row,sizeof(row),
        "ONEXBTN v=1 pid=%ld seq=%u ms=%lld stage=%s adapter=%s event=%s b=%d detail=%d state=%d armed=%d held=%d active=%d result=%d origin=%d gen=%llu activation=%llu epoch=%llu loop=%llu dup=%d dropped=%u cap=%d\n",
        static_cast<long>(getpid()),s.rows+1,static_cast<long long>(now),stage,adapter,kind,button,detail,
        c.state,c.armed,c.held,c.active,c.result,c.origin,
        static_cast<unsigned long long>(c.generation),static_cast<unsigned long long>(c.activation),
        static_cast<unsigned long long>(c.epoch),static_cast<unsigned long long>(c.loop),duplicate,
        s.dropped.load(),s.rows+1==MaxRows);
    if (n<=0 || n>=int(sizeof(row))) { ++s.dropped; return; }
    ++s.rows;
    if (write(s.fd,row,n)!=n) { close(s.fd); s.fd=-1; } // no retry/partial-row publication
}
template<class Getter> struct Scope {
    const char *stage,*kind;
    int button,detail,result=-1;
    Getter get;
    bool live=true;
    Scope(const char *s,const char *k,int b,int d,Getter g):stage(s),kind(k),button(b),detail(d),get(g) {
        event(stage,"before",kind,button,detail,get());
    }
    Scope(const Scope &)=delete;
    Scope(Scope &&other):stage(other.stage),kind(other.kind),button(other.button),detail(other.detail),
        result(other.result),get(std::move(other.get)),live(other.live) { other.live=false; }
    ~Scope() { if (!live) return; auto c=get(); c.result=result; event(stage,"after",kind,button,detail,c); }
};
template<class Getter> Scope<Getter> scope(const char*s,const char*k,int b,int d,Getter g) {
    return Scope<Getter>(s,k,b,d,g);
}
}
#define ONEX_INPUT_EVENT(stage,adapter,kind,button,detail) ButtonInputTrace::event(stage,adapter,kind,button,detail)
#define ONEX_INPUT_FORWARD(slot,adapter,kind) [this](int b) { ONEX_INPUT_EVENT("hw.forward",adapter,kind,b,0); (this->*slot)(b); }
#define ONEX_INPUT_RETURN(value) do { inputTrace.result=(value); return (value); } while(false)
#else
// Arguments are not evaluated. Normal builds retain original signal-to-signal connections.
#define ONEX_INPUT_EVENT(stage,adapter,kind,button,detail) do {} while(false)
#define ONEX_INPUT_FORWARD(slot,adapter,kind) slot
#define ONEX_INPUT_RETURN(value) return (value)
#endif
#endif
