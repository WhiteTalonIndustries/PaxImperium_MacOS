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

struct Pane {
    int32_t cls = 0;
    uint32_t id = 0;
    Rect rect;                       // relative to the parent pane
    bool visible = true, enabled = true;
    std::vector<uint8_t> data;       // class-specific bytes after the 32-byte common header
    std::vector<Pane> children;      // containers (8200)

    std::optional<ButtonDef> button;
    std::optional<LabelDef> label;
    std::optional<SpriteDef> sprite;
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
