#ifndef TEMPORALAVERAGE_H
#define TEMPORALAVERAGE_H
#include <QtGlobal>
#include <deque>
#include <algorithm>
#include <cmath>

// Covered source intervals only. No timer, resampling or extrapolation.
class TemporalAverage {
    struct Span { qint64 start, end; double value; };
    std::deque<Span> spans;
    qint64 last = -1, window = 30000;
public:
    void reset() { spans.clear(); last = -1; }
    void setWindow(qint64 ms) { window = std::max(qint64(1), ms); reset(); }
    bool push(double value, qint64 end, qint64 start = -1) {
        if (end < 0 || !std::isfinite(value)) { reset(); return false; }
        if (end == last) return false;
        if (last >= 0 && (end < last || end - last > 5000)) reset();
        if (start >= 0 && (start >= end || end - start > 5000)) { reset(); return false; }
        if (start >= 0 && last >= 0 && start != last) reset();
        if (start < 0) start = last;
        last = end;
        if (start >= 0) spans.push_back({start, end, value});
        while (!spans.empty() && spans.front().end <= end - window) spans.pop_front();
        return start >= 0;
    }
    bool average(double &value) const {
        double sum = 0; qint64 covered = 0;
        for (const auto &s : spans) {
            const qint64 dt = s.end - std::max(s.start, last - window);
            covered += dt; sum += s.value * dt;
        }
        if (covered != window) return false;
        value = sum / covered; return true;
    }
    qint64 lastTime() const { return last; }
};
#endif
