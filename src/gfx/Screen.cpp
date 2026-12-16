#include "gfx/Screen.h"

#include <algorithm>

namespace pax {

bool Screen::init(SDL_Renderer* r) {
    renderer_ = r;
    texture_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, kWidth, kHeight);
    return texture_ != nullptr;
}

void Screen::shutdown() {
    if (texture_) SDL_DestroyTexture(texture_);
    texture_ = nullptr;
}

const char* Screen::filterName(Filter f) {
    switch (f) {
        case Filter::Nearest: return "nearest";
        case Filter::PixelArt: return "pixel-art";
        case Filter::Smooth: return "smooth";
    }
    return "?";
}

void Screen::clear(uint8_t index) { std::fill(pixels_.begin(), pixels_.end(), index); }

void Screen::blit(const IndexedImage& img, int x, int y) {
    const int x0 = std::max(0, x), y0 = std::max(0, y);
    const int x1 = std::min(kWidth, x + img.width), y1 = std::min(kHeight, y + img.height);
    for (int sy = y0; sy < y1; ++sy) {
        const uint8_t* src = &img.pixels[size_t(sy - y) * img.width + (x0 - x)];
        uint8_t* dst = &pixels_[size_t(sy) * kWidth + x0];
        for (int sx = x0; sx < x1; ++sx, ++src, ++dst)
            if (*src != kTransparentIndex) *dst = *src;
    }
}

void Screen::blitClipped(const IndexedImage& img, int x, int y, int cx, int cy, int cw, int ch) {
    const int x0 = std::max({0, x, cx}), y0 = std::max({0, y, cy});
    const int x1 = std::min({kWidth, x + img.width, cx + cw}), y1 = std::min({kHeight, y + img.height, cy + ch});
    for (int sy = y0; sy < y1; ++sy) {
        const uint8_t* src = &img.pixels[size_t(sy - y) * img.width + (x0 - x)];
        uint8_t* dst = &pixels_[size_t(sy) * kWidth + x0];
        for (int sx = x0; sx < x1; ++sx, ++src, ++dst)
            if (*src != kTransparentIndex) *dst = *src;
    }
}

void Screen::line(int x0, int y0, int x1, int y1, uint8_t color) {
    const int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0);
    const int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        if (x0 >= 0 && y0 >= 0 && x0 < kWidth && y0 < kHeight) pixels_[size_t(y0) * kWidth + x0] = color;
        if (x0 == x1 && y0 == y1) break;
        const int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

SDL_FRect Screen::gameRect() const {
    int ow = 0, oh = 0;
    SDL_GetCurrentRenderOutputSize(renderer_, &ow, &oh);
    const float scale = std::min(float(ow) / kWidth, float(oh) / kHeight);
    const float w = kWidth * scale, h = kHeight * scale;
    return {(ow - w) * 0.5f, (oh - h) * 0.5f, w, h};
}

bool Screen::toGame(float wx, float wy, int& gx, int& gy) const {
    const SDL_FRect r = gameRect();
    gx = int((wx - r.x) * kWidth / r.w);
    gy = int((wy - r.y) * kHeight / r.h);
    return gx >= 0 && gy >= 0 && gx < kWidth && gy < kHeight;
}

void Screen::present() {
    void* out = nullptr;
    int pitch = 0;
    if (!SDL_LockTexture(texture_, nullptr, &out, &pitch)) return;
    uint32_t lut[256];
    for (int i = 0; i < 256; ++i)
        lut[i] = 0xFF000000u | (palette_[i].r << 16) | (palette_[i].g << 8) | palette_[i].b;
    for (int y = 0; y < kHeight; ++y) {
        auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(out) + size_t(y) * pitch);
        const uint8_t* src = &pixels_[size_t(y) * kWidth];
        for (int x = 0; x < kWidth; ++x) row[x] = lut[src[x]];
    }
    SDL_UnlockTexture(texture_);
    SDL_SetTextureScaleMode(texture_, filter_ == Filter::Nearest    ? SDL_SCALEMODE_NEAREST
                                      : filter_ == Filter::PixelArt ? SDL_SCALEMODE_PIXELART
                                                                    : SDL_SCALEMODE_LINEAR);
    const SDL_FRect dst = gameRect();
    SDL_RenderTexture(renderer_, texture_, nullptr, &dst);
}

}  // namespace pax
