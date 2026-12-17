// The Sector Display — screen 12 (FUN_0049a760, view 13000 "Universe Window", background Main.img
// 13000, palette 5, cursor 0x32, music track 14). Setup FUN_0049a920 / FUN_0049a980 / FUN_0049ab70;
// listener FUN_0049ac60.
//
// Panes:
//   13100  map pane, large style: the selected star's system (class 9000, mode 1)
//   13101  map pane, small style: the galaxy (mode 0)
//   13102  SWAP VIEWS (message 13102, FUN_0049b540: swaps the two panes' modes, stored in the empire's
//          +0x52c). The button is hidden and nothing shows it, so the layout above is what players see.
//   13103  GOVERNOR: shows / hides the governor panel 13800 for the selected star (message 13103)
//   13104  the selected star / planet / fleet (class 19650, ui/SectorInfoPanel)
//   13105  one line under the command icons: the name of the icon under the mouse (STR# 13100)
//   13200 / 13220  command icons (class 8039) for a planet / a fleet; 13230 / 13240 the planet's
//          BUILD and structure sub-groups; 13600 the (empty) star group. Shown by FUN_0049b5c0.
//   13920  BUILD A SHIP: the player's designs (list 13922 with header 13924 and scrollbar 13923), the
//          picked design (13925, class 8038) and "Build how many?" (13926), BUILD SHIP (13927)
//   13800, 13900/13901, 13920  the left-hand panels for the selected star / planet / fleet (TBD)
//
// Keys as on the bridge: F1 bridge, F3–F8 the other stations, Esc Game Options.
#pragma once
#include <cstdint>
#include <vector>

#include "core/Assets.h"
#include "game/Game.h"
#include "gfx/Screen.h"
#include "ui/GalaxyMap.h"
#include "ui/SectorInfoPanel.h"
#include "ui/ViewScreen.h"

namespace pax {

class SectorScreen {
public:
    bool init(Assets& assets, Sound* sound, Game& game);
    void leave() {}
    ViewScreen& view() { return view_; }

    // mouseUp / key return the screen to switch to (FUN_0045e720), or 0 to stay.
    void mouseMove(int gx, int gy);
    void mouseDown(int gx, int gy, int clicks);
    int mouseUp(int gx, int gy);
    int key(int keycode);
    void update(uint64_t ms);
    void draw(Screen& s, uint64_t ms);

private:
    void applyLayout();  // FUN_0049b560 / FUN_0049b590
    void select();                 // FUN_0049bde0: the panels for the current selection
    void showPanels(int mode);     // FUN_0049b5c0
    void showName(uint32_t pane);  // FUN_0049c670
    int command(uint32_t id);      // listener FUN_0049ac60, icon messages
    void fillGovernor();           // FUN_0049c0f0
    void drawGovernor(Screen& s, int x, int y, int w, int h);  // class 19800, FUN_00469860
    void fillShipList();           // FUN_0049be90
    void drawShipRows(Screen& s, int x, int y, int w, int h);   // class 8019, FUN_0042c100 + rows FUN_00461100
    void drawColumns(Screen& s, const Pane& p);                 // class 8034, FUN_0042caf0 / FUN_00494210
    void drawScrollbar(Screen& s, const Pane& p, int x, int y); // class 8033, FUN_00478720
    void drawDesign(Screen& s, int x, int y, int w, int h);     // class 8038 mode 2, FUN_00482de0
    GalaxyMap* mapAt(int gx, int gy, int& lx, int& ly, int& w, int& h);

    Assets* assets_ = nullptr;
    Game* game_ = nullptr;
    ViewScreen view_;
    GalaxyMap large_, small_;  // panes 13100 and 13101
    SectorInfoPanel info_;     // pane 13104
    uint64_t now_ = 0;
    Selection shown_{};      // the selection the panels were last set up for
    int panelMode_ = -1;     // +0x38
    int cursorMode_ = 0;     // the map panes' +0xb0 (FUN_00454d90): 0 select, 1–3 fleet orders
    uint32_t named_ = 0;     // the icon whose name 13105 shows
    std::vector<int> shipRows_;  // design slots listed in 13922
    int designFrame_ = 0;    // 13925 +0x48: 0..31, one per 66 ms (FUN_00482d80)
    uint64_t designLast_ = 0;
};

}  // namespace pax
