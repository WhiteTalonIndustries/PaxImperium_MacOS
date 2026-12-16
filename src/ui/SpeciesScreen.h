// New-game "Species Selection Window" — screen 8 (FUN_004882e0, view 11000, palette 3).
//
// Stock mode: hovering a specimen tube selects that species. The original drives this with a state
// machine (FUN_00488c10 on selection, FUN_00488dd0 on animation end), ported here:
//   0 idle → 1 tube plays (drops) → 2 species steps out to the centre → 3 shown (name/description)
//   choosing another: 3 → 4 centre plays back → 5 tube plays back → 1 with the new tube.
// Custom mode (FUN_00488850 / FUN_00488a50): the player's designs from Data/SpecData; the centre shows
// the generic hologram 11038:  6 hologram plays → 7 shown;  leaving: 8 hologram plays back → stock.
#pragma once
#include <string>
#include <vector>

#include "core/Assets.h"
#include "game/SpeciesDesign.h"
#include "gfx/Screen.h"
#include "ui/ViewScreen.h"

namespace pax {

class SpeciesScreen {
public:
    enum class Action { None, Back, Accept, Design };

    // specDataPath: where custom species are kept (the original's Data/SpecData).
    bool init(Assets& assets, Sound* sound, const std::string& specDataPath);
    void leave();  // stop the lab ambience
    ViewScreen& view() { return view_; }

    void mouseMove(int gx, int gy);
    void mouseDown(int gx, int gy) { view_.mouseDown(gx, gy); }
    Action mouseUp(int gx, int gy);
    void update(uint64_t ms);
    void draw(Screen& s, uint64_t ms) { view_.draw(s, ms); }

    // The species to play / to design from. customIndex() is -1 for a stock species.
    SpeciesDesign chosen() const;
    int customIndex() const { return custom_ ? cur_ : -1; }
    int selected() const { return sel_; }
    // Hover tube i as if the mouse entered its hotspot (used by --tube for headless tests).
    void hoverTube(int i) { select(i); }
    void setCustomMode(bool on) { customMode(on); }

private:
    void select(int index);          // FUN_00488c10
    void finished(uint32_t paneId);  // FUN_00488dd0
    void customMode(bool on);        // FUN_00488850
    void showCustomDisplay(bool on); // FUN_00488a50
    void showInfo();                 // FUN_004890a0 (stock) / FUN_00489250 (custom)
    void clearInfo();                // FUN_00489110
    void cycle(bool next);           // FUN_004891c0
    void deleteCurrent();            // FUN_00489580
    void updateButtons();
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

    std::string specPath_;
    std::vector<SpeciesDesign> customs_;  // +0x44 array, count +0x1e0
    int cur_ = 0;                         // +0x1de
    bool custom_ = false;                 // +0x1e8
};

}  // namespace pax
