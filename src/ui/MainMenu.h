// Front-end main menu — screen 1 of the game's screen switcher (FUN_0045e720 → FUN_00441160).
#pragma once
#include "core/Assets.h"
#include "gfx/Screen.h"
#include "ui/ViewScreen.h"

namespace pax {

class MainMenu {
public:
    enum class Action { None, NewGame, LoadGame, Multiplayer, ReplayIntro, Credits, Exit };

    // variant: 0 or 1; the original picks one at random each time (FUN_00472eb0(2)).
    bool init(Assets& assets, int variant);
    ViewScreen& view() { return view_; }

    void mouseMove(int gx, int gy) { view_.setHover(view_.buttonAt(gx, gy)); }
    void mouseDown(int gx, int gy) { view_.mouseDown(gx, gy); }
    Action mouseUp(int gx, int gy);
    Action key(int keycode);  // keyboard navigation (modern addition)
    void draw(Screen& screen, uint64_t ms) { view_.draw(screen, ms); }

private:
    void showPage(int page);
    Action activate(uint32_t paneId);

    ViewScreen view_;
    int page_ = 0;
};

}  // namespace pax
