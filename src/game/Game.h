// A game in progress: the universe plus the empires. Game::New ports the original new-game routine
// FUN_0043ebf0 call-for-call where it touches the random number generator, so a seed gives the same
// empires, home systems and starting fleets as the original (checked by re/verify_newgame.py):
//   1. FUN_0043efc0  AI empire descriptors: species, fleet style, flag, name; then the empire objects
//   2. FUN_0043ec40  per-empire setup (diplomatic attitudes, …)      — not ported yet, see below
//   3. FUN_00497e00  universe generation (reseeds, so 1–2 do not affect it)
//   4. FUN_004987c0  home systems: star (FUN_00498520), planet, colony and starting fleets
//
// Not ported yet: the AI's starting ship designs and the attitudes in step 2. They draw from the
// generator before the universe reseeds it, so nothing below depends on them.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "core/Settings.h"
#include "game/SpeciesDesign.h"
#include "game/Universe.h"

namespace pax {

struct Fleet {
    int star = -1, planet = -1;   // orbiting this planet (index into Star::planets)
    std::vector<int> ships;       // ship design categories (FUN_0046e1f0): 0, 2, …
    int orbitRadius = 30;         // FUN_004358b0 → FUN_00499fc0(30)
    double angle = 0;             // degrees (already stepped once, as FUN_00499fc0 does)
    double angularSpeed = 0;      // 50 / radius, negative = retrograde
};

// A colony's orbital structure (the colony's +0x198 list, class 0x4bd868). Its design's +0x24 is the
// type: 5 Shipyard, 6 Fleet Academy, 7 Fighter Base, 8 Missile Base, 9 Battle Station, 10 Minefield
// (STR# 101 index type − 5).
struct Structure {
    int type = 0;
    int design = 0;               // design record id (FUN_00491b00)
    int count = 1;                // +0x84
    double hp = 0, hpMax = 0;     // +0x38 / +0x40
};

// A colony (planet +0x210). Only what the Sector Display shows so far; the economy is not ported.
struct Colony {
    int empire = -1, star = -1, planet = -1;
    int maxPopulation = 0;        // +4
    double growth = 0;            // +8, shown ×10
    // +0x10: 0 income, 1 research, 2 espionage, 3 construction (shown ×10), 4 population.
    std::array<double, 5> output{};
    // +0x60: spending allocations 0..3; [4] adds to the maximum population (FUN_004682b0(4)).
    std::array<double, 5> allocation{50, 50, 50, 50, 1};
    std::vector<Structure> structures;  // list order (new ones go to the front)
    double population() const { return output[4]; }
    const Structure* structure(int type) const {  // FUN_00467250 / 280 / 2b0 / 2e0 / 310 / 340
        for (const Structure& st : structures)
            if (st.type == type) return &st;
        return nullptr;
    }
};

// An officer of the empire (FUN_00469030, the empire's +0x708 list). Roles 0–3 are the four
// specialists, rated in their own field only; role 5 is a system governor (+0x2c the star), rated in
// all four. The fields are Domestic, Research, Espionage, Fleet in the order 2, 0, 1, 3 of `rating`
// (as the governor panel shows them, FUN_0049c0f0).
struct Officer {
    int role = 0;                 // +0x34
    int star = -1;                // +0x2c
    int image = 0;                // +0x38: Advisors.img (species portrait + 1)·1000 + rand(10)
    std::array<double, 4> rating{};  // +0x08
    bool negative = false;        // +0x40: ratings count against (×−1)
    double value(int k) const {   // FUN_00469580
        const double v = role != 5 && k != role ? 0.0 : rating[size_t(k)];
        return negative ? -v : v;
    }
};

// A ship design (class 0x4bdeb0, the empire's +0x568 slots). Only what the Sector Display shows so
// far; hull (+0x64, HullData 2000 + category) and components (+0x68…) are not ported yet.
struct ShipDesign {
    int category = 0;             // +0x60: 0 Scout, 1 Destroyer, 2 Transport, 3 Cruiser, 4 Battleship, 5 Carrier
    std::string name;             // +0x08
    std::string code;             // +0x14: STR# 20005[category] + the empire's count of that category
};

struct Empire {
    int index = 0;                // +0x4a4
    bool human = false;           // class 0x1bbf (human) or 0x1bbe (computer)
    SpeciesDesign species;
    std::string name;
    int flag = 0;                 // Empire.img 3000 + flag
    int fleetStyle = 0;           // Combat.img fleet·1000 + …
    int homeStar = -1, homePlanet = -1;
    int sectorLayout = 1;         // +0x52c: Sector Display 1 = system view large, galaxy small; 0 = swapped
    std::vector<Fleet> fleets;
    std::vector<Officer> officers;  // in creation order (the original list is newest first)
    std::vector<ShipDesign> designs;  // slots 0.. (the original has 100, +0x568)
    std::array<int, 6> designCount{};  // +0x770: designs made per category (the next code number)
    int buildDesign = 1;          // +0x548: the design last picked in the ship build list
    const Officer* governor(int star) const {  // FUN_0046df50(5, star)
        for (const Officer& o : officers)
            if (o.role == 5 && o.star == star) return &o;
        return nullptr;
    }
};

// FUN_00472500: how many of the planet's atmosphere and temperature suit the species (0..2).
int Habitability(const SpeciesDesign& species, const Planet& planet);
// FUN_0046dea0: maximum population of the planet for the empire's species (colony may be null).
int MaxPopulation(const SpeciesDesign& species, const Planet& planet, const Colony* colony);

// The selected object (universe +0x9c58): a map object of the selected star (FUN_00499300).
struct Selection {
    enum class Kind : uint8_t { None, Star, Planet, Gate, Fleet };
    Kind kind = Kind::None;
    int index = -1;               // planet / gate index in the star, or fleet index in its empire
    int empire = -1;              // fleets only
    bool is(Kind k, int i, int e = -1) const { return kind == k && index == i && empire == e; }
};

// Per-empire star knowledge (star +0xb8 + 4·empire, FUN_0047a6f0): 0 unknown, 1 seen before,
// 2 currently observed (a colony or fleet there; psychic species always 2).
enum class StarKnowledge : uint8_t { Unknown = 0, Seen = 1, Observed = 2 };

struct Game {
    Universe universe;
    std::vector<Empire> empires;  // the human player first
    int player = 0;               // the local player's empire index
    int difficulty = 3;           // 1..5
    int year = 2100, yearPart = 0;  // game +0x14 (u32) / +0x18 (u8, shown /10) (FUN_00440910)
    int selectedStar = -1;        // universe +0x9c54
    Selection selected;           // universe +0x9c58, an object of the selected star
    std::vector<std::vector<StarKnowledge>> knowledge;  // [star][empire]
    std::vector<Colony> colonies;
    // Diplomatic relation of empire a towards b (FUN_00430f80): 200 = never met, 1 = contact made.
    std::vector<std::vector<int>> relation;
    // First contacts made by the local player (each shows a message and First Contact.smk, FUN_004704f0).
    std::vector<int> pendingFirstContacts;
    uint32_t rngCallsUniverse = 0, rngStateAfterUniverse = 0, rngCallsAfterUniverse = 0;  // for re/verify_newgame.py

    // aiSpecies: the stock species in GameData order (the AI picks rand(8) of them).
    static Game New(const NewGameSettings& settings, const std::vector<SpeciesDesign>& aiSpecies,
                    const Strings& strings, Rng& rng);

    // Number of jumps between two stars along the lanes (FUN_004981b0; the lanes form a tree).
    int jumps(int a, int b) const;
    // Recompute what each empire observes (FUN_004795b0 / FUN_00479540, simplified: no alliances yet).
    void updateKnowledge();

    const Empire& playerEmpire() const { return empires[size_t(player)]; }
    // FUN_00440a30: "%i" year, '.', yearPart / 10.
    std::string dateString() const { return std::to_string(year) + "." + std::to_string(yearPart / 10); }
    // Owner of a planet (FUN_0046a690), -1 if none.
    int planetOwner(int star, int planet) const;
    const Colony* colonyAt(int star, int planet) const;
    // Relation of empire a towards b (FUN_00430f80).
    int relationOf(int a, int b) const { return relation[size_t(a)][size_t(b)]; }
    // Does the empire have a colony or a fleet at the star (FUN_00479540, simplified)?
    bool presentAt(int empire, int star) const;
    // A fleet's position in system space (orbiting its planet, FUN_0049a0a0).
    Point fleetPosition(const Fleet& f) const;
    // FUN_00479810: after a colony is founded at a star, empires present one jump away meet it.
    void checkContacts(int empire, int star);
};

}  // namespace pax
