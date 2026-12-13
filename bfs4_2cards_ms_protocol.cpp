#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;

// ============================================================
// 4-variable committed-format protocol reachability search
// Four input commitments + two additional cards = five pairs.
// A FREE pair is represented implicitly by TOTAL_PAIRS - n.
// Each commitment is represented modulo output NOT.
// ============================================================

constexpr int TOTAL_PAIRS = 5;
constexpr int NPERM = 24;
constexpr uint16_t FULL_MASK = 0xffff;
constexpr uint16_t CANON_MAX = 0x7fff;
using Func = uint16_t;

static inline Func neg(Func f) { return static_cast<Func>(f ^ FULL_MASK); }
static inline Func norm(Func f) { return min(f, neg(f)); }
static inline Func fAnd(Func a, Func b) { return static_cast<Func>(a & b); }
static inline Func fXor(Func a, Func b) { return static_cast<Func>(a ^ b); }
static inline Func fNotAnd(Func a, Func b) {
    return static_cast<Func>((static_cast<uint32_t>(~a) & b) & FULL_MASK);
}

static string hexFunc(Func f) {
    ostringstream os;
    os << "0x" << hex << setw(4) << setfill('0') << static_cast<unsigned>(f);
    return os.str();
}

// Convert a 16-bit truth table to algebraic normal form (ANF).
// Assignment index: (x1<<3)|(x2<<2)|(x3<<1)|x4.
static string anfString(Func f) {
    array<uint8_t, 16> a{};
    for (int i = 0; i < 16; ++i) a[i] = static_cast<uint8_t>((f >> i) & 1U);
    for (int bit = 0; bit < 4; ++bit) {
        for (int mask = 0; mask < 16; ++mask) {
            if (mask & (1 << bit)) a[mask] ^= a[mask ^ (1 << bit)];
        }
    }
    vector<string> terms;
    for (int mask = 0; mask < 16; ++mask) {
        if (!a[mask]) continue;
        if (mask == 0) { terms.emplace_back("1"); continue; }
        string term;
        for (int bit = 3; bit >= 0; --bit) {
            if (mask & (1 << bit)) {
                if (!term.empty()) term += "&";
                term += "x" + to_string(4 - bit);
            }
        }
        terms.push_back(term);
    }
    if (terms.empty()) return "0";
    string result;
    for (const string& term : terms) {
        if (!result.empty()) result += " ^ ";
        result += term;
    }
    return result;
}

struct State {
    uint8_t n = 0;
    array<Func, TOTAL_PAIRS> c{};

    bool operator==(const State& rhs) const noexcept {
        if (n != rhs.n) return false;
        for (int i = 0; i < n; ++i) if (c[i] != rhs.c[i]) return false;
        return true;
    }
};

static inline void sortActive(State& s) {
    for (int i = 1; i < s.n; ++i) {
        Func x = s.c[i];
        int j = i;
        while (j > 0 && x < s.c[j - 1]) {
            s.c[j] = s.c[j - 1];
            --j;
        }
        s.c[j] = x;
    }
    for (int i = s.n; i < TOTAL_PAIRS; ++i) s.c[i] = 0;
}

static inline uint64_t hashState(const State& s) noexcept {
    uint64_t h = 0x9e3779b97f4a7c15ULL ^ s.n;
    for (int i = 0; i < s.n; ++i) {
        uint64_t z = static_cast<uint64_t>(s.c[i]) + 0x9e3779b97f4a7c15ULL;
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        z ^= z >> 31;
        h ^= z + (h << 6) + (h >> 2);
    }
    return h;
}

static inline State makeState(vector<Func> values) {
    if (values.size() > TOTAL_PAIRS) throw runtime_error("Too many commitments in state.");
    State s;
    s.n = static_cast<uint8_t>(values.size());
    for (size_t i = 0; i < values.size(); ++i) s.c[i] = norm(values[i]);
    sortActive(s);
    return s;
}

static inline State initialState(const array<Func, 4>& vars) {
    return makeState({vars[0], vars[1], vars[2], vars[3]});
}

// ============================================================
// Global input-permutation quotient and coordinate transforms.
// ============================================================

struct CanonicalState {
    State state;
    uint8_t permutation = 0; // permutation applied to raw child to canonicalize it
};

class InputPermutationTable {
    array<array<uint8_t, 16>, NPERM> source{};
    array<uint8_t, NPERM> inversePerm{};
    array<array<uint8_t, NPERM>, NPERM> composition{};
    vector<array<Func, 1 << 15>> image;

public:
    InputPermutationTable() {
        vector<array<int, 4>> perms;
        array<int, 4> p{0, 1, 2, 3};
        do { perms.push_back(p); } while (next_permutation(p.begin(), p.end()));
        if (static_cast<int>(perms.size()) != NPERM)
            throw runtime_error("Could not generate the 24 input permutations.");

        for (int pi = 0; pi < NPERM; ++pi) {
            for (int x = 0; x < 16; ++x) {
                int src = 0;
                for (int j = 0; j < 4; ++j) {
                    int bit = (x >> (3 - j)) & 1;
                    src |= bit << (3 - perms[pi][j]);
                }
                source[pi][x] = static_cast<uint8_t>(src);
            }
        }

        // Find inverse and composition tables from assignment maps.
        for (int pidx = 0; pidx < NPERM; ++pidx) {
            array<uint8_t, 16> inv{};
            for (int x = 0; x < 16; ++x) inv[source[pidx][x]] = static_cast<uint8_t>(x);
            int invId = -1;
            for (int q = 0; q < NPERM; ++q) if (source[q] == inv) { invId = q; break; }
            if (invId < 0) throw runtime_error("Permutation inverse not found.");
            inversePerm[pidx] = static_cast<uint8_t>(invId);

            for (int qidx = 0; qidx < NPERM; ++qidx) {
                array<uint8_t, 16> composed{};
                // A_p(A_q(f))(x) = f(source_q[source_p[x]])
                for (int x = 0; x < 16; ++x)
                    composed[x] = source[qidx][source[pidx][x]];
                int compId = -1;
                for (int r = 0; r < NPERM; ++r) if (source[r] == composed) { compId = r; break; }
                if (compId < 0) throw runtime_error("Permutation composition not found.");
                composition[pidx][qidx] = static_cast<uint8_t>(compId);
            }
        }

        image.resize(NPERM);
        for (int pi = 0; pi < NPERM; ++pi) {
            for (int f = 0; f <= CANON_MAX; ++f) {
                Func g = 0;
                for (int x = 0; x < 16; ++x)
                    if ((f >> source[pi][x]) & 1U) g = static_cast<Func>(g | (1U << x));
                image[pi][f] = norm(g);
            }
        }
    }

    // Apply variable permutation while preserving output polarity.
    Func transformFull(Func f, uint8_t pi) const {
        bool complemented = (f > CANON_MAX);
        Func base = norm(f);
        Func g = image[pi][base];
        return complemented ? neg(g) : g;
    }

    uint8_t inverseOf(uint8_t p) const { return inversePerm[p]; }
    uint8_t compose(uint8_t p, uint8_t q) const { return composition[p][q]; }

    CanonicalState canonicalizeWithPermutation(const State& input) const {
        CanonicalState result;
        result.state = input;
        sortActive(result.state);
        result.permutation = 0;

        for (int pi = 1; pi < NPERM; ++pi) {
            State cand;
            cand.n = input.n;
            for (int i = 0; i < input.n; ++i)
                cand.c[i] = image[pi][input.c[i]];
            sortActive(cand);

            bool smaller = false;
            for (int i = 0; i < input.n; ++i) {
                if (cand.c[i] < result.state.c[i]) { smaller = true; break; }
                if (cand.c[i] > result.state.c[i]) break;
            }
            if (smaller) {
                result.state = cand;
                result.permutation = static_cast<uint8_t>(pi);
            }
        }
        return result;
    }

    State canonicalize(const State& input) const {
        return canonicalizeWithPermutation(input).state;
    }
};

// ============================================================
// NPN classification.
// ============================================================

struct NPNInfo {
    array<int16_t, 1 << 16> classOf{};
    vector<Func> representatives;
    vector<uint8_t> easy;
    int classesAtMost3 = 0;
    int classesWithSymmetricMember = 0;
    int overlap = 0;

    static int essentialCount(Func f) {
        int count = 0;
        for (int bit = 0; bit < 4; ++bit) {
            bool essential = false;
            for (int x = 0; x < 16; ++x) {
                if ((x >> bit) & 1) continue;
                int y = x | (1 << bit);
                if (((f >> x) & 1U) != ((f >> y) & 1U)) { essential = true; break; }
            }
            count += essential;
        }
        return count;
    }

    static int weight4(int x) {
        return ((x >> 0) & 1) + ((x >> 1) & 1) + ((x >> 2) & 1) + ((x >> 3) & 1);
    }

    static bool isSymmetric(Func f) {
        array<int8_t, 5> values{};
        values.fill(-1);
        for (int x = 0; x < 16; ++x) {
            int w = weight4(x), v = (f >> x) & 1U;
            if (values[w] == -1) values[w] = static_cast<int8_t>(v);
            else if (values[w] != v) return false;
        }
        return true;
    }

    static Func transform(Func f, const array<uint8_t, 16>& sourceIndex) {
        Func g = 0;
        for (int x = 0; x < 16; ++x)
            if ((f >> sourceIndex[x]) & 1U) g = static_cast<Func>(g | (1U << x));
        return g;
    }

    NPNInfo() {
        classOf.fill(-1);
        array<array<uint8_t, 16>, 7> generators{};
        int ng = 0;
        for (int bit = 0; bit < 4; ++bit) {
            for (int x = 0; x < 16; ++x) generators[ng][x] = static_cast<uint8_t>(x ^ (1 << bit));
            ++ng;
        }
        for (int bit = 0; bit < 3; ++bit) {
            for (int x = 0; x < 16; ++x) {
                int b0 = (x >> bit) & 1, b1 = (x >> (bit + 1)) & 1;
                int y = x;
                if (b0 != b1) y ^= (1 << bit) | (1 << (bit + 1));
                generators[ng][x] = static_cast<uint8_t>(y);
            }
            ++ng;
        }

        vector<Func> stack;
        stack.reserve(768);
        representatives.reserve(222);
        easy.reserve(222);

        for (int seed = 0; seed < (1 << 16); ++seed) {
            if (classOf[seed] != -1) continue;
            int id = static_cast<int>(representatives.size());
            Func rep = static_cast<Func>(seed);
            bool hasSymmetric = false, hasAtMost3 = false;
            stack.clear();
            stack.push_back(static_cast<Func>(seed));
            classOf[seed] = static_cast<int16_t>(id);

            while (!stack.empty()) {
                Func f = stack.back(); stack.pop_back();
                rep = min(rep, f);
                hasSymmetric |= isSymmetric(f);
                hasAtMost3 |= (essentialCount(f) <= 3);
                Func outNeg = neg(f);
                if (classOf[outNeg] == -1) { classOf[outNeg] = static_cast<int16_t>(id); stack.push_back(outNeg); }
                for (int k = 0; k < ng; ++k) {
                    Func g = transform(f, generators[k]);
                    if (classOf[g] == -1) { classOf[g] = static_cast<int16_t>(id); stack.push_back(g); }
                }
            }
            representatives.push_back(rep);
            easy.push_back(static_cast<uint8_t>(hasSymmetric || hasAtMost3));
            classesAtMost3 += hasAtMost3;
            classesWithSymmetricMember += hasSymmetric;
            overlap += hasSymmetric && hasAtMost3;
        }
    }

    int count() const { return static_cast<int>(representatives.size()); }
    int prunedCount() const {
        return static_cast<int>(count_if(easy.begin(), easy.end(), [](uint8_t x) { return x != 0; }));
    }
    int targetCount(bool prune) const { return prune ? count() - prunedCount() : count(); }
};

// ============================================================
// Flat open-addressed visited table.
// ============================================================

class FlatVisited {
    vector<uint32_t> buckets;
    size_t used = 0;

    void insertExisting(uint32_t id, const vector<State>& states) {
        size_t mask = buckets.size() - 1;
        size_t pos = static_cast<size_t>(hashState(states[id])) & mask;
        while (buckets[pos] != 0) pos = (pos + 1) & mask;
        buckets[pos] = id + 1;
        ++used;
    }
    void rehash(size_t newSize, const vector<State>& states) {
        vector<uint32_t> old = move(buckets);
        buckets.assign(newSize, 0);
        used = 0;
        for (uint32_t entry : old) if (entry != 0) insertExisting(entry - 1, states);
    }
public:
    explicit FlatVisited(size_t capacity = (1u << 20)) {
        size_t c = 1; while (c < capacity) c <<= 1;
        buckets.assign(c, 0);
    }
    bool contains(const State& s, const vector<State>& states) const {
        size_t mask = buckets.size() - 1;
        size_t pos = static_cast<size_t>(hashState(s)) & mask;
        while (buckets[pos] != 0) {
            uint32_t id = buckets[pos] - 1;
            if (states[id] == s) return true;
            pos = (pos + 1) & mask;
        }
        return false;
    }
    void insert(uint32_t id, const vector<State>& states) {
        if ((used + 1) * 10 >= buckets.size() * 7) rehash(buckets.size() * 2, states);
        insertExisting(id, states);
    }
};
// ============================================================
// MS protocol candidates: simultaneous XOR and selection subprotocols.
//
// A state consists of committed Boolean functions. The remaining
// TOTAL_PAIRS - state.n pairs are FREE pairs (known orientation 0).
// Every transition below is ONE random bisection cut.
//
// An MS protocol has one masked anchor commitment a. The anchor is exposed
// after the cut, giving s = a xor r, and is returned as one FREE pair.
// The other selected resources are partitioned into:
//   (i) singleton payloads c: output a xor c;
//   (ii) selection-protocol inputs (d,b): output sel(a;d,b), sel(a;b,d),
//        where sel(a;d,b) = (a & b) xor (~a & d).
// Unselected commitments/FREE pairs are left untouched.
//
// Examples of MS protocols, each implemented by one random bisection cut, are:
//   (a,b) -> (a xor b, F)                         [one singleton]
//   (a,b,F) -> (a&b, ~a&b, F)                    [pair (F,b)]
//   (a,b,c,F) -> (a^b, a^c, a, F)                [singletons b,c,F]
//   (a,b,c,F) -> (a&b, ~a&b, a^c, F)            [pair (F,b), singleton c]
// Multiple selection-protocol inputs and singleton payloads can share the same
// cut/anchor; their subprotocols are carried out simultaneously.
// ============================================================

constexpr int MAX_SUBPROTOCOLS = TOTAL_PAIRS - 1;

enum class MSSubprotocolKind : uint8_t { XOR_PROTOCOL = 1, SELECTION_PROTOCOL = 2 };

struct ResourceRef {
    bool isFree = false; // otherwise index is a commitment index in the parent state
    uint8_t index = 0;   // FREE-pair ordinal or commitment index
    uint8_t polarity = 0; // used only in selection-protocol inputs: 0=value, 1=NOT(value)
};

struct MSSubprotocol {
    MSSubprotocolKind kind = MSSubprotocolKind::XOR_PROTOCOL;
    ResourceRef first{};
    ResourceRef second{}; // used only by SELECTION_PROTOCOL
};

struct MSProtocol {
    uint8_t anchorIndex = 0;
    uint8_t subprotocolCount = 0;
    array<MSSubprotocol, MAX_SUBPROTOCOLS> subprotocols{};
};

struct Config {
    bool pruneEasy = false; // default: search all 222 NPN classes
    bool permutationSymmetry = true;
    bool progress = true;
    bool keepPaths = true;
    bool saveFiles = true;
    bool showPaths = false;
    uint64_t maxStates = 0;
    uint64_t maxSeconds = 0;
    string outputPrefix = "bfs4_2cards_ms_protocol";
};

struct Transition {
    MSProtocol protocol{};
    uint8_t canonicalPermutation = 0;
};

static inline Func selectFunc(Func a, Func d, Func b) {
    // sel(a;d,b) = (a AND b) XOR ((NOT a) AND d)
    return fXor(fAnd(a, b), fAnd(neg(a), d));
}

class Search {
    Config cfg;
    NPNInfo npn;
    InputPermutationTable permutationTable;
    vector<State> states;
    vector<uint32_t> parent; // UINT32_MAX for initial state
    FlatVisited visited;

    array<Func, 4> inputVars{};
    array<uint8_t, 222> found{};
    array<uint32_t, 222> foundDepth{};
    array<uint32_t, 222> foundState{};
    array<Func, 222> foundFunction{};
    int totalTargets = 0;
    int foundTargets = 0;
    State startState;
    chrono::steady_clock::time_point startTime;
    uint64_t expandedStates = 0;
    uint64_t generatedMSProtocols = 0;
    bool stoppedByLimit = false;

    CanonicalState canonicalizeWithPermutation(const State& s) const {
        if (cfg.permutationSymmetry)
            return permutationTable.canonicalizeWithPermutation(s);
        CanonicalState r;
        r.state = s;
        sortActive(r.state);
        r.permutation = 0;
        return r;
    }

    void checkTargets(const State& s, uint32_t depth, uint32_t stateId) {
        for (int i = 0; i < s.n; ++i) {
            int id = npn.classOf[s.c[i]];
            if (id < 0 || found[id]) continue;
            if (cfg.pruneEasy && npn.easy[id]) continue;
            found[id] = 1;
            foundDepth[id] = depth;
            foundState[id] = stateId;
            foundFunction[id] = s.c[i];
            ++foundTargets;
        }
    }

    static Func resourceValue(const State& s, const ResourceRef& r) {
        if (r.isFree) {
            // A FREE pair can be oriented as the constant 0 or 1.
            return r.polarity ? FULL_MASK : static_cast<Func>(0);
        }
        Func v = s.c[r.index];
        return r.polarity ? neg(v) : v;
    }

    State applyMSProtocol(const State& s, const MSProtocol& protocol) const {
        if (protocol.anchorIndex >= s.n) throw runtime_error("Invalid anchor index in MS protocol.");
        const Func a = s.c[protocol.anchorIndex];
        array<uint8_t, TOTAL_PAIRS> usedCommit{};
        array<uint8_t, TOTAL_PAIRS> usedFree{};
        usedCommit[protocol.anchorIndex] = 1;

        auto mark = [&](const ResourceRef& r) {
            if (r.isFree) {
                if (r.index >= TOTAL_PAIRS || usedFree[r.index])
                    throw runtime_error("Invalid/repeated FREE resource in MS protocol.");
                usedFree[r.index] = 1;
            } else {
                if (r.index >= s.n || usedCommit[r.index])
                    throw runtime_error("Invalid/repeated commitment resource in MS protocol.");
                usedCommit[r.index] = 1;
            }
        };

        for (int p = 0; p < protocol.subprotocolCount; ++p) {
            const MSSubprotocol& subprotocol = protocol.subprotocols[p];
            mark(subprotocol.first);
            if (subprotocol.kind == MSSubprotocolKind::SELECTION_PROTOCOL) mark(subprotocol.second);
        }

        vector<Func> out;
        out.reserve(TOTAL_PAIRS);
        for (int i = 0; i < s.n; ++i)
            if (!usedCommit[i]) out.push_back(s.c[i]);

        for (int p = 0; p < protocol.subprotocolCount; ++p) {
            const MSSubprotocol& subprotocol = protocol.subprotocols[p];
            if (subprotocol.kind == MSSubprotocolKind::XOR_PROTOCOL) {
                const Func c = resourceValue(s, subprotocol.first);
                out.push_back(fXor(a, c));
            } else {
                const Func d = resourceValue(s, subprotocol.first);
                const Func b = resourceValue(s, subprotocol.second);
                out.push_back(selectFunc(a, d, b));
                out.push_back(selectFunc(a, b, d));
            }
        }

        if (out.size() > TOTAL_PAIRS)
            throw runtime_error("An MS protocol generated too many commitments.");
        return makeState(move(out));
    }

    template<class Callback>
    void enumerateMSProtocols(const State& s, Callback&& callback) const {
        const int freePairs = TOTAL_PAIRS - s.n;

        // The anchor must be a committed bit. The other resources consist
        // of all remaining commitments and all available FREE pairs.
        for (int anchor = 0; anchor < s.n; ++anchor) {
            vector<ResourceRef> resources;
            resources.reserve(TOTAL_PAIRS - 1);
            for (int i = 0; i < s.n; ++i) {
                if (i == anchor) continue;
                resources.push_back(ResourceRef{false, static_cast<uint8_t>(i), 0});
            }
            for (int j = 0; j < freePairs; ++j)
                resources.push_back(ResourceRef{true, static_cast<uint8_t>(j), 0});

            const int m = static_cast<int>(resources.size());
            array<uint8_t, TOTAL_PAIRS> used{};
            array<MSSubprotocol, MAX_SUBPROTOCOLS> subprotocols{};
            int subprotocolCount = 0;

            auto emit = [&]() {
                if (subprotocolCount == 0) return; // discard the empty/no-op MS protocol
                MSProtocol protocol;
                protocol.anchorIndex = static_cast<uint8_t>(anchor);
                protocol.subprotocolCount = static_cast<uint8_t>(subprotocolCount);
                for (int i = 0; i < subprotocolCount; ++i) protocol.subprotocols[i] = subprotocols[i];
                State raw = applyMSProtocol(s, protocol);
                if (!(raw == s)) callback(raw, protocol);
            };

            auto dfs = [&](auto&& self) -> void {
                int i = 0;
                while (i < m && used[i]) ++i;
                if (i == m) {
                    emit();
                    return;
                }

                // Choice 1: leave this resource untouched.
                used[i] = 1;
                self(self);
                used[i] = 0;

                // Choice 2: use it as a singleton XOR payload: a XOR c.
                used[i] = 1;
                subprotocols[subprotocolCount++] = MSSubprotocol{MSSubprotocolKind::XOR_PROTOCOL, resources[i], {}};
                self(self);
                --subprotocolCount;
                used[i] = 0;

                // Choice 3: pair it with a later resource and produce both
                // selection-protocol outputs. Swapping the pair merely swaps outputs,
                // so only i<j is needed. All four input polarities are tried.
                used[i] = 1;
                for (int j = i + 1; j < m; ++j) {
                    if (used[j]) continue;
                    used[j] = 1;
                    for (int pi = 0; pi < 2; ++pi) {
                        for (int pj = 0; pj < 2; ++pj) {
                            ResourceRef left = resources[i];
                            ResourceRef right = resources[j];
                            left.polarity = static_cast<uint8_t>(pi);
                            right.polarity = static_cast<uint8_t>(pj);
                            subprotocols[subprotocolCount++] = MSSubprotocol{MSSubprotocolKind::SELECTION_PROTOCOL, left, right};
                            self(self);
                            --subprotocolCount;
                        }
                    }
                    used[j] = 0;
                }
                used[i] = 0;
            };

            dfs(dfs);
        }
    }

    void addState(State raw, uint32_t parentId, uint32_t depth) {
        if (cfg.maxStates != 0 && states.size() >= cfg.maxStates) return;
        State s = canonicalizeWithPermutation(raw).state;
        if (visited.contains(s, states)) return;
        if (states.size() >= numeric_limits<uint32_t>::max())
            throw runtime_error("State index exceeds uint32_t capacity.");
        const uint32_t id = static_cast<uint32_t>(states.size());
        states.push_back(s);
        if (cfg.keepPaths) parent.push_back(parentId);
        visited.insert(id, states);
        checkTargets(s, depth, id);
    }

    void expand(const State& s, uint32_t stateId, uint32_t depth) {
        enumerateMSProtocols(s, [&](const State& raw, const MSProtocol&) {
            ++generatedMSProtocols;
            addState(raw, stateId, depth + 1);
        });
        ++expandedStates;
    }

    Transition findTransition(const State& from, const State& to) const {
        bool foundEdge = false;
        Transition result;
        enumerateMSProtocols(from, [&](const State& raw, const MSProtocol& protocol) {
            if (foundEdge) return;
            CanonicalState c = canonicalizeWithPermutation(raw);
            if (c.state == to) {
                foundEdge = true;
                result.protocol = protocol;
                result.canonicalPermutation = c.permutation;
            }
        });
        if (!foundEdge) throw runtime_error("Could not reconstruct an MS-protocol transition.");
        return result;
    }

    void buildInputs() {
        for (int j = 0; j < 4; ++j) {
            Func f = 0;
            const int bit = 3 - j;
            for (int x = 0; x < 16; ++x)
                if ((x >> bit) & 1) f = static_cast<Func>(f | (1U << x));
            inputVars[j] = norm(f);
        }
        startState = canonicalizeWithPermutation(initialState(inputVars)).state;
    }

    vector<uint32_t> pathTo(uint32_t targetStateId) const {
        if (!cfg.keepPaths) return {};
        vector<uint32_t> path;
        uint32_t cur = targetStateId;
        while (cur != 0) {
            path.push_back(cur);
            cur = parent.at(cur);
            if (cur == numeric_limits<uint32_t>::max())
                throw runtime_error("Broken parent chain while reconstructing protocol.");
        }
        reverse(path.begin(), path.end());
        return path;
    }

    static string stateString(const State& s, const InputPermutationTable& table, uint8_t totalPerm) {
        const uint8_t inv = table.inverseOf(totalPerm);
        ostringstream os;
        os << "{";
        for (int i = 0; i < s.n; ++i) {
            if (i) os << ", ";
            os << hexFunc(norm(table.transformFull(s.c[i], inv)));
        }
        os << "}";
        return os.str();
    }

    Func actualResourceValue(const State& before, const ResourceRef& r, uint8_t inverseBefore) const {
        if (r.isFree) return r.polarity ? FULL_MASK : static_cast<Func>(0);
        Func value = permutationTable.transformFull(before.c[r.index], inverseBefore);
        return r.polarity ? neg(value) : value;
    }

    string resourceString(const State& before, const ResourceRef& r, uint8_t inverseBefore) const {
        if (r.isFree) return r.polarity ? "F oriented as 1" : "F (constant 0)";
        Func v = actualResourceValue(before, r, inverseBefore);
        ostringstream os;
        os << (r.polarity ? "NOT(" : "") << hexFunc(norm(v));
        if (r.polarity) os << ")";
        os << " [" << anfString(v) << "]";
        return os.str();
    }

    void writeOneProtocol(ostream& os, ostream* csv, int classId) const {
        struct TraceEdge {
            uint32_t nodeId;
            Transition transition;
            uint8_t totalBefore;
            uint8_t totalAfter;
        };

        const uint32_t targetId = foundState[classId];
        vector<uint32_t> path = pathTo(targetId);
        vector<TraceEdge> edges;
        edges.reserve(path.size());

        uint8_t totalPerm = 0;
        State previous = startState;
        for (uint32_t nodeId : path) {
            const State& child = states[nodeId];
            Transition tr = findTransition(previous, child);
            // Child canonicalization applies P after the existing coordinate map.
            const uint8_t nextTotal = permutationTable.compose(tr.canonicalPermutation, totalPerm);
            edges.push_back(TraceEdge{nodeId, tr, totalPerm, nextTotal});
            totalPerm = nextTotal;
            previous = child;
        }

        const uint8_t inverseFinal = permutationTable.inverseOf(totalPerm);
        const Func actualTarget = permutationTable.transformFull(foundFunction[classId], inverseFinal);

        os << "============================================================\n";
        os << "NPN class " << classId << "  representative=" << hexFunc(npn.representatives[classId]) << '\n';
        os << "Found state id=" << targetId << "  MS-protocol depth=" << foundDepth[classId] << '\n';
        os << "Output function in original input coordinates=" << hexFunc(actualTarget) << '\n';
        os << "Output ANF: " << anfString(actualTarget) << '\n';

        if (edges.empty()) {
            os << "Already present in the initial state.\n\n";
            return;
        }

        State before = startState;
        for (size_t step = 0; step < edges.size(); ++step) {
            const TraceEdge& edge = edges[step];
            const MSProtocol& protocol = edge.transition.protocol;
            const State& child = states[edge.nodeId];
            const uint8_t inverseBefore = permutationTable.inverseOf(edge.totalBefore);
            const Func a = permutationTable.transformFull(before.c[protocol.anchorIndex], inverseBefore);

            os << "\nStep " << (step + 1) << ": MS PROTOCOL (one random bisection cut)\n";
            os << "  anchor a = " << hexFunc(a) << " [" << anfString(a) << "]\n";
            os << "  revealed masked bit: s = a XOR r (uniform and input-independent)\n";
            os << "  the following subprotocols are performed simultaneously in this MS protocol:\n";

            vector<string> csvSubprotocols;
            for (int p = 0; p < protocol.subprotocolCount; ++p) {
                const MSSubprotocol& subprotocol = protocol.subprotocols[p];
                if (subprotocol.kind == MSSubprotocolKind::XOR_PROTOCOL) {
                    const Func c = actualResourceValue(before, subprotocol.first, inverseBefore);
                    const Func out = fXor(a, c);
                    os << "    XOR payload: " << resourceString(before, subprotocol.first, inverseBefore)
                       << " -> a XOR c = " << hexFunc(out) << " [" << anfString(out) << "]\n";
                    csvSubprotocols.push_back("XOR(" + hexFunc(out) + ")");
                } else {
                    const Func d = actualResourceValue(before, subprotocol.first, inverseBefore);
                    const Func b = actualResourceValue(before, subprotocol.second, inverseBefore);
                    const Func out1 = selectFunc(a, d, b);
                    const Func out2 = selectFunc(a, b, d);
                    os << "    SELECTION protocol: d=" << resourceString(before, subprotocol.first, inverseBefore)
                       << ", b=" << resourceString(before, subprotocol.second, inverseBefore) << '\n';
                    os << "      -> sel(a;d,b) = " << hexFunc(out1) << " [" << anfString(out1) << "]\n";
                    os << "      -> sel(a;b,d) = " << hexFunc(out2) << " [" << anfString(out2) << "]\n";
                    csvSubprotocols.push_back("SEL(" + hexFunc(out1) + "," + hexFunc(out2) + ")");
                }
            }
            os << "  the exposed anchor pair is normalized, turned face down, and returned as one FREE pair.\n";
            os << "  FREE pairs after operation = " << (TOTAL_PAIRS - child.n) << '\n';
            os << "  commitments after operation = "
               << stateString(child, permutationTable, edge.totalAfter) << '\n';

            if (csv) {
                *csv << classId << ',' << hexFunc(npn.representatives[classId]) << ','
                     << hexFunc(actualTarget) << ',' << foundDepth[classId] << ',' << (step + 1) << ','
                     << hexFunc(a) << ",\"";
                for (size_t j = 0; j < csvSubprotocols.size(); ++j) {
                    if (j) *csv << "; ";
                    *csv << csvSubprotocols[j];
                }
                *csv << "\"," << (TOTAL_PAIRS - child.n) << ",\""
                     << stateString(child, permutationTable, edge.totalAfter) << "\"\n";
            }
            before = child;
        }

        os << "\nFinal output commitment = " << hexFunc(actualTarget) << '\n';
        os << "NPN representative = " << hexFunc(npn.representatives[classId]) << '\n';
        os << "============================================================\n\n";
    }

    void writeSummary(ostream& os, double elapsed, bool complete) const {
        os << "4-input committed-format protocol search by MS-protocol transitions\n";
        os << "Additional cards: 2 (one FREE pair)\n";
        os << "Total card pairs: " << TOTAL_PAIRS << " (4 inputs + 1 FREE initially)\n";
        os << "One BFS transition is one MS protocol application, implemented by one random bisection cut, regardless of the number of subprotocols it contains.\n";
        os << "MS protocol structure: one anchor; the selected resources are assigned to XOR and selection subprotocols, which are executed simultaneously.\n";
        os << "NPN classes: " << npn.count() << '\n';
        os << "Classes with <=3 essential variables: " << npn.classesAtMost3 << '\n';
        os << "Classes containing a symmetric function: " << npn.classesWithSymmetricMember << '\n';
        os << "Overlap: " << npn.overlap << '\n';
        os << "Pruned easy classes: " << (cfg.pruneEasy ? npn.prunedCount() : 0) << '\n';
        os << "Target classes: " << totalTargets << '\n';
        os << "Visited states: " << states.size() << '\n';
        os << "Expanded states: " << expandedStates << '\n';
        os << "Generated MS protocol candidates: " << generatedMSProtocols << '\n';
        os << "Found target classes: " << foundTargets << '/' << totalTargets << '\n';
        os << "Elapsed seconds: " << fixed << setprecision(3) << elapsed << '\n';
        os << "Global input-permutation quotient: " << (cfg.permutationSymmetry ? "on" : "off") << '\n';
        os << "Path reconstruction: " << (cfg.keepPaths ? "on" : "off") << '\n';
        os << "Search complete: " << (complete ? "yes" : "no (stopped by a limit or target stopping rule)") << '\n';
        os << "\nFound target classes (canonical NPN representative):\n";
        for (int id = 0; id < npn.count(); ++id) if (found[id]) {
            os << "  class=" << setw(3) << setfill('0') << id
               << " rep=" << hexFunc(npn.representatives[id])
               << " depth=" << foundDepth[id] << '\n';
        }
        os << "\nMissing target classes (canonical NPN representative):\n";
        for (int id = 0; id < npn.count(); ++id) {
            if (cfg.pruneEasy && npn.easy[id]) continue;
            if (!found[id]) os << "  class=" << setw(3) << setfill('0') << id
                               << " rep=" << hexFunc(npn.representatives[id]) << '\n';
        }
    }

    void writeProtocols(ostream& os, ostream* csv) const {
        os << "MS-protocol search: 4 input commitments + 2 additional cards (one FREE pair).\n";
        os << "Truth-table convention: assignment i=(x1<<3)|(x2<<2)|(x3<<1)|x4; bit i is f(x1,x2,x3,x4).\n";
        os << "A FREE pair is a known-orientation reusable pair, not an ordinary stored commitment.\n";
        os << "Each listed Step is one MS protocol, implemented by one random bisection cut; all subprotocols in that MS protocol are performed simultaneously.\n\n";
        if (!cfg.keepPaths) {
            os << "Path recording was disabled. Re-run without --no-paths to save protocols.\n";
            return;
        }
        if (csv)
            *csv << "class_id,npn_representative,found_function_original,ms_protocol_depth,step,anchor,subprotocols,free_pairs_after,commitments_after\n";
        for (int id = 0; id < npn.count(); ++id) {
            if (!found[id]) continue;
            if (cfg.pruneEasy && npn.easy[id]) continue;
            writeOneProtocol(os, csv, id);
        }
    }

public:
    explicit Search(Config config) : cfg(move(config)) {
        buildInputs();
        totalTargets = npn.targetCount(cfg.pruneEasy);
        states.reserve(1u << 20);
        if (cfg.keepPaths) parent.reserve(1u << 20);
    }

    void run() {
        startTime = chrono::steady_clock::now();
        states.push_back(startState);
        if (cfg.keepPaths) parent.push_back(numeric_limits<uint32_t>::max());
        visited.insert(0, states);
        checkTargets(startState, 0, 0);

        uint32_t head = 0;
        uint32_t layerEnd = 1;
        uint32_t currentDepth = 0;
        uint64_t reportAt = 250000;
        bool complete = false;

        while (head < states.size()) {
            if (head == layerEnd) {
                ++currentDepth;
                layerEnd = static_cast<uint32_t>(states.size());
            }
            if (cfg.maxStates != 0 && states.size() >= cfg.maxStates) {
                stoppedByLimit = true;
                break;
            }
            if (cfg.maxSeconds != 0) {
                const auto elapsed = chrono::duration_cast<chrono::seconds>(
                    chrono::steady_clock::now() - startTime).count();
                if (static_cast<uint64_t>(elapsed) >= cfg.maxSeconds) {
                    stoppedByLimit = true;
                    break;
                }
            }
            if (foundTargets == totalTargets) {
                complete = true;
                break;
            }

            State current = states[head];
            expand(current, head, currentDepth);
            ++head;

            if (cfg.progress && states.size() >= reportAt) {
                const double sec = chrono::duration<double>(chrono::steady_clock::now() - startTime).count();
                cerr << "states=" << states.size() << " expanded=" << expandedStates
                     << " found=" << foundTargets << "/" << totalTargets
                     << " elapsed=" << fixed << setprecision(1) << sec << "s\n";
                reportAt += 250000;
            }
        }
        if (head >= states.size()) complete = true;
        const double elapsed = chrono::duration<double>(chrono::steady_clock::now() - startTime).count();
        printResults(elapsed, complete);
        if (cfg.saveFiles) saveOutputs(elapsed, complete);
    }

    void printResults(double elapsed, bool complete) const {
        writeSummary(cout, elapsed, complete);
    }

    void saveOutputs(double elapsed, bool complete) const {
        const string summaryName = cfg.outputPrefix + "_summary.txt";
        const string protocolsName = cfg.outputPrefix + "_protocols.txt";
        const string csvName = cfg.outputPrefix + "_protocols.csv";
        const string targetsName = cfg.outputPrefix + "_targets.csv";

        ofstream summary(summaryName);
        if (!summary) throw runtime_error("Cannot open output file: " + summaryName);
        writeSummary(summary, elapsed, complete);

        ofstream protocols(protocolsName);
        if (!protocols) throw runtime_error("Cannot open output file: " + protocolsName);
        ofstream csv(csvName);
        if (!csv) throw runtime_error("Cannot open output file: " + csvName);
        writeProtocols(protocols, &csv);

        ofstream targets(targetsName);
        if (!targets) throw runtime_error("Cannot open output file: " + targetsName);
        targets << "class_id,npn_representative,found,found_function_canonical,ms_protocol_depth,state_id\n";
        for (int id = 0; id < npn.count(); ++id) {
            if (cfg.pruneEasy && npn.easy[id]) continue;
            targets << id << ',' << hexFunc(npn.representatives[id]) << ',' << (found[id] ? 1 : 0) << ',';
            if (found[id])
                targets << hexFunc(foundFunction[id]) << ',' << foundDepth[id] << ',' << foundState[id];
            else targets << ",,";
            targets << '\n';
        }

        cout << "\nSaved output files:\n"
             << "  " << summaryName << '\n'
             << "  " << protocolsName << '\n'
             << "  " << csvName << '\n'
             << "  " << targetsName << '\n';
        if (cfg.showPaths) {
            cout << "\nProtocol details:\n";
            writeProtocols(cout, nullptr);
        }
    }
};

int main(int argc, char** argv) {
    Config cfg;
    for (int i = 1; i < argc; ++i) {
        const string arg = argv[i];
        if (arg == "--prune-easy") cfg.pruneEasy = true;
        else if (arg == "--no-permutation-symmetry") cfg.permutationSymmetry = false;
        else if (arg == "--quiet") cfg.progress = false;
        else if (arg == "--no-paths") cfg.keepPaths = false;
        else if (arg == "--show-paths") cfg.showPaths = true;
        else if (arg == "--no-save") cfg.saveFiles = false;
        else if (arg == "--max-states" && i + 1 < argc) cfg.maxStates = stoull(argv[++i]);
        else if (arg == "--max-seconds" && i + 1 < argc) cfg.maxSeconds = stoull(argv[++i]);
        else if (arg == "--output-prefix" && i + 1 < argc) cfg.outputPrefix = argv[++i];
        else if (arg == "--help") {
            cout << "Usage: bfs4_2cards_ms_protocol [options]\n"
                 << "  --max-states N          stop after N registered states (0=unlimited)\n"
                 << "  --max-seconds N         stop after N seconds (0=unlimited)\n"
                 << "  --prune-easy            skip NPN classes with <=3 essential variables or a symmetric member\n"
                 << "  --no-permutation-symmetry  disable quotient by global input permutations\n"
                 << "  --no-paths              do not store predecessor links (less memory)\n"
                 << "  --show-paths            also print found protocols to stdout\n"
                 << "  --quiet                 suppress progress messages\n"
                 << "  --no-save               do not write result files\n"
                 << "  --output-prefix NAME    output file prefix\n"
                 << "\nDefault: all 222 NPN classes are targets; global input-permutation quotient is on.\n";
            return 0;
        } else {
            cerr << "Unknown or incomplete option: " << arg << '\n';
            return 2;
        }
    }

    try {
        Search search(cfg);
        search.run();
    } catch (const bad_alloc&) {
        cerr << "Memory allocation failed. Consider --max-states N or --no-paths.\n";
        return 3;
    } catch (const exception& e) {
        cerr << "Error: " << e.what() << '\n';
        return 4;
    }
    return 0;
}
