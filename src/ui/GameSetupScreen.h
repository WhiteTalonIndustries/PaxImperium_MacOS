// "Game Setup" — screen 10 (FUN_00441da0, view 10000, palette 5).
// Listener FUN_00442230:
//   10002/10003/10004 spinners: stars (also regenerates the universe preview), opponents, difficulty
//   10100 START → FUN_004423f0      10101 CANCEL → screen 8 (species)
//   10102 NEW UNIVERSE → regenerate the preview
//   10103/10104 fleet style −/+ (0..15, class 10002 pane 10006)
//   10105/10106 flag −/+ (0..29, class 10003 pane 10007)
//   10005: empire name (edit field)
#pragma once
#include <string>

#include "core/Assets.h"
#include "core/Settings.h"
#include "game/Universe.h"
#include "gfx/Screen.h"
#include "ui/ViewScreen.h"

namespace pax {

class GameSetupScreen {
public:
    enum class Action { None, Start, Back };

    bool init(Assets& assets, Sound* sound, Settings& settings, NewGameSettings& game);
    void leave();  // persist choices
    ViewScreen& view() { return view_; }

    void mouseMove(int gx, int gy);
    void mouseDown(int gx, int gy) { view_.mouseDown(gx, gy); }
    Action mouseUp(int gx, int gy);
    void textInput(const char* utf8);
    void key(int keycode);
    void update(uint64_t ms);
    void draw(Screen& s, uint64_t ms);

private:
    void handle(uint32_t message);
    void drawFleet(Screen& s, const Pane& p, int x, int y);  // class 10002 (FUN_0043b370)
    void drawFlag(Screen& s, const Pane& p, int x, int y);   // class 10003 (FUN_00435370)
    void drawName(Screen& s, const Pane& p, int x, int y);
    void drawUniverse(Screen& s, const Pane& p, int x, int y);  // class 10001 (FUN_00489da0)
    void newUniverse(uint32_t seed);

    Assets* assets_ = nullptr;
    Settings* settings_ = nullptr;
    NewGameSettings* game_ = nullptr;
    ViewScreen view_;
    uint64_t now_ = 0;
    std::vector<Universe::PreviewStar> preview_;
};

}  // namespace pax
