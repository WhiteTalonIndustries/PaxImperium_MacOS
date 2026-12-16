#include "ui/SpeciesScreen.h"

namespace pax {

namespace {
constexpr uint32_t kHotspot0 = 11010;  // 0x2b02: 8 invisible hover regions over the tubes
constexpr uint32_t kTube0 = 11020;     // 0x2b0c: tube animations (glass drains / refills)
constexpr uint32_t kCentre0 = 11030;   // 0x2b16: species stepping out to the centre
constexpr uint32_t kName = 11100, kDescription = 11101;
constexpr uint32_t kAccept = 11800, kCancel = 11801;
// Sounds (FUN_00485940 ids; see SoundTable.inc). The 8 tubes share 5 positional sounds
// (far-left, left, middle, right, far-right): g = i - (i>0) - (i>3) - (i>6).
constexpr int kSelect = 20000, kFrontLock = 20100, kReturn = 20200, kBackLock = 20300, kAmbience = 45000;
int Pos(int i) { return i - (i > 0) - (i > 3) - (i > 6); }
}  // namespace

bool SpeciesScreen::init(Assets& assets, Sound* sound) {
    assets_ = &assets;
    sound_ = sound;
    if (!view_.load(assets, 11000, 3)) return false;  // FUN_004882e0
    view_.setSound(sound);
    if (sound_) ambience_ = sound_->play(kAmbience, true);  // FUN_00488530: FUN_00485940(45000, 1)
    sel_ = -1;
    state_ = 0;
    tube_ = centre_ = 0;
    select(0);  // FUN_00488530 → FUN_00488c10(this, 0x2b02)
    return true;
}

void SpeciesScreen::leave() {
    if (sound_ && ambience_) sound_->stop(ambience_);
    ambience_ = 0;
}

void SpeciesScreen::select(int i) {
    if (i == sel_) return;
    if (sel_ >= 0) view_.setEnabled(kHotspot0 + sel_, true);
    const int prev = sel_;
    sel_ = i;
    switch (state_) {
        case 5:  // tube refilling: if it is the newly chosen tube, just drain it again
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
        case 1:  // tube still draining: refill it from where it is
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

void SpeciesScreen::finished(uint32_t id) {
    switch (state_) {
        case 1:  // tube drained → species steps out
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
        case 4:  // species back in the tube → refill the tube
            state_ = 5;
            view_.playReverse(tube_, 0, false);
            break;
        case 5:  // tube refilled → start the newly selected one
            sfx(kBackLock + Pos(int(id - kTube0)));
            state_ = 1;
            tube_ = kTube0 + uint32_t(sel_);
            view_.play(tube_, 0, false);
            sfx(kSelect + Pos(sel_));
            break;
    }
}

void SpeciesScreen::showInfo() {
    const auto& sp = assets_->species();
    if (sel_ < 0 || sel_ >= int(sp.size())) return;
    view_.setLabelText(kName, sp[sel_].name);
    view_.setLabelText(kDescription, sp[sel_].description);
}

void SpeciesScreen::clearInfo() {
    view_.clearLabelText(kName);
    view_.clearLabelText(kDescription);
}

void SpeciesScreen::mouseMove(int gx, int gy) {
    view_.setHover(view_.buttonAt(gx, gy));
    const uint32_t h = view_.hotspotAt(gx, gy);
    if (h && h != lastHotspot_) select(int(h - kHotspot0));  // hotspot broadcasts on mouse enter
    lastHotspot_ = h;
}

SpeciesScreen::Action SpeciesScreen::mouseUp(int gx, int gy) {
    switch (view_.mouseUp(gx, gy)) {
        case kCancel: return Action::Back;
        case kAccept: return Action::Accept;
    }
    return Action::None;
}

void SpeciesScreen::update(uint64_t ms) {
    for (uint32_t id : view_.update(ms)) finished(id);
}

}  // namespace pax
