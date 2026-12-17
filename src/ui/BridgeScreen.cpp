#include "ui/BridgeScreen.h"

#include <SDL3/SDL_keycode.h>

#include <cstdio>

namespace pax {

namespace {
constexpr uint32_t kFirstStation = 22001, kLastStation = 22007, kMap = 22008, kDate = 22109;
constexpr uint32_t kLeftSpot = 22500, kRightSpot = 22501, kPicture = 22502;
constexpr int kHologramHighlight = 50;      // FUN_0044a250
constexpr uint64_t kCaptionDelayMs = 100;   // +0x44
constexpr int kAmbience = 45100;            // FUN_0044a0a0: FUN_00485940(0xb02c, 1)

// FUN_00449e20: station hotspot → screen.
int StationScreen(uint32_t id) {
    switch (id) {
    case 22001: return 17;  // Fleet Command
    case 22002: return 13;  // Research
    case 22003: return 18;  // Foreign Affairs
    case 22004: return 16;  // Domestic Policy
    case 22005: return 15;  // Ship Design
    case 22006: return 14;  // Planetary Surface
    case 22007: return 19;  // Game Options
    case 22008: return 12;  // Sector Display
    default: return 0;
    }
}
}  // namespace

bool BridgeScreen::init(Assets& assets, Sound* sound, Game& game) {
    assets_ = &assets;
    game_ = &game;
    sound_ = sound;
    if (!view_.load(assets, 22000, 0)) return false;
    view_.setSound(sound);
    map_.init(assets, game, /*bridge=*/true);
    view_.setCustomDraw(kMap, [this](Screen& s, const Pane& p, int x, int y) { map_.draw(s, x, y, p.rect.w, p.rect.h, now_); });
    // FUN_0044a0a0: holograms loop from the start; state reset.
    for (uint32_t id = 22201; id <= 22207; ++id) view_.play(id, 0, true);
    station_ = 0;
    captionShown_ = false;
    leftClicks_ = rightClicks_ = 0;
    pendingScreen_ = 0;
    if (sound_) ambience_ = sound_->play(kAmbience, true);
    view_.setLabelText(kDate, game.dateString());
    return true;
}

void BridgeScreen::leave() {
    if (sound_ && ambience_) sound_->stop(ambience_);
    ambience_ = 0;
}

void BridgeScreen::enterStation(uint32_t id) {
    if (id == station_) return;
    leaveStation();
    station_ = id;
    stationSince_ = now_;
    captionShown_ = false;
    view_.setSpriteImageOffset(id + 200, kHologramHighlight);
}

void BridgeScreen::leaveStation() {
    if (!station_) return;
    view_.setSpriteImageOffset(station_ + 200, 0);    // FUN_0044a280
    view_.setVisible(station_ + 100, false);          // FUN_0044a2b0(0)
    station_ = 0;
    captionShown_ = false;
}

void BridgeScreen::mouseMove(int gx, int gy) {
    const uint32_t h = view_.hotspotAt(gx, gy);
    if (h >= kFirstStation && h <= kLastStation) enterStation(h);
    else leaveStation();
    const Pane* map = FindPane(view_.view().panes, kMap);
    if (map && map->rect.contains(gx, gy)) map_.hover(gx - map->rect.x, gy - map->rect.y, map->rect.w, map->rect.h, now_);
    else map_.leave();
}

void BridgeScreen::mouseDown(int gx, int gy, int clicks) {
    pressed_ = 0;
    const Pane* map = FindPane(view_.view().panes, kMap);
    if (map && map->rect.contains(gx, gy)) {
        const int lx = gx - map->rect.x, ly = gy - map->rect.y;
        if (clicks >= 2) {
            if (map_.doubleClick(lx, ly, map->rect.w, map->rect.h)) pendingScreen_ = 12;  // FUN_004555d0 state 5
        } else {
            map_.click(lx, ly, map->rect.w, map->rect.h);
        }
        return;
    }
    pressed_ = view_.hotspotAt(gx, gy);
}

int BridgeScreen::mouseUp(int gx, int gy) {
    if (pendingScreen_) return std::exchange(pendingScreen_, 0);
    const uint32_t h = view_.hotspotAt(gx, gy);
    if (!h || h != pressed_) return 0;
    pressed_ = 0;
    if (h == kLeftSpot || h == kRightSpot) {
        click(h);
        return 0;
    }
    return StationScreen(h);
}

void BridgeScreen::click(uint32_t id) {
    // FUN_00449e20: each spot counts its own clicks (resetting the other); past 20 it wraps to 12.
    int& n = id == kLeftSpot ? leftClicks_ : rightClicks_;
    (id == kLeftSpot ? rightClicks_ : leftClicks_) = 0;
    if (++n > 20) n = 12;
}

int BridgeScreen::key(int k) {
    switch (k) {  // app commands 300–308 (FUN_0045dc70)
    case SDLK_F2: return 12;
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

void BridgeScreen::update(uint64_t ms) {
    now_ = ms;
    view_.update(ms);
    // FUN_0044a2b0: the caption appears once the pointer has rested on a station for 100 ms.
    if (station_ && !captionShown_ && ms - stationSince_ >= kCaptionDelayMs) {
        view_.setVisible(station_ + 100, true);
        captionShown_ = true;
    }
    // FUN_0044a110: date readout and the picture behind the hidden spots.
    view_.setLabelText(kDate, game_->dateString());
    if (leftClicks_ >= 12 || rightClicks_ >= 12) {
        const uint32_t image = leftClicks_ >= 12 ? uint32_t(9988 + leftClicks_) : uint32_t(10988 + rightClicks_);
        view_.setPicture(kPicture, "Empire", image);
        view_.setVisible(kPicture, true);
    } else {
        view_.setVisible(kPicture, false);
    }
}

void BridgeScreen::draw(Screen& s, uint64_t ms) {
    now_ = ms;
    view_.draw(s, ms);
}

}  // namespace pax
