#include "ui/GalaxyMap.h"

#include <cmath>

namespace pax {

void GalaxyMap::init(Assets& assets, Game& game, bool bridge, bool large) {
    assets_ = &assets;
    game_ = &game;
    bridge_ = bridge;
    large_ = large;
    markerFrame_ = 0;
    leave();
}

int GalaxyMap::starAt(int lx, int ly, int w, int h) const {
    if (w <= 0 || h <= 0) return -1;
    // FUN_00456520: pane → galaxy coordinates.
    const int gx = lx * 450 / w, gy = ly * 450 / h;
    int best = -1, bestDist = 40;
    for (const Star& st : game_->universe.stars) {
        const double dx = gx - st.pos.x, dy = gy - st.pos.y;
        const int d = int(std::sqrt(dx * dx + dy * dy));  // FUN_00409090, truncated
        if (d < bestDist) { bestDist = d; best = st.index; }
    }
    return best;
}

uint32_t GalaxyMap::starIcon(int star) const {
    const Game& g = *game_;
    const int me = g.player;
    switch (g.knowledge[size_t(star)][size_t(me)]) {
    case StarKnowledge::Unknown: return 20000;
    case StarKnowledge::Seen: return 20009;
    case StarKnowledge::Observed: break;
    }
    // Observed: 20010 + t, or 20020 + t if the player owns a planet here; t is the most hostile
    // attitude of the other owners towards the player: < 1 → 3, 1..3 or unmet → 2, 4..6 → 1.
    uint32_t base = 10, t = 0;
    const Star& st = g.universe.stars[size_t(star)];
    for (size_t p = 0; p < st.planets.size(); ++p) {
        const int owner = g.planetOwner(star, int(p));
        if (owner < 0) continue;
        if (owner == me) { base = 20; continue; }
        const int r = g.relationOf(owner, me);
        if (r < 1) t = std::max(t, 3u);
        else if (r < 4 || r == 200) t = std::max(t, 2u);
        else if (r < 7) t = std::max(t, 1u);
    }
    return 20000 + base + t;
}

void GalaxyMap::drawStar(Screen& s, int star, Point p) {
    const uint32_t bridgeAdd = bridge_ ? 100 : 0;
    auto put = [&](uint32_t id) {
        if (const auto* img = assets_->image("Universe", id + bridgeAdd)) s.blit(*img, p.x - img->width / 2, p.y - img->height / 2);
    };
    put(starIcon(star));
    const Game& g = *game_;
    const int me = g.player;
    if (g.knowledge[size_t(star)][size_t(me)] != StarKnowledge::Observed) return;
    // Fleet overlays (FUN_0047a8e0 / 0047a7a0 / 0047a810 / 0047a880).
    bool own = false, allied = false, neutral = false, hostile = false;
    for (const Empire& e : g.empires)
        for (const Fleet& f : e.fleets) {
            if (f.star != star) continue;
            if (e.index == me) { own = true; continue; }
            const int r = g.relationOf(me, e.index);
            if (r > 3 && r < 7) allied = true;
            if ((r > 0 && r < 4) || r == 200) neutral = true;
            if (r < 1) hostile = true;
        }
    if (own) put(20030);
    if (allied) put(20031);
    if (neutral) put(20032);
    if (hostile) put(20033);
}

void GalaxyMap::drawLabel(Screen& s, int x, int y, int w, int h) {
    const Game& g = *game_;
    const Star& st = g.universe.stars[size_t(hoverStar_)];
    const Font& font = assets_->fonts().byId(large_ ? 4 : 1);
    const Point lp = toPane(st.pos, w, h);
    int tx = x + lp.x, ty = y + lp.y;
    const int tw = font.measure(st.name);
    if (x + w < tw + 2 + tx) tx = x + w - tw - 2;
    else tx += 2;
    if (ty - font.ascent() < y) ty = font.ascent() + y;
    const bool known = g.knowledge[size_t(hoverStar_)][size_t(g.player)] != StarKnowledge::Unknown;
    const uint8_t color = known ? (bridge_ ? 0x52 : 0x16) : (bridge_ ? 0xb3 : 0x10);
    font.draw(s, st.name, tx, ty, color);
}

void GalaxyMap::draw(Screen& s, int x, int y, int w, int h, uint64_t ms) {
    if (!game_) return;
    const Game& g = *game_;
    const auto& stars = g.universe.stars;
    // 1. Selection marker (FUN_00456280).
    // The original advances one frame per redraw of the pane; the port redraws every display frame,
    // so the rate is capped (TBD: the original redraw rate).
    if (ms - markerLast_ >= kMarkerFrameMs) { markerFrame_ = (markerFrame_ + 1) % 10; markerLast_ = ms; }
    if (g.selectedStar >= 0) {
        const uint32_t base = (large_ ? 1000u : 1050u) + (bridge_ ? 50u : 0u);
        const Point m = toPane(stars[size_t(g.selectedStar)].pos, w, h);
        if (const auto* img = assets_->image("Infra", base + uint32_t(markerFrame_)))
            s.blit(*img, x + m.x - img->width / 2, y + m.y - img->height / 2);
    }
    // 2. Lanes.
    auto lanes = [&](const Star& st, uint8_t color) {
        if (g.knowledge[size_t(st.index)][size_t(g.player)] == StarKnowledge::Unknown) return;
        const Point a = toPane(st.pos, w, h);
        for (const Gate& gt : st.gates) {
            if (gt.toStar < 0) continue;
            const Point b = toPane(stars[size_t(gt.toStar)].pos, w, h);
            s.line(x + a.x, y + a.y, x + b.x, y + b.y, color);
        }
    };
    for (const Star& st : stars)
        if (st.index != g.selectedStar) lanes(st, bridge_ ? 0x1d : 0x17);
    if (g.selectedStar >= 0) lanes(stars[size_t(g.selectedStar)], bridge_ ? 0x52 : 0x16);
    // 3. Stars.
    for (const Star& st : stars) {
        const Point p = toPane(st.pos, w, h);
        drawStar(s, st.index, {x + p.x, y + p.y});
    }
    // 4. Hover label.
    if (hoverStar_ >= 0 && !showLabel_ && ms - hoverSince_ >= kLabelDelayMs) showLabel_ = true;
    if (showLabel_ && hoverStar_ >= 0) drawLabel(s, x, y, w, h);
}

void GalaxyMap::hover(int lx, int ly, int w, int h, uint64_t ms) {
    const int st = starAt(lx, ly, w, h);
    if (st != hoverStar_) {
        hoverStar_ = st;
        hoverSince_ = ms;
        showLabel_ = false;
    }
}

void GalaxyMap::click(int lx, int ly, int w, int h) {
    const int st = starAt(lx, ly, w, h);
    if (st >= 0) select(st);
}

void GalaxyMap::select(int star) {
    // FUN_00499320: a selected object elsewhere (other than a fleet) gives way to the star itself.
    if (star != game_->selectedStar) game_->selectedPlanet = -1;
    game_->selectedStar = star;
}

bool GalaxyMap::doubleClick(int lx, int ly, int w, int h) {
    const int st = starAt(lx, ly, w, h);
    if (st < 0) return false;
    select(st);  // state 5: select, then open (or recentre) the Sector Display
    return true;
}

}  // namespace pax
