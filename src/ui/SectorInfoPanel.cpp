#include "ui/SectorInfoPanel.h"

#include <algorithm>
#include <cstdio>

namespace pax {

namespace {
constexpr int kRow = 66;  // 0x42: one planet per row in the star panel
constexpr int kGasGiant = 5;
constexpr int kFontPft9 = 0, kFontPft10 = 1, kFontPft11 = 2, kFontPft10Bold = 0x81;
enum Align { Left = 0, Centre = 1, Right = 2 };
}  // namespace

void SectorInfoPanel::init(Assets& assets, Game& game) {
    assets_ = &assets;
    game_ = &game;
    frame_ = 0;  // FUN_0049cf90
    last_ = 0;
}

void SectorInfoPanel::text(Screen& s, int fontId, const std::string& t, int x, int y, uint8_t color, int align) {
    bool bold = false;
    const Font& f = assets_->fonts().byId(fontId, &bold);
    if (align == Centre) x -= f.measure(t, bold) / 2;
    else if (align == Right) x -= f.measure(t, bold);
    f.draw(s, t, x, y, color, bold);
}

void SectorInfoPanel::listText(Screen& s, int fontId, uint32_t list, uint32_t index, int x, int y, uint8_t color, int align) {
    text(s, fontId, assets_->strings().get(list, index), x, y, color, align);  // FUN_0042f220
}

void SectorInfoPanel::blit(Screen& s, const char* archive, uint32_t id, int x, int y, int anchor) {
    const auto* img = assets_->image(archive, id);
    if (!img) return;
    if (anchor == 5) { x -= img->width / 2; y -= img->height / 2; }  // FUN_0042f3f0
    else if (anchor == 11) y -= img->height;
    s.blitClipped(*img, x, y, clipX_, clipY_, clipW_, clipH_);
}

uint8_t SectorInfoPanel::ownerColor(int owner) const {
    const Game& g = *game_;
    const int r = owner == g.player ? 6 : g.relationOf(g.player, owner);
    if (r == 200) return 0xff;
    if (r < 1) return 0x12;
    if (r < 4) return 0x10;
    return 0x16;
}

void SectorInfoPanel::healthBar(Screen& s, int x, int y, double fraction) {
    // Combat.img 20002 (empty) in a 30×3 box, then 20003 (full) cut to the fraction.
    const auto* empty = assets_->image("Combat", 20002);
    const auto* full = assets_->image("Combat", 20003);
    if (empty) s.blitClipped(*empty, x, y, x, y, 30, 3);
    if (full) s.blitClipped(*full, x, y, x, y, int(fraction * 30.0), 3);
}

void SectorInfoPanel::draw(Screen& s, int x, int y, int w, int h, uint64_t ms) {
    if (!game_) return;
    Game& g = *game_;
    clipX_ = x; clipY_ = y; clipW_ = w; clipH_ = h;
    const Selection& sel = g.selected;
    if (ms - last_ >= kPeriodMs) {  // FUN_0049cef0
        last_ = ms;
        if (sel.kind == Selection::Kind::Planet) frame_ = frame_ + 1 > 31 ? 0 : frame_ + 1;
        else if (sel.kind == Selection::Kind::Star) frame_ = frame_ + 1 > 19 ? 0 : frame_ + 1;
    }
    if (g.selectedStar < 0 || sel.kind == Selection::Kind::None) return;
    const int L = x, T = y, R = x + w, B = y + h;
    switch (sel.kind) {
    case Selection::Kind::Planet: drawPlanet(s, L, T, R, B); drawPlanetInfo(s, L, T, R, B); break;
    case Selection::Kind::Fleet: drawFleet(s, L, T, R, B); break;
    case Selection::Kind::Star: drawStar(s, L, T, R, B); break;
    default: break;
    }
    blit(s, "Main", 13012, L, B, 11);
}

// FUN_0049d860.
void SectorInfoPanel::drawStar(Screen& s, int L, int T, int R, int B) {
    (void)B;
    const Game& g = *game_;
    const Star& st = g.universe.stars[size_t(g.selectedStar)];
    const StarKnowledge k = g.knowledge[size_t(st.index)][size_t(g.player)];
    if (k == StarKnowledge::Unknown) {
        listText(s, kFontPft10, 83, 7, (R - L) / 2 + L, T + 30, 0xff, Centre);  // "Unexplored"
        return;
    }
    const SpeciesDesign& me = g.playerEmpire().species;
    int row = 0;
    for (int i = 0; i < int(st.planets.size()); ++i, row += kRow) {
        const Planet& p = st.planets[size_t(i)];
        blit(s, "Planets", p.image + 20 + uint32_t(frame_), L + 22, T + 24 + row, 5);
        const Colony* c = g.colonyAt(st.index, i);
        uint8_t color = 0xff;
        if (c && k == StarKnowledge::Observed) {
            color = ownerColor(c->empire);
            blit(s, "Empire", 1000 + uint32_t(g.empires[size_t(c->empire)].flag), L + 46, T + 18 + row, 5);
        }
        text(s, kFontPft9, p.name, L + 36, T + 38 + row, color, Left);
        std::string value;
        if (c && c->empire == g.player && k == StarKnowledge::Observed)
            value = std::to_string(int(c->population())) + assets_->strings().get(108, 4) + std::to_string(c->maxPopulation);
        else
            value = assets_->strings().get(109, 3) + std::to_string(MaxPopulation(me, p, c));  // "--/" + capacity
        if (p.atmosphere != kGasGiant) text(s, kFontPft9, value, L + 128, T + 38 + row, color, Right);
        const uint32_t icon = p.atmosphere == kGasGiant ? 17017 : 17001 + uint32_t(Habitability(me, p));
        blit(s, "Main", icon, L + 138, T + 34 + row, 5);
        if (p.atmosphere != kGasGiant)
            listText(s, kFontPft9, 14001, uint32_t(std::max(0, int(p.value208 - 1.0))), L + 146, T + 18 + row, color, Right);
    }
}

// FUN_0049d2a0: the surface and the colony's structures.
void SectorInfoPanel::drawPlanet(Screen& s, int L, int T, int R, int B) {
    (void)R;
    const Game& g = *game_;
    const Planet& p = g.universe.stars[size_t(g.selectedStar)].planets[size_t(g.selected.index)];
    blit(s, "Universe", 22120 + uint32_t(p.atmosphere), L, B, 11);
    const Colony* c = g.colonyAt(g.selectedStar, g.selected.index);
    if (!c || g.knowledge[size_t(g.selectedStar)][size_t(g.player)] != StarKnowledge::Observed) return;
    // TBD: the city lights, Universe.img 22010 (22000 on atmosphere 4) + (n − 1) / 5 for the n
    // improvements built (FUN_00467c80) — improvements are not ported yet.
    const uint8_t color = ownerColor(c->empire);
    const uint32_t f = uint32_t(frame_);
    auto structure = [&](int type, int imgBase, int ix, int iy, int tx, int ty, int bx, int by) {
        const Structure* st = c->structure(type);
        if (!st) return;
        const uint32_t id = imgBase < 0 ? f + uint32_t((st->count - imgBase) * 100) : f + uint32_t(imgBase);
        blit(s, "Universe", id, L + ix, T + iy, 11);
        text(s, kFontPft10, std::to_string(st->count), L + tx, T + ty, color, Left);
        healthBar(s, L + bx, T + by, st->hpMax > 0 ? st->hp / st->hpMax : 0.0);
    };
    // Negative bases: (count + n)·100.
    structure(9, -119, 9, 270, 9, 234, 14, 270);      // Battle Station
    structure(7, -169, 21, 313, 19, 293, 24, 313);    // Fighter Base
    structure(8, -129, 57, 302, 55, 272, 65, 297);    // Missile Base
    if (const Structure* mf = c->structure(10)) {    // Minefield: ten mines down a diagonal
        for (int i = 0; i < 10; ++i)
            blit(s, "Universe", f + uint32_t((mf->count + 149) * 100), L + 9 + 15 * i, T + 175 + 12 * i, 5);
        text(s, kFontPft10, std::to_string(mf->count), L + 65, T + 210, color, Left);
        healthBar(s, L + 75, T + 210, mf->hpMax > 0 ? mf->hp / mf->hpMax : 0.0);
    }
    structure(5, 16000, 108, 377, 108, 357, 113, 377);  // Shipyard
    structure(6, 14000, 105, 330, 100, 310, 105, 335);  // Fleet Academy
}

// FUN_0049e390: name and figures.
void SectorInfoPanel::drawPlanetInfo(Screen& s, int L, int T, int R, int B) {
    (void)R; (void)B;
    const Game& g = *game_;
    const Planet& p = g.universe.stars[size_t(g.selectedStar)].planets[size_t(g.selected.index)];
    const Colony* c = g.colonyAt(g.selectedStar, g.selected.index);
    const bool observed = g.knowledge[size_t(g.selectedStar)][size_t(g.player)] == StarKnowledge::Observed;
    const uint8_t color = c && observed ? ownerColor(c->empire) : 0xff;
    const SpeciesDesign& me = g.playerEmpire().species;
    const Strings& str = assets_->strings();

    text(s, kFontPft11, p.name, L + 22, T + 15, color, Left);
    if (p.atmosphere != kGasGiant) blit(s, "Main", 17001 + uint32_t(Habitability(me, p)), L + 12, T + 10, 5);
    listText(s, kFontPft10, 14000, 1, L + 6, T + 35, color, Left);    // Wealth
    listText(s, kFontPft10, 14000, 2, L + 6, T + 51, color, Left);    // Population
    listText(s, kFontPft10, 14000, 4, L + 6, T + 79, color, Left);    // Income
    listText(s, kFontPft10, 14000, 5, L + 6, T + 113, color, Left);   // Research
    listText(s, kFontPft10, 14000, 6, L + 6, T + 96, color, Left);    // Espionage
    listText(s, kFontPft10, 14000, 7, L + 6, T + 130, color, Left);   // Construction
    listText(s, kFontPft10, 14000, 14, L + 6, T + 147, color, Left);  // Strength
    listText(s, kFontPft10, 14001, uint32_t(std::max(0, int(p.value208 - 1.0))), L + 148, T + 35, color, Right);

    const bool mine = c && c->empire == g.player;
    std::string pop, growth;
    if (!mine) {
        pop = str.get(109, 3) + std::to_string(MaxPopulation(me, p, c));  // "--/" + capacity
    } else {
        pop = std::to_string(int(c->population())) + str.get(108, 4) + std::to_string(c->maxPopulation);
        char buf[32];
        std::snprintf(buf, sizeof buf, "%.1f", c->growth * 10.0);
        growth = std::string("+") + buf;
        // Population bar: a 0x16 frame, filled in 0x12 by population / capacity.
        const int x0 = L + 6, y0 = T + 57, x1 = L + 114, y1 = T + 62;
        s.line(x0, y0, x1 - 1, y0, 0x16);
        s.line(x0, y1 - 1, x1 - 1, y1 - 1, 0x16);
        s.line(x0, y0, x0, y1 - 1, 0x16);
        s.line(x1 - 1, y0, x1 - 1, y1 - 1, 0x16);
        const int inner = x1 - x0 - 2;
        const int fill = c->maxPopulation > 0 ? int(double(inner) * (c->population() / double(c->maxPopulation))) : 0;
        for (int yy = y0 + 1; yy < y1 - 1; ++yy)
            if (fill > 0) s.line(x0 + 1, yy, x0 + fill, yy, 0x12);
    }
    text(s, kFontPft10Bold, growth, L + 148, T + 51, color, Right);
    text(s, kFontPft10Bold, pop, L + 148, T + 64, color, Right);

    const std::string none = str.get(109, 4);  // "--"
    auto figure = [&](int y, const std::string& v) { text(s, kFontPft10, mine ? v : none, L + 148, T + y, color, Right); };
    // TBD: income subtracts the colony's expenses (FUN_004680e0); they are 0 until the economy runs.
    figure(79, str.get(104, 0) + std::to_string(c ? int(c->output[0] * 10.0) : 0));
    figure(113, std::to_string(c ? int(c->output[1] * 10.0) : 0));
    figure(96, std::to_string(c ? int(c->output[2] * 10.0) : 0));
    figure(130, std::to_string(c ? int(c->output[3] * 10.0) : 0));
    // TBD: Strength (FUN_00468bc0) sums each structure's hit points and weapon components
    // (FUN_0046cf10); component designs are not ported, so it shows "--" for now.
    text(s, kFontPft10, none, L + 148, T + 147, color, Right);
    // TBD: the line at +164 (what the Shipyard is building or the next improvement, FUN_004688d0).
}

// FUN_0049de80 (partly: the figures need ship designs).
void SectorInfoPanel::drawFleet(Screen& s, int L, int T, int R, int B) {
    (void)R; (void)B;
    const Game& g = *game_;
    const Empire& e = g.empires[size_t(g.selected.empire)];
    const Fleet& f = e.fleets[size_t(g.selected.index)];
    const uint8_t color = ownerColor(e.index);
    // TBD: the fleet's name (FUN_0046f260 at creation).
    const int ships = int(f.ships.size());  // FUN_00436200
    if (ships > 0) {
        blit(s, "Main", 13010, L + 115, T + 12, 5);
        text(s, kFontPft10, std::to_string(ships) + "X", L + 140, T + 15, color, Right);
    }
    listText(s, kFontPft10, 20000, 6, L + 6, T + 32, color, Left);   // Speed
    listText(s, kFontPft10, 20000, 7, L + 6, T + 47, color, Left);   // OP Level
    listText(s, kFontPft10, 20000, 8, L + 6, T + 62, color, Left);   // Strength
    listText(s, kFontPft10, 21000, 9, L + 6, T + 77, color, Left);   // Jump Range
    listText(s, kFontPft10, 21000, 12, L + 6, T + 92, color, Left);  // Ships
    // TBD: the figures (speed +0xb0, OP level FUN_00436090 %, strength +0xb8, jump range +0xc0 /
    // FUN_00436160, ships FUN_004361e0) come from the ship designs.
}

void SectorInfoPanel::click(int lx, int ly) {
    (void)lx;
    // FUN_0049d090: in the star panel, a row selects its planet unless it is a gas giant.
    Game& g = *game_;
    if (g.selected.kind != Selection::Kind::Star || g.selectedStar < 0 || ly < 0) return;
    const Star& st = g.universe.stars[size_t(g.selectedStar)];
    const int i = ly / kRow;
    if (i >= int(st.planets.size())) return;
    if (st.planets[size_t(i)].atmosphere == kGasGiant) return;
    g.selected = {Selection::Kind::Planet, i};
}

}  // namespace pax
