#include "ui/SectorScreen.h"

#include <SDL3/SDL_keycode.h>

#include <cstdio>

namespace pax {

namespace {
constexpr uint32_t kLargeMap = 13100, kSmallMap = 13101, kSwapViews = 13102, kInfo = 13104, kIconName = 13105;
constexpr uint32_t kPlanetIcons = 13200, kFleetIcons = 13220, kBuildIcons = 13230, kStructureIcons = 13240;
constexpr uint32_t kStarIcons = 13600, kGroup13700 = 13700, kGovernorPanel = 13800, kFleetList = 13900,
                   kFleetShips = 13901, kShipList = 13920;
constexpr uint32_t kGovernorButton = 13103, kFire = 13801, kPortrait = 13802, kGovernorText = 13811;
constexpr int kModeStructures = 0x3395, kModeBuild = 0x3397, kModeGovernor = 0x35e8;  // also 0x3660 ship list (TBD)
// The structure types behind the 13231–13236 (BUILD) and 13241–13246 icons (FUN_0049b270 / FUN_0049b3a0).
constexpr int kIconStructure[6] = {9, 7, 8, 10, 6, 5};

// FUN_0049c670: STR# 13100 index of an icon's name. The BUILD and structure icons name the structure;
// "upgrade" (19–24 + 6) when the colony already has one, "… (n)" (31–36) when it has several.
int IconName(uint32_t id, const Colony* c) {
    switch (id) {
    case 13201: return 0;   case 13202: return 1;  case 13204: return 2;  case 13203: return 3;
    case 13207: return 4;   case 13206: return 5;  case 13205: return 18;
    case 13221: return 6;   case 13222: return 7;  case 13223: return 8;  case 13224: return 9;
    case 13225: return 11;
    default: break;
    }
    if (id >= 13231 && id <= 13236) {
        const int k = int(id - 13231);
        return c && c->structure(kIconStructure[k]) ? 25 + k : 12 + k;
    }
    if (id >= 13241 && id <= 13246) {
        const int k = int(id - 13241);
        const Structure* st = c ? c->structure(kIconStructure[k]) : nullptr;
        return st && st->count > 1 ? 31 + k : 19 + k;
    }
    return -1;
}

// FUN_00468ca0 and friends: whether the colony may build one more structure of a type. Needs the
// empire's TECH records (count < 5 and < the best researched design's +0x48, plus a second tech for
// Battle Station / Fighter Base); a new game's home colony can build none, as the emulator shows.
bool CanBuild(const Colony&, int /*type*/) { return false; }
}  // namespace

bool SectorScreen::init(Assets& assets, Sound* sound, Game& game) {
    assets_ = &assets;
    game_ = &game;
    if (!view_.load(assets, 13000, 5)) return false;
    view_.setSound(sound);
    large_.init(assets, game, /*bridge=*/false, /*large=*/true);  // FUN_0049ab70 sets 13100's +0xa8
    small_.init(assets, game, /*bridge=*/false, /*large=*/false);
    info_.init(assets, game);
    applyLayout();
    select();
    view_.setCustomDraw(kPortrait, [this](Screen& s, const Pane& p, int x, int y) { drawGovernor(s, x, y, p.rect.w, p.rect.h); });
    view_.setCustomDraw(kInfo, [this](Screen& s, const Pane& p, int x, int y) { info_.draw(s, x, y, p.rect.w, p.rect.h, now_); });
    view_.setCustomDraw(kLargeMap, [this](Screen& s, const Pane& p, int x, int y) { large_.draw(s, x, y, p.rect.w, p.rect.h, now_); });
    view_.setCustomDraw(kSmallMap, [this](Screen& s, const Pane& p, int x, int y) { small_.draw(s, x, y, p.rect.w, p.rect.h, now_); });
    return true;
}

void SectorScreen::applyLayout() {
    // Empire +0x52c: 1 (the starting value) puts the system in the large pane, 0 the galaxy.
    const bool systemLarge = game_->playerEmpire().sectorLayout != 0;
    large_.setMode(systemLarge ? GalaxyMap::System : GalaxyMap::Galaxy);
    small_.setMode(systemLarge ? GalaxyMap::Galaxy : GalaxyMap::System);
}

void SectorScreen::select() {
    // FUN_0049bde0: both maps back to select mode, the info panel (FUN_0049cf90) and the fleet's ship
    // list (13901) given the selection, then the panels for its kind.
    cursorMode_ = 0;
    shown_ = game_->selected;
    info_.reset();
    switch (shown_.kind) {
    case Selection::Kind::Planet: showPanels(1); break;
    case Selection::Kind::Fleet: showPanels(2); break;
    case Selection::Kind::Star: showPanels(0); break;
    default: break;  // gates keep the panels they had
    }
}

void SectorScreen::showPanels(int mode) {
    panelMode_ = mode;
    Game& g = *game_;
    const Colony* c = shown_.kind == Selection::Kind::Planet ? g.colonyAt(g.selectedStar, shown_.index) : nullptr;
    auto show = [&](uint32_t id, bool v) { view_.setVisible(id, v); };
    for (uint32_t id : {kShipList, kFleetList, kFleetShips, kPlanetIcons, kFleetIcons, kBuildIcons, kStructureIcons,
                        kStarIcons, kGroup13700, kGovernorPanel})
        show(id, false);
    show(kIconName, true);
    show(kInfo, mode != kModeGovernor);
    switch (mode) {
    case kModeGovernor:
        show(kStarIcons, true);
        show(kGovernorPanel, true);
        fillGovernor();
        break;
    case 0:
        show(kStarIcons, true);
        break;
    case 1: {
        show(kPlanetIcons, true);
        show(13201, true);
        if (!c) {
            // 13202 colonise: the player has a fleet with ships at this star (FUN_00479de0).
            bool fleet = false;
            for (const Fleet& f : g.playerEmpire().fleets)
                if (f.star == g.selectedStar && !f.ships.empty()) fleet = true;
            show(13202, fleet);
        } else {
            show(13202, false);
        }
        // TBD: vfunc 0x30 of the planet (false for every planet seen so far) also hides these.
        const bool mine = c && c->empire == g.player;
        bool damaged = false;  // FUN_00467a10: a structure below 100 % of its hit points
        if (c)
            for (const Structure& st : c->structures)
                if (st.hpMax > 0 && st.hp / st.hpMax * 100.0 < 100.0) damaged = true;
        const bool busy = false;  // FUN_00467a50: the Shipyard's build job (+0xa0) — not ported
        bool canBuild = false;
        if (c)
            for (int t : kIconStructure) canBuild |= CanBuild(*c, t);
        show(13204, mine);
        show(13203, mine && !busy && c->structure(5) && !damaged);
        show(13207, mine && !busy && canBuild);
        show(13206, mine && (busy || damaged));
        show(13205, mine && !c->structures.empty());
        break;
    }
    case 2: {
        show(kFleetShips, true);
        show(kFleetIcons, true);
        const bool mine = shown_.empire == g.player;
        for (uint32_t id = 13221; id <= 13224; ++id) show(id, mine);
        const Fleet* f = mine ? &g.empires[size_t(shown_.empire)].fleets[size_t(shown_.index)] : nullptr;
        show(13225, f && !f->ships.empty());
        break;
    }
    case kModeStructures:
        show(kStructureIcons, true);
        for (int k = 0; k < 6; ++k) show(13241 + uint32_t(k), c && c->structure(kIconStructure[k]));
        break;
    case kModeBuild:
        show(kBuildIcons, true);
        for (int k = 0; k < 6; ++k) show(13231 + uint32_t(k), c && CanBuild(*c, kIconStructure[k]));
        break;
    default:
        break;
    }
    named_ = 0;
    view_.clearLabelText(kIconName);
}

void SectorScreen::showName(uint32_t pane) {
    if (pane == named_) return;
    named_ = pane;
    const Game& g = *game_;
    const Colony* c = shown_.kind == Selection::Kind::Planet ? g.colonyAt(g.selectedStar, shown_.index) : nullptr;
    const int k = IconName(pane, c);
    if (k < 0) view_.clearLabelText(kIconName);
    else view_.setLabelText(kIconName, assets_->strings().get(13100, uint32_t(k)));
}

// FUN_0049c0f0: the player's governor of the selected star (pane 13802 is given officer type 5 and
// the star), its four ratings as percentages, and "Governor of <star> sector".
void SectorScreen::fillGovernor() {
    const Game& g = *game_;
    const Officer* gov = g.selectedStar >= 0 ? g.playerEmpire().governor(g.selectedStar) : nullptr;
    const Strings& str = assets_->strings();
    // Domestic, Research, Espionage, Fleet rows show ratings 2, 0, 1, 3.
    const int field[4] = {2, 0, 1, 3};
    for (int row = 0; row < 4; ++row) {
        const uint32_t id = 13803 + uint32_t(row);
        if (!gov) { view_.setLabelText(id, ""); continue; }
        view_.setLabelText(id, std::to_string(int(gov->value(field[row]) * 100.0)) + str.get(109, 2));
    }
    const std::string star = g.selectedStar >= 0 ? g.universe.stars[size_t(g.selectedStar)].name : "";
    view_.setLabelText(kGovernorText, str.get(83, 5) + star + str.get(83, 6));
}

// FUN_00469860: the officer's portrait, Advisors.img image + (variant + 1)·50 centred, where the variant
// is the third argument of FUN_00469840 (0 here; each officer has the two pictures +50 and +100). The
// pane's 50 ms counter (FUN_004697a0, 0..39) only makes it redraw. A specialist (not shown here) also
// gets its rating at the top right.
void SectorScreen::drawGovernor(Screen& s, int x, int y, int w, int h) {
    const Game& g = *game_;
    const Officer* gov = g.selectedStar >= 0 ? g.playerEmpire().governor(g.selectedStar) : nullptr;
    if (!gov) return;
    if (const IndexedImage* img = assets_->image("Advisors", uint32_t(gov->image + 50)))
        s.blitClipped(*img, x + (w - img->width) / 2, y + (h - img->height) / 2, x, y, w, h);
}

int SectorScreen::command(uint32_t id) {
    switch (id) {
    case kGovernorButton: {
        // Toggles: with 13800 up it restores the selection's panels (FUN_0049bde0), otherwise it shows
        // the governor panel unless the empire's +0x4f0 forbids it (always 0 so far).
        const Pane* panel = FindPane(view_.view().panes, kGovernorPanel);
        if (panel && panel->visible) select();
        else showPanels(kModeGovernor);
        return 0;
    }
    case 13201: return 14;  // EXAMINE PLANET: the planet's surface (FUN_0045e720(14))
    case 13221:             // EXAMINE FLEET: the fleet display, maps back to select mode
        cursorMode_ = 0;
        return 17;
    case 13205: showPanels(kModeStructures); return 0;  // SCRAP/DOWNGRADE ORBITAL
    case 13207: showPanels(kModeBuild); return 0;       // BUILD (structures)
    // The fleet's map orders: the cursor changes (FUN_00454e60: 0x6e, 0x82 / 0x136, 0xe6 / 0x122) and the
    // next map click gives the order. TBD: the cursors and the orders themselves.
    case 13222: cursorMode_ = 1; return 0;  // MOVE FLEET
    case 13223: cursorMode_ = 2; return 0;  // ATTACK WITH FLEET
    case 13225: cursorMode_ = 3; return 0;  // COLONIZE PLANET
    default: break;
    }
    if (id == kFire) {  // FUN_0049ac60 0x35e9: dismisses the governor (a game command) — not ported yet
        std::fprintf(stderr, "sector command %u (FIRE) is not ported yet\n", id);
        return 0;
    }
    // Not ported yet: 13202 colonise (FUN_0049b440, an order to a fleet at the star), 13203 BUILD A SHIP
    // (0x3660: the list 13920, FUN_0049be90), 13204 ABANDON PLANET / 13241–13246 scrap (dialog 26 via
    // FUN_0049b1f0 / FUN_0049b3a0), 13206 repair (FUN_0049b140), 13224 INTERDICT WITH FLEET (an order),
    // 13231–13236 building a structure (FUN_0049b270).
    if ((id >= 13202 && id <= 13207) || id == 13224 || (id >= 13231 && id <= 13246))
        std::fprintf(stderr, "sector command %u is not ported yet\n", id);
    return 0;
}

GalaxyMap* SectorScreen::mapAt(int gx, int gy, int& lx, int& ly, int& w, int& h) {
    for (const uint32_t id : {kLargeMap, kSmallMap}) {
        const Pane* p = FindPane(view_.view().panes, id);
        if (!p || !p->rect.contains(gx, gy)) continue;
        lx = gx - p->rect.x;
        ly = gy - p->rect.y;
        w = p->rect.w;
        h = p->rect.h;
        return id == kLargeMap ? &large_ : &small_;
    }
    return nullptr;
}

void SectorScreen::mouseMove(int gx, int gy) {
    int lx, ly, w, h;
    GalaxyMap* m = mapAt(gx, gy, lx, ly, w, h);
    for (GalaxyMap* other : {&large_, &small_})
        if (other != m) other->leave();
    if (m) m->hover(lx, ly, w, h, now_);
    view_.setHover(view_.buttonAt(gx, gy));
    showName(view_.hover());  // messages 3001 / 3002 from the icons (FUN_0049c670)
}

void SectorScreen::mouseDown(int gx, int gy, int clicks) {
    int lx, ly, w, h;
    if (GalaxyMap* m = mapAt(gx, gy, lx, ly, w, h)) {
        // A double-click on a star asks for screen 12 (FUN_004555d0 state 5): here that only selects it.
        if (clicks >= 2) m->doubleClick(lx, ly, w, h);
        else m->click(lx, ly, w, h);
        return;
    }
    if (const Pane* p = FindPane(view_.view().panes, kInfo); p && p->rect.contains(gx, gy)) {
        info_.click(gx - p->rect.x, gy - p->rect.y);
        return;
    }
    view_.mouseDown(gx, gy);
}

int SectorScreen::mouseUp(int gx, int gy) {
    const uint32_t id = view_.mouseUp(gx, gy);
    if (id == kSwapViews) {  // FUN_0049b540
        int& layout = game_->empires[size_t(game_->player)].sectorLayout;
        layout = layout ? 0 : 1;
        applyLayout();
        return 0;
    }
    return id ? command(id) : 0;
}

int SectorScreen::key(int k) {
    switch (k) {  // app commands 300–308 (FUN_0045dc70)
    case SDLK_F1: return 11;
    case SDLK_F3: return 13;
    case SDLK_F4: return 17;
    case SDLK_F5: return 16;
    case SDLK_F6: return 18;
    case SDLK_F7: return 14;
    case SDLK_F8: return 15;
    case SDLK_ESCAPE: return 19;
    default: return 0;
    }
}

void SectorScreen::update(uint64_t ms) {
    now_ = ms;
    // Message 0x3ec (the selection changed) → FUN_0049bde0.
    const Selection& s = game_->selected;
    if (s.kind != shown_.kind || s.index != shown_.index || s.empire != shown_.empire) select();
    view_.update(ms);
}

void SectorScreen::draw(Screen& s, uint64_t ms) {
    now_ = ms;
    view_.draw(s, ms);
}

}  // namespace pax
