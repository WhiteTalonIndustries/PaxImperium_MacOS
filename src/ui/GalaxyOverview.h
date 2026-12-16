// Temporary view of a generated galaxy, shown after START until the main game screen (screen 11,
// view 22000) is ported: jump lanes, star sprites by type and star names.
#pragma once
#include "core/Assets.h"
#include "game/Universe.h"
#include "gfx/Screen.h"

namespace pax {

class GalaxyOverview {
public:
    void set(Assets& assets, Universe u) { assets_ = &assets; universe_ = std::move(u); }
    const Universe& universe() const { return universe_; }
    void draw(Screen& s);

private:
    Assets* assets_ = nullptr;
    Universe universe_;
};

}  // namespace pax
