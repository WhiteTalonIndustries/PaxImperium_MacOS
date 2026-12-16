#include "ui/View.h"

namespace pax {

static int32_t rd32(const uint8_t* p) { return int32_t(p[0] | (p[1] << 8) | (p[2] << 16) | (uint32_t(p[3]) << 24)); }

std::optional<ViewDef> LoadView(const ResFile& viewData, uint32_t id) {
    auto res = viewData.get(FourCC("VIEW"), id);
    if (!res || res->size() < 34) return std::nullopt;
    const uint8_t* d = res->data();
    const size_t n = res->size();
    ViewDef v;
    // Header: i32 class(8000), id/background, x, y, w, h, ?, ?; u16 child count.
    v.background = uint32_t(rd32(d + 4));
    v.id = id;
    v.rect = {rd32(d + 8), rd32(d + 12), rd32(d + 16), rd32(d + 20)};
    const int count = d[32] | (d[33] << 8);
    size_t o = 34;
    for (int i = 0; i < count; ++i) {
        if (o + 32 > n) break;
        const int32_t cls = rd32(d + o);
        if (cls != 8002 || o + 72 > n) {  // record sizes of other classes not known yet
            v.unparsedChildren = count - i;
            break;
        }
        const uint8_t* c = d + o;
        ButtonDef b;
        b.id = uint32_t(rd32(c + 4));
        b.rect = {rd32(c + 8), rd32(c + 12), rd32(c + 16), rd32(c + 20)};
        b.visible = rd32(c + 24) != 0;
        b.enabled = rd32(c + 28) != 0;
        b.image = uint32_t(rd32(c + 33));
        b.strList = uint32_t(rd32(c + 37));
        b.strIndex = uint32_t(rd32(c + 41));
        b.color = c[45];
        b.hoverColor = c[46];
        b.align = c[49];
        b.font = c[50];
        b.anchorX = rd32(c + 52);
        b.anchorY = rd32(c + 56);
        b.sound = uint32_t(rd32(c + 68));
        v.buttons.push_back(b);
        o += 72;
    }
    return v;
}

}  // namespace pax
