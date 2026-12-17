#include "game/Game.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <deque>

namespace pax {

namespace {

// FUN_00498520: a random free star whose jump distance to every other home star is at least
// stars / empires (minimum 2). Ten rounds of ten tries; each failed try in a round relaxes the
// distance to max(2, (d − 2) · 0.1). Then ten tries with distance 2, then any free star.
int PickHomeStar(const Game& g, int numEmpires, std::vector<uint8_t>& free, Rng& rng) {
    const int n = int(g.universe.stars.size());
    auto randomFree = [&] {
        uint32_t s = rng.next(uint32_t(n));
        while (!free[s]) s = rng.next(uint32_t(n));
        return int(s);
    };
    auto farEnough = [&](int s, double d) {
        for (int j = 0; j < n; ++j)
            if (!free[size_t(j)] && double(g.jumps(j, s)) < d) return false;
        return true;
    };
    for (int round = 0; round < 10; ++round) {
        double d = double(n / numEmpires);
        if (d < 2.0) d = 2.0;
        for (int t = 0; t < 10; ++t) {
            const int s = randomFree();
            if (farEnough(s, d)) { free[size_t(s)] = 0; return s; }
            d = (d - 2.0) * 0.1;
            if (d < 2.0) d = 2.0;
        }
    }
    for (int t = 0;; ++t) {
        const int s = randomFree();
        bool ok = true;
        for (int j = 0; j < n; ++j)
            if (!free[size_t(j)] && g.jumps(j, s) < 2) { ok = false; break; }
        if (ok) { free[size_t(s)] = 0; return s; }
        if (t + 1 > 9) {
            const int any = randomFree();
            free[size_t(any)] = 0;
            return any;
        }
    }
}

// FUN_004983f0: turn the chosen planet into the empire's home world.
void MakeHomeworld(Planet& p, const Empire& e, int difficulty) {
    p.planetClass = 3;                     // FUN_0046a320(3)
    p.classValue = 40;
    p.field204 = 5;
    p.moons = 2;                           // FUN_0046a7d0(2)
    StepOrbit(p);                          // vtable +0x40
    const auto& sp = e.species;
    using S = SpeciesDesign;
    if (sp.physical[S::Anaerobic]) {
        if (p.atmosphere == 5) p.atmosphere = 3;
    } else {
        for (int a = 0; a < S::kAtmospheres; ++a)
            if (sp.atmosphere[size_t(a)]) { p.atmosphere = a; break; }
    }
    p.temperature = sp.temperature;        // FUN_0046a300
    p.image = PlanetImage(p);              // FUN_0046a340
    p.value208 = e.human ? 11.0 - 2.0 * double(difficulty - 1) : 11.0;
}

// FUN_00499fc0 for a fleet orbiting its planet at radius 30.
// FUN_0046e090: a design joins the first free slot, coded by category and count ("SC0").
void AddDesign(Empire& e, ShipDesign d, const Strings& strings) {
    d.code = strings.get(20005, uint32_t(d.category)) + std::to_string(e.designCount[size_t(d.category)]++);
    e.designs.push_back(std::move(d));
}

// FUN_00469030. Politician species (cultural trait 2, FUN_00472d20) get better officers.
Officer MakeOfficer(const Empire& e, int role, int star, Rng& rng) {
    Officer o;
    o.role = role;
    o.star = star;
    o.image = (e.species.portrait + 1) * 1000 + int(rng.next(10));
    const bool politician = e.species.cultural[SpeciesDesign::Politician];
    if (role == 5) o.rating.fill(politician ? 0.04 : 0.02);
    else o.rating[size_t(role)] = double(int(rng.next(5)) + (politician ? 8 : 6)) * 0.01;
    return o;
}

Fleet MakeFleet(int star, int planet, Rng& rng) {
    Fleet f;
    f.star = star;
    f.planet = planet;
    f.angle = double(int(rng.next(3600))) * 0.1;
    f.angularSpeed = 50.0 / double(f.orbitRadius);
    if (int(rng.next(100)) < 30) f.angularSpeed = -f.angularSpeed;
    // FUN_0049a0a0: one orbit step straight away.
    f.angle += f.angularSpeed;
    while (f.angle >= 360.0) f.angle -= 360.0;
    while (f.angle < 0.0) f.angle += 360.0;
    return f;
}

}  // namespace

int Game::jumps(int a, int b) const {
    if (a == b) return 0;
    const auto& stars = universe.stars;
    std::vector<int> dist(stars.size(), -1);
    std::deque<int> q{a};
    dist[size_t(a)] = 0;
    while (!q.empty()) {
        const int s = q.front();
        q.pop_front();
        for (const Gate& gt : stars[size_t(s)].gates) {
            if (gt.toStar < 0 || dist[size_t(gt.toStar)] >= 0) continue;
            dist[size_t(gt.toStar)] = dist[size_t(s)] + 1;
            if (gt.toStar == b) return dist[size_t(b)];
            q.push_back(gt.toStar);
        }
    }
    return 100;  // unreachable: the original's path buffer holds 100 entries
}

const Colony* Game::colonyAt(int star, int planet) const {
    for (const Colony& c : colonies)
        if (c.star == star && c.planet == planet) return &c;
    return nullptr;
}

int Game::planetOwner(int star, int planet) const {
    const Colony* c = colonyAt(star, planet);
    return c ? c->empire : -1;
}

int Habitability(const SpeciesDesign& sp, const Planet& p) {
    using S = SpeciesDesign;
    // FUN_00472440: Anaerobic breathes anything; otherwise the planet's atmosphere (0..3) must be one of
    // the species'. FUN_004724c0: Subterranean ignores temperature; otherwise |t − T| ≤ tolerance.
    const bool air = sp.physical[S::Anaerobic] ||
                     (p.atmosphere >= 0 && p.atmosphere < S::kAtmospheres && sp.atmosphere[size_t(p.atmosphere)]);
    const bool heat = sp.physical[S::Subterranean] ||
                      (p.temperature >= sp.temperature - sp.tolerance && p.temperature <= sp.temperature + sp.tolerance);
    return int(air) + int(heat);
}

int MaxPopulation(const SpeciesDesign& sp, const Planet& p, const Colony* c) {
    const int h = Habitability(sp, p) + 1;
    int n = (p.field204 + h * 2) * p.planetClass + p.moons * h;
    if (c) n += int(c->allocation[4]);
    return n;
}

Point Game::fleetPosition(const Fleet& f) const {
    // FUN_0049a0a0: centre (the planet's position) + r·(cos, sin), truncated.
    Point c{kSystemCentre, kSystemCentre};
    if (f.star >= 0 && f.planet >= 0) {
        const Planet& p = universe.stars[size_t(f.star)].planets[size_t(f.planet)];
        c = {kSystemCentre + p.offset.x, kSystemCentre + p.offset.y};
    }
    const double r = f.angle * 3.141593 * 0.005555555555555556;
    return {int(std::cos(r) * f.orbitRadius + c.x), int(std::sin(r) * f.orbitRadius + c.y)};
}

bool Game::presentAt(int empire, int star) const {
    const Empire& e = empires[size_t(empire)];
    if (e.homeStar == star) return true;
    for (const Fleet& f : e.fleets)
        if (f.star == star) return true;
    return false;
}

void Game::checkContacts(int empire, int star) {
    for (const Gate& gt : universe.stars[size_t(star)].gates)
        for (int o = 0; o < int(empires.size()); ++o) {
            if (o == empire || !presentAt(o, gt.toStar) || relation[size_t(empire)][size_t(o)] != 200) continue;
            relation[size_t(empire)][size_t(o)] = 1;   // FUN_004310c0
            relation[size_t(o)][size_t(empire)] = 1;
            if (empire == player) pendingFirstContacts.push_back(o);
            if (o == player) pendingFirstContacts.push_back(empire);
        }
}

void Game::updateKnowledge() {
    const size_t ne = empires.size();
    knowledge.resize(universe.stars.size());
    for (auto& k : knowledge) k.resize(ne, StarKnowledge::Unknown);
    for (size_t s = 0; s < knowledge.size(); ++s)
        for (size_t e = 0; e < ne; ++e) {
            const Empire& emp = empires[e];
            bool present = emp.homeStar == int(s);
            for (const Fleet& f : emp.fleets) present |= f.star == int(s);
            StarKnowledge& k = knowledge[s][e];
            if (present) k = StarKnowledge::Observed;
            else if (k == StarKnowledge::Observed) k = StarKnowledge::Seen;
        }
}

Game Game::New(const NewGameSettings& settings, const std::vector<SpeciesDesign>& aiSpecies,
               const Strings& strings, Rng& rng) {
    Game g;
    g.difficulty = settings.difficulty;
    rng.seed(settings.seed);                        // FUN_0043ebf0

    // FUN_0043efc0. The human player first; flag and fleet style are taken by the player.
    Empire human;
    human.human = true;
    human.species = settings.design;
    human.name = settings.empireName;
    human.flag = settings.flag;
    human.fleetStyle = settings.fleet;
    g.empires.push_back(human);
    std::array<bool, 32> flagUsed{}, nameUsed{};
    std::array<bool, 16> fleetUsed{};
    flagUsed[size_t(human.flag)] = true;
    fleetUsed[size_t(human.fleetStyle)] = true;
    for (int k = 0; k < settings.opponents; ++k) {
        Empire e;
        const uint32_t sp = rng.next(8);
        uint32_t fleet = rng.next(16), flag = rng.next(30), name = rng.next(30);
        while (nameUsed[name]) name = rng.next(30);
        nameUsed[name] = true;
        while (flagUsed[flag]) flag = rng.next(30);
        flagUsed[flag] = true;
        while (fleetUsed[fleet]) fleet = rng.next(16);
        fleetUsed[fleet] = true;
        if (sp < aiSpecies.size()) e.species = aiSpecies[sp];
        e.name = strings.get(46000, name);
        e.flag = int(flag);
        e.fleetStyle = int(fleet);
        g.empires.push_back(std::move(e));
    }
    for (size_t i = 0; i < g.empires.size(); ++i) g.empires[i].index = int(i);
    // FUN_0046e670: each empire object starts with one specialist per role 0–3 (FUN_00469030). These
    // rolls come before the universe generator reseeds, so they do not shift anything after.
    for (Empire& e : g.empires) {
        for (int role = 0; role < 4; ++role)
            e.officers.push_back(MakeOfficer(e, role, -1, rng));
        // FUN_0046d950: the player's starting designs Scout, Destroyer, Transport (STR# 26000/27–29), hull
        // category = index; their components (FUN_00406920) are not ported. The AI's (FUN_00428380, one
        // per category 0–5, rolling dice) are not ported either.
        if (e.human)
            for (int i = 0; i < 3; ++i) AddDesign(e, ShipDesign{i, strings.get(26000, uint32_t(27 + i)), {}}, strings);
    }

    // FUN_00497e00 (reseeds).
    const uint32_t callsPre = rng.calls();
    g.universe = Universe::Generate(settings.seed, settings.stars, strings, rng);
    g.rngCallsUniverse = rng.calls() - callsPre;
    g.rngStateAfterUniverse = rng.state();

    // FUN_004987c0: home systems, in empire order.
    const int ne = int(g.empires.size());
    g.relation.assign(size_t(ne), std::vector<int>(size_t(ne), 200));
    const uint32_t callsBefore = rng.calls();
    std::vector<uint8_t> free(g.universe.stars.size(), 1);
    for (Empire& e : g.empires) {
        const int s = PickHomeStar(g, ne, free, rng);
        if (e.index == g.player) g.selectedStar = s;              // FUN_00499320
        // The planet closest to the species' climate: min |t − T + tolerance| (first wins).
        Star& star = g.universe.stars[size_t(s)];
        int best = -1, bestScore = 999999999;
        for (size_t i = 0; i < star.planets.size(); ++i) {
            const int score = std::abs(star.planets[i].temperature - e.species.temperature + e.species.tolerance);
            if (score < bestScore) { bestScore = score; best = int(i); }
        }
        e.homeStar = s;
        e.homePlanet = best;
        MakeHomeworld(star.planets[size_t(best)], e, g.difficulty);
        // FUN_0046f4f0.
        if (!e.human) {
            // FUN_00406820(-1): the AI designs its starting ships; categories 1 and 3 each roll
            // rand(100) < 30 for an optional extra component (design itself not ported yet).
            rng.next(100);
            rng.next(100);
        }
        // FUN_0046f6f0: the home system's governor.
        e.officers.push_back(MakeOfficer(e, 5, s, rng));
        g.checkContacts(e.index, s);  // FUN_00479810 (the colony counts as present from here)
        if (e.human) {
            // Easier games give the player more scouts: difficulty 5 → 0, 4–3 → 1, 2–1 → 2,
            // all in the first fleet, then a second fleet with one category-0 ship.
            const int extra = g.difficulty >= 5 ? 0 : g.difficulty >= 3 ? 1 : 2;
            Fleet a = MakeFleet(s, best, rng);
            a.ships.assign(size_t(extra), 2);
            e.fleets.push_back(std::move(a));
            Fleet b = MakeFleet(s, best, rng);
            b.ships.push_back(0);
            e.fleets.push_back(std::move(b));
        } else {
            for (int i = 0; i < std::clamp(g.difficulty, 0, 5); ++i) {
                Fleet f = MakeFleet(s, best, rng);
                f.ships.push_back(2);
                e.fleets.push_back(std::move(f));
            }
        }
        // The home colony (FUN_0046f6f0, FUN_0046f4f0): a Shipyard, then a Fighter Base (each the best
        // design of its type the empire has, FUN_00473f90 — at the start designs 10 and 15), every
        // improvement it can buy (FUN_00468af0; not ported), and a full population.
        {
            Colony c;
            c.empire = e.index;
            c.star = s;
            c.planet = best;
            c.structures.insert(c.structures.begin(), Structure{5, 10, 1, 500, 500});
            c.structures.insert(c.structures.begin(), Structure{7, 15, 1, 1500, 1500});
            c.maxPopulation = MaxPopulation(e.species, star.planets[size_t(best)], &c);
            c.output[4] = c.maxPopulation;  // FUN_004681a0(4, +4)
            g.colonies.push_back(std::move(c));
        }
        if (e.index == g.player) g.selected = {Selection::Kind::Planet, best};         // FUN_00499300
    }
    g.rngCallsAfterUniverse = rng.calls() - callsBefore;
    g.updateKnowledge();
    return g;
}

}  // namespace pax
