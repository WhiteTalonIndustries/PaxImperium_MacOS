#include "ui/MainMenu.h"

#include <SDL3/SDL_keycode.h>

#include <algorithm>
#include <vector>

namespace pax {

namespace {
// Pane ids and actions from the menu's ListenToMessage (0x441340); see docs/FORMATS.md.
constexpr uint32_t kSinglePlayer = 31100, kMultiplayer = 31101, kReplay = 31102, kCredits = 31103,
                   kExit = 31104, kNewGame = 31105, kLoadGame = 31106, kPrevious = 31107;
constexpr uint32_t kTopPage[] = {kSinglePlayer, kMultiplayer, kReplay, kCredits, kExit};
constexpr uint32_t kSubPage[] = {kNewGame, kLoadGame, kPrevious};
}  // namespace

bool MainMenu::init(Assets& assets, int variant) {
    // FUN_00441160: variant 0 -> view 31001 (background 30000), palette 15;
    //               variant 1 -> view 31000 (background 31000), palette 1.
    if (!view_.load(assets, variant == 0 ? 31001 : 31000, variant == 0 ? 15 : 1)) return false;
    showPage(0);
    return true;
}

void MainMenu::showPage(int page) {  // FUN_004416b0
    page_ = page;
    view_.setHover(0);
    for (uint32_t id : kTopPage)
        if (Pane* p = FindPane(view_.view().panes, id)) p->visible = page == 0;
    for (uint32_t id : kSubPage)
        if (Pane* p = FindPane(view_.view().panes, id)) p->visible = page == 1;
}

MainMenu::Action MainMenu::mouseUp(int gx, int gy) {
    const uint32_t id = view_.mouseUp(gx, gy);
    return id ? activate(id) : Action::None;
}

MainMenu::Action MainMenu::activate(uint32_t id) {
    switch (id) {
        case kSinglePlayer: showPage(1); return Action::None;
        case kMultiplayer: return Action::Multiplayer;   // screen 2
        case kReplay: return Action::ReplayIntro;        // Pax2.smk
        case kCredits: return Action::Credits;           // Pax2Credits.smk
        case kExit: return Action::Exit;
        case kNewGame: return Action::NewGame;           // screen 8
        case kLoadGame: return Action::LoadGame;         // in-menu save list (FUN_00441760)
        case kPrevious: showPage(0); return Action::None;
    }
    return Action::None;
}

MainMenu::Action MainMenu::key(int keycode) {
    std::vector<uint32_t> ids;
    if (page_ == 0) ids.assign(std::begin(kTopPage), std::end(kTopPage));
    else ids.assign(std::begin(kSubPage), std::end(kSubPage));
    auto pos = std::find(ids.begin(), ids.end(), view_.hover());
    switch (keycode) {
        case SDLK_DOWN:
            view_.setHover(pos == ids.end() || pos + 1 == ids.end() ? ids.front() : *(pos + 1));
            break;
        case SDLK_UP:
            view_.setHover(pos == ids.end() || pos == ids.begin() ? ids.back() : *(pos - 1));
            break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            if (view_.hover()) return activate(view_.hover());
            break;
        case SDLK_ESCAPE:
            if (page_ == 1) showPage(0);
            break;
    }
    return Action::None;
}

}  // namespace pax
