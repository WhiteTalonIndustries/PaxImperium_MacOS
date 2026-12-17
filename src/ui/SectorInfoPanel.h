// Class 19650: the Sector Display's left-hand information panel (pane 13104; ctor FUN_0049cd40, draw
// FUN_0049cfb0, click FUN_0049d090). It shows the selected object (FUN_0049cf90 gives it the player
// empire and the selection):
//   star    FUN_0049d860  one 66-pixel row per planet: picture, owner's flag, name, population,
//                         habitability icon, mineral richness; clicking a row selects that planet
//   planet  FUN_0049d2a0  surface picture with the colony's orbital structures, then
//           FUN_0049e390  name, habitability, and the Wealth / Population / Income / Espionage /
//                         Research / Construction / Strength rows (STR# 14000)
//   fleet   FUN_0049de80  name and Speed / OP Level / Strength / Jump Range / Ships rows
// and Main.img 13012 at its bottom-left corner. Every 100 ms it redraws and advances a frame counter:
// 0..31 for a planet (the structures' animations), 0..19 for a star (the planets in the list).
#pragma once
#include <cstdint>

#include "core/Assets.h"
#include "game/Game.h"
#include "gfx/Screen.h"

namespace pax {

class SectorInfoPanel {
public:
    void init(Assets& assets, Game& game);
    void draw(Screen& s, int x, int y, int w, int h, uint64_t ms);
    void click(int lx, int ly);  // pane-local
    void reset() { frame_ = 0; }  // FUN_0049cf90

private:
    void drawStar(Screen& s, int L, int T, int R, int B);
    void drawPlanet(Screen& s, int L, int T, int R, int B);
    void drawPlanetInfo(Screen& s, int L, int T, int R, int B);
    void drawFleet(Screen& s, int L, int T, int R, int B);
    void healthBar(Screen& s, int x, int y, double fraction);  // FUN_0049d110
    void text(Screen& s, int fontId, const std::string& t, int x, int y, uint8_t color, int align);
    void listText(Screen& s, int fontId, uint32_t list, uint32_t index, int x, int y, uint8_t color, int align);
    void blit(Screen& s, const char* archive, uint32_t id, int x, int y, int anchor);
    uint8_t ownerColor(int owner) const;  // attitude colours 0x12 / 0x10 / 0x16, 0xff unmet

    Assets* assets_ = nullptr;
    Game* game_ = nullptr;
    int frame_ = 0;               // +0x58
    uint64_t last_ = 0;           // +0x5c
    static constexpr uint64_t kPeriodMs = 100;  // +0x64
    int clipX_ = 0, clipY_ = 0, clipW_ = 0, clipH_ = 0;
};

}  // namespace pax
