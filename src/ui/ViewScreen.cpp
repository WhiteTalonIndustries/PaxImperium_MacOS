#include "ui/ViewScreen.h"

#include <cstdio>

namespace pax {

bool ViewScreen::load(Assets& assets, uint32_t viewId, int paletteIndex, std::string* err) {
    assets_ = &assets;
    paletteIndex_ = paletteIndex;
    auto v = LoadView(assets.viewData(), viewId, err);
    if (!v) return false;
    view_ = std::move(*v);
    hover_ = 0;
    labelText_.clear();
    return true;
}

void ViewScreen::draw(Screen& s, uint64_t ms) {
    s.setPalette(assets_->palette(paletteIndex_));
    s.clear(0);
    if (auto* bg = assets_->image("Main", view_.background)) s.blit(*bg, view_.rect.x, view_.rect.y);
    drawPanes(s, view_.panes, view_.rect.x, view_.rect.y, ms);
}

void ViewScreen::drawPanes(Screen& s, std::vector<Pane>& panes, int ox, int oy, uint64_t ms) {
    for (auto& p : panes) {
        if (!p.visible) continue;
        const int x = ox + p.rect.x, y = oy + p.rect.y;
        if (p.sprite && p.sprite->frames) {
            const uint64_t delay = p.sprite->fps ? 1000 / p.sprite->fps : 100;
            const uint32_t frame = uint32_t((ms / delay) % p.sprite->frames);
            if (auto* img = assets_->image("Main", p.sprite->firstImage + frame)) s.blit(*img, x, y);
        } else if (p.button) {
            const ButtonDef& b = *p.button;
            if (auto* img = assets_->image("Main", b.image)) s.blit(*img, x, y);
            bool bold = false;
            const Font& font = assets_->fonts().byId(b.font, &bold);
            const std::string& text = assets_->strings().get(b.strList, b.strIndex);
            int tx = x + b.anchorX;
            if (b.align == 1) tx -= font.measure(text, bold) / 2;
            font.draw(s, text, tx, y + b.anchorY, p.id == hover_ ? b.hoverColor : b.color, bold);
        } else if (p.label) {
            if (auto it = labelText_.find(p.id); it != labelText_.end()) {
                bool bold = false;
                const Font& font = assets_->fonts().byId(p.label->font, &bold);
                int tx = x;
                if (p.label->align == 1) tx += (p.rect.w - font.measure(it->second, bold)) / 2;
                font.draw(s, it->second, tx, y + font.ascent(bold), uint8_t(p.label->a), bold);
            }
        }
        drawPanes(s, p.children, x, y, ms);
    }
}

uint32_t ViewScreen::hit(std::vector<Pane>& panes, int ox, int oy, int gx, int gy) {
    for (auto it = panes.rbegin(); it != panes.rend(); ++it) {
        Pane& p = *it;
        if (!p.visible) continue;
        const int x = ox + p.rect.x, y = oy + p.rect.y;
        if (uint32_t c = hit(p.children, x, y, gx, gy)) return c;
        if (p.button && p.enabled && Rect{x, y, p.rect.w, p.rect.h}.contains(gx, gy)) return p.id;
    }
    return 0;
}

uint32_t ViewScreen::buttonAt(int gx, int gy) { return hit(view_.panes, view_.rect.x, view_.rect.y, gx, gy); }

void ViewScreen::drawDebug(SDL_Renderer* r, const Screen& screen, float ts) {
    debugPanes(r, screen.gameRect(), view_.panes, view_.rect.x, view_.rect.y, ts);
}

void ViewScreen::debugPanes(SDL_Renderer* r, const SDL_FRect& a, std::vector<Pane>& panes, int ox, int oy, float ts) {
    const float sx = a.w / Screen::kWidth, sy = a.h / Screen::kHeight;
    for (auto& p : panes) {
        const int x = ox + p.rect.x, y = oy + p.rect.y;
        const SDL_FRect rc{a.x + x * sx, a.y + y * sy, p.rect.w * sx, p.rect.h * sy};
        // colour by kind: buttons green, sprites cyan, labels yellow, containers magenta, other red
        if (p.button) SDL_SetRenderDrawColor(r, 80, 255, 80, 255);
        else if (p.sprite) SDL_SetRenderDrawColor(r, 80, 220, 255, 255);
        else if (p.label) SDL_SetRenderDrawColor(r, 255, 230, 60, 255);
        else if (!p.children.empty()) SDL_SetRenderDrawColor(r, 255, 80, 255, 255);
        else SDL_SetRenderDrawColor(r, 255, 80, 60, 255);
        if (!p.visible) SDL_SetRenderDrawColor(r, 120, 120, 120, 255);
        SDL_RenderRect(r, &rc);
        char buf[32];
        std::snprintf(buf, sizeof buf, "%d:%u", p.cls, p.id);
        SDL_SetRenderScale(r, ts, ts);
        SDL_RenderDebugText(r, (rc.x + 2) / ts, (rc.y + 2) / ts, buf);
        SDL_SetRenderScale(r, 1, 1);
        debugPanes(r, a, p.children, x, y, ts);
    }
}

}  // namespace pax
