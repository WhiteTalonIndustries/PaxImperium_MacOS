#include "ui/MainMenu.h"

#include <SDL3/SDL_keycode.h>

#include <algorithm>
#include <vector>

namespace pax {

namespace {
// STR# 31000: 0 Single Player Game, 1 Multiplayer Game, 2 Replay Introduction, 3 Show Credits,
// 4 Exit Program, 5 New Game, 6 Load Game, 7 Previous Menu.
constexpr uint32_t kMenuStrings = 31000;
bool OnPage(const ButtonDef& b, int page) {
    if (b.strList != kMenuStrings) return false;
    return page == 0 ? b.strIndex <= 4 : (b.strIndex >= 5 && b.strIndex <= 7);
}
}  // namespace

bool MainMenu::init(Assets& assets, int variant) {
    assets_ = &assets;
    // FUN_00441160: variant 0 -> view 31001 (background 30000), palette 15;
    //               variant 1 -> view 31000 (background 31000), palette 1.
    const uint32_t viewId = variant == 0 ? 31001 : 31000;
    paletteIndex_ = variant == 0 ? 15 : 1;
    auto v = LoadView(assets.viewData(), viewId);
    if (!v) return false;
    view_ = std::move(*v);
    showPage(0);
    return true;
}

void MainMenu::showPage(int page) {
    page_ = page;
    hover_ = -1;
    for (auto& b : view_.buttons) b.visible = OnPage(b, page);
}

void MainMenu::mouseMove(int gx, int gy) {
    hover_ = -1;
    for (int i = 0; i < int(view_.buttons.size()); ++i) {
        const auto& b = view_.buttons[i];
        if (b.visible && b.enabled && b.rect.contains(gx, gy)) hover_ = i;
    }
}

MainMenu::Action MainMenu::click(int gx, int gy) {
    mouseMove(gx, gy);
    return hover_ >= 0 ? activate(view_.buttons[hover_]) : Action::None;
}

MainMenu::Action MainMenu::activate(const ButtonDef& b) {
    switch (b.strIndex) {
        case 0: showPage(1); return Action::None;
        case 1: return Action::Multiplayer;
        case 2: return Action::ReplayIntro;
        case 3: return Action::Credits;
        case 4: return Action::Exit;
        case 5: return Action::SinglePlayerNew;
        case 6: return Action::SinglePlayerLoad;
        case 7: showPage(0); return Action::None;
    }
    return Action::None;
}

MainMenu::Action MainMenu::key(int keycode) {
    std::vector<int> vis;
    for (int i = 0; i < int(view_.buttons.size()); ++i)
        if (view_.buttons[i].visible) vis.push_back(i);
    if (vis.empty()) return Action::None;
    auto pos = std::find(vis.begin(), vis.end(), hover_);
    switch (keycode) {
        case SDLK_DOWN:
            hover_ = pos == vis.end() || pos + 1 == vis.end() ? vis.front() : *(pos + 1);
            break;
        case SDLK_UP:
            hover_ = pos == vis.end() || pos == vis.begin() ? vis.back() : *(pos - 1);
            break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            if (hover_ >= 0) return activate(view_.buttons[hover_]);
            break;
        case SDLK_ESCAPE:
            if (page_ == 1) showPage(0);
            break;
    }
    return Action::None;
}

void MainMenu::draw(Screen& screen) {
    screen.setPalette(assets_->palette(paletteIndex_));
    screen.clear(0);
    if (auto* bg = assets_->image("Main", view_.background)) screen.blit(*bg, 0, 0);
    for (int i = 0; i < int(view_.buttons.size()); ++i) {
        const auto& b = view_.buttons[i];
        if (!b.visible) continue;
        if (auto* img = assets_->image("Main", b.image)) screen.blit(*img, b.rect.x, b.rect.y);
        bool bold = false;
        const Font& font = assets_->fonts().byId(b.font, &bold);
        const std::string& text = assets_->strings().get(b.strList, b.strIndex);
        int x = b.rect.x + b.anchorX;
        if (b.align == 1) x -= font.measure(text, bold) / 2;
        font.draw(screen, text, x, b.rect.y + b.anchorY, i == hover_ ? b.hoverColor : b.color, bold);
    }
}

}  // namespace pax
