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

struct Empire {
    int index = 0;                // +0x4a4
    bool human = false;           // class 0x1bbf (human) or 0x1bbe (computer)
    SpeciesDesign species;
    std::string name;
    int flag = 0;                 // Empire.img 3000 + flag
    int fleetStyle = 0;           // Combat.img fleet·1000 + …
    int homeStar = -1, homePlanet = -1;
    int sectorLayout = 1;         // +0x52c: Sector Display 1 = system view large, galaxy small; 0 = swapped
    int systemRecordRoll = 0;     // FUN_00469030: rand(10) added to (empire +0x74c + 1)·1000, meaning TBD
    std::vector<Fleet> fleets;
};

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
    // Owner of a planet (FUN_0046a690), -1 if none. Only home worlds are colonised so far.
    int planetOwner(int star, int planet) const;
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
