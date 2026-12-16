// New-game "Species Selection Window" — screen 8 (FUN_004882e0, view 11000, palette 3).
//
// Hovering a specimen tube selects that species. The original drives this with a small state machine
// (FUN_00488c10 on selection, FUN_00488dd0 on animation end), ported here:
//   0 idle → 1 tube plays (glass drains) → 2 species steps out to the centre → 3 shown (name/description)
//   choosing another: 3 → 4 centre plays back → 5 tube plays back (refills) → 1 with the new tube.
// The custom-species path (states 6–8, "Custom"/"Design") is not ported yet.
#pragma once
#include "core/Assets.h"
#include "gfx/Screen.h"
#include "ui/ViewScreen.h"

namespace pax {

class SpeciesScreen {
public:
    enum class Action { None, Back, Accept };

    bool init(Assets& assets, Sound* sound);
    void leave();  // stop the lab ambience
    ViewScreen& view() { return view_; }

    void mouseMove(int gx, int gy);
    void mouseDown(int gx, int gy) { view_.mouseDown(gx, gy); }
    Action mouseUp(int gx, int gy);
    void update(uint64_t ms);
    void draw(Screen& s, uint64_t ms) { view_.draw(s, ms); }
    int selected() const { return sel_; }
    // Hover tube i as if the mouse entered its hotspot (used by --tube for headless tests).
    void hoverTube(int i) { select(i); }

private:
    void select(int index);          // FUN_00488c10
    void finished(uint32_t paneId);  // FUN_00488dd0
    void showInfo();                 // FUN_004890a0
    void clearInfo();                // FUN_00489110
    void sfx(int id) { if (sound_) sound_->play(id); }

    Assets* assets_ = nullptr;
    ViewScreen view_;
    int sel_ = -1;        // +0x1dc
    int state_ = 0;       // +0x1e4
    uint32_t tube_ = 0;   // +0x1d8 (tube sprite)
    uint32_t centre_ = 0; // +0x1d4 (centre sprite)
    uint32_t lastHotspot_ = 0;
    Sound* sound_ = nullptr;
    int ambience_ = 0;
};

}  // namespace pax
