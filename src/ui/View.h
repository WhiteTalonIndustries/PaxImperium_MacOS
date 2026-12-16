// VIEW layouts (Data/ViewData). A PowerPlant-style serialized pane tree: header (class 8000)
// followed by child panes, each starting with its class id. See docs/FORMATS.md.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "res/ResFile.h"

namespace pax {

struct Rect { int x = 0, y = 0, w = 0, h = 0;
    bool contains(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; } };

// Class 8002 (factory FUN_0040c090, serializer FUN_0040c1c0): image-backed text button.
struct ButtonDef {
    uint32_t id = 0;
    Rect rect;
    bool visible = true, enabled = true;
    uint32_t image = 0;              // PPIC drawn at rect (background slice)
    uint32_t strList = 0, strIndex = 0;
    uint8_t color = 0, hoverColor = 0;
    uint8_t align = 1;               // 1 = centred on anchorX (others unverified)
    uint8_t font = 0;                // game font id, see Fonts::byId
    int anchorX = 0, anchorY = 0;    // text origin relative to rect: x, baseline
    uint32_t sound = 0;              // 11000 on most buttons; meaning TBD
};

struct ViewDef {
    uint32_t id = 0;
    uint32_t background = 0;  // PPIC id
    Rect rect;
    std::vector<ButtonDef> buttons;
    int unparsedChildren = 0; // children of classes not decoded yet
};

std::optional<ViewDef> LoadView(const ResFile& viewData, uint32_t id);

}  // namespace pax
