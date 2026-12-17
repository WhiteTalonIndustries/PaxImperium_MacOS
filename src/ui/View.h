// VIEW layouts (Data/ViewData): a PowerPlant-style serialized pane tree. See docs/FORMATS.md.
// All 32 views in the game parse byte-exactly with the class table in View.cpp.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "res/ResFile.h"

namespace pax {

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
    bool contains(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};

// Class 8002: image-backed text button (reader FUN_0040c110).
struct ButtonDef {
    uint32_t image = 0;              // PPIC drawn at rect (background slice)
    uint32_t strList = 0, strIndex = 0;
    uint8_t color = 0, hoverColor = 0;
    uint8_t align = 1;               // 1 = centred on anchorX
    uint8_t font = 0;                // game font id, see Fonts::byId
    int anchorX = 0, anchorY = 0;    // text origin relative to the pane: x, baseline
    uint32_t sound = 0;
    bool hilite = false;             // runtime: shown selected (FUN_0040c550), e.g. radio choices
};

// Class 8039 (ctor FUN_00409150, reader FUN_00409380, draw FUN_00409560): a button drawn as a picture
// (ButtonDef::image, +100 while pressed, hit-tested on its opaque pixels, FUN_00409450) with an
// animated icon on top. The icon runs only while the mouse is over the button (FUN_004094d0 /
// FUN_004094e0, one frame per 66 ms) and rests on its first frame otherwise.
struct IconDef {
    uint32_t firstImage = 0;         // +0x8c
    int frames = 1;                  // +0x90
    int x = 0, y = 0;                // +0x64 / +0x68: icon offset in the pane
};

// Class 8017: text field filled at runtime (reader FUN_00492db0).
struct LabelDef {
    uint32_t a = 0;                  // +0x50, meaning TBD
    uint8_t align = 0, font = 0;     // font id resolved via FUN_004640f0
    uint8_t b0 = 0, b1 = 0, b2 = 0, b3 = 0;
};

// Class 8037: looping frame animation (reader FUN_00409940).
struct SpriteDef {
    uint32_t a = 0;                  // +0x70, meaning TBD (0 everywhere seen)
    uint32_t firstImage = 0;         // PPIC id of frame 0
    uint32_t frames = 0;
    uint8_t loop = 0;
    uint32_t fps = 0;                // the reader stores 1000/fps as the frame delay
    uint8_t b0 = 0, b1 = 0;
};

// Class 8025: static caption from a STR# list (reader FUN_00447690, draw FUN_004477e0).
struct CaptionDef {
    uint32_t strList = 0, strIndex = 0;
    uint32_t style = 0;   // text mode bits: 1 = bold, 4 = drop shadow (FUN_0043bb00)
    uint32_t align = 0;   // 0 left, 1 centre, 2 right; baseline = pane bottom - font descent
    uint32_t font = 0;    // game font id
    uint32_t color = 0;   // disabled panes draw in colour 10
    uint32_t shadowColor = 0;
};

// Class 8027: numeric spinner [◀ value ▶] (reader FUN_0040a850, draw FUN_0040ae50, mouse FUN_0040ab50/ac20).
struct SpinDef {
    uint32_t message = 0;
    int value = 0, min = 0, max = 0;
    uint32_t leftImage = 0, rightImage = 0, middleImage = 0;  // +100 pressed, +200 disabled
    uint32_t sound = 0;   // up; sound+100 = down
    uint8_t color = 0;    // value text colour (font id 0x80 → pft9)
    uint32_t textList = 0;  // runtime (+0xc8): if set, show STR#[textList][value - min] instead of the number
};

// Class 8016: checkbox with STR# label (reader FUN_0040d0c0, draw FUN_0040d380, click FUN_0040d260).
// Toggles on mouse-down, playing its sound; image+100 when checked.
struct CheckboxDef {
    uint32_t strList = 0, strIndex = 0;
    uint8_t style = 0, font = 0, color = 0, checkedColor = 0, align = 0;
    uint32_t image = 0, sound = 0;
    bool checked = false;  // runtime (+0x59)
};

// Class 8028: text readout whose text is set at runtime (reader FUN_004473a0, draw FUN_00447440).
// Same text model as captions: style bits (1 bold, 4 shadow), align 0/1/2, baseline = bottom - descent.
struct ReadoutDef { uint32_t style = 0, align = 0, font = 0, color = 0, shadowColor = 0; };

// Class 8009: picture pane; image set at runtime (archive index via FUN_00469bc0).
struct PictureDef { uint32_t image = 0; };

struct Pane {
    int32_t cls = 0;
    uint32_t id = 0;
    Rect rect;                       // relative to the parent pane
    bool visible = true, enabled = true;
    std::vector<uint8_t> data;       // class-specific bytes after the 32-byte common header
    std::vector<Pane> children;      // containers (8200)
    uint32_t groupPicture = 0;       // 8200 +0x48: Main.img drawn behind the children (39500, 13001, …)

    std::optional<ButtonDef> button;
    std::optional<IconDef> icon;     // with button, for class 8039
    std::optional<LabelDef> label;
    std::optional<SpriteDef> sprite;
    std::optional<CaptionDef> caption;
    std::optional<SpinDef> spin;
    std::optional<CheckboxDef> checkbox;
    std::optional<ReadoutDef> readout;
    std::optional<PictureDef> picture;
};

struct ViewDef {
    uint32_t id = 0;
    uint32_t background = 0;         // PPIC id (the view's pane id doubles as its background)
    Rect rect;
    std::string name;                // e.g. "Species Selection Window"
    std::vector<Pane> panes;
};

std::optional<ViewDef> LoadView(const ResFile& viewData, uint32_t id, std::string* err = nullptr);

// Depth-first search by pane id.
Pane* FindPane(std::vector<Pane>& panes, uint32_t id);

}  // namespace pax
