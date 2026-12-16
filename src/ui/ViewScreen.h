// Generic renderer/hit-tester for a VIEW layout: background, buttons, animated sprites, labels.
// Pane classes whose drawing is not reversed yet can be shown as outlines (debug overlay).
#pragma once
#include <SDL3/SDL.h>

#include <map>
#include <string>
#include <vector>

#include "core/Assets.h"
#include "gfx/Screen.h"
#include "media/Sound.h"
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
    // Button press/release as the 8002 class (FUN_0040c270 / FUN_0040c310): the press plays the
    // button's sound, the release over the same button plays sound+100 and returns its id (the
    // message). Releasing elsewhere cancels and returns 0.
    void mouseDown(int gx, int gy);
    uint32_t mouseUp(int gx, int gy);
    void setSound(Sound* s) { sound_ = s; }
    Sound* sound() const { return sound_; }
    void setLabelText(uint32_t paneId, std::string text) { labelText_[paneId] = std::move(text); }
    void clearLabelText(uint32_t paneId) { labelText_.erase(paneId); }
    void setVisible(uint32_t paneId, bool v);
    void setEnabled(uint32_t paneId, bool e);

    // Class 8021 hotspots broadcast their id when the mouse enters them (species tubes).
    uint32_t hotspotAt(int gx, int gy);

    // Class 8037 sprite runtime, as FUN_00409aa0 / FUN_00409af0 / FUN_00409b40: a sprite rests on
    // its current frame until played; at the end it stops (or loops) and reports completion.
    void play(uint32_t paneId, int startFrame, bool loop);
    void playReverse(uint32_t paneId, int startFrame, bool loop);  // startFrame 0 = last frame
    int frame(uint32_t paneId) const;
    // Advance animations; returns ids of sprites that finished this tick.
    std::vector<uint32_t> update(uint64_t ticksMs);

    void draw(Screen& screen, uint64_t ticksMs);
    // Outlines + class ids for every pane, drawn at window resolution over the game area.
    void drawDebug(SDL_Renderer* r, const Screen& screen, float textScale);

private:
    struct Anim { int frame = 0; bool playing = false, reverse = false, loop = false; uint64_t last = 0, seq = 0; };
    struct PendingSprite { uint64_t seq; int x, y; uint32_t image; };
    void drawPanes(Screen& s, std::vector<Pane>& panes, int ox, int oy, uint64_t ms);
    void drawText(Screen& s, const Pane& p, int x, int y, const std::string& text);
    uint32_t hotspot(std::vector<Pane>& panes, int ox, int oy, int gx, int gy);
    void debugPanes(SDL_Renderer* r, const SDL_FRect& area, std::vector<Pane>& panes, int ox, int oy, float ts);
    uint32_t hit(std::vector<Pane>& panes, int ox, int oy, int gx, int gy);

    Assets* assets_ = nullptr;
    ViewDef view_;
    int paletteIndex_ = 0;
    uint32_t hover_ = 0;
    uint32_t pressed_ = 0;
    Sound* sound_ = nullptr;
    std::map<uint32_t, std::string> labelText_;
    std::map<uint32_t, Anim> anims_;
    uint64_t now_ = 0;
    uint64_t playSeq_ = 0;
    std::vector<PendingSprite> pending_;
};

}  // namespace pax
