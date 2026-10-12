#include "XcOptimization.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <memory>
#include <new>

namespace XcOptimization {
namespace {
// Canonical reconstruction searches the ordered nonnegative binary64 domain.
static_assert(std::numeric_limits<double>::is_iec559
              && std::numeric_limits<double>::digits == 53
              && sizeof(double) == sizeof(std::uint64_t), "XC requires IEEE binary64 double");
struct UnitVector { long double value[3], error[3]; };
UnitVector unitVector(const Point &p) {
    const long double rad=std::acos(-1.0L)/180;
    const long double lat=p.latitudeDegrees*rad, lon=p.longitudeDegrees*rad;
    const long double cp=std::cos(lat), sp=std::sin(lat), cl=std::cos(lon), sl=std::sin(lon);
    UnitVector r{{cp*cl,cp*sl,sp},{0,0,0}};
    // First-order angular sensitivity plus relative evaluation error. The
    // 64-ulp envelope allows conversion/product/libm rounding on supported
    // hosts; it is NOT a certified bound on arbitrary C++ libm implementations.
    const long double e=64*std::numeric_limits<long double>::epsilon();
    r.error[0]=e*(std::abs(r.value[0])+std::abs(lat*sp*cl)+std::abs(lon*cp*sl));
    r.error[1]=e*(std::abs(r.value[1])+std::abs(lat*sp*sl)+std::abs(lon*cp*cl));
    r.error[2]=e*(std::abs(sp)+std::abs(lat*cp));
    return r;
}
bool geographicallyNondegenerate(const UnitVector &a, const UnitVector &b, const UnitVector &c) {
    // det(a,b,c) vanishes exactly on a great circle. Componentwise error is
    // important near an antipode: a uniform absolute determinant tolerance
    // would discard the genuinely noncollinear millimetre-scale neighbors.
    long double determinant=0, permanent=0, uncertainty=0;
    for (unsigned i=0;i<3;++i) for (unsigned sign=0;sign<2;++sign) {
        const unsigned j=(i+1+sign)%3, k=(i+2-sign)%3;
        const long double x=a.value[i], y=b.value[j], z=c.value[k];
        const long double ax=std::abs(x), ay=std::abs(y), az=std::abs(z);
        const long double ex=a.error[i], ey=b.error[j], ez=c.error[k];
        const long double term=(x*y)*z;
        determinant += sign ? -term : term;
        permanent += std::abs(term);
        // Product perturbation, including mixed error terms, without
        // subtracting nearly equal products to obtain their error bound.
        uncertainty += ex*(ay+ey)*(az+ez)+ax*ey*(az+ez)+ax*ay*ez;
    }
    uncertainty += 16*std::numeric_limits<long double>::epsilon()*permanent;
    return std::abs(determinant)>uncertainty;
}
bool positionValid(const Point &p) {
    return std::isfinite(p.latitudeDegrees) && std::isfinite(p.longitudeDegrees)
        && std::abs(p.latitudeDegrees) <= 90 && std::abs(p.longitudeDegrees) <= 180;
}
bool scoringValid(const ScoringPolicy &p) {
    if (!p.version || p.maximumFreeChords < 1 || p.maximumFreeChords > 4
        || !std::isfinite(p.triangleClosure) || !(p.triangleClosure > 0 && p.triangleClosure < 1)
        || !std::isfinite(p.closedClosure) || !(p.closedClosure > 0 && p.closedClosure < p.triangleClosure)
        || !std::isfinite(p.faiMinimumLeg) || !(p.faiMinimumLeg > 0 && p.faiMinimumLeg <= 1.0/3)
        || !std::isfinite(p.minimumTriangleSideMeters) || p.minimumTriangleSideMeters < 0
        || !std::isfinite(p.minimumTrianglePerimeterMeters) || p.minimumTrianglePerimeterMeters < 0
        || !std::isfinite(p.minimumTriangleSlackMeters) || p.minimumTriangleSlackMeters < 0) return false;
    for (unsigned i = 1; i < 6; ++i)
        if (!std::isfinite(p.coefficient[i]) || p.coefficient[i] <= 0 || p.coefficient[i] > 1000) return false;
    // Minimum gap must dominate within either mutually exclusive shape class.
    return p.coefficient[4] >= p.coefficient[2] && p.coefficient[5] >= p.coefficient[3];
}
bool policiesValid(const ScoringPolicy &s, const EligibilityPolicy &e, const Limits &l) {
    return scoringValid(s) && e.version && e.maximumGapMs > 0 && e.maximumBridgedOutageMs > 0
        && std::isfinite(e.maximumHorizontalSpeedMps) && e.maximumHorizontalSpeedMps >= 0
        && l.maximumInputPoints <= 50000 && l.maximumCandidates >= 2 && l.maximumCandidates <= 256
        && l.maximumMemoryBytes <= 16*1024*1024
        && l.maximumOperations <= 100000000 && l.maximumGeometryEvaluations <= 100000000
        && l.maximumTriangleEvaluations <= 100000000
        && (l.triangleSolver == TriangleSolver::GapTable || l.triangleSolver == TriangleSolver::ExhaustiveReference);
}
struct Work {
    Result &out; const Limits &limits; Cancellation cancel;
    bool stopped = false;
    Work(Result &r, const Limits &l, Cancellation c) : out(r), limits(l), cancel(c) {}
    bool stop(StopReason reason) {
        stopped = true; out.stopReason = reason; out.completeness = Completeness::Interrupted; return false;
    }
    bool step() {
        if (stopped) return false;
        if (cancel.requested && cancel.requested(cancel.context)) return stop(StopReason::Cancelled);
        if (out.counters.operations == limits.maximumOperations) return stop(StopReason::OperationLimit);
        ++out.counters.operations; return true;
    }
    bool geometry(const Point &a, const Point &b, double &d) {
        if (!step()) return false;
        if (out.counters.geometryEvaluations == limits.maximumGeometryEvaluations) return stop(StopReason::GeometryLimit);
        ++out.counters.geometryEvaluations; d = distanceMeters(a,b); return true;
    }
    bool vector(const Point &p, UnitVector &v) {
        if (!step()) return false;
        if (out.counters.geometryEvaluations == limits.maximumGeometryEvaluations) return stop(StopReason::GeometryLimit);
        ++out.counters.geometryEvaluations; v=unitVector(p); return true;
    }
    bool triangle() {
        if (!step()) return false;
        if (out.counters.triangleEvaluations == limits.maximumTriangleEvaluations) return stop(StopReason::TriangleLimit);
        ++out.counters.triangleEvaluations; return true;
    }
};
struct Meta { int run; bool selected; };
struct Gap { double distance; std::size_t start, finish; };
struct State { double distance; unsigned count; std::size_t index[5]; };

// One bounded allocation, including alignment/rounding in the memory counter.
struct Arena {
    std::unique_ptr<std::max_align_t[]> data;
    std::size_t offset = 0;
    explicit Arena(std::size_t bytes) : data(new std::max_align_t[bytes/sizeof(std::max_align_t)]) {}
    template<class T> static void size(std::size_t &bytes, std::size_t count) {
        bytes += (alignof(T)-bytes%alignof(T))%alignof(T); bytes += sizeof(T)*count;
    }
    template<class T> T *take(std::size_t count) {
        offset += (alignof(T)-offset%alignof(T))%alignof(T);
        T *p = reinterpret_cast<T *>(reinterpret_cast<unsigned char *>(data.get())+offset);
        offset += sizeof(T)*count; return p;
    }
};

struct Kernel {
    const Point *p; std::size_t n, capacity, m = 0;
    const ScoringPolicy &score; const EligibilityPolicy &eligibility;
    Work &w; Meta *meta; std::size_t *sortedIds, *candidate;
    double *dist; Gap *gaps; State *states; UnitVector *vectors;
    Kernel(const Point *points, std::size_t count, std::size_t cap,
           const ScoringPolicy &s, const EligibilityPolicy &e, Work &work, Arena &a)
        : p(points), n(count), capacity(cap), score(s), eligibility(e), w(work),
          meta(a.take<Meta>(n)), sortedIds(a.take<std::size_t>(n)),
          candidate(a.take<std::size_t>(cap)), dist(a.take<double>(cap*cap)),
          gaps(a.take<Gap>(cap*cap)), states(a.take<State>(5*cap)), vectors(a.take<UnitVector>(cap)) {}
    bool reject() {
        w.out.completeness = Completeness::Rejected; w.out.stopReason = StopReason::InvalidInput; return false;
    }
    bool sift(std::size_t root, std::size_t end) {
        while (root < end/2) {
            if (!w.step()) return false;
            std::size_t child = 2*root+1;
            if (child+1 < end && p[sortedIds[child]].id < p[sortedIds[child+1]].id) ++child;
            if (p[sortedIds[root]].id >= p[sortedIds[child]].id) break;
            std::swap(sortedIds[root],sortedIds[child]); root = child;
        }
        return true;
    }
    bool prepare() {
        for (std::size_t i=0;i<n;++i) {
            if (!w.step()) return false;
            new (meta+i) Meta{p[i].qualified ? 0 : -1, false};
            new (sortedIds+i) std::size_t(i);
            if (p[i].timeMs < 0 || (i && p[i].timeMs <= p[i-1].timeMs)
                || (p[i].qualified && !positionValid(p[i]))
                || (p[i].breakBefore != BreakBefore::None && p[i].breakBefore != BreakBefore::Outage
                    && p[i].breakBefore != BreakBefore::Hard)) return reject();
            if (!p[i].qualified || (i && p[i].breakBefore != BreakBefore::None)) w.out.partialInput = true;
        }
        // Bounded heapsort instead of uninterruptible std::sort / a hash table.
        for (std::size_t i=n/2;i>0;--i) if (!sift(i-1,n)) return false;
        for (std::size_t end=n;end>1;--end) {
            if (!w.step()) return false;
            std::swap(sortedIds[0],sortedIds[end-1]); if (!sift(0,end-1)) return false;
        }
        for (std::size_t i=1;i<n;++i) {
            if (!w.step()) return false;
            if (p[sortedIds[i-1]].id == p[sortedIds[i]].id) return reject();
        }
        // Check ORIGINAL edges even if an earlier edge quarantined an endpoint.
        if (eligibility.maximumHorizontalSpeedMps > 0) for (std::size_t i=1;i<n;++i) {
            if (!w.step()) return false;
            if (!p[i-1].qualified || !p[i].qualified) continue;
            double d; if (!w.geometry(p[i-1],p[i],d)) return false;
            if (d*1000/double(p[i].timeMs-p[i-1].timeMs) > eligibility.maximumHorizontalSpeedMps) {
                meta[i-1].run = meta[i].run = -1; w.out.partialInput = true;
            }
        }
        int run = -1;
        for (std::size_t i=0;i<n;++i) {
            if (!w.step()) return false;
            if (meta[i].run < 0) continue;
            bool connected = i && meta[i-1].run >= 0;
            if (connected) {
                const auto dt = p[i].timeMs-p[i-1].timeMs;
                connected = p[i].breakBefore != BreakBefore::Hard
                    && (p[i].breakBefore == BreakBefore::Outage
                        ? eligibility.bridgeMarkedOutages && dt <= eligibility.maximumBridgedOutageMs
                        : dt <= eligibility.maximumGapMs);
                if (!connected) w.out.partialInput = true;
            }
            if (!connected) ++run;
            meta[i].run = run; ++w.out.counters.eligiblePoints;
        }
        w.out.hasObservationCutoff = n != 0;
        if (n) { w.out.observationCutoffId = p[n-1].id; w.out.observationCutoffMs = p[n-1].timeMs; }
        return true;
    }
    void retain(const Route &r) {
        if (r.category == Category::FreeDistance) {
            if (betterRoute(r,w.out.freeDistance)) w.out.freeDistance = r;
        } else if (betterRoute(r,w.out.triangle)) w.out.triangle = r;
        if (betterRoute(r,w.out.winner)) w.out.winner = r;
    }
    Route triangleRoute(const std::size_t *ix, const std::array<double,3> &legs, double gap,
                        const UnitVector &a, const UnitVector &b, const UnitVector &c) const {
        const auto v = evaluateTriangle(legs,gap,score);
        Route r;
        if (!v.eligible || !geographicallyNondegenerate(a,b,c)) return r;
        r.available = true; r.category = v.category; r.pointCount = 5;
        for (unsigned i=0;i<5;++i) r.pointIds[i] = p[ix[i]].id;
        r.triangleLegMeters = legs; r.perimeterMeters = v.perimeterMeters;
        r.closingGapMeters = gap; r.scoringDistanceMeters = v.scoringDistanceMeters;
        r.coefficient = v.coefficient; r.scorePoints = v.scorePoints; return r;
    }
    bool lookup(std::uint64_t id, std::size_t &index) {
        std::size_t lo=0,hi=n;
        while (lo<hi) {
            if (!w.step()) return false;
            const std::size_t mid=lo+(hi-lo)/2;
            if (p[sortedIds[mid]].id < id) lo=mid+1; else hi=mid;
        }
        if (lo==n || p[sortedIds[lo]].id != id) return false;
        index = sortedIds[lo]; return true;
    }
    bool seed(const Route *old) {
        if (!old || !old->available) return true;
        std::size_t ix[5] = {};
        const bool free = old->category == Category::FreeDistance;
        if ((free && (old->pointCount<2 || old->pointCount>score.maximumFreeChords+1))
            || (!free && (old->category < Category::FreeTriangle || old->category > Category::ClosedFaiTriangle
                         || old->pointCount!=5))) return true;
        for (unsigned j=0;j<old->pointCount;++j) {
            if (!lookup(old->pointIds[j],ix[j])) return !w.stopped;
            if (meta[ix[j]].run < 0 || (j && meta[ix[j]].run != meta[ix[0]].run)) return true;
        }
        Route r;
        if (free) {
            double total=0;
            for (unsigned j=1;j<old->pointCount;++j) {
                if (ix[j]<=ix[j-1]) return true;
                double d; if (!w.geometry(p[ix[j-1]],p[ix[j]],d)) return false;
                total += d;
            }
            r.available = true; r.category = Category::FreeDistance; r.pointCount = old->pointCount;
            r.pointIds = old->pointIds; r.scoringDistanceMeters = total;
            r.coefficient = score.coefficient[1]; r.scorePoints = total/1000*r.coefficient;
        } else {
            if (!(ix[0]<=ix[1] && ix[1]<ix[2] && ix[2]<ix[3] && ix[3]<=ix[4])) return true;
            std::array<double,3> legs; double gap;
            if (!w.geometry(p[ix[1]],p[ix[2]],legs[0]) || !w.geometry(p[ix[2]],p[ix[3]],legs[1])
                || !w.geometry(p[ix[3]],p[ix[1]],legs[2]) || !w.geometry(p[ix[0]],p[ix[4]],gap)
                || !w.triangle()) return false;
            UnitVector a,b,c;
            if (!w.vector(p[ix[1]],a) || !w.vector(p[ix[2]],b) || !w.vector(p[ix[3]],c)) return false;
            r = triangleRoute(ix,legs,gap,a,b,c);
        }
        if (!r.available) return true;
        retain(r); w.out.incumbentAccepted = true;
        // Pin all unique seed IDs when they fit. Otherwise the validated seed
        // still survives outside the searched candidate set in the result.
        std::size_t unique = 0;
        for (unsigned j=0;j<old->pointCount;++j) if (!j || ix[j]!=ix[j-1]) ++unique;
        if (unique<=capacity) for (unsigned j=0;j<old->pointCount;++j) if (!meta[ix[j]].selected) {
            meta[ix[j]].selected = true;
            new (candidate+m) std::size_t(ix[j]); ++m;
        }
        return true;
    }
    bool reduce() {
        const std::size_t eligible=w.out.counters.eligiblePoints;
        const std::size_t target=std::min(eligible,capacity), slots=target-m;
        std::size_t ordinal=0,next=0;
        for (std::size_t i=0;i<n && next<slots;++i) {
            if (!w.step()) return false;
            if (meta[i].run<0) continue;
            const std::size_t wanted=slots>1 ? next*(eligible-1)/(slots-1) : (eligible-1)/2;
            if (ordinal==wanted) {
                if (!meta[i].selected) { meta[i].selected=true; new (candidate+m) std::size_t(i); ++m; }
                ++next;
            }
            ++ordinal;
        }
        // Fill collisions with pinned representatives deterministically.
        for (std::size_t i=0;i<n && m<target;++i) {
            if (!w.step()) return false;
            if (meta[i].run>=0 && !meta[i].selected) {
                meta[i].selected=true; new (candidate+m) std::size_t(i); ++m;
            }
        }
        for (std::size_t i=1;i<m;++i) {
            std::size_t j=i;
            while (j) {
                if (!w.step()) return false;
                if (candidate[j-1]<candidate[j]) break;
                std::swap(candidate[j-1],candidate[j]); --j;
            }
        }
        w.out.counters.candidates=m;
        return true;
    }
    bool same(std::size_t a, std::size_t b) const { return meta[candidate[a]].run == meta[candidate[b]].run; }
    double d(std::size_t a, std::size_t b) const { return dist[a*m+b]; }
    bool matrix() {
        for (std::size_t i=0;i<m;++i) {
            if (!w.step()) return false;
            new (vectors+i) UnitVector{};
            if (!w.vector(p[candidate[i]],vectors[i])) return false;
        }
        for (std::size_t i=0;i<m;++i) for (std::size_t j=0;j<=i;++j) {
            if (!w.step()) return false;
            double value=std::numeric_limits<double>::infinity();
            if (i==j) value=0;
            else if (same(i,j) && !w.geometry(p[candidate[i]],p[candidate[j]],value)) return false;
            new (dist+i*m+j) double(value);
            if (i!=j) new (dist+j*m+i) double(value);
        }
        return true;
    }
    bool betterState(const State &a, const State &b) const {
        if (!a.count) return false;
        if (!b.count || a.distance!=b.distance) return !b.count || a.distance>b.distance;
        if (a.count!=b.count) return a.count<b.count;
        for (unsigned i=0;i<a.count;++i)
            if (p[a.index[i]].id!=p[b.index[i]].id) return p[a.index[i]].id<p[b.index[i]].id;
        return false;
    }
    bool openDistance() {
        double maximum=-1;
        unsigned chords=0;
        for (unsigned l=0;l<=score.maximumFreeChords;++l) for (std::size_t i=0;i<m;++i) {
            if (!w.step()) return false;
            new (states+l*m+i) State{};
            if (!l) { states[i].count=1; states[i].index[0]=candidate[i]; }
        }
        for (std::size_t b=0;b<m;++b) for (std::size_t a=0;a<b;++a) {
            if (!w.step()) return false;
            if (!same(a,b)) continue;
            for (unsigned l=1;l<=score.maximumFreeChords;++l) {
                if (!w.step()) return false;
                const auto &previous=states[(l-1)*m+a];
                if (!previous.count) continue;
                State next=previous; next.distance+=d(a,b); next.index[next.count++]=candidate[b];
                if (next.distance>maximum || (next.distance==maximum && l<chords)) {
                    maximum=next.distance; chords=l;
                }
                if (betterState(next,states[l*m+b])) states[l*m+b]=next;
                Route r; r.available=true; r.category=Category::FreeDistance; r.pointCount=next.count;
                for (unsigned j=0;j<next.count;++j) r.pointIds[j]=p[next.index[j]].id;
                r.scoringDistanceMeters=next.distance; r.coefficient=score.coefficient[1];
                r.scorePoints=next.distance/1000*r.coefficient; retain(r);
            }
        }
        return !chords || canonicalFree(maximum,chords);
    }
    bool inverseAdd(double threshold, double edge, double &minimum) {
        // Exact lower_bound over nonnegative representable doubles: the least
        // x for which rounded(x+edge)>=threshold. No epsilon or real-arithmetic
        // subtraction can reproduce the rounding boundary in general.
        if (!w.step()) return false;
        if (edge>=threshold) { minimum=0; return true; }
        std::uint64_t lo=0, hi;
        std::memcpy(&hi,&threshold,sizeof hi);
        while (lo<hi) {
            if (!w.step()) return false;
            const std::uint64_t mid=lo+(hi-lo)/2;
            double value; std::memcpy(&value,&mid,sizeof value);
            const double sum=value+edge;
            if (sum>=threshold) hi=mid; else lo=mid+1;
        }
        std::memcpy(&minimum,&lo,sizeof minimum); return true;
    }
    bool canonicalFree(double maximum, unsigned chords) {
        // Numeric DP dominance preserves maxima, but not final rounded ties.
        // Reuse its dead scratch for backward suffix feasibility thresholds:
        // T[0,i]=maximum; T[k,i]=min_j inverseAdd(T[k-1,j],d(i,j)).
        // A prefix sum x can finish k chords iff x>=T[k,i]. Monotonicity of
        // nonnegative rounded addition proves this without storing tie paths.
        const double inf=std::numeric_limits<double>::infinity();
        for (std::size_t i=0;i<m;++i) {
            if (!w.step()) return false;
            states[i].distance=maximum;
        }
        for (unsigned k=1;k<=chords;++k) for (std::size_t i=0;i<m;++i) {
            if (!w.step()) return false;
            double threshold=inf;
            for (std::size_t j=i+1;j<m;++j) {
                if (!w.step()) return false;
                const double suffix=states[(k-1)*m+j].distance;
                if (!same(i,j) || !std::isfinite(suffix)) continue;
                double value;
                if (!inverseAdd(suffix,d(i,j),value)) return false;
                threshold=std::min(threshold,value);
            }
            states[k*m+i].distance=threshold;
        }
        Route route; route.category=Category::FreeDistance; route.pointCount=chords+1;
        std::size_t last=m;
        double total=0;
        for (unsigned entry=0;entry<=chords;++entry) {
            std::size_t chosen=m;
            double chosenTotal=0;
            for (std::size_t i=entry ? last+1 : 0;i<m;++i) {
                if (!w.step()) return false;
                if (entry && !same(last,i)) continue;
                const double next=entry ? total+d(last,i) : 0;
                if (next>=states[(chords-entry)*m+i].distance
                    && (chosen==m || p[candidate[i]].id<p[candidate[chosen]].id)) {
                    chosen=i; chosenTotal=next;
                }
            }
            // Existence follows from the numeric optimum and threshold
            // recurrence; every selected prefix retains that feasibility.
            if (chosen==m) return w.stop(StopReason::InvalidInput);
            route.pointIds[entry]=p[candidate[chosen]].id; last=chosen; total=chosenTotal;
        }
        route.available=true; route.scoringDistanceMeters=total;
        route.coefficient=score.coefficient[1]; route.scorePoints=total/1000*route.coefficient;
        retain(route); return true;
    }
    bool betterGap(const Gap &a, const Gap &b) const {
        if (a.distance!=b.distance) return a.distance<b.distance;
        if (!std::isfinite(a.distance)) return false;
        if (p[candidate[a.start]].id!=p[candidate[b.start]].id)
            return p[candidate[a.start]].id<p[candidate[b.start]].id;
        return p[candidate[a.finish]].id<p[candidate[b.finish]].id;
    }
    bool triangleTable() {
        for (std::size_t a=0;a<m;++a) for (std::size_t end=m;end>0;--end) {
            if (!w.step()) return false;
            const auto c=end-1;
            Gap g{std::numeric_limits<double>::infinity(),0,0};
            if (a<c && same(a,c)) {
                g=Gap{d(a,c),a,c};
                if (a && same(a-1,c) && betterGap(gaps[(a-1)*m+c],g)) g=gaps[(a-1)*m+c];
                if (c+1<m && same(a,c+1) && betterGap(gaps[a*m+c+1],g)) g=gaps[a*m+c+1];
            }
            new (gaps+a*m+c) Gap(g);
        }
        for (std::size_t a=0;a<m;++a) for (std::size_t b=a+1;b<m;++b)
            for (std::size_t c=b+1;c<m;++c) {
                if (!w.step()) return false;
                if (!same(a,c)) continue;
                if (!w.triangle()) return false;
                const auto &g=gaps[a*m+c];
                const std::size_t ix[5]={candidate[g.start],candidate[a],candidate[b],candidate[c],candidate[g.finish]};
                retain(triangleRoute(ix,{{d(a,b),d(b,c),d(c,a)}},g.distance,vectors[a],vectors[b],vectors[c]));
            }
        return true;
    }
    bool triangleReference() {
        for (std::size_t a=0;a<m;++a) for (std::size_t b=a+1;b<m;++b)
            for (std::size_t c=b+1;c<m;++c) for (std::size_t s=0;s<=a;++s)
                for (std::size_t f=c;f<m;++f) {
                    if (!w.step()) return false;
                    if (!same(s,f)) continue;
                    if (!w.triangle()) return false;
                    const std::size_t ix[5]={candidate[s],candidate[a],candidate[b],candidate[c],candidate[f]};
                    retain(triangleRoute(ix,{{d(a,b),d(b,c),d(c,a)}},d(s,f),vectors[a],vectors[b],vectors[c]));
                }
        return true;
    }
};
}

double distanceMeters(const Point &a, const Point &b) {
    if (!positionValid(a) || !positionValid(b)) return std::numeric_limits<double>::quiet_NaN();
    const double rad=std::acos(-1.0)/180;
    const double latA=a.latitudeDegrees*rad, latB=b.latitudeDegrees*rad;
    const double dlat=latB-latA, dlon=(b.longitudeDegrees-a.longitudeDegrees)*rad;
    double t=std::pow(std::sin(dlat/2),2)+std::cos(latA)*std::cos(latB)*std::pow(std::sin(dlon/2),2);
    t=std::max(0.0,std::min(1.0,t));
    return 6371000.0*2*std::atan2(std::sqrt(t),std::sqrt(1-t));
}

TriangleValue evaluateTriangle(const std::array<double,3> &legs, double gap, const ScoringPolicy &p) {
    TriangleValue r;
    if (!scoringValid(p) || !std::isfinite(gap) || gap<0) return r;
    for (double side:legs) if (!std::isfinite(side) || side<=0 || side<p.minimumTriangleSideMeters) return r;
    const double perimeter=(legs[0]+legs[1])+legs[2];
    if (!std::isfinite(perimeter) || perimeter<=0 || perimeter<p.minimumTrianglePerimeterMeters
        || perimeter-2*std::max(legs[0],std::max(legs[1],legs[2]))<=p.minimumTriangleSlackMeters
        || !(gap/perimeter<p.triangleClosure) || !(perimeter-gap>0)) return r;
    const bool fai=std::min(legs[0],std::min(legs[1],legs[2]))/perimeter>=p.faiMinimumLeg;
    const bool closed=gap/perimeter<p.closedClosure;
    r.eligible=true;
    r.category=fai ? (closed ? Category::ClosedFaiTriangle : Category::FaiTriangle)
                   : (closed ? Category::ClosedFreeTriangle : Category::FreeTriangle);
    r.perimeterMeters=perimeter; r.closingGapMeters=gap; r.scoringDistanceMeters=perimeter-gap;
    r.coefficient=p.coefficient[static_cast<unsigned>(r.category)];
    r.scorePoints=r.scoringDistanceMeters/1000*r.coefficient; return r;
}

bool betterRoute(const Route &a, const Route &b) {
    if (!a.available) return false;
    if (!b.available || a.scorePoints!=b.scorePoints) return !b.available || a.scorePoints>b.scorePoints;
    if (a.scoringDistanceMeters!=b.scoringDistanceMeters) return a.scoringDistanceMeters>b.scoringDistanceMeters;
    if (a.category!=b.category) return a.category>b.category;
    if (a.closingGapMeters!=b.closingGapMeters) return a.closingGapMeters<b.closingGapMeters;
    if (a.pointCount!=b.pointCount) return a.pointCount<b.pointCount;
    for (unsigned i=0;i<a.pointCount && i<5;++i)
        if (a.pointIds[i]!=b.pointIds[i]) return a.pointIds[i]<b.pointIds[i];
    return false;
}

Result optimize(const Point *points, std::size_t count, const ScoringPolicy &s,
                const EligibilityPolicy &e, const Limits &l, Cancellation cancel, const Route *old) {
    Result r; r.inputPoints=count; r.scoringPolicyVersion=s.version; r.eligibilityPolicyVersion=e.version;
    if (!policiesValid(s,e,l)) { r.stopReason=StopReason::InvalidPolicy; return r; }
    if (count>l.maximumInputPoints || (l.triangleSolver==TriangleSolver::ExhaustiveReference
        && (count>20 || count>l.maximumCandidates))) { r.stopReason=StopReason::InputLimit; return r; }
    if (count && !points) { r.stopReason=StopReason::InvalidInput; return r; }
    Work w(r,l,cancel);
    // Check cancellation before allocating even for empty input.
    if (cancel.requested && cancel.requested(cancel.context)) { w.stop(StopReason::Cancelled); return r; }
    if (!count) { r.completeness=Completeness::ExactFullInput; return r; }
    const std::size_t cap=std::min(count,l.maximumCandidates);
    std::size_t bytes=0;
    Arena::size<Meta>(bytes,count); Arena::size<std::size_t>(bytes,count);
    Arena::size<std::size_t>(bytes,cap); Arena::size<double>(bytes,cap*cap);
    Arena::size<Gap>(bytes,cap*cap); Arena::size<State>(bytes,5*cap);
    Arena::size<UnitVector>(bytes,cap);
    bytes+=(sizeof(std::max_align_t)-bytes%sizeof(std::max_align_t))%sizeof(std::max_align_t);
    if (bytes>l.maximumMemoryBytes) { r.stopReason=StopReason::MemoryLimit; return r; }
    try {
        Arena arena(bytes); r.counters.controlledMemoryBytes=bytes;
        Kernel k(points,count,cap,s,e,w,arena);
        if (!k.prepare() || !k.seed(old) || !k.reduce() || !k.matrix() || !k.openDistance()) return r;
        if (!(l.triangleSolver==TriangleSolver::GapTable ? k.triangleTable() : k.triangleReference())) return r;
        if (r.counters.candidates==r.counters.eligiblePoints) r.completeness=Completeness::ExactFullInput;
        else { r.completeness=Completeness::ExactCandidateSet; r.stopReason=StopReason::CandidateReduction; }
    } catch (const std::bad_alloc &) { r.completeness=Completeness::Rejected; r.stopReason=StopReason::AllocationFailure; }
    return r;
}
}
