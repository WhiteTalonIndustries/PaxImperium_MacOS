// Galaxy generation (universe class at game+0x1c, FUN_00497e00), ported call-for-call so a seed
// produces the same galaxy as the original:
//   1. star positions in a 450×450 space (FUN_0049cc50 placement test)
//   2. reseed, star types rand(7)
//   3. unique star names from STR# 1000 (102 names)
//   4. per star (FUN_0047a030): 2–6 planets in distinct orbit slots, each set up by FUN_0046a3d0
//      and placed on its orbit by the planet's +0x50/+0x40 virtuals
//   5. jump lanes: minimum spanning tree over star distances (FUN_00498970)
//   6. jump gates placed 175 units from each star centre towards the destination (FUN_00498240)
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "game/Rng.h"
#include "res/Strings.h"

namespace pax {

struct Point { int x = 0, y = 0; };

// The star system view's space is 441 × 441 units (scaled to the pane per axis, FUN_004562f0) with
// the star at (220, 220) (the star's map object +4/+8).
constexpr int kSystemSpace = 441;
constexpr int kSystemCentre = 220;

struct MoonOrbit {
    int radius = 0;           // 20..24
    double angle = 0;         // degrees
    double angularSpeed = 0;  // 25 / radius, negative = retrograde
};

struct Planet {
    std::string name;
    int slot = 0;             // orbit slot 0..5
    int orbitRadius = 0;      // 38, 64, 90, 116, 152, 178 (table at 0x4bdd48)
    int temperature = 0;      // +0x1f4 = (star type − slot + 3) × 25
    int planetClass = 0;      // +0x200: 1..3, 4 = gas giant (TBD exact meaning)
    int classValue = 0;       // +0x1fc: 53 for class 4, otherwise 40
    int field204 = 0;         // +0x204: 1..5 (TBD)
    int moons = 0;            // +0x1e8: 0..class−1 (TBD)
    int atmosphere = 0;       // +0x1f8: 0..4, 5 for gas giants
    double value208 = 0;      // +0x208: 1..5 + Σ rand(3) per moon (TBD)
    uint32_t image = 0;       // Planets.img base frame (FUN_0046a340)
    double angle = 0;         // orbit angle, degrees
    double angularSpeed = 0;  // degrees per tick; negative = retrograde
    Point offset;             // position relative to the star centre in the system view
    int rotation = 0;         // +0x44: rotation frame 0..19 (rand(20) in the constructor), +1 every 125 ms
    std::array<MoonOrbit, 18> moonOrbits{};  // constructor FUN_0046a6b0; `moons` of them are used
};

struct Gate {
    int toStar = -1;
    double angle = 0;         // degrees, towards the destination star
    Point offset;             // 175 units from the star centre
    int frame = 0;            // animation frame 0..44 of Universe.img 8000 (FUN_004a50f0)
    bool active = false;      // +0x8c: playing the full 0..44 cycle (a ship jumping); idle skips 8..36
};

struct Star {
    std::string name;
    int index = 0;
    int type = 0;             // 0..6; Universe.img (type+100)*50 in the system view, 2000+type on maps
    Point pos;                // galaxy coordinates, 20..430
    std::vector<Planet> planets;  // in slot order
    std::vector<Gate> gates;
};

struct Universe {
    uint32_t seed = 0;
    std::vector<Star> stars;

    // numStars is clamped to 100. strings: STR# 1000 (star names) and 111 (I, II, …).
    static Universe Generate(uint32_t seed, int numStars, const Strings& strings, Rng& rng);

    // The Game Setup preview (FUN_00489eb0) draws the first N of 100 stars made the same way.
    struct PreviewStar { Point pos; int type; };
    static std::vector<PreviewStar> Preview(uint32_t seed, Rng& rng);
};

// FUN_0046a340: Planets.img base frame from atmosphere, class and temperature.
uint32_t PlanetImage(const Planet& p);
// FUN_0049a0a0: advance one orbit step and recompute the offset from the star centre.
void StepOrbit(Planet& p);

}  // namespace pax
