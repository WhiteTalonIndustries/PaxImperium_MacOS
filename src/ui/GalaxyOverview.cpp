#include "ui/GalaxyOverview.h"

#include <limits>

namespace pax {

namespace {
uint8_t Nearest(const Palette& p, int r, int g, int b) {
    int best = std::numeric_limits<int>::max(), idx = 0;
    for (int i = 0; i < 256; ++i) {
        if (i == kTransparentIndex) continue;
        const int d = (p[i].r - r) * (p[i].r - r) + (p[i].g - g) * (p[i].g - g) + (p[i].b - b) * (p[i].b - b);
        if (d < best) { best = d; idx = i; }
    }
    return uint8_t(idx);
}
}  // namespace

void GalaxyOverview::draw(Screen& s) {
    const Palette& pal = assets_->palette(0);  // screen 11 uses palette index 0
    s.setPalette(pal);
    s.clear(Nearest(pal, 0, 0, 0));
    if (auto* bg = assets_->image("Universe", 1)) {  // tile the starfield behind the map
        for (int y = 0; y < Screen::kHeight; y += bg->height)
            for (int x = 0; x < Screen::kWidth; x += bg->width) s.blit(*bg, x, y);
    }
    // 450×450 galaxy → 470×470 square, centred.
    auto map = [](Point p) { return Point{85 + p.x * 470 / 450, 5 + p.y * 470 / 450}; };
    const uint8_t lane = Nearest(pal, 70, 110, 200), label = Nearest(pal, 200, 210, 230);
    for (const Star& st : universe_.stars)
        for (const Gate& g : st.gates)
            if (g.toStar > st.index) {
                const Point a = map(st.pos), b = map(universe_.stars[size_t(g.toStar)].pos);
                s.line(a.x, a.y, b.x, b.y, lane);
            }
    const Font& font = assets_->fonts().byId(6);  // pft8
    for (const Star& st : universe_.stars) {
        const Point c = map(st.pos);
        if (auto* img = assets_->image("Universe", uint32_t(2000 + st.type))) s.blit(*img, c.x - img->width / 2, c.y - img->height / 2);
        font.draw(s, st.name, c.x - font.measure(st.name) / 2, c.y + 14, label);
    }
}

}  // namespace pax
