// Front-end main menu — screen 1 of the game's screen switcher (FUN_0045e720 → FUN_00441160).
#pragma once
#include <optional>

#include "core/Assets.h"
#include "gfx/Screen.h"
#include "ui/View.h"

namespace pax {

class MainMenu {
public:
    enum class Action { None, SinglePlayerNew, SinglePlayerLoad, Multiplayer, ReplayIntro, Credits, Exit };

    // variant: 0 or 1; the original picks one at random each time (FUN_00472eb0(2)).
    bool init(Assets& assets, int variant);
    int paletteIndex() const { return paletteIndex_; }

    void mouseMove(int gx, int gy);
    Action click(int gx, int gy);
    Action key(int keycode);  // keyboard navigation (modern addition)
    void draw(Screen& screen);

private:
    void showPage(int page);
    Action activate(const ButtonDef& b);

    Assets* assets_ = nullptr;
    ViewDef view_;
    int paletteIndex_ = 1;
    int page_ = 0;            // 0: top menu, 1: single player submenu
    int hover_ = -1;          // index into view_.buttons
};

}  // namespace pax
