#include "game/Universe.h"

#include <algorithm>
#include <cmath>

namespace pax {

Rng& GameRng() {
    static Rng rng;
    return rng;
}

namespace {

constexpr int kSpace = 450;                                   // 0x1c2
constexpr int kOrbitRadius[6] = {38, 64, 90, 116, 152, 178};  // DAT_004bdd48
constexpr double kPi = 3.141593;                              // the constant the game uses
constexpr int kGateDistance = 175;

// FUN_0049cc50 / FUN_00489f90: inside [20, 430] and its 30×30 box does not intersect an earlier one
// (rectangles touching at an edge are fine: FUN_00443ff0 treats right <= left as empty).
bool PlacementOk(const std::vector<Point>& p, int i) {
    const Point a = p[i];
    if (a.x < 20 || a.x > 430 || a.y < 20 || a.y > 430) return false;
    for (int j = 0; j < i; ++j)
        if (std::abs(p[j].x - a.x) < 30 && std::abs(p[j].y - a.y) < 30) return false;
    return true;
}

std::vector<Point> PlaceStars(int n, uint32_t seed, Rng& rng) {
    rng.seed(seed);
    std::vector<Point> p(n);
    for (int i = 0; i < n; ++i) {
        do {
            p[i].x = int(rng.next(kSpace));
            p[i].y = int(rng.next(kSpace));
        } while (!PlacementOk(p, i));
    }
    return p;
}

// FUN_00408e20: angle from a to b in degrees, 0..360 (y grows downwards).
double AngleDeg(Point a, Point b) {
    if (a.y == b.y) return b.x < a.x ? 180.0 : 0.0;
    if (a.x == b.x) return b.y < a.y ? 270.0 : 90.0;
    double d = std::atan2(double(b.y - a.y), double(b.x - a.x)) * 180.0 * 0.3183098510851024;
    if (d < 0) d += 360.0;
    return d;
}

// The C runtime qsort the original links against (FUN_004849d0): median-of-middle quicksort with a
// selection-sort cutoff of 8. Ported exactly so equal distances tie-break the same way.
template <class T, class Cmp>
void MsvcQsort(T* base, size_t num, Cmp cmp) {
    if (num < 2) return;
    T* lo = base;
    T* hi = base + num - 1;
    T* loStack[30];
    T* hiStack[30];
    int sp = 0;
    for (;;) {
        const size_t size = size_t(hi - lo) + 1;
        if (size <= 8) {  // FUN_00484b80: move the max to the end, shrink
            for (T* h = hi; h > lo; --h) {
                T* mx = lo;
                for (T* p = lo + 1; p <= h; ++p)
                    if (cmp(*p, *mx) > 0) mx = p;
                std::swap(*mx, *h);
            }
        } else {
            T* mid = lo + size / 2;
            std::swap(*mid, *lo);
            T* l = lo;
            T* h = hi + 1;
            for (;;) {
                do { ++l; } while (l <= hi && cmp(*l, *lo) <= 0);
                do { --h; } while (h > lo && cmp(*h, *lo) >= 0);
                if (h < l) break;
                std::swap(*l, *h);
            }
            std::swap(*lo, *h);
            if (h - 1 - lo >= hi - l) {
                if (lo + 1 < h) { loStack[sp] = lo; hiStack[sp] = h - 1; ++sp; }
                if (l < hi) { lo = l; continue; }
            } else {
                if (l < hi) { loStack[sp] = l; hiStack[sp] = hi; ++sp; }
                if (lo + 1 < h) { hi = h - 1; continue; }
            }
        }
        if (--sp < 0) return;
        lo = loStack[sp];
        hi = hiStack[sp];
    }
}

// Planet constructor (FUN_00469f60 + FUN_0046a6b0): rand(20), then 18 moon orbits.
Planet ConstructPlanet(Rng& rng) {
    Planet p;
    p.rotation = int(rng.next(20));
    for (MoonOrbit& m : p.moonOrbits) {
        m.radius = int(rng.next(5)) + 20;
        m.angle = double(int(rng.next(3600))) * 0.1;
        m.angularSpeed = 25.0 / double(m.radius);
        if (int(rng.next(100)) < 30) m.angularSpeed = -m.angularSpeed;
    }
    return p;
}

// FUN_0046a3d0 (+ the planet's +0x50 orbit setup FUN_00499fc0 and +0x40 position update FUN_0049a0a0).
void InitPlanet(Planet& p, const Star& star, int slot, const Strings& strings, Rng& rng) {
    p.slot = slot;
    p.orbitRadius = kOrbitRadius[slot];
    p.name = star.name + " " + strings.get(111, uint32_t(slot));  // FUN_0048b840: I, II, …
    p.temperature = (star.type - slot + 3) * 25;                    // FUN_0046a300
    int cls;
    if (p.temperature < 1 && rng.next(2) != 0) cls = 4;
    else cls = int(rng.next(3)) + 1;
    p.planetClass = cls;
    if (cls == 4 && slot == 1) p.planetClass = 3;
    p.classValue = p.planetClass == 4 ? 53 : 40;                    // FUN_0046a320
    p.field204 = int(rng.next(5)) + 1;
    p.moons = int(rng.next(uint32_t(p.planetClass)));               // FUN_0046a7d0
    p.atmosphere = p.planetClass == 4 ? 5 : int(rng.next(5));       // FUN_0046a310
    p.image = PlanetImage(p);                                        // FUN_0046a340
    // FUN_00499fc0: random start angle, speed inversely proportional to radius, 30% retrograde.
    p.angle = double(int(rng.next(3600))) * 0.1;
    p.angularSpeed = 50.0 / double(p.orbitRadius);
    if (int(rng.next(100)) < 30) p.angularSpeed = -p.angularSpeed;
    StepOrbit(p);  // FUN_0049a0a0: one step, then the position
    double sum = 0;
    for (int i = 0; i < p.moons; ++i) sum += double(int(rng.next(3)));
    p.value208 = double(int(rng.next(5)) + 1) + sum;
}

}  // namespace

uint32_t PlanetImage(const Planet& p) {
    if (p.atmosphere == 5) return uint32_t((p.temperature > -26 ? 0 : 1000) + 1 + p.planetClass * 100000);
    return uint32_t(p.atmosphere * 10000 + 300001);
}

void StepOrbit(Planet& p) {
    p.angle += p.angularSpeed;
    while (p.angle >= 360.0) p.angle -= 360.0;
    while (p.angle < 0.0) p.angle += 360.0;
    const double r = p.angle * kPi * 0.005555555555555556;
    // The original truncates the absolute position (centre + r·cos), not the offset.
    p.offset = {int(std::cos(r) * p.orbitRadius + kSystemCentre) - kSystemCentre,
                int(std::sin(r) * p.orbitRadius + kSystemCentre) - kSystemCentre};
}

std::vector<Universe::PreviewStar> Universe::Preview(uint32_t seed, Rng& rng) {
    const auto pos = PlaceStars(100, seed, rng);
    rng.seed(seed);
    std::vector<PreviewStar> out(100);
    for (int i = 0; i < 100; ++i) out[i] = {pos[i], int(rng.next(7))};
    rng.seed(seed);  // FUN_00489eb0 leaves the generator re-seeded after the types
    for (int i = 0; i < 100; ++i) rng.next(7);
    return out;
}

Universe Universe::Generate(uint32_t seed, int numStars, const Strings& strings, Rng& rng) {
    Universe u;
    u.seed = seed;
    const int n = std::clamp(numStars, 0, 100);
    const auto pos = PlaceStars(n, seed, rng);
    rng.seed(seed);
    std::vector<int> types(n);
    for (auto& t : types) t = int(rng.next(7));
    // Unique names: rand(102) until an unused index comes up.
    std::array<bool, 102> used{};
    u.stars.resize(n);
    for (int i = 0; i < n; ++i) {
        uint32_t k;
        do { k = rng.next(102); } while (used[k]);
        used[k] = true;
        Star& s = u.stars[i];
        s.index = i;
        s.pos = pos[i];
        s.type = types[i];
        s.name = strings.get(1000, k);
    }
    // FUN_0047a030: planets.
    for (Star& s : u.stars) {
        const uint32_t a = rng.next(3);
        const uint32_t b = rng.next(3);
        const int count = int(a + 2 + b);
        // All planets are constructed first; each is pushed on the front of the star's list.
        std::vector<Planet> list;
        for (int c = 0; c < count; ++c) list.insert(list.begin(), ConstructPlanet(rng));
        std::array<bool, 6> slot{};
        for (int c = 0; c < count; ++c) {
            uint32_t k;
            do { k = rng.next(6); } while (slot[k]);
            slot[k] = true;
        }
        // Ascending slots are assigned walking the list from its head (the last one constructed).
        size_t next = 0;
        for (int k = 0; k < 6; ++k)
            if (slot[k]) {
                InitPlanet(list[next], s, k, strings, rng);
                s.planets.push_back(std::move(list[next++]));
            }
    }
    // FUN_00498970: all pairs by truncated distance, sorted with the CRT qsort, then Prim's MST.
    struct Edge { int a, b, d; };
    std::vector<Edge> edges;
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j) {
            const double dx = pos[i].x - pos[j].x, dy = pos[i].y - pos[j].y;
            edges.push_back({i, j, int(std::sqrt(dx * dx + dy * dy))});
        }
    MsvcQsort(edges.data(), edges.size(), [](const Edge& x, const Edge& y) { return x.d < y.d ? -1 : x.d > y.d ? 1 : 0; });
    std::vector<char> inTree(n, 0), accepted(edges.size(), 0);
    std::vector<int> degree(n, 0);
    if (!edges.empty()) {
        accepted[0] = 1;
        inTree[edges[0].a] = inTree[edges[0].b] = 1;
        ++degree[edges[0].a];
        ++degree[edges[0].b];
        size_t i = 1;
        while (i < edges.size()) {
            const Edge& e = edges[i];
            if (inTree[e.a] != inTree[e.b]) {
                accepted[i] = 1;
                inTree[e.a] = inTree[e.b] = 1;
                ++degree[e.a];
                ++degree[e.b];
                i = 1;  // rescan from the start (the original resets its index to 1)
            } else {
                ++i;
            }
        }
    }
    // FUN_0047a270 sizes each star's gate list by degree (the gate constructor FUN_004a50f0 rolls
    // its animation frame, rand(45)); FUN_0047a320 fills A from the back, B at its first free slot.
    for (int i = 0; i < n; ++i) {
        u.stars[i].gates.resize(size_t(degree[i]));
        for (Gate& g : u.stars[i].gates) g.frame = int(rng.next(45));
    }
    std::vector<int> nextFromBack(degree);
    for (size_t k = 0; k < edges.size(); ++k) {
        if (!accepted[k]) continue;
        const int a = edges[k].a, b = edges[k].b;
        auto& ga = u.stars[a].gates;
        auto& gb = u.stars[b].gates;
        const int slotA = --nextFromBack[a];  // the caller decrements whether or not a link is made
        const bool exists = std::any_of(ga.begin(), ga.end(), [&](const Gate& g) { return g.toStar == b; });
        if (exists || slotA < 0) continue;
        ga[size_t(slotA)].toStar = b;
        if (gb.empty()) continue;
        size_t free = gb.size() - 1;  // no free slot: the last one is reused, as in the original loop
        for (size_t g = 0; g < gb.size(); ++g)
            if (gb[g].toStar < 0) { free = g; break; }
        gb[free].toStar = a;
    }
    // FUN_00498240: gate 175 units from the star centre towards its destination.
    for (Star& s : u.stars)
        for (Gate& g : s.gates) {
            if (g.toStar < 0) continue;
            g.angle = AngleDeg(s.pos, u.stars[g.toStar].pos);
            const double r = g.angle * kPi * 0.005555555555555556;
            g.offset = {int(std::cos(r) * kGateDistance), int(std::sin(r) * kGateDistance)};
        }
    return u;
}

}  // namespace pax
