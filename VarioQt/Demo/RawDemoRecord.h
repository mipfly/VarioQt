#ifndef RAWDEMORECORD_H
#define RAWDEMORECORD_H
#include "RawDemoPlayer.h"

// Shared D1 framing/admission, not a LIVE parser or a source-router bypass.
namespace RawDemoRecord {
struct Timeline {
    qint64 first = -1, last = -1, step = 0;
    quint64 count = 0;
};
RawDemoPlayer::Error inspect(const QByteArray &line, Timeline &timeline, qint64 maxGap,
                            RawDemoPlayer::Observation &out);
}
#endif
