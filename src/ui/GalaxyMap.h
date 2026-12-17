// Class 9000: the galaxy map pane (ctor FUN_004549d0, reader FUN_00454c10). The same pane shows the
// galaxy (mode 0, FUN_00455af0) or a star system (mode 1, FUN_004556d0, not ported yet). It appears
// small on the bridge (pane 22008, "bridge" flag +0xb4) and full size in the Sector Display.
//
// Galaxy mode, in drawing order:
//   1. selection marker: Infra.img 1050+f (1100+f on the bridge, 1000+f in the large style +0xa8),
//      centred on the selected star; f advances 0..9 every redraw (FUN_00456280)
//   2. jump lanes of every star the player knows (knowledge ≠ 0), colour 0x17 (bridge 0x1d), then the
//      selected star's lanes on top in 0x16 (bridge 0x52)
//   3. stars (FUN_004898a0, style 2): Universe.img icon from FUN_0047a930 (+100 on the bridge),
//      overlays 20030..20033 for fleets at stars the player observes
//   4. the hovered star's name after 400 ms (FUN_00455fd0), pft10 (pft14 in the large style)
// Galaxy coordinates (0..450) map to the pane as local = size · g / 450 (FUN_004562f0).
#pragma once
#include <cstdint>

#include "core/Assets.h"
#include "game/Game.h"
#include "gfx/Screen.h"

namespace pax {

class GalaxyMap {
public:
    void init(Assets& assets, Game& game, bool bridge, bool large = false);

    // Pane rectangle in screen coordinates.
    void draw(Screen& s, int x, int y, int w, int h, uint64_t ms);

    // Mouse in pane-local coordinates. hover: FUN_00455180; click: FUN_00455320 (select the star);
    // doubleClick: FUN_00455400 + FUN_004555d0 — selects it and returns true when the game should
    // open the Sector Display (screen 12).
    void hover(int lx, int ly, int w, int h, uint64_t ms);
    void leave() { hoverStar_ = -1; showLabel_ = false; }
    void click(int lx, int ly, int w, int h);
    bool doubleClick(int lx, int ly, int w, int h);

private:
    Point toPane(Point g, int w, int h) const { return {w * g.x / 450, h * g.y / 450}; }
    int starAt(int lx, int ly, int w, int h) const;  // FUN_00499430: nearest star closer than 40 units
    uint32_t starIcon(int star) const;               // FUN_0047a930
    void drawStar(Screen& s, int star, Point p);
    void drawLabel(Screen& s, int x, int y, int w, int h);
    void select(int star);

    Assets* assets_ = nullptr;
    Game* game_ = nullptr;
    bool bridge_ = false, large_ = false;
    int markerFrame_ = 0;
    uint64_t markerLast_ = 0;
    static constexpr uint64_t kMarkerFrameMs = 66;
    int hoverStar_ = -1;
    uint64_t hoverSince_ = 0;
    bool showLabel_ = false;
    static constexpr uint64_t kLabelDelayMs = 400;  // +0x84
};

}  // namespace pax
