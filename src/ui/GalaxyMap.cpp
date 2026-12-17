#include "ui/GalaxyMap.h"

#include <algorithm>
#include <cmath>

namespace pax {

namespace {
constexpr double kPi = 3.141593;
constexpr double kDegToRad = kPi * 0.005555555555555556;

void NormaliseDegrees(double& a) {  // FUN_00409000
    while (a >= 360.0) a -= 360.0;
    while (a < 0.0) a += 360.0;
}
}  // namespace

void GalaxyMap::init(Assets& assets, Game& game, bool bridge, bool large) {
    assets_ = &assets;
    game_ = &game;
    bridge_ = bridge;
    large_ = large;
    markerFrame_ = 0;
    animStar_ = -1;
    leave();
}

Point GalaxyMap::toPaneSystem(Point p, int w, int h) {
    // FUN_004562f0: (double)(size · s) · (1/441) + 0.5, truncated.
    return {int(double(w * p.x) * 0.0022675736961451248 + 0.5), int(double(h * p.y) * 0.0022675736961451248 + 0.5)};
}

void GalaxyMap::blit(Screen& s, const char* archive, uint32_t id, int x, int y, bool centred) {
    const auto* img = assets_->image(archive, id);
    if (!img) return;
    if (centred) { x -= img->width / 2; y -= img->height / 2; }  // FUN_0042f3f0 anchor 5; 10 = top-left
    s.blitClipped(*img, x, y, clipX_, clipY_, clipW_, clipH_);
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
    auto put = [&](uint32_t id) { blit(s, "Universe", id + bridgeAdd, p.x, p.y, true); };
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

void GalaxyMap::advanceMarker(uint64_t ms) {
    // FUN_00456280 advances one frame per redraw of the pane, i.e. every 40 ms (FUN_00454d50).
    if (ms - markerLast_ >= kRedrawMs) { markerFrame_ = (markerFrame_ + 1) % 10; markerLast_ = ms; }
}

void GalaxyMap::draw(Screen& s, int x, int y, int w, int h, uint64_t ms) {
    if (!game_) return;
    clipX_ = x; clipY_ = y; clipW_ = w; clipH_ = h;
    advanceMarker(ms);
    if (mode_ == System) drawSystem(s, x, y, w, h, ms);
    else drawGalaxy(s, x, y, w, h, ms);
}

void GalaxyMap::drawGalaxy(Screen& s, int x, int y, int w, int h, uint64_t ms) {
    const Game& g = *game_;
    const auto& stars = g.universe.stars;
    // 1. Selection marker (FUN_00456280).
    if (g.selectedStar >= 0) {
        const uint32_t base = (large_ ? 1000u : 1050u) + (bridge_ ? 50u : 0u);
        const Point m = toPane(stars[size_t(g.selectedStar)].pos, w, h);
        blit(s, "Infra", base + uint32_t(markerFrame_), x + m.x, y + m.y, true);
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

// ---- System mode ---------------------------------------------------------------------------------

void GalaxyMap::animateSystem(Star& st, uint64_t ms) {
    if (animStar_ != st.index) {
        animStar_ = st.index;
        sunFrame_ = 0;
        sunLast_ = gateLast_ = planetLast_ = moonLast_ = ms;
    }
    // Star FUN_004898a0: 0..14 every 100 ms.
    if (ms - sunLast_ >= kSunMs) { sunLast_ = ms; sunFrame_ = sunFrame_ + 1 > 14 ? 0 : sunFrame_ + 1; }
    // Gates FUN_004a53c0: 0..44 every 66 ms; idle gates skip 8..36 (the opening and closing).
    if (ms - gateLast_ >= kGateMs) {
        gateLast_ = ms;
        for (Gate& g : st.gates) {
            ++g.frame;
            if (!g.active) {
                if (g.frame > 7 && g.frame < 37) g.frame = 37;
            } else if (g.frame == 36) {
                g.active = false;
            }
            if (g.frame > 44) g.frame = 0;
        }
    }
    // Planets FUN_0046adf0: rotation 0..19 every 125 ms.
    if (ms - planetLast_ >= kPlanetMs) {
        planetLast_ = ms;
        for (Planet& p : st.planets) p.rotation = p.rotation + 1 > 19 ? 0 : p.rotation + 1;
    }
    // Moons FUN_0046a840: one orbit step per redraw.
    if (ms - moonLast_ >= kRedrawMs) {
        moonLast_ = ms;
        for (Planet& p : st.planets)
            for (int i = 0; i < p.moons; ++i) {
                MoonOrbit& m = p.moonOrbits[size_t(i)];
                m.angle += m.angularSpeed;
                NormaliseDegrees(m.angle);
            }
    }
}

void GalaxyMap::drawGate(Screen& s, const Star& st, int index, Point p, bool selected) {
    const Gate& g = st.gates[size_t(index)];
    if (!large_) { blit(s, "Universe", 20059, p.x, p.y, true); return; }
    blit(s, "Universe", 8000 + uint32_t(g.frame), p.x, p.y, true);
    if (!selected || g.toStar < 0) return;
    // The destination's name, pft10, centred 16 below.
    const Game& gm = *game_;
    const Star& dest = gm.universe.stars[size_t(g.toStar)];
    const bool known = gm.knowledge[size_t(g.toStar)][size_t(gm.player)] != StarKnowledge::Unknown;
    const Font& font = assets_->fonts().byId(1);
    font.draw(s, dest.name, p.x - font.measure(dest.name) / 2, p.y + 16, known ? 0x16 : 0x19);
}

void GalaxyMap::drawPlanet(Screen& s, const Star& st, int index, Point p, bool selected) {
    const Game& g = *game_;
    const Planet& pl = st.planets[size_t(index)];
    const int owner = g.planetOwner(st.index, index);
    const int me = g.player;
    if (!large_) {
        uint32_t id = 20054;
        if (owner == me) id = 20055;
        else if (owner >= 0) {
            const int r = g.relationOf(owner, me);
            if (r < 1) id = 20058;
            else if (r < 4) id = 20057;
            else if (r < 7) id = 20056;
        }
        blit(s, "Universe", id, p.x, p.y, true);
        return;
    }
    // Lit from the star: 36 directions of 20 rotation frames, picked by the orbit angle.
    double a = pl.angle - 5.0;
    NormaliseDegrees(a);
    blit(s, "Planets", pl.image + uint32_t(pl.rotation) + 20u * uint32_t(int(a * 0.1)), p.x, p.y, true);
    const bool observed = g.knowledge[size_t(st.index)][size_t(me)] == StarKnowledge::Observed;
    if (observed && owner >= 0) blit(s, "Empire", 6000 + uint32_t(g.empires[size_t(owner)].flag), p.x - 15, p.y - 15, false);
    // TBD: Main.img 1100 below the flag when FUN_00467340 (the colony's …) holds.
    // Moons (FUN_0046a840): Universe.img 28 on their orbits; the further dots (29) for ships in orbit
    // need colonies and are not drawn yet.
    for (int i = 0; i < pl.moons; ++i) {
        const MoonOrbit& m = pl.moonOrbits[size_t(i)];
        const double r = double(int(m.angle)) * kDegToRad;  // the game's cos/sin tables by whole degree
        blit(s, "Universe", 28, int(std::cos(r) * m.radius + p.x), int(std::sin(r) * m.radius + p.y), true);
    }
    if (!selected) return;
    uint8_t color = 0xff;
    if (owner >= 0 && observed) {
        const int r = owner == me ? 4 : g.relationOf(owner, me);
        if (r == 200) color = 0xff;
        else if (r < 1) color = 0x12;
        else if (r < 4) color = 0x10;
        else if (r < 7) color = 0x16;
    }
    const Font& font = assets_->fonts().byId(0);  // pft9
    font.draw(s, pl.name, p.x - font.measure(pl.name) / 2, p.y + pl.classValue / 2, color);
}

void GalaxyMap::drawFleet(Screen& s, const Empire& e, Point p) {
    if (!large_) {
        const Game& g = *game_;
        uint32_t id = 20059 + 1;
        if (e.index != g.player) {
            const int r = g.relationOf(e.index, g.player);
            if (r < 1) id = 20063;
            else if (r < 4) id = 20062;
            else if (r < 7) id = 20061;
        }
        blit(s, "Universe", id, p.x, p.y, true);
        return;
    }
    // Infra.img (style + 1)·50 + heading; a fleet without orders faces 0.
    blit(s, "Infra", uint32_t((e.fleetStyle + 1) * 50), p.x, p.y, true);
    blit(s, "Empire", 6000 + uint32_t(e.flag), p.x - 15, p.y - 15, false);
}

void GalaxyMap::drawSystem(Screen& s, int x, int y, int w, int h, uint64_t ms) {
    Game& g = *game_;
    if (g.selectedStar < 0) return;
    Star& st = g.universe.stars[size_t(g.selectedStar)];
    const StarKnowledge k = g.knowledge[size_t(st.index)][size_t(g.player)];
    animateSystem(st, ms);
    auto at = [&](Point sys) { const Point p = toPaneSystem(sys, w, h); return Point{x + p.x, y + p.y}; };
    const Point centre{kSystemCentre, kSystemCentre};

    // 1. Background (FUN_00456590 / FUN_004565e0).
    if (large_) blit(s, "Universe", 1 + uint32_t(st.index % 7), x, y, false);
    const Font& nameFont = assets_->fonts().byId(3);  // pft12
    // 2. "Unexplored".
    if (k == StarKnowledge::Unknown) {
        const std::string text = "Unexplored";
        nameFont.draw(s, text, x + w - 2 - nameFont.measure(text), y + 31, 0x19);
    }
    // 3. The star.
    blit(s, "Universe", uint32_t((st.type + 100) * 50 + sunFrame_ + (large_ ? 0 : 1000)), at(centre).x, at(centre).y, true);
    // 4. Gates, planets, fleets.
    if (k != StarKnowledge::Unknown) {
        for (int i = 0; i < int(st.gates.size()); ++i)
            drawGate(s, st, i, at({centre.x + st.gates[size_t(i)].offset.x, centre.y + st.gates[size_t(i)].offset.y}),
                     g.selected.is(Selection::Kind::Gate, i));
        for (int i = 0; i < int(st.planets.size()); ++i)
            drawPlanet(s, st, i, at({centre.x + st.planets[size_t(i)].offset.x, centre.y + st.planets[size_t(i)].offset.y}),
                       g.selected.is(Selection::Kind::Planet, i));
        if (k == StarKnowledge::Observed)
            for (const Empire& e : g.empires)
                for (const Fleet& f : e.fleets)
                    if (f.star == st.index) drawFleet(s, e, at(g.fleetPosition(f)));
    }
    // 5. Stale view.
    if (k == StarKnowledge::Seen)
        for (int row = 0; row < h; row += 2) s.line(x, y + row, x + w - 1, y + row, 0xb5);
    // 6. The star's name.
    nameFont.draw(s, st.name, x + w - 2 - nameFont.measure(st.name), y + 15, k == StarKnowledge::Unknown ? 0x19 : 0x16);
    // 7. Selection marker (FUN_00454f40): the selected object if it is here, else the pane origin.
    Point m{x, y};
    const Selection& sel = g.selected;
    switch (sel.kind) {
    case Selection::Kind::Star: m = at(centre); break;
    case Selection::Kind::Planet: {
        const Point o = st.planets[size_t(sel.index)].offset;
        m = at({centre.x + o.x, centre.y + o.y});
        break;
    }
    case Selection::Kind::Gate: {
        const Point o = st.gates[size_t(sel.index)].offset;
        m = at({centre.x + o.x, centre.y + o.y});
        break;
    }
    case Selection::Kind::Fleet: {
        const Fleet& f = g.empires[size_t(sel.empire)].fleets[size_t(sel.index)];
        if (f.star == st.index) m = at(g.fleetPosition(f));
        break;
    }
    case Selection::Kind::None: break;
    }
    blit(s, "Infra", (large_ ? 1000u : 1050u) + uint32_t(markerFrame_), m.x, m.y, true);
}

Selection GalaxyMap::objectAt(int lx, int ly, int w, int h) const {
    // FUN_00456520: pane → system space; then the nearest of the candidates, each within its ±20 box
    // (FUN_00499f90): fleets, planets, gates, the star (FUN_00479260).
    const Game& g = *game_;
    const Star& st = g.universe.stars[size_t(g.selectedStar)];
    const Point q{lx * kSystemSpace / std::max(w, 1), ly * kSystemSpace / std::max(h, 1)};
    Selection best;
    int bestDist = 0xfffff;
    auto consider = [&](Point p, Selection what) {
        if (q.x < p.x - 20 || q.x > p.x + 20 || q.y < p.y - 20 || q.y > p.y + 20) return;
        const double dx = q.x - p.x, dy = q.y - p.y;
        const int d = int(std::sqrt(dx * dx + dy * dy));
        if (d < bestDist) { bestDist = d; best = what; }
    };
    const Point c{kSystemCentre, kSystemCentre};
    for (const Empire& e : g.empires)
        for (int i = 0; i < int(e.fleets.size()); ++i)
            if (e.fleets[size_t(i)].star == st.index)
                consider(g.fleetPosition(e.fleets[size_t(i)]), {Selection::Kind::Fleet, i, e.index});
    for (int i = 0; i < int(st.planets.size()); ++i)
        consider({c.x + st.planets[size_t(i)].offset.x, c.y + st.planets[size_t(i)].offset.y}, {Selection::Kind::Planet, i});
    for (int i = 0; i < int(st.gates.size()); ++i)
        consider({c.x + st.gates[size_t(i)].offset.x, c.y + st.gates[size_t(i)].offset.y}, {Selection::Kind::Gate, i});
    consider(c, {Selection::Kind::Star, -1});
    return best;
}

void GalaxyMap::hover(int lx, int ly, int w, int h, uint64_t ms) {
    if (mode_ == System) return;  // FUN_00455180 notes the object but shows no label in system mode
    const int st = starAt(lx, ly, w, h);
    if (st != hoverStar_) {
        hoverStar_ = st;
        hoverSince_ = ms;
        showLabel_ = false;
    }
}

void GalaxyMap::click(int lx, int ly, int w, int h) {
    if (mode_ == System) {
        // FUN_00455320: only in systems the player knows.
        const Game& g = *game_;
        if (g.selectedStar < 0 || g.knowledge[size_t(g.selectedStar)][size_t(g.player)] == StarKnowledge::Unknown) return;
        const Selection hit = objectAt(lx, ly, w, h);
        if (hit.kind != Selection::Kind::None) game_->selected = hit;  // FUN_00499300
        return;
    }
    const int st = starAt(lx, ly, w, h);
    if (st >= 0) select(st);
}

void GalaxyMap::select(int star) {
    // FUN_00499320: the selection moves to the star itself unless it is a fleet.
    if (star != game_->selectedStar && game_->selected.kind != Selection::Kind::Fleet)
        game_->selected = {Selection::Kind::Star, -1};
    game_->selectedStar = star;
}

bool GalaxyMap::doubleClick(int lx, int ly, int w, int h) {
    if (mode_ == System) { click(lx, ly, w, h); return false; }  // TBD: FUN_00455400 in system mode
    const int st = starAt(lx, ly, w, h);
    if (st < 0) return false;
    select(st);  // state 5: select, then open (or recentre) the Sector Display
    return true;
}

}  // namespace pax
