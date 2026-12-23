// Project 02: Hospital Emergency Patient Management
// Compares three priority-queue implementations:
//   A) Unsorted list (vector)   B) Sorted list (vector)   C) Binary heap
// Priority rule: higher 'priority' value = more urgent.
// Tie rule     : equal priority -> smaller arrival sequence number first (FIFO).
//
// Build : g++ -O2 -std=c++17 -o hospital_pq hospital_pq.cpp
// Run   : ./hospital_pq <n> <reps> [--append]
// Output: raw_results.csv, op_counts.csv, memory.csv, correctness.log
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <random>
#include <set>
#include <string>
#include <vector>
using namespace std;

struct Patient {
    uint32_t id;    // patient id
    int32_t  pr;    // urgency (higher = more urgent)
    uint32_t seq;   // arrival order (unique, increasing)
};

static uint64_t g_cmp = 0;  // comparison counter (only used in counted runs)

// true if a must be served before b
template <bool COUNT>
static inline bool moreUrgent(const Patient& a, const Patient& b) {
    if (COUNT) ++g_cmp;
    return a.pr > b.pr || (a.pr == b.pr && a.seq < b.seq);
}

// ---------------- A) Unsorted list ----------------
// enqueue: push_back O(1); extract: linear scan O(n), swap with last, pop.
template <bool COUNT>
struct UnsortedPQ {
    vector<Patient> v;
    void enqueue(const Patient& p) { v.push_back(p); }
    bool empty() const { return v.empty(); }
    Patient extract() {
        size_t best = 0;
        for (size_t i = 1; i < v.size(); ++i)
            if (moreUrgent<COUNT>(v[i], v[best])) best = i;
        Patient r = v[best];
        v[best] = v.back();
        v.pop_back();
        return r;
    }
    size_t capacityBytes() const { return v.capacity() * sizeof(Patient); }
};

// ---------------- B) Sorted list ----------------
// Kept in ascending urgency, so the most urgent patient is at the back.
// enqueue: binary search + vector insert (shifting) O(n); extract: pop_back O(1).
template <bool COUNT>
struct SortedPQ {
    vector<Patient> v;
    void enqueue(const Patient& p) {
        size_t lo = 0, hi = v.size();
        while (lo < hi) {
            size_t mid = (lo + hi) / 2;
            if (moreUrgent<COUNT>(v[mid], p)) hi = mid; else lo = mid + 1;
        }
        v.insert(v.begin() + lo, p);
    }
    bool empty() const { return v.empty(); }
    Patient extract() {
        Patient r = v.back();
        v.pop_back();
        return r;
    }
    size_t capacityBytes() const { return v.capacity() * sizeof(Patient); }
};

// ---------------- C) Binary heap ----------------
// Array-based max-heap on (priority desc, seq asc). enqueue/extract O(log n).
template <bool COUNT>
struct HeapPQ {
    vector<Patient> h;
    void enqueue(const Patient& p) {
        h.push_back(p);
        size_t i = h.size() - 1;
        while (i > 0) {
            size_t par = (i - 1) / 2;
            if (moreUrgent<COUNT>(h[i], h[par])) { swap(h[i], h[par]); i = par; }
            else break;
        }
    }
    bool empty() const { return h.empty(); }
    Patient extract() {
        Patient r = h[0];
        h[0] = h.back();
        h.pop_back();
        size_t n = h.size(), i = 0;
        while (true) {
            size_t l = 2 * i + 1, rr = l + 1, best = i;
            if (l < n && moreUrgent<COUNT>(h[l], h[best])) best = l;
            if (rr < n && moreUrgent<COUNT>(h[rr], h[best])) best = rr;
            if (best == i) break;
            swap(h[i], h[best]);
            i = best;
        }
        return r;
    }
    size_t capacityBytes() const { return h.capacity() * sizeof(Patient); }
};

// ---------------- Workload generation ----------------
struct Op { bool isEnqueue; int32_t pr; };  // pr only used for enqueue

static const char* PATTERNS[] = {"random", "increasing", "decreasing", "repeated"};
static const char* WORKLOADS[] = {"batch", "mixed"};

static int32_t makePriority(int pattern, size_t i, size_t n, mt19937& rng) {
    switch (pattern) {
        case 0: return (int32_t)(rng() % 1000000u) + 1;      // random wide range
        case 1: return (int32_t)i + 1;                       // each newcomer MORE urgent
        case 2: return (int32_t)(n - i);                     // each newcomer LESS urgent
        default: return (int32_t)(rng() % 5u) + 1;           // 5 triage levels: many ties
    }
}

static vector<Op> makeOps(int pattern, int workload, size_t n, uint32_t seed) {
    mt19937 rng(seed);
    vector<Op> ops;
    ops.reserve(2 * n);
    size_t inQueue = 0;
    if (workload == 0) {  // batch: n enqueues, then n extracts
        for (size_t i = 0; i < n; ++i) ops.push_back({true, makePriority(pattern, i, n, rng)});
        for (size_t i = 0; i < n; ++i) ops.push_back({false, 0});
    } else {              // mixed: after each arrival, 50% chance of one extraction
        mt19937 coin(seed ^ 0x9e3779b9u);
        for (size_t i = 0; i < n; ++i) {
            ops.push_back({true, makePriority(pattern, i, n, rng)});
            ++inQueue;
            if (inQueue > 0 && (coin() & 1u)) { ops.push_back({false, 0}); --inQueue; }
        }
    }
    return ops;
}

// Run an op sequence on any PQ. Returns the order of served sequence numbers.
template <class PQ>
static vector<uint32_t> runOps(PQ& pq, const vector<Op>& ops) {
    vector<uint32_t> served;
    served.reserve(ops.size());
    uint32_t seq = 0;
    for (const Op& o : ops) {
        if (o.isEnqueue) { pq.enqueue({seq, o.pr, seq}); ++seq; }
        else served.push_back(pq.extract().seq);
    }
    return served;
}

// Timed run: only the operation loop is timed, no console I/O inside.
template <class PQ>
static double timedRun(const vector<Op>& ops, uint64_t& sink) {
    PQ pq;
    uint32_t seq = 0;
    uint64_t acc = 0;
    auto t0 = chrono::steady_clock::now();
    for (const Op& o : ops) {
        if (o.isEnqueue) { pq.enqueue({seq, o.pr, seq}); ++seq; }
        else acc += pq.extract().seq;
    }
    auto t1 = chrono::steady_clock::now();
    sink += acc;
    return chrono::duration<double, milli>(t1 - t0).count();
}

// Independent oracle using std::set (red-black tree) - different structure/code.
static vector<uint32_t> oracle(const vector<Op>& ops) {
    struct Cmp {
        bool operator()(const Patient& a, const Patient& b) const {
            return a.pr > b.pr || (a.pr == b.pr && a.seq < b.seq);
        }
    };
    set<Patient, Cmp> s;
    vector<uint32_t> served;
    uint32_t seq = 0;
    for (const Op& o : ops) {
        if (o.isEnqueue) { s.insert({seq, o.pr, seq}); ++seq; }
        else { served.push_back(s.begin()->seq); s.erase(s.begin()); }
    }
    return served;
}

int main(int argc, char** argv) {
    size_t n = argc > 1 ? (size_t)atoll(argv[1]) : 1000;
    int reps = argc > 2 ? atoi(argv[2]) : 5;
    bool append = argc > 3 && string(argv[3]) == "--append";

    FILE* fr = fopen("raw_results.csv", append ? "a" : "w");
    FILE* fo = fopen("op_counts.csv", append ? "a" : "w");
    FILE* fm = fopen("memory.csv", append ? "a" : "w");
    FILE* fc = fopen("correctness.log", append ? "a" : "w");
    if (!append) {
        fprintf(fr, "algorithm,pattern,workload,n,rep,time_ms\n");
        fprintf(fo, "algorithm,pattern,workload,n,comparisons\n");
        fprintf(fm, "algorithm,pattern,workload,n,peak_size,peak_payload_bytes,allocated_bytes\n");
    }
    const char* ALGO[] = {"Unsorted list", "Sorted list", "Binary heap"};
    uint64_t sink = 0;

    for (int p = 0; p < 4; ++p) {
        for (int w = 0; w < 2; ++w) {
            vector<Op> ops = makeOps(p, w, n, 12345u + (uint32_t)n);

            // ---- 1) correctness (before timing) ----
            vector<uint32_t> ref = oracle(ops);
            UnsortedPQ<false> a; SortedPQ<false> b; HeapPQ<false> c;
            vector<uint32_t> ra = runOps(a, ops), rb = runOps(b, ops), rc = runOps(c, ops);
            bool ok = (ra == ref) && (rb == ref) && (rc == ref);
            fprintf(fc, "n=%zu pattern=%-10s workload=%-5s served=%zu  A==ref:%d B==ref:%d C==ref:%d  => %s\n",
                    n, PATTERNS[p], WORKLOADS[w], ref.size(), ra == ref, rb == ref, rc == ref,
                    ok ? "PASS" : "FAIL");
            if (!ok) { fprintf(stderr, "CORRECTNESS FAILURE\n"); return 1; }

            // ---- 2) operation counts (separate counted run) ----
            // ---- 3) memory (peak payload and allocated capacity) ----
            size_t peak = 0;
            { uint32_t seq=0; size_t cur=0; for (auto& o: ops){ if(o.isEnqueue){++cur;++seq; peak=max(peak,cur);} else --cur; } }
            {
                UnsortedPQ<true> x; g_cmp = 0; runOps(x, ops);
                fprintf(fo, "%s,%s,%s,%zu,%llu\n", ALGO[0], PATTERNS[p], WORKLOADS[w], n, (unsigned long long)g_cmp);
                fprintf(fm, "%s,%s,%s,%zu,%zu,%zu,%zu\n", ALGO[0], PATTERNS[p], WORKLOADS[w], n, peak, peak*sizeof(Patient), x.capacityBytes());
                SortedPQ<true> y; g_cmp = 0; runOps(y, ops);
                fprintf(fo, "%s,%s,%s,%zu,%llu\n", ALGO[1], PATTERNS[p], WORKLOADS[w], n, (unsigned long long)g_cmp);
                fprintf(fm, "%s,%s,%s,%zu,%zu,%zu,%zu\n", ALGO[1], PATTERNS[p], WORKLOADS[w], n, peak, peak*sizeof(Patient), y.capacityBytes());
                HeapPQ<true> z; g_cmp = 0; runOps(z, ops);
                fprintf(fo, "%s,%s,%s,%zu,%llu\n", ALGO[2], PATTERNS[p], WORKLOADS[w], n, (unsigned long long)g_cmp);
                fprintf(fm, "%s,%s,%s,%zu,%zu,%zu,%zu\n", ALGO[2], PATTERNS[p], WORKLOADS[w], n, peak, peak*sizeof(Patient), z.capacityBytes());
            }

            // ---- 4) timing: warm-up + 'reps' repetitions, identical ops for all ----
            timedRun<UnsortedPQ<false>>(vector<Op>(ops.begin(), ops.begin() + min<size_t>(ops.size(), 200)), sink); // warm-up
            for (int r = 0; r < reps; ++r) {
                fprintf(fr, "%s,%s,%s,%zu,%d,%.6f\n", ALGO[0], PATTERNS[p], WORKLOADS[w], n, r + 1, timedRun<UnsortedPQ<false>>(ops, sink));
                fprintf(fr, "%s,%s,%s,%zu,%d,%.6f\n", ALGO[1], PATTERNS[p], WORKLOADS[w], n, r + 1, timedRun<SortedPQ<false>>(ops, sink));
                fprintf(fr, "%s,%s,%s,%zu,%d,%.6f\n", ALGO[2], PATTERNS[p], WORKLOADS[w], n, r + 1, timedRun<HeapPQ<false>>(ops, sink));
            }
            fflush(fr); fflush(fo); fflush(fm); fflush(fc);
        }
    }
    fclose(fr); fclose(fo); fclose(fm); fclose(fc);
    fprintf(stderr, "n=%zu done (sink=%llu)\n", n, (unsigned long long)sink);
    return 0;
}
