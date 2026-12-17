#include "ui/SectorScreen.h"

#include <SDL3/SDL_keycode.h>

namespace pax {

namespace {
constexpr uint32_t kLargeMap = 13100, kSmallMap = 13101, kSwapViews = 13102, kInfo = 13104;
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
    view_.setVisible(kInfo, true);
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
    }
    return 0;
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
    view_.update(ms);
}

void SectorScreen::draw(Screen& s, uint64_t ms) {
    now_ = ms;
    view_.draw(s, ms);
}

}  // namespace pax
