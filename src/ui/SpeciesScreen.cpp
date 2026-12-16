#include "ui/SpeciesScreen.h"

namespace pax {

namespace {
constexpr uint32_t kHotspot0 = 11010;  // 0x2b02: 8 invisible hover regions over the tubes
constexpr uint32_t kTube0 = 11020;     // 0x2b0c: tube animations
constexpr uint32_t kCentre0 = 11030;   // 0x2b16: species stepping out to the centre
constexpr uint32_t kHologram = 11038;  // 0x2b1e: centre figure for custom species
constexpr uint32_t kName = 11100, kDescription = 11101;
constexpr uint32_t kPrev = 11102, kNext = 11103, kDelete = 11104, kDesign = 11105;
constexpr uint32_t kAccept = 11800, kCancel = 11801, kStock = 11802, kCustom = 11803;
// Sounds (FUN_00485940 ids; see SoundTable.inc). The 8 tubes share 5 positional sounds
// (far-left, left, middle, right, far-right): g = i - (i>0) - (i>3) - (i>6).
constexpr int kSelect = 20000, kFrontLock = 20100, kReturn = 20200, kBackLock = 20300, kAmbience = 45000;
int Pos(int i) { return i - (i > 0) - (i > 3) - (i > 6); }
}  // namespace

bool SpeciesScreen::init(Assets& assets, Sound* sound, const std::string& specDataPath) {
    assets_ = &assets;
    sound_ = sound;
    if (!view_.load(assets, 11000, 3, nullptr, 11000)) return false;  // FUN_004882e0
    view_.setSound(sound);
    if (sound_) ambience_ = sound_->play(kAmbience, true);  // FUN_00488530: FUN_00485940(45000, 1)
    specPath_ = specDataPath;
    customs_ = SpeciesDesign::LoadSpecData(specPath_);    // FUN_004892c0
    sel_ = -1;
    state_ = 0;
    tube_ = centre_ = 0;
    cur_ = 0;
    custom_ = false;
    updateButtons();
    select(0);  // FUN_00488530 → FUN_00488c10(this, 0x2b02)
    return true;
}

void SpeciesScreen::leave() {
    if (sound_ && ambience_) sound_->stop(ambience_);
    ambience_ = 0;
}

void SpeciesScreen::updateButtons() {
    // Stock/Custom behave as a pair of radio buttons (FUN_0040c550); Custom needs saved designs.
    if (Pane* p = FindPane(view_.view().panes, kStock); p && p->button) p->button->hilite = !custom_;
    if (Pane* p = FindPane(view_.view().panes, kCustom); p && p->button) p->button->hilite = custom_;
    view_.setEnabled(kCustom, !customs_.empty());
    view_.setEnabled(kDelete, custom_ && !customs_.empty());
}

SpeciesDesign SpeciesScreen::chosen() const {
    if (custom_ && cur_ >= 0 && cur_ < int(customs_.size())) return customs_[cur_];
    const auto& sp = assets_->species();
    return sel_ >= 0 && sel_ < int(sp.size()) ? sp[sel_] : SpeciesDesign{};
}

void SpeciesScreen::select(int i) {
    if (i == sel_) return;
    if (sel_ >= 0) view_.setEnabled(kHotspot0 + sel_, true);
    const int prev = sel_;
    sel_ = i;
    switch (state_) {
        case 5:  // tube refilling: if it is the newly chosen tube, just drop it again
            if (tube_ == kTube0 + uint32_t(i)) {
                state_ = 1;
                view_.play(tube_, view_.frame(tube_), false);
            }
            break;
        case 3:  // species shown: send it back
            sfx(kReturn + Pos(prev));
            state_ = 4;
            view_.playReverse(centre_, 0, false);
            clearInfo();
            break;
        case 1:  // tube still dropping: bring it back from where it is
            state_ = 5;
            view_.playReverse(tube_, view_.frame(tube_), false);
            break;
        case 2:  // species still stepping out: walk it back from where it is
            state_ = 4;
            view_.playReverse(centre_, view_.frame(centre_), false);
            break;
        case 0:
            state_ = 1;
            tube_ = kTube0 + uint32_t(i);
            view_.play(tube_, 0, false);
            sfx(kSelect + Pos(prev < 0 ? 0 : prev));  // the original uses the previous index here
            break;
    }
}

void SpeciesScreen::showCustomDisplay(bool on) {  // FUN_00488a50
    if (on) {
        for (int i = 0; i < 8; ++i) {  // tubes return to rest and are not drawn
            view_.setVisible(kTube0 + i, false);
            view_.setEnabled(kTube0 + i, false);
        }
        if (centre_) { view_.setVisible(centre_, false); view_.setEnabled(centre_, false); }
        centre_ = kHologram;
        view_.setVisible(centre_, true);
        view_.setEnabled(centre_, true);
        state_ = 6;
        view_.play(centre_, 0, false);
        return;
    }
    custom_ = false;
    for (int i = 0; i < 8; ++i) {
        view_.setVisible(kTube0 + i, true);
        view_.setEnabled(kTube0 + i, true);
        view_.resetSprite(kTube0 + i);
    }
    clearInfo();
    if (centre_) { view_.setVisible(centre_, false); view_.setEnabled(centre_, false); }
    centre_ = 0;
    state_ = 0;
    const int s = sel_ < 0 ? 0 : sel_;
    sel_ = -1;
    select(s);
}

void SpeciesScreen::customMode(bool on) {  // FUN_00488850
    if (custom_ == on || (on && customs_.empty())) return;
    if (on) {
        custom_ = true;
        for (int i = 0; i < 8; ++i) view_.setEnabled(kHotspot0 + i, false);
        clearInfo();
        switch (state_) {
            case 3: state_ = 4; view_.playReverse(centre_, 0, false); break;
            case 2: state_ = 4; view_.playReverse(centre_, view_.frame(centre_), false); break;
            case 1: state_ = 5; view_.playReverse(tube_, view_.frame(tube_), false); break;
            case 0: showCustomDisplay(true); break;
        }
    } else {
        custom_ = false;
        for (int i = 0; i < 8; ++i) view_.setEnabled(kHotspot0 + i, true);
        clearInfo();
        if (state_ == 7) view_.playReverse(centre_, 0, false);
        else if (state_ == 6) view_.playReverse(centre_, view_.frame(centre_), false);
        state_ = 8;
    }
    updateButtons();
}

void SpeciesScreen::finished(uint32_t id) {
    switch (state_) {
        case 1:  // tube dropped → species steps out
            if (centre_) { view_.setVisible(centre_, false); view_.setEnabled(centre_, false); }
            view_.setEnabled(kHotspot0 + sel_, false);
            centre_ = kCentre0 + uint32_t(sel_);
            view_.setVisible(centre_, true);
            view_.setEnabled(centre_, true);
            view_.play(centre_, 0, false);
            state_ = 2;
            break;
        case 2:  // species in place → show name and description
            sfx(kFrontLock);
            state_ = 3;
            showInfo();
            break;
        case 4:  // species back in the tube → bring the tube back
            state_ = 5;
            view_.playReverse(tube_, 0, false);
            break;
        case 5:  // tube back: start the newly selected one, or switch to custom display
            sfx(kBackLock + Pos(int(id - kTube0)));
            if (custom_) {
                state_ = 0;
                showCustomDisplay(true);
                break;
            }
            state_ = 1;
            tube_ = kTube0 + uint32_t(sel_);
            view_.play(tube_, 0, false);
            sfx(kSelect + Pos(sel_));
            break;
        case 6:  // hologram in place → show the custom species
            if (custom_) {
                sfx(kFrontLock);
                state_ = 7;
                showInfo();
            }
            break;
        case 8:  // hologram gone
            if (!custom_) showCustomDisplay(false);
            else {
                state_ = 0;
                showCustomDisplay(true);
            }
            break;
    }
}

void SpeciesScreen::showInfo() {
    if (custom_) {
        if (cur_ < 0 || cur_ >= int(customs_.size())) return;
        view_.setLabelText(kName, customs_[cur_].name);
        view_.setLabelText(kDescription, customs_[cur_].description);
        return;
    }
    const auto& sp = assets_->species();
    if (sel_ < 0 || sel_ >= int(sp.size())) return;
    view_.setLabelText(kName, sp[sel_].name);
    view_.setLabelText(kDescription, sp[sel_].description);
}

void SpeciesScreen::clearInfo() {
    view_.clearLabelText(kName);
    view_.clearLabelText(kDescription);
}

void SpeciesScreen::cycle(bool next) {  // FUN_004891c0
    if (!custom_) {
        int s = (sel_ < 0 ? 0 : sel_) + (next ? 1 : -1);
        if (s < 0) s = 7;
        if (s > 7) s = 0;
        select(s);
        return;
    }
    const int n = int(customs_.size());
    if (n == 0) return;
    const int c = (cur_ + (next ? 1 : -1) + n) % n;
    if (c != cur_) {
        cur_ = c;
        if (state_ == 7) showInfo();
    }
}

void SpeciesScreen::deleteCurrent() {  // FUN_00489580
    if (!custom_ || cur_ < 0 || cur_ >= int(customs_.size())) return;
    customs_.erase(customs_.begin() + cur_);
    SpeciesDesign::SaveSpecData(specPath_, customs_);
    if (cur_ >= int(customs_.size())) cur_ = std::max(0, int(customs_.size()) - 1);
    if (customs_.empty()) customMode(false);
    else if (state_ == 7) showInfo();
    updateButtons();
}

void SpeciesScreen::mouseMove(int gx, int gy) {
    view_.setHover(view_.buttonAt(gx, gy));
    const uint32_t h = view_.hotspotAt(gx, gy);
    if (h && h != lastHotspot_) select(int(h - kHotspot0));  // hotspot broadcasts on mouse enter
    lastHotspot_ = h;
}

SpeciesScreen::Action SpeciesScreen::mouseUp(int gx, int gy) {
    switch (view_.mouseUp(gx, gy)) {  // listener FUN_00488610
        case kCancel: return Action::Back;
        case kAccept: return (custom_ ? state_ == 7 : sel_ >= 0) ? Action::Accept : Action::None;
        case kDesign: return Action::Design;
        case kStock: customMode(false); break;
        case kCustom: customMode(true); break;
        case kPrev: cycle(false); break;
        case kNext: cycle(true); break;
        case kDelete: deleteCurrent(); break;
    }
    return Action::None;
}

void SpeciesScreen::update(uint64_t ms) {
    for (uint32_t id : view_.update(ms)) finished(id);
}

}  // namespace pax
