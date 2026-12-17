// The command bridge — screen 11 (FUN_00449c80, view 22000, background Main.img 22000, palette 0,
// cursor 0xbe), the hub of the game. Music track 14 and the looped ambience 45100 (FUN_0044a0a0).
//
// Panes:
//   22001–22007  hidden hotspots over the stations (class 8021); 22201–22207 their looping holograms
//   22101–22108  station captions, shown 100 ms after the pointer settles on a station
//   22008        the galaxy map (class 9000, bridge style)     22009  event message line (class 22002)
//   22109        the date readout ("2100.0", FUN_00440a30)      22500/22501, 22502: see below
//
// Listener FUN_00449e20 (hotspot ids, 3001 = pointer entered, 3002 = left):
//   22001 Fleet Command → screen 17      22002 Research → 13       22003 Foreign Affairs → 18
//   22004 Domestic Policy → 16           22005 Ship Design → 15    22006 Planetary Surface → 14
//   22007 Game Options → 19              22008 map → 12 (Sector Display)
// Entering a station switches its hologram to the highlighted frames (+50, FUN_0044a250).
// 22500 / 22501 are hidden spots left and right of the screen: clicking one twelve times shows
// Empire.img 10000 (left) or 11000 (right) in picture 22502; further clicks cycle through 9 pictures.
#pragma once
#include <cstdint>

#include "core/Assets.h"
#include "game/Game.h"
#include "gfx/Screen.h"
#include "ui/GalaxyMap.h"
#include "ui/ViewScreen.h"

namespace pax {

class BridgeScreen {
public:
    bool init(Assets& assets, Sound* sound, Game& game);
    void leave();
    ViewScreen& view() { return view_; }

    // Returns the screen to switch to (FUN_0045e720), or 0 to stay.
    void mouseMove(int gx, int gy);
    void mouseDown(int gx, int gy, int clicks);
    int mouseUp(int gx, int gy);
    int key(int keycode);  // F1–F8 / Esc (app commands 300–308, FUN_0045dc70)
    void update(uint64_t ms);
    void draw(Screen& s, uint64_t ms);

private:
    void enterStation(uint32_t id);
    void leaveStation();
    void click(uint32_t id);

    Assets* assets_ = nullptr;
    Game* game_ = nullptr;
    Sound* sound_ = nullptr;
    ViewScreen view_;
    GalaxyMap map_;
    uint64_t now_ = 0;
    uint32_t station_ = 0;        // +0x38: station under the pointer
    uint64_t stationSince_ = 0;   // +0x3c
    bool captionShown_ = false;   // +0x54
    int leftClicks_ = 0, rightClicks_ = 0;  // +0x58 / +0x5c
    uint32_t pressed_ = 0;
    int pendingScreen_ = 0;
    int ambience_ = 0;
};

}  // namespace pax
