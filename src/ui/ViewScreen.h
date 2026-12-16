// Generic renderer/hit-tester for a VIEW layout: background, buttons, animated sprites, labels.
// Pane classes whose drawing is not reversed yet can be shown as outlines (debug overlay).
#pragma once
#include <SDL3/SDL.h>

#include <map>
#include <string>

#include "core/Assets.h"
#include "gfx/Screen.h"
#include "ui/View.h"

namespace pax {

class ViewScreen {
public:
    bool load(Assets& assets, uint32_t viewId, int paletteIndex, std::string* err = nullptr);
    ViewDef& view() { return view_; }
    int paletteIndex() const { return paletteIndex_; }

    void setHover(uint32_t paneId) { hover_ = paneId; }
    uint32_t hover() const { return hover_; }
    // Topmost visible, enabled button under a 640x480 point (0 if none).
    uint32_t buttonAt(int gx, int gy);
    void setLabelText(uint32_t paneId, std::string text) { labelText_[paneId] = std::move(text); }

    void draw(Screen& screen, uint64_t ticksMs);
    // Outlines + class ids for every pane, drawn at window resolution over the game area.
    void drawDebug(SDL_Renderer* r, const Screen& screen, float textScale);

private:
    void drawPanes(Screen& s, std::vector<Pane>& panes, int ox, int oy, uint64_t ms);
    void debugPanes(SDL_Renderer* r, const SDL_FRect& area, std::vector<Pane>& panes, int ox, int oy, float ts);
    uint32_t hit(std::vector<Pane>& panes, int ox, int oy, int gx, int gy);

    Assets* assets_ = nullptr;
    ViewDef view_;
    int paletteIndex_ = 0;
    uint32_t hover_ = 0;
    std::map<uint32_t, std::string> labelText_;
};

}  // namespace pax
