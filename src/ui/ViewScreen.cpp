#include "ui/ViewScreen.h"

#include <algorithm>
#include <string>
#include <utility>
#include <cstdio>

namespace pax {

bool ViewScreen::load(Assets& assets, uint32_t viewId, int paletteIndex, std::string* err, uint32_t background) {
    assets_ = &assets;
    paletteIndex_ = paletteIndex;
    auto v = LoadView(assets.viewData(), viewId, err);
    if (!v) return false;
    view_ = std::move(*v);
    if (background) view_.background = background;
    pictures_.clear();
    custom_.clear();
    hover_ = 0;
    labelText_.clear();
    anims_.clear();
    return true;
}

void ViewScreen::setPicture(uint32_t id, const std::string& archive, uint32_t image) { pictures_[id] = {archive, image}; }

void ViewScreen::setChecked(uint32_t id, bool on) {
    if (Pane* p = FindPane(view_.panes, id); p && p->checkbox) p->checkbox->checked = on;
}

bool ViewScreen::checked(uint32_t id) {
    Pane* p = FindPane(view_.panes, id);
    return p && p->checkbox && p->checkbox->checked;
}

void ViewScreen::setHover(uint32_t id) {
    if (id == hover_) return;
    hover_ = id;
    iconFrame_ = 0;
    iconLast_ = now_;
}

void ViewScreen::setVisible(uint32_t id, bool v) {
    if (Pane* p = FindPane(view_.panes, id)) p->visible = v;
}

void ViewScreen::setEnabled(uint32_t id, bool e) {
    if (Pane* p = FindPane(view_.panes, id)) p->enabled = e;
}

// ---- sprite runtime -------------------------------------------------------------------------

void ViewScreen::play(uint32_t id, int start, bool loop) {
    Anim& a = anims_[id];
    a.seq = ++playSeq_;
    a.frame = start;
    a.playing = true;
    a.reverse = false;
    a.loop = loop;
    a.last = now_;
}

void ViewScreen::playReverse(uint32_t id, int start, bool loop) {
    Pane* p = FindPane(view_.panes, id);
    const int frames = p && p->sprite ? int(p->sprite->frames) : 1;
    Anim& a = anims_[id];
    a.seq = ++playSeq_;
    a.frame = start == 0 ? frames - 1 : start;  // FUN_00409af0: 0 means "from the last frame"
    a.playing = true;
    a.reverse = true;
    a.loop = loop;
    a.last = now_;
}

int ViewScreen::frame(uint32_t id) const {
    auto it = anims_.find(id);
    return it == anims_.end() ? 0 : it->second.frame;
}

std::vector<uint32_t> ViewScreen::update(uint64_t ms) {
    now_ = ms;
    if (spinPane_ && (spinPressedPart_ == 1 || spinPressedPart_ == 2) && spinPart_ == spinPressedPart_ &&
        ms - spinLast_ >= spinDelay_) {
        spinLast_ = ms;
        spinDelay_ = 25;
        if (Pane* p = FindPane(view_.panes, spinPane_)) spinStep(*p, spinPressedPart_);
    }
    if (hover_) {  // FUN_00409500
        if (Pane* p = FindPane(view_.panes, hover_); p && p->icon) {
            while (ms - iconLast_ >= kIconFrameMs) {
                iconLast_ += kIconFrameMs;
                if (++iconFrame_ >= p->icon->frames) iconFrame_ = 0;
            }
        }
    }
    std::vector<uint32_t> done;
    for (auto& [id, a] : anims_) {
        if (!a.playing) continue;
        Pane* p = FindPane(view_.panes, id);
        if (!p || !p->sprite || !p->sprite->frames) { a.playing = false; continue; }
        const int frames = int(p->sprite->frames);
        const uint64_t delay = p->sprite->fps ? 1000 / p->sprite->fps : 100;
        // FUN_00409b40 advances one frame per tick once the delay has elapsed.
        while (a.playing && ms - a.last >= delay) {
            a.last += delay;
            if (!a.reverse) {
                if (++a.frame >= frames) {
                    if (a.loop) a.frame = 0;
                    else { a.frame = frames - 1; a.playing = false; done.push_back(id); }
                }
            } else if (--a.frame < 0) {
                if (a.loop) a.frame = frames - 1;
                else { a.frame = 0; a.playing = false; done.push_back(id); }
            }
        }
    }
    return done;
}

// ---- drawing --------------------------------------------------------------------------------

void ViewScreen::draw(Screen& s, uint64_t ms) {
    now_ = ms;
    s.setPalette(assets_->palette(paletteIndex_));
    s.clear(0);
    if (auto* bg = assets_->image("Main", view_.background)) s.blit(*bg, view_.rect.x, view_.rect.y);
    pending_.clear();
    drawPanes(s, view_.panes, view_.rect.x, view_.rect.y, ms);
    // Sprites that have been played are drawn last, most recently started on top: the original only
    // redraws a sprite's own pane when its frame changes, so an animating sprite is never covered by
    // an overlapping neighbour (the species tubes overlap).
    std::sort(pending_.begin(), pending_.end(), [](auto& a, auto& b) { return a.seq < b.seq; });
    for (auto& p : pending_)
        if (auto* img = assets_->image("Main", p.image)) s.blit(*img, p.x, p.y);
}

void ViewScreen::drawText(Screen& s, const Pane& p, int x, int y, const std::string& text) {
    // 8028 (single line, centred) / 8024 (word-wrapped box): font and colour fields of these classes
    // are not decoded yet, so pft10 in palette white is used. TODO: reverse their draw methods.
    const Font& font = assets_->fonts().byId(1);
    const uint8_t color = 255;
    if (p.cls == 8028) {
        font.draw(s, text, x + (p.rect.w - font.measure(text)) / 2, y + (p.rect.h + font.ascent()) / 2, color);
        return;
    }
    int line = y + font.ascent() + 2;
    std::string cur;
    size_t i = 0;
    while (i <= text.size()) {
        size_t j = text.find(' ', i);
        if (j == std::string::npos) j = text.size();
        std::string word = text.substr(i, j - i);
        std::string next = cur.empty() ? word : cur + " " + word;
        if (!cur.empty() && font.measure(next) > p.rect.w - 8) {
            font.draw(s, cur, x + 4, line, color);
            line += font.height();
            cur = word;
        } else {
            cur = next;
        }
        i = j + 1;
    }
    if (!cur.empty() && line < y + p.rect.h) font.draw(s, cur, x + 4, line, color);
}

void ViewScreen::drawPanes(Screen& s, std::vector<Pane>& panes, int ox, int oy, uint64_t ms) {
    for (auto& p : panes) {
        if (!p.visible) continue;
        const int x = ox + p.rect.x, y = oy + p.rect.y;
        if (p.groupPicture)
            if (auto* img = assets_->image("Main", p.groupPicture)) s.blit(*img, x, y);
        if (p.sprite && p.sprite->frames) {
            // A sprite resting on frame 0 that has never moved is not drawn: frame 0 is a snapshot of
            // the background (mean colour difference ~7/765), and drawing it would cover neighbours.
            auto it = anims_.find(p.id);
            if (it != anims_.end() && (it->second.playing || it->second.frame != 0))
                pending_.push_back({it->second.seq, x, y, p.sprite->firstImage + uint32_t(it->second.imageOffset + it->second.frame)});
        } else if (auto cd = custom_.find(p.id); cd != custom_.end()) {
            cd->second(s, p, x, y);
        } else if (p.caption) {
            drawCaption(s, p, x, y);
        } else if (p.checkbox) {
            drawCheckbox(s, p, x, y);
        } else if (auto pic = pictures_.find(p.id); pic != pictures_.end()) {
            if (auto* img = assets_->image(pic->second.first, pic->second.second)) s.blit(*img, x, y);
        } else if (p.readout) {
            if (auto t = labelText_.find(p.id); t != labelText_.end()) drawReadout(s, p, x, y, t->second);
        } else if (p.spin) {
            drawSpin(s, p, x, y);
        } else if (p.icon) {  // FUN_00409560
            const bool down = pressed_ == p.id && hover_ == p.id;
            if (auto* img = assets_->image("Main", p.button->image + (down ? 100 : 0))) s.blit(*img, x, y);
            const int f = p.id == hover_ ? iconFrame_ : 0;
            if (auto* img = assets_->image("Main", p.icon->firstImage + uint32_t(f))) s.blit(*img, x + p.icon->x, y + p.icon->y);
        } else if (p.button) {
            const ButtonDef& b = *p.button;
            if (auto* img = assets_->image("Main", b.image)) s.blit(*img, x, y);
            bool bold = false;
            const Font& font = assets_->fonts().byId(b.font, &bold);
            const std::string& text = assets_->strings().get(b.strList, b.strIndex);
            int tx = x + b.anchorX;
            if (b.align == 1) tx -= font.measure(text, bold) / 2;
            font.draw(s, text, tx, y + b.anchorY, p.id == hover_ || b.hilite ? b.hoverColor : b.color, bold);
        } else if (auto it = labelText_.find(p.id); it != labelText_.end()) {
            if (p.label) {
                bool bold = false;
                const Font& font = assets_->fonts().byId(p.label->font, &bold);
                int tx = x;
                if (p.label->align == 1) tx += (p.rect.w - font.measure(it->second, bold)) / 2;
                font.draw(s, it->second, tx, y + font.ascent(bold), uint8_t(p.label->a), bold);
            } else {
                drawText(s, p, x, y, it->second);
            }
        }
        drawPanes(s, p.children, ox, oy, ms);  // child rects are in view coordinates, not the parent's
    }
}

void ViewScreen::drawCaption(Screen& s, const Pane& p, int x, int y) {
    const CaptionDef& c = *p.caption;
    const std::string& text = assets_->strings().get(c.strList, c.strIndex);
    const Font& font = assets_->fonts().byId(int(c.font));
    const bool bold = c.style & 1;
    const uint8_t color = p.enabled ? uint8_t(c.color) : 10;
    const int baseline = y + p.rect.h - (font.height() - font.ascent(bold));
    int tx = x;
    if (c.align == 1) tx = x + p.rect.w / 2 - font.measure(text, bold) / 2;
    else if (c.align == 2) tx = x + p.rect.w - font.measure(text, bold);
    if (c.style & 4) font.draw(s, text, tx + 1, baseline + 1, uint8_t(c.shadowColor), bold);
    font.draw(s, text, tx, baseline, color, bold);
}

void ViewScreen::drawSpin(Screen& s, const Pane& p, int x, int y) {
    const SpinDef& d = *p.spin;
    const bool live = p.id == spinPane_;
    const int pressed = live && spinPart_ == spinPressedPart_ ? spinPart_ : 0;
    auto img = [&](uint32_t id) { return assets_->image("Main", id); };
    const uint32_t off = p.enabled ? 0 : 200;
    const IndexedImage* l = img(d.leftImage + (pressed == 2 ? 100 : off));
    const IndexedImage* m = img(d.middleImage + off);
    if (!m) m = img(d.middleImage);
    const IndexedImage* r = img(d.rightImage + (pressed == 1 ? 100 : off));
    int cx = x;
    for (const IndexedImage* i : {l, m, r}) {
        if (!i) continue;
        s.blit(*i, cx, y);
        cx += i->width;
    }
    if (!p.enabled) return;
    const Font& font = assets_->fonts().byId(0x80);  // FUN_004640f0(0x80) → pft9
    std::string text = std::to_string(d.value);
    if (d.textList) text = assets_->strings().get(d.textList, uint32_t(d.value - d.min));  // FUN_0040ae50
    const int baseline = y + p.rect.h / 2 + font.height() / 2 - (font.height() - font.ascent()) + 1;
    font.draw(s, text, x + p.rect.w / 2 - font.measure(text) / 2, baseline, d.color);
}

// FUN_0040d380: box image (+100 when checked) then the label right of it, baseline = bottom - descent - 1.
void ViewScreen::drawCheckbox(Screen& s, const Pane& p, int x, int y) {
    const CheckboxDef& c = *p.checkbox;
    const bool on = c.checked && p.enabled;
    const IndexedImage* box = assets_->image("Main", c.image + (on ? 100 : 0));
    if (box) s.blit(*box, x, y);
    const std::string& text = assets_->strings().get(c.strList, c.strIndex);
    if (text.empty()) return;
    const Font& font = assets_->fonts().byId(c.font);
    const bool bold = c.style & 1;
    const uint8_t color = p.enabled ? (on ? c.checkedColor : c.color) : 10;
    const int baseline = y + p.rect.h - (font.height() - font.ascent(bold)) - 1;
    font.draw(s, text, x + (box ? box->width : 0) + 1, baseline, color, bold);
}

void ViewScreen::drawReadout(Screen& s, const Pane& p, int x, int y, const std::string& text) {
    const ReadoutDef& r = *p.readout;
    const Font& font = assets_->fonts().byId(int(r.font));
    const bool bold = r.style & 1;
    const int w = font.measure(text, bold);
    int tx = x;
    if (r.align == 1) tx = x + p.rect.w / 2 - w / 2;
    else if (r.align == 2) tx = x + p.rect.w - w;
    const int baseline = y + p.rect.h - (font.height() - font.ascent(bold));
    if (r.style & 4) font.draw(s, text, tx + 1, baseline + 1, uint8_t(r.shadowColor), bold);
    font.draw(s, text, tx, baseline, uint8_t(r.color), bold);
}

Pane* ViewScreen::checkboxAt(std::vector<Pane>& panes, int ox, int oy, int gx, int gy) {
    for (auto it = panes.rbegin(); it != panes.rend(); ++it) {
        Pane& p = *it;
        if (!p.visible) continue;
        const int x = ox + p.rect.x, y = oy + p.rect.y;
        if (Pane* c = checkboxAt(p.children, ox, oy, gx, gy)) return c;
        if (p.checkbox && p.enabled && Rect{x, y, p.rect.w, p.rect.h}.contains(gx, gy)) return &p;
    }
    return nullptr;
}

// ---- hit testing ----------------------------------------------------------------------------

uint32_t ViewScreen::hit(std::vector<Pane>& panes, int ox, int oy, int gx, int gy) {
    for (auto it = panes.rbegin(); it != panes.rend(); ++it) {
        Pane& p = *it;
        if (!p.visible) continue;
        const int x = ox + p.rect.x, y = oy + p.rect.y;
        if (uint32_t c = hit(p.children, ox, oy, gx, gy)) return c;
        if (!p.button || !p.enabled || !Rect{x, y, p.rect.w, p.rect.h}.contains(gx, gy)) continue;
        if (!p.icon) return p.id;
        // FUN_00409450: the picture's opaque pixels, or the icon's when there is no picture.
        if (assets_->image("Main", p.button->image) ? opaqueAt(p.button->image, gx - x, gy - y)
                                                    : opaqueAt(p.icon->firstImage, gx - x - p.icon->x, gy - y - p.icon->y))
            return p.id;
    }
    return 0;
}

bool ViewScreen::opaqueAt(uint32_t image, int px, int py) {
    const IndexedImage* img = assets_->image("Main", image);
    if (!img || px < 0 || py < 0 || px >= img->width || py >= img->height) return false;
    return img->pixels[size_t(py) * size_t(img->width) + size_t(px)] != kTransparentIndex;
}

uint32_t ViewScreen::buttonAt(int gx, int gy) { return hit(view_.panes, view_.rect.x, view_.rect.y, gx, gy); }

Pane* ViewScreen::paneAt(std::vector<Pane>& panes, int ox, int oy, int gx, int gy, Rect* abs) {
    for (auto it = panes.rbegin(); it != panes.rend(); ++it) {
        Pane& p = *it;
        if (!p.visible) continue;
        const int x = ox + p.rect.x, y = oy + p.rect.y;
        if (Pane* c = paneAt(p.children, ox, oy, gx, gy, abs)) return c;
        if (p.spin && p.enabled && Rect{x, y, p.rect.w, p.rect.h}.contains(gx, gy)) {
            *abs = {x, y, p.rect.w, p.rect.h};
            return &p;
        }
    }
    return nullptr;
}

SpinDef* ViewScreen::spin(uint32_t id) {
    Pane* p = FindPane(view_.panes, id);
    return p && p->spin ? &*p->spin : nullptr;
}

// Part layout from FUN_0040a910: [left image][middle image][right image] from the pane's left edge.
int ViewScreen::spinPart(const Pane& p, int px, int py) const {
    const SpinDef& s = *p.spin;
    auto w = [&](uint32_t id) { const IndexedImage* i = assets_->image("Main", id); return i ? i->width : 0; };
    auto h = [&](uint32_t id) { const IndexedImage* i = assets_->image("Main", id); return i ? i->height : 0; };
    const int l = w(s.leftImage), m = w(s.middleImage), r = w(s.rightImage);
    if (px >= 0 && px < l && py >= 0 && py < h(s.leftImage)) return 2;
    if (px >= l + m && px < l + m + r && py >= 0 && py < h(s.rightImage)) return 1;
    if (px >= l && px < l + m && py >= 0 && py < h(s.middleImage)) return 5;
    return 0;
}

void ViewScreen::spinStep(Pane& p, int part) {
    SpinDef& s = *p.spin;
    if (part == 1 && s.value < s.max) {
        ++s.value;
        if (sound_ && s.sound) sound_->play(int(s.sound));
        messages_.push_back(p.id);
    } else if (part == 2 && s.value > s.min) {
        --s.value;
        if (sound_ && s.sound) sound_->play(int(s.sound) + 100);
        messages_.push_back(p.id);
    }
}

void ViewScreen::mouseDrag(int gx, int gy) {
    if (!spinPane_) return;
    Pane* p = FindPane(view_.panes, spinPane_);
    if (!p || !p->spin) return;
    SpinDef& s = *p->spin;
    if (spinPressedPart_ == 5) {  // drag the value horizontally, one step per pixel
        const int v = std::clamp(dragStartValue_ + (gx - dragStartX_), s.min, s.max);
        if (v != s.value) {
            if (sound_ && s.sound) sound_->play(int(s.sound) + (v > s.value ? 0 : 100));
            s.value = v;
            messages_.push_back(p->id);
        }
        return;
    }
    Rect abs;
    Pane* under = paneAt(view_.panes, view_.rect.x, view_.rect.y, gx, gy, &abs);
    spinPart_ = under == p ? spinPart(*p, gx - abs.x, gy - abs.y) : 0;
}

void ViewScreen::mouseDown(int gx, int gy) {
    if (Pane* cb = checkboxAt(view_.panes, view_.rect.x, view_.rect.y, gx, gy)) {
        if (sound_ && cb->checkbox->sound) sound_->play(int(cb->checkbox->sound));
        cb->checkbox->checked = !cb->checkbox->checked;
        messages_.push_back(cb->id);
        return;
    }
    Rect abs;
    if (Pane* sp = paneAt(view_.panes, view_.rect.x, view_.rect.y, gx, gy, &abs)) {
        const int part = spinPart(*sp, gx - abs.x, gy - abs.y);
        if (part) {
            spinPane_ = sp->id;
            spinPart_ = spinPressedPart_ = part;
            spinLast_ = now_;
            spinDelay_ = 500;  // first repeat after 500 ms, then every 25 ms
            if (part == 5) { dragStartX_ = gx; dragStartValue_ = sp->spin->value; }
            else spinStep(*sp, part);
            return;
        }
    }
    pressed_ = buttonAt(gx, gy);
    if (!pressed_ || !sound_) return;
    if (Pane* p = FindPane(view_.panes, pressed_); p && p->button && p->button->sound)
        sound_->play(int(p->button->sound));
}

uint32_t ViewScreen::mouseUp(int gx, int gy) {
    if (spinPane_) {
        spinPane_ = 0;
        spinPart_ = spinPressedPart_ = 0;
        return 0;
    }
    const uint32_t id = pressed_;
    pressed_ = 0;
    if (!id || buttonAt(gx, gy) != id) return 0;
    if (Pane* p = FindPane(view_.panes, id); sound_ && p && p->button && p->button->sound)
        sound_->play(int(p->button->sound) + 100);
    return id;
}

uint32_t ViewScreen::hotspot(std::vector<Pane>& panes, int ox, int oy, int gx, int gy) {
    for (auto it = panes.rbegin(); it != panes.rend(); ++it) {
        Pane& p = *it;
        const int x = ox + p.rect.x, y = oy + p.rect.y;
        if (uint32_t c = hotspot(p.children, ox, oy, gx, gy)) return c;
        // Hotspots are invisible by design (they draw nothing) but still track the mouse.
        if (p.cls == 8021 && p.enabled && Rect{x, y, p.rect.w, p.rect.h}.contains(gx, gy)) return p.id;
    }
    return 0;
}

uint32_t ViewScreen::hotspotAt(int gx, int gy) { return hotspot(view_.panes, view_.rect.x, view_.rect.y, gx, gy); }

// ---- debug overlay --------------------------------------------------------------------------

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
        debugPanes(r, a, p.children, ox, oy, ts);
    }
}

}  // namespace pax
