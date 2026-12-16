// "Player Design Window" — screen 9 (FUN_00486970, view 11300, palette 4, background Main.img 25000).
// Listener FUN_004873f0; after every message the original refreshes points (FUN_00487a90),
// the temperature marker (FUN_00487780) and enabled states (FUN_00487ff0).
#pragma once
#include <string>

#include "core/Assets.h"
#include "game/SpeciesDesign.h"
#include "gfx/Screen.h"
#include "ui/ViewScreen.h"

namespace pax {

class DesignerScreen {
public:
    enum class Action { None, Cancel, Accept };

    // `templ` is the species the player started from (stock or custom); its name is reset to
    // "Unnamed" like FUN_00486b80 does. `editing` = index of the custom species being edited, or -1.
    bool init(Assets& assets, Sound* sound, const SpeciesDesign& templ, int editing);
    ViewScreen& view() { return view_; }
    const SpeciesDesign& design() const { return d_; }
    int editing() const { return editing_; }

    void mouseMove(int gx, int gy);
    void mouseDown(int gx, int gy);
    Action mouseUp(int gx, int gy);
    void textInput(const char* utf8);
    void key(int keycode);
    void update(uint64_t ms);
    void draw(Screen& s, uint64_t ms) { view_.draw(s, ms); }

private:
    void handle(uint32_t m);
    void syncControls();   // FUN_00486e70 / FUN_00486f30: data → checkboxes, spinners, temperature
    void refresh();        // FUN_00487a90 + FUN_00487780 + FUN_00487ff0
    bool canAccept() const;
    void drawField(Screen& s, const Pane& p, int x, int y, const std::string& text, bool focused);

    Assets* assets_ = nullptr;
    Sound* sound_ = nullptr;
    ViewScreen view_;
    SpeciesDesign d_;
    int editing_ = -1;
    uint32_t focus_ = 0;   // edit field with keyboard focus (11341 name / 11342 description)
    uint64_t now_ = 0;
};

}  // namespace pax
