#include "ui/GameSetupScreen.h"

#include <SDL3/SDL_keycode.h>

#include <algorithm>
#include <random>

namespace pax {

namespace {
constexpr uint32_t kUniverse = 10001, kStars = 10002, kOpponents = 10003, kDifficulty = 10004;
constexpr uint32_t kName = 10005, kFleet = 10006, kFlag = 10007;
constexpr uint32_t kStart = 10100, kCancel = 10101, kNewUniverse = 10102;
constexpr uint32_t kFleetPrev = 10103, kFleetNext = 10104, kFlagPrev = 10105, kFlagNext = 10106;
constexpr int kFleets = 16, kFlags = 30;  // FUN_0043b330/350, FUN_00435330/350
}  // namespace

bool GameSetupScreen::init(Assets& assets, Sound* sound, Settings& settings, NewGameSettings& game) {
    assets_ = &assets;
    settings_ = &settings;
    game_ = &game;
    if (!view_.load(assets, 10000, 5)) return false;  // FUN_00441da0
    view_.setSound(sound);

    // The original keeps these in its preferences under the pane ids (FUN_0040a910, FUN_00442050).
    auto restore = [&](uint32_t id, int& field) {
        if (SpinDef* s = view_.spin(id)) {
            s->value = std::clamp(settings.getInt("setup." + std::to_string(id), s->value), s->min, s->max);
            field = s->value;
        }
    };
    restore(kStars, game.stars);
    restore(kOpponents, game.opponents);
    restore(kDifficulty, game.difficulty);
    game.fleet = std::clamp(settings.getInt("setup.fleet", game.fleet), 0, kFleets - 1);
    game.flag = std::clamp(settings.getInt("setup.flag", game.flag), 0, kFlags - 1);
    if (game.empireName.empty()) game.empireName = settings.get("setup.name");

    // FUN_00489b60: the preview starts from a random seed below 25000 (FUN_00472eb0 is time based).
    if (game.seed == 0) game.seed = std::random_device{}() % 25000 + 1;
    newUniverse(game.seed);
    view_.setCustomDraw(kUniverse, [this](Screen& s, const Pane& p, int x, int y) { drawUniverse(s, p, x, y); });
    view_.setCustomDraw(kFleet, [this](Screen& s, const Pane& p, int x, int y) { drawFleet(s, p, x, y); });
    view_.setCustomDraw(kFlag, [this](Screen& s, const Pane& p, int x, int y) { drawFlag(s, p, x, y); });
    view_.setCustomDraw(kName, [this](Screen& s, const Pane& p, int x, int y) { drawName(s, p, x, y); });
    return true;
}

void GameSetupScreen::leave() {
    settings_->set("setup." + std::to_string(kStars), game_->stars);
    settings_->set("setup." + std::to_string(kOpponents), game_->opponents);
    settings_->set("setup." + std::to_string(kDifficulty), game_->difficulty);
    settings_->set("setup.fleet", game_->fleet);
    settings_->set("setup.flag", game_->flag);
    settings_->set("setup.name", game_->empireName);
    settings_->save();
}

void GameSetupScreen::handle(uint32_t m) {
    switch (m) {
        case kStars: game_->stars = view_.spin(kStars)->value; break;  // FUN_00489e60: shows the first N
        case kOpponents: game_->opponents = view_.spin(kOpponents)->value; break;
        case kDifficulty: game_->difficulty = view_.spin(kDifficulty)->value; break;
        case kFleetPrev: game_->fleet = (game_->fleet + kFleets - 1) % kFleets; break;
        case kFleetNext: game_->fleet = (game_->fleet + 1) % kFleets; break;
        case kFlagPrev: game_->flag = (game_->flag + kFlags - 1) % kFlags; break;
        case kFlagNext: game_->flag = (game_->flag + 1) % kFlags; break;
        case kNewUniverse: newUniverse(GameRng().next(10000)); break;  // FUN_00489e80
    }
}

void GameSetupScreen::mouseMove(int gx, int gy) {
    view_.setHover(view_.buttonAt(gx, gy));
    view_.mouseDrag(gx, gy);
}

GameSetupScreen::Action GameSetupScreen::mouseUp(int gx, int gy) {
    const uint32_t id = view_.mouseUp(gx, gy);
    if (id == kCancel) return Action::Back;
    if (id == kStart) return Action::Start;
    if (id) handle(id);
    return Action::None;
}

void GameSetupScreen::textInput(const char* utf8) {
    // Edit field 10005 (class 8017): the record's first field is the maximum length (15).
    const Pane* p = FindPane(view_.view().panes, kName);
    const size_t maxLen = p && p->label ? p->label->a : 15;
    for (const char* c = utf8; *c; ++c)
        if (static_cast<unsigned char>(*c) >= 32 && static_cast<unsigned char>(*c) < 127 && game_->empireName.size() < maxLen)
            game_->empireName += *c;
}

void GameSetupScreen::key(int keycode) {
    if (keycode == SDLK_BACKSPACE && !game_->empireName.empty()) game_->empireName.pop_back();
}

void GameSetupScreen::update(uint64_t ms) {
    now_ = ms;
    view_.update(ms);
    for (uint32_t m : view_.takeMessages()) handle(m);
}

void GameSetupScreen::draw(Screen& s, uint64_t ms) { view_.draw(s, ms); }

void GameSetupScreen::newUniverse(uint32_t seed) {
    game_->seed = seed;
    preview_ = Universe::Preview(seed, GameRng());  // FUN_00489eb0
}

// FUN_00489da0: Universe.img 1 as backdrop, then star dot 2000+type for the first N stars, centred at
// their 450×450 coordinates scaled into the pane.
void GameSetupScreen::drawUniverse(Screen& s, const Pane& p, int x, int y) {
    if (auto* bg = assets_->image("Universe", 1)) s.blitClipped(*bg, x, y, x, y, p.rect.w, p.rect.h);
    const int n = std::min<int>(game_->stars, int(preview_.size()));
    for (int i = 0; i < n; ++i) {
        const auto& st = preview_[size_t(i)];
        if (auto* img = assets_->image("Universe", uint32_t(2000 + st.type))) {
            const int cx = p.rect.w * st.pos.x / 450 + x, cy = p.rect.h * st.pos.y / 450 + y;
            s.blitClipped(*img, cx - img->width / 2, cy - img->height / 2, x, y, p.rect.w, p.rect.h);
        }
    }
}

// FUN_0043b370: three ships of the chosen fleet style, left-anchored at x+15, x+95, x+180 and
// vertically centred (anchor mode 1 of FUN_0042f3f0). The original also animates two backdrop
// layers behind them (FUN_0045cbc0) — not ported yet.
void GameSetupScreen::drawFleet(Screen& s, const Pane& p, int x, int y) {
    const int base = game_->fleet * 1000;
    const int cy = y + p.rect.h / 2;
    const std::pair<int, int> ships[] = {{1101, 15}, {1301, 95}, {1401, 180}};
    for (auto [id, dx] : ships)
        if (auto* img = assets_->image("Combat", uint32_t(base + id))) s.blit(*img, x + dx, cy - img->height / 2);
}

// FUN_00435370: flag 3000+n from Empire.img, centred in the pane.
void GameSetupScreen::drawFlag(Screen& s, const Pane& p, int x, int y) {
    if (auto* img = assets_->image("Empire", uint32_t(3000 + game_->flag)))
        s.blit(*img, x + (p.rect.w - img->width) / 2, y + (p.rect.h - img->height) / 2);
}

void GameSetupScreen::drawName(Screen& s, const Pane& p, int x, int y) {
    const LabelDef l = p.label ? *p.label : LabelDef{};
    const Font& font = assets_->fonts().byId(l.font);
    std::string text = game_->empireName;
    if ((now_ / 500) % 2 == 0) text += '_';  // caret
    const int tx = x + (p.rect.w - font.measure(game_->empireName)) / 2;
    font.draw(s, text, tx, y + (p.rect.h + font.ascent()) / 2 - 1, l.b0 ? l.b0 : 255);
}

}  // namespace pax
