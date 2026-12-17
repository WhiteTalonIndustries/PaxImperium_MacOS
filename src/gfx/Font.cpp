#include "gfx/Font.h"

#include <fstream>

namespace pax {

static uint32_t rd32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (uint32_t(p[3]) << 24); }
static uint16_t rd16(const uint8_t* p) { return uint16_t(p[0] | (p[1] << 8)); }

// "II" u16 first u16 last u32 height, then faces:
//   face 0: u32 ascent, glyphs[first..last]
//   face n: u16 first u16 last u32 ascent, glyphs   (first == 0xFFFF: empty face, no glyphs)
//   glyph:  u32 width; if width: u32 size, size bytes of 1-bpp MSB-first rows (height rows).
bool Font::load(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    std::vector<uint8_t> d((std::istreambuf_iterator<char>(f)), {});
    if (d.size() < 14 || d[0] != 'I' || d[1] != 'I') return false;
    unsigned first = rd16(&d[2]), last = rd16(&d[4]);
    height_ = int(rd32(&d[6]));
    size_t o = 10;
    for (int fi = 0; fi < 2 && o + 4 <= d.size(); ++fi) {
        Face& face = faces_[fi];
        face.ascent = int(rd32(&d[o]));
        o += 4;
        if (first != 0xFFFF) {
            face.present = true;
            for (unsigned c = first; c <= last && c < 256; ++c) {
                if (o + 4 > d.size()) return false;
                Glyph& g = face.glyphs[c];
                g.width = int(rd32(&d[o]));
                o += 4;
                if (!g.width) continue;
                if (o + 4 > d.size()) return false;
                const uint32_t size = rd32(&d[o]);
                o += 4;
                if (o + size > d.size() || height_ <= 0) return false;
                g.rowBytes = int(size / height_);
                g.bits.assign(d.begin() + o, d.begin() + o + size);
                o += size;
            }
        }
        if (o + 8 > d.size()) break;
        first = rd16(&d[o]);
        last = rd16(&d[o + 2]);
        o += 4;
    }
    return faces_[0].present || faces_[1].present;
}

// FUN_0043b980 / FUN_0043bcb0: each character advances by its glyph width less the font's spacing
// byte (+0x24), which FUN_0043b5c0 sets to 1 for every font.
int Font::advance(const Glyph& g) { return g.width > 0 ? g.width - 1 : 0; }

int Font::measure(std::string_view text, bool bold) const {
    const Face& f = face(bold);
    int w = 0;
    for (unsigned char c : text) w += advance(f.glyphs[c]);
    return w;
}

void Font::draw(Screen& s, std::string_view text, int x, int baseline, uint8_t color, bool bold) const {
    const Face& f = face(bold);
    const int top = baseline - f.ascent;
    uint8_t* px = s.pixels();
    for (unsigned char c : text) {
        const Glyph& g = f.glyphs[c];
        for (int y = 0; y < height_ && g.rowBytes; ++y) {
            const int sy = top + y;
            if (sy < 0 || sy >= Screen::kHeight) continue;
            const uint8_t* row = &g.bits[size_t(y) * g.rowBytes];
            for (int bx = 0; bx < g.rowBytes * 8; ++bx) {
                if (!(row[bx >> 3] & (0x80 >> (bx & 7)))) continue;
                const int sx = x + bx;
                if (sx >= 0 && sx < Screen::kWidth) px[size_t(sy) * Screen::kWidth + sx] = color;
            }
        }
        x += advance(g);
    }
}

bool Fonts::load(const std::string& dataDir) {
    const int sizes[] = {8, 9, 10, 11, 12, 14, 18};
    bool ok = true;
    for (int i = 0; i < 7; ++i) ok &= fonts_[i].load(dataDir + "/pft" + std::to_string(sizes[i]));
    return ok;
}

const Font& Fonts::byId(int id, bool* bold) const {
    if (bold) *bold = id >= 0x80;
    if (id >= 0x80) id -= 0x80;
    switch (id) {  // FUN_004640f0
        case 1: return fonts_[2];  // pft10
        case 2: return fonts_[3];  // pft11
        case 3: return fonts_[4];  // pft12
        case 4: return fonts_[5];  // pft14
        case 6: return fonts_[0];  // pft8
        default: return fonts_[1]; // pft9
    }
}

}  // namespace pax
