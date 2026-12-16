// The game's 640x480 8-bit framebuffer (what DirectDraw was in the original) and its
// presentation to a modern, high-DPI window.
//
// Resolution model: original art is drawn into the 8-bit buffer exactly as the 1998 game did,
// then scaled to the window (nearest / pixel-art / smooth). Anything that can be better than the
// original — movies, text, UI overlays — is drawn afterwards at full window resolution into
// gameRect(), so it is not limited to 640x480.
#pragma once
#include <SDL3/SDL.h>

#include <vector>

#include "gfx/Image.h"

namespace pax {

class Screen {
public:
    static constexpr int kWidth = 640, kHeight = 480;

    bool init(SDL_Renderer* r);
    void shutdown();

    void setPalette(const Palette& p) { palette_ = p; }
    const Palette& palette() const { return palette_; }

    void clear(uint8_t index = 0);
    // Blit honoring transparency (index 1), clipped to the screen.
    void blit(const IndexedImage& img, int x, int y);
    // Blit restricted to a clip rectangle (x, y, w, h in screen coordinates).
    void blitClipped(const IndexedImage& img, int x, int y, int cx, int cy, int cw, int ch);
    void line(int x0, int y0, int x1, int y1, uint8_t color);

    enum class Filter { Nearest, PixelArt, Smooth };
    void setFilter(Filter f) { filter_ = f; }
    Filter filter() const { return filter_; }
    static const char* filterName(Filter f);

    // Window-pixel rect the 640x480 game area maps to (4:3, letterboxed).
    SDL_FRect gameRect() const;
    // Convert the 8-bit buffer to RGBA and draw it into gameRect().
    void present();
    // Map window-pixel coords to 640x480 game coords; false if outside.
    bool toGame(float wx, float wy, int& gx, int& gy) const;

    uint8_t* pixels() { return pixels_.data(); }

private:
    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* texture_ = nullptr;
    std::vector<uint8_t> pixels_ = std::vector<uint8_t>(kWidth * kHeight, 0);
    Palette palette_{};
    Filter filter_ = Filter::PixelArt;
};

}  // namespace pax
