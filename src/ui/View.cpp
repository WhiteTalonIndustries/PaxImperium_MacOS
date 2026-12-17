#include <algorithm>
#include "ui/View.h"

#include <unordered_map>

namespace pax {

namespace {

int32_t rd32(const uint8_t* p) { return int32_t(p[0] | (p[1] << 8) | (p[2] << 16) | (uint32_t(p[3]) << 24)); }
uint16_t rd16(const uint8_t* p) { return uint16_t(p[0] | (p[1] << 8)); }

// Bytes each pane class reads after the 32-byte common header (class id + FUN_0045c4b0:
// i32 id, i32 x, y, w, h, i32 visible, i32 enabled). Derived from the decompiled readers by
// re/view_classes.py and validated: all 32 views parse to their exact length.
// 8200 (container) and 8034 (list) are variable and handled separately.
const std::unordered_map<int32_t, int> kClassExtra = {
    {8002, 40}, {8009, 4},  {8012, 4},  {8016, 21}, {8017, 10}, {8019, 10}, {8021, 8},  {8024, 5},
    {8025, 28}, {8027, 33}, {8028, 20}, {8031, 24}, {8032, 4},  {8033, 25}, {8035, 20}, {8036, 0},
    {8037, 19}, {8038, 0},  {8039, 48}, {8040, 0},  {8041, 20}, {8042, 8},  {9000, 1},  {9002, 0},
    {9003, 20}, {10001, 0}, {10002, 1}, {10003, 1}, {13002, 0}, {14001, 0}, {14900, 0}, {18001, 1},
    {18002, 0}, {19500, 0}, {19600, 0}, {19650, 0}, {19800, 0}, {22001, 0}, {22002, 0}, {24001, 0},
    {24002, 0}, {26001, 0}, {26002, 0},
};
constexpr int kListItemSize = 29;  // FUN_00494090

struct Reader {
    const uint8_t* d;
    size_t n, o = 0;
    std::string err;
    bool need(size_t k) {
        if (o + k <= n) return true;
        if (err.empty()) err = "truncated at " + std::to_string(o);
        return false;
    }
};

void Decode(Pane& p) {
    const uint8_t* c = p.data.data();
    if ((p.cls == 8002 && p.data.size() >= 40) || (p.cls == 8039 && p.data.size() >= 48)) {
        ButtonDef b;
        b.image = uint32_t(rd32(c + 1));
        b.strList = uint32_t(rd32(c + 5));
        b.strIndex = uint32_t(rd32(c + 9));
        b.color = c[13];
        b.hoverColor = c[14];
        b.align = c[17];
        b.font = c[18];
        b.anchorX = rd32(c + 20);
        b.anchorY = rd32(c + 24);
        b.sound = uint32_t(rd32(c + 36));
        p.button = b;
        if (p.cls == 8039)
            p.icon = IconDef{uint32_t(rd32(c + 40)), std::max(1, rd32(c + 44)), rd32(c + 28), rd32(c + 32)};
    } else if (p.cls == 8017 && p.data.size() >= 10) {
        // reader order: u32 +0x50, u8 +0x54, u8 +0x59 (font), u8 +0x56, +0x57, +0x58, +0x55
        p.label = LabelDef{uint32_t(rd32(c)), c[4], c[5], c[6], c[7], c[8], c[9]};
    } else if (p.cls == 8025 && p.data.size() >= 28) {
        p.caption = CaptionDef{uint32_t(rd32(c)), uint32_t(rd32(c + 4)), uint32_t(rd32(c + 8)), uint32_t(rd32(c + 12)),
                               uint32_t(rd32(c + 16)), uint32_t(rd32(c + 20)), uint32_t(rd32(c + 24))};
    } else if (p.cls == 8027 && p.data.size() >= 33) {
        SpinDef s;
        s.message = uint32_t(rd32(c));
        s.value = rd32(c + 4);
        s.min = rd32(c + 8);
        s.max = rd32(c + 12);
        s.leftImage = uint32_t(rd32(c + 16));
        s.rightImage = uint32_t(rd32(c + 20));
        s.middleImage = uint32_t(rd32(c + 24));
        s.sound = uint32_t(rd32(c + 28));
        s.color = c[32];
        p.spin = s;
    } else if (p.cls == 8016 && p.data.size() >= 21) {
        CheckboxDef b;
        b.strList = uint32_t(rd32(c));
        b.strIndex = uint32_t(rd32(c + 4));
        b.style = c[8];
        b.font = c[9];
        b.color = c[10];
        b.checkedColor = c[11];
        b.align = c[12];
        b.image = uint32_t(rd32(c + 13));
        b.sound = uint32_t(rd32(c + 17));
        p.checkbox = b;
    } else if (p.cls == 8028 && p.data.size() >= 20) {
        p.readout = ReadoutDef{uint32_t(rd32(c)), uint32_t(rd32(c + 4)), uint32_t(rd32(c + 8)), uint32_t(rd32(c + 12)),
                               uint32_t(rd32(c + 16))};
    } else if (p.cls == 8009 && p.data.size() >= 4) {
        p.picture = PictureDef{uint32_t(rd32(c))};
    } else if (p.cls == 8037 && p.data.size() >= 19) {
        SpriteDef s;
        s.a = uint32_t(rd32(c));
        s.firstImage = uint32_t(rd32(c + 4));
        s.frames = uint32_t(rd32(c + 8));
        s.loop = c[12];
        s.fps = uint32_t(rd32(c + 13));
        s.b0 = c[17];
        s.b1 = c[18];
        p.sprite = s;
    }
}

bool ReadPane(Reader& r, Pane& p) {
    if (!r.need(32)) return false;
    const uint8_t* h = r.d + r.o;
    p.cls = rd32(h);
    p.id = uint32_t(rd32(h + 4));
    p.rect = {rd32(h + 8), rd32(h + 12), rd32(h + 16), rd32(h + 20)};
    p.visible = rd32(h + 24) != 0;
    p.enabled = rd32(h + 28) != 0;
    r.o += 32;

    if (p.cls == 8200) {  // container: u32, u16 count, children (FUN_0044a540)
        if (!r.need(6)) return false;
        p.data.assign(r.d + r.o, r.d + r.o + 4);
        p.groupPicture = uint32_t(rd32(r.d + r.o));
        const int count = rd16(r.d + r.o + 4);
        r.o += 6;
        p.children.resize(count);
        for (auto& ch : p.children)
            if (!ReadPane(r, ch)) return false;
        return true;
    }
    if (p.cls == 8034) {  // list: u32, u32 count, count x 29-byte items (FUN_0042c8d0)
        if (!r.need(8)) return false;
        const size_t count = uint32_t(rd32(r.d + r.o + 4));
        if (!r.need(8 + count * kListItemSize)) return false;
        p.data.assign(r.d + r.o, r.d + r.o + 8 + count * kListItemSize);
        r.o += p.data.size();
        return true;
    }
    auto it = kClassExtra.find(p.cls);
    if (it == kClassExtra.end()) {
        r.err = "unknown pane class " + std::to_string(p.cls) + " at " + std::to_string(r.o - 32);
        return false;
    }
    if (!r.need(size_t(it->second))) return false;
    p.data.assign(r.d + r.o, r.d + r.o + it->second);
    r.o += it->second;
    Decode(p);
    return true;
}

}  // namespace

std::optional<ViewDef> LoadView(const ResFile& viewData, uint32_t id, std::string* err) {
    auto res = viewData.get(FourCC("VIEW"), id);
    if (!res) {
        if (err) *err = "no VIEW " + std::to_string(id);
        return std::nullopt;
    }
    Reader r{res->data(), res->size()};
    ViewDef v;
    v.id = id;
    // Top level (FUN_004a3ce0): common header, u16 count, children, u8, u16 len + window name.
    if (!r.need(34)) return std::nullopt;
    v.background = uint32_t(rd32(r.d + 4));
    v.rect = {rd32(r.d + 8), rd32(r.d + 12), rd32(r.d + 16), rd32(r.d + 20)};
    const int count = rd16(r.d + 32);
    r.o = 34;
    v.panes.resize(count);
    for (auto& p : v.panes)
        if (!ReadPane(r, p)) {
            if (err) *err = "VIEW " + std::to_string(id) + ": " + r.err;
            return std::nullopt;
        }
    if (r.need(3)) {
        const size_t len = rd16(r.d + r.o + 1);
        r.o += 3;
        if (r.need(len)) v.name.assign(reinterpret_cast<const char*>(r.d + r.o), len);
    }
    return v;
}

Pane* FindPane(std::vector<Pane>& panes, uint32_t id) {
    for (auto& p : panes) {
        if (p.id == id) return &p;
        if (Pane* c = FindPane(p.children, id)) return c;
    }
    return nullptr;
}

}  // namespace pax
