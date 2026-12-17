// Class 9000: the map pane (ctor FUN_004549d0, reader FUN_00454c10). The same pane shows the galaxy
// (mode 0, FUN_00455af0) or the selected star's system (mode 1, FUN_004556d0); FUN_00454f10 switches.
// It appears small on the bridge (pane 22008, "bridge" flag +0xb4) and twice in the Sector Display
// (13100 in the large style +0xa8, 13101 small). The pane redraws every 40 ms (FUN_00454d50), and
// each redraw advances the selection marker one frame.
//
// Galaxy mode, in drawing order:
//   1. selection marker: Infra.img 1050+f (1100+f on the bridge, 1000+f in the large style),
//      centred on the selected star; f = 0..9 (FUN_00456280)
//   2. jump lanes of every star the player knows (knowledge ≠ 0), colour 0x17 (bridge 0x1d), then the
//      selected star's lanes on top in 0x16 (bridge 0x52)
//   3. stars (FUN_004898a0, style 2): Universe.img icon from FUN_0047a930 (+100 on the bridge),
//      overlays 20030..20033 for fleets at stars the player observes
//   4. the hovered star's name after 400 ms (FUN_00455fd0), pft10 (pft14 in the large style)
// Galaxy coordinates (0..450) map to the pane as local = size · g / 450 (FUN_004562f0).
//
// System mode (the selected star), in drawing order:
//   1. background Universe.img 1 + star index % 7 (large style only, FUN_004565e0)
//   2. "Unexplored" (pft12, 0x19, right-aligned) if the player does not know the star
//   3. the star: Universe.img (type + 100)·50 + f, f = 0..14 every 100 ms (small style +1000)
//   4. if known: gates, planets, then — if observed — fleets (each object's draw virtual +0x6c)
//   5. if only seen before: every other row of the pane in colour 0xb5 (FUN_00442b70)
//   6. the star's name (pft12, right-aligned, 0x16 or 0x19 if unknown)
//   7. selection marker on the selected object (Infra.img 1000+f large, 1050+f small)
// System coordinates (0..441, the star at 220,220) map per axis as round(size · s / 441).
// The small style's system icons (Universe.img 20054–20063, star +1000) are not in the shipped
// archive; the original draws nothing for them either.
#pragma once
#include <cstdint>

#include "core/Assets.h"
#include "game/Game.h"
#include "gfx/Screen.h"

namespace pax {

class GalaxyMap {
public:
    enum Mode { Galaxy = 0, System = 1 };

    void init(Assets& assets, Game& game, bool bridge, bool large = false);
    void setMode(int mode) { mode_ = mode; leave(); }  // FUN_00454f10
    int mode() const { return mode_; }

    // Pane rectangle in screen coordinates.
    void draw(Screen& s, int x, int y, int w, int h, uint64_t ms);

    // Mouse in pane-local coordinates. hover: FUN_00455180; click: FUN_00455320 (select the star, or
    // in system mode the nearest object); doubleClick: FUN_00455400 + FUN_004555d0 — selects the star
    // and returns true when the game should open the Sector Display (screen 12).
    void hover(int lx, int ly, int w, int h, uint64_t ms);
    void leave() { hoverStar_ = -1; showLabel_ = false; }
    void click(int lx, int ly, int w, int h);
    bool doubleClick(int lx, int ly, int w, int h);

private:
    Point toPane(Point g, int w, int h) const { return {w * g.x / 450, h * g.y / 450}; }
    static Point toPaneSystem(Point p, int w, int h);  // FUN_004562f0, mode 1
    int starAt(int lx, int ly, int w, int h) const;  // FUN_00499430: nearest star closer than 40 units
    uint32_t starIcon(int star) const;               // FUN_0047a930
    void drawStar(Screen& s, int star, Point p);
    void drawLabel(Screen& s, int x, int y, int w, int h);
    void select(int star);
    void advanceMarker(uint64_t ms);
    void blit(Screen& s, const char* archive, uint32_t id, int x, int y, bool centred);

    void drawGalaxy(Screen& s, int x, int y, int w, int h, uint64_t ms);
    void drawSystem(Screen& s, int x, int y, int w, int h, uint64_t ms);
    void animateSystem(Star& st, uint64_t ms);
    void drawGate(Screen& s, const Star& st, int index, Point p, bool selected);    // FUN_004a53c0
    void drawPlanet(Screen& s, const Star& st, int index, Point p, bool selected);  // FUN_0046adf0
    void drawFleet(Screen& s, const Empire& e, Point p);                            // FUN_00436230
    Selection objectAt(int lx, int ly, int w, int h) const;                         // FUN_00479260

    Assets* assets_ = nullptr;
    Game* game_ = nullptr;
    bool bridge_ = false, large_ = false;
    int mode_ = Galaxy;
    int markerFrame_ = 0;
    uint64_t markerLast_ = 0;
    static constexpr uint64_t kRedrawMs = 40;  // +0x78: the pane's redraw period
    int hoverStar_ = -1;
    uint64_t hoverSince_ = 0;
    bool showLabel_ = false;
    static constexpr uint64_t kLabelDelayMs = 400;  // +0x84
    int clipX_ = 0, clipY_ = 0, clipW_ = 0, clipH_ = 0;  // the pane, while drawing

    // System-mode animation clocks (each object's +0x60 timer and +0x68 period).
    int animStar_ = -1;
    int sunFrame_ = 0;
    uint64_t sunLast_ = 0, gateLast_ = 0, planetLast_ = 0, moonLast_ = 0;
    static constexpr uint64_t kSunMs = 100, kGateMs = 66, kPlanetMs = 125;
};

}  // namespace pax
