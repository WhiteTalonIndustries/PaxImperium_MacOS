// Developer tool: browse every PPIC image with any palette (F1 in game, or --browser).
#pragma once
#include <SDL3/SDL.h>

#include <string>
#include <vector>

#include "core/Assets.h"
#include "gfx/Screen.h"

namespace pax {

class AssetBrowser {
public:
    void init(Assets& assets, const std::string& archive, int imageId, uint32_t paletteId);
    void key(SDL_Keycode k, SDL_Keymod mod, Screen& screen);
    void draw(Screen& screen);
    std::string status(const Screen& screen) const;

private:
    void selectArchive(int i);
    void autoPalette();
    const IndexedImage* current();

    Assets* assets_ = nullptr;
    std::vector<std::string> names_;
    std::vector<uint32_t> ids_;
    int archive_ = 0, index_ = 0;
    uint32_t paletteId_ = 1005;
};

}  // namespace pax
