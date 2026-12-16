#include "ui/DesignerScreen.h"

#include <SDL3/SDL_keycode.h>

#include <algorithm>

namespace pax {

namespace {
using SD = SpeciesDesign;
constexpr uint32_t kCancel = 11301, kClear = 11302, kAccept = 11303, kPortraitPrev = 11304, kPortraitNext = 11305;
constexpr uint32_t kAtm0 = 11306, kPhys0 = 11310, kCult0 = 11315;   // checkboxes (0x2c2a..0x2c39)
constexpr uint32_t kChar0 = 11322, kRes0 = 11327;                   // spinners (0x2c3a..0x2c43)
constexpr uint32_t kTemp0 = 11332;                                  // VERY HOT..VERY COLD (0x2c44..0x2c49)
constexpr uint32_t kName = 11341, kDescription = 11342;             // edit fields (0x2c4d/0x2c4e)
constexpr uint32_t kSpent = 11343, kRemaining = 11344;              // readouts (0x2c4f/0x2c50)
constexpr uint32_t kResCost0 = 11345, kCharCost0 = 11438;           // per-row readouts (0x2c51.., 0x2cae..)
constexpr uint32_t kPortrait = 11351, kTempMarker = 11352;          // pictures (0x2c57/0x2c58)
constexpr uint32_t kCostHeader = 11418, kAtmCost0 = 11434;          // "COST", "0 1 2 3" (0x2c9a, 0x2caa..)
constexpr int kPortraits = 18;
constexpr int kNameMax = 11, kDescriptionMax = 512;  // 8017 records' first field
}  // namespace

bool DesignerScreen::init(Assets& assets, Sound* sound, const SpeciesDesign& templ, int editing) {
    assets_ = &assets;
    sound_ = sound;
    if (!view_.load(assets, 11300, 4, nullptr, 25000)) return false;  // FUN_00486970
    view_.setSound(sound);
    d_ = templ;
    editing_ = editing;
    if (editing < 0) d_.name = "Unnamed";  // FUN_00486b80: STR# 100 index 3
    // FUN_00486df0: spinners show text, not numbers.
    for (int i = 0; i < SD::kCharacteristics; ++i)
        if (SpinDef* s = view_.spin(kChar0 + i)) s->textList = 11302;  // 50% .. 150%
    for (int i = 0; i < SD::kResearch; ++i)
        if (SpinDef* s = view_.spin(kRes0 + i)) s->textList = 11301;   // Low / Normal / High
    view_.setCustomDraw(kName, [this](Screen& s, const Pane& p, int x, int y) { drawField(s, p, x, y, d_.name, focus_ == kName); });
    view_.setCustomDraw(kDescription, [this](Screen& s, const Pane& p, int x, int y) {
        drawField(s, p, x, y, d_.description, focus_ == kDescription);
    });
    focus_ = kName;
    syncControls();
    refresh();
    return true;
}

void DesignerScreen::syncControls() {
    for (int i = 0; i < SD::kAtmospheres; ++i) view_.setChecked(kAtm0 + i, d_.atmosphere[i]);
    for (int i = 0; i < SD::kPhysical; ++i) view_.setChecked(kPhys0 + i, d_.physical[i]);
    for (int i = 0; i < SD::kCultural; ++i) view_.setChecked(kCult0 + i, d_.cultural[i]);
    for (int i = 0; i < SD::kCharacteristics; ++i)
        if (SpinDef* s = view_.spin(kChar0 + i)) s->value = d_.characteristics[i];
    for (int i = 0; i < SD::kResearch; ++i)
        if (SpinDef* s = view_.spin(kRes0 + i)) s->value = d_.research[i];
    d_.portrait = std::clamp(d_.portrait, 0, kPortraits - 1);
}

bool DesignerScreen::canAccept() const {
    return d_.cost() <= SD::kMaxPoints && !d_.name.empty() && !d_.description.empty();  // FUN_00487ff0
}

void DesignerScreen::refresh() {
    // FUN_00487a90: points and per-row cost readouts.
    view_.setLabelText(kSpent, std::to_string(d_.cost()));
    view_.setLabelText(kRemaining, std::to_string(d_.pointsRemaining()));
    for (int i = 0; i < SD::kResearch; ++i) view_.setLabelText(kResCost0 + i, std::to_string(d_.research[i]));
    for (int i = 0; i < SD::kCharacteristics; ++i)
        view_.setLabelText(kCharCost0 + i, std::to_string(d_.characteristics[i]));
    // Atmosphere cost column "0 1 2 3": the entry for the current count is highlighted (0x12 vs 0x38).
    int n = 0;
    if (!d_.physical[SD::Anaerobic])
        for (bool a : d_.atmosphere) n += a;
    const int lit = n <= 1 ? 0 : n - 1;
    for (int i = 0; i < 4; ++i)
        if (Pane* p = FindPane(view_.view().panes, kAtmCost0 + i); p && p->caption) p->caption->color = i == lit ? 0x12 : 0x38;

    // FUN_00487780: temperature marker x = 0x18b + (temperature + 75) * 0.6; hidden for subterranean species.
    if (Pane* m = FindPane(view_.view().panes, kTempMarker)) {
        m->visible = !d_.physical[SD::Subterranean];
        m->rect.x = 0x18b + int((d_.temperature + 75) * 0.6);
    }
    view_.setPicture(kTempMarker, "Main", 25012);
    view_.setPicture(kPortrait, "Advisors", uint32_t((d_.portrait + 1) * 1000));  // FUN_00486ec0

    // FUN_00487ff0: anaerobic species need no atmosphere; subterranean ones ignore temperature.
    const bool anaerobic = d_.physical[SD::Anaerobic], subterranean = d_.physical[SD::Subterranean];
    for (int i = 0; i < SD::kAtmospheres; ++i) {
        view_.setVisible(kAtm0 + i, !anaerobic);
        view_.setEnabled(kAtm0 + i, !anaerobic);
    }
    for (int i = 0; i < 4; ++i) view_.setVisible(kAtmCost0 + i, !anaerobic);
    view_.setVisible(kCostHeader, !anaerobic);
    for (int i = 0; i < 6; ++i) view_.setEnabled(kTemp0 + i, !subterranean);
    view_.setEnabled(kAccept, canAccept());
    // Selected temperature button is shown hilited (FUN_00487000 → FUN_0040c550).
    for (int i = 0; i < 6; ++i)
        if (Pane* p = FindPane(view_.view().panes, kTemp0 + i); p && p->button)
            p->button->hilite = d_.temperature == SD::kTemperatures[i];
}

void DesignerScreen::handle(uint32_t m) {
    if (m >= kAtm0 && m < kAtm0 + SD::kAtmospheres) {  // FUN_00487350 + FUN_00487280
        const int i = int(m - kAtm0);
        d_.atmosphere[i] = view_.checked(m);
        if (std::none_of(d_.atmosphere.begin(), d_.atmosphere.end(), [](bool b) { return b; })) {
            static constexpr int kPartner[4] = {1, 0, 3, 2};  // CO2↔Methane, Oxygen↔Sulfur
            d_.atmosphere[kPartner[i]] = true;
            view_.setChecked(kAtm0 + kPartner[i], true);
        }
    } else if (m >= kPhys0 && m < kPhys0 + SD::kPhysical) {
        d_.physical[m - kPhys0] = view_.checked(m);
    } else if (m >= kCult0 && m < kCult0 + SD::kCultural) {
        d_.cultural[m - kCult0] = view_.checked(m);
    } else if (m >= kChar0 && m < kChar0 + SD::kCharacteristics) {  // FUN_00487170
        d_.characteristics[m - kChar0] = int8_t(view_.spin(m)->value);
    } else if (m >= kRes0 && m < kRes0 + SD::kResearch) {
        d_.research[m - kRes0] = int8_t(view_.spin(m)->value);
    } else if (m >= kTemp0 && m < kTemp0 + 6) {  // FUN_00487040
        d_.temperature = SD::kTemperatures[m - kTemp0];
    } else if (m == kPortraitPrev) {  // FUN_00486ec0(-99)
        d_.portrait = (d_.portrait + kPortraits - 1) % kPortraits;
    } else if (m == kPortraitNext) {  // FUN_00486ec0(+99)
        d_.portrait = (d_.portrait + 1) % kPortraits;
    } else if (m == kClear) {  // FUN_004725e0 + FUN_00486e70
        const std::string name = d_.name;
        d_ = SpeciesDesign{};
        d_.name = name;
        syncControls();
    }
    refresh();
}

void DesignerScreen::mouseMove(int gx, int gy) {
    view_.setHover(view_.buttonAt(gx, gy));
    view_.mouseDrag(gx, gy);
}

void DesignerScreen::mouseDown(int gx, int gy) {
    for (uint32_t f : {kName, kDescription})
        if (Pane* p = FindPane(view_.view().panes, f); p && p->rect.contains(gx, gy)) focus_ = f;
    view_.mouseDown(gx, gy);
}

DesignerScreen::Action DesignerScreen::mouseUp(int gx, int gy) {
    const uint32_t id = view_.mouseUp(gx, gy);
    if (id == kCancel) {
        if (sound_) sound_->play(37000);  // "Species declined"
        return Action::Cancel;
    }
    if (id == kAccept && canAccept()) {
        if (sound_) sound_->play(36900);  // "Species complete"
        return Action::Accept;
    }
    if (id) handle(id);
    return Action::None;
}

void DesignerScreen::textInput(const char* utf8) {
    std::string& s = focus_ == kDescription ? d_.description : d_.name;
    const size_t max = focus_ == kDescription ? kDescriptionMax : kNameMax;
    for (const char* c = utf8; *c; ++c)
        if (static_cast<unsigned char>(*c) >= 32 && static_cast<unsigned char>(*c) < 127 && s.size() < max) s += *c;
    refresh();
}

void DesignerScreen::key(int keycode) {
    std::string& s = focus_ == kDescription ? d_.description : d_.name;
    if (keycode == SDLK_BACKSPACE && !s.empty()) s.pop_back();
    if (keycode == SDLK_TAB) focus_ = focus_ == kName ? kDescription : kName;
    refresh();
}

void DesignerScreen::update(uint64_t ms) {
    now_ = ms;
    view_.update(ms);
    for (uint32_t m : view_.takeMessages()) handle(m);
}

void DesignerScreen::drawField(Screen& s, const Pane& p, int x, int y, const std::string& text, bool focused) {
    const LabelDef l = p.label ? *p.label : LabelDef{};
    const Font& font = assets_->fonts().byId(l.font);
    std::string shown = text;
    // Single-line field: show the tail that fits, like a scrolled edit field.
    while (!shown.empty() && font.measure(shown) > p.rect.w - 8) shown.erase(0, 1);
    const int tx = l.align == 1 && !focused ? x + (p.rect.w - font.measure(shown)) / 2 : x + 2;
    const int baseline = y + (p.rect.h + font.ascent()) / 2 - 1;
    font.draw(s, shown, tx, baseline, l.b0 ? l.b0 : 255);
    if (focused && (now_ / 500) % 2 == 0) font.draw(s, "|", tx + font.measure(shown), baseline, l.b0 ? l.b0 : 255);
}

}  // namespace pax
