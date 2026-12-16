#include "gfx/Image.h"

#include <algorithm>

namespace pax {

static uint32_t rd32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (uint32_t(p[3]) << 24); }

// PPIC header: u32 palette_id (always 1003, unused), i32 ox, i32 oy, u32 w, u32 h,
// u32 data_size, u32 0; then u32 row_offset[h-1] (rows 1..h-1; row 0 at 0); then RLE data:
// b < 0xC0 -> one pixel b, else (b - 0xC0) pixels of the following byte.
std::optional<IndexedImage> DecodePPIC(std::span<const uint8_t> r) {
    if (r.size() < 28) return std::nullopt;
    IndexedImage img;
    img.originX = int32_t(rd32(&r[4]));
    img.originY = int32_t(rd32(&r[8]));
    img.width = int(rd32(&r[12]));
    img.height = int(rd32(&r[16]));
    const int w = img.width, h = img.height;
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096) return std::nullopt;
    const size_t tableEnd = 28 + size_t(h - 1) * 4;
    if (r.size() < tableEnd) return std::nullopt;
    const uint8_t* data = r.data() + tableEnd;
    const size_t dataLen = r.size() - tableEnd;

    img.pixels.assign(size_t(w) * h, kTransparentIndex);
    for (int y = 0; y < h; ++y) {
        size_t i = y == 0 ? 0 : rd32(&r[28 + size_t(y - 1) * 4]);
        uint8_t* row = &img.pixels[size_t(y) * w];
        for (int x = 0; x < w;) {
            if (i >= dataLen) return std::nullopt;
            uint8_t b = data[i++];
            int n = 1;
            if (b >= 0xC0) {
                if (i >= dataLen) return std::nullopt;
                n = b - 0xC0;
                b = data[i++];
            }
            n = std::min(n, w - x);
            std::fill_n(row + x, n, b);
            x += n;
        }
    }
    return img;
}

// CPLT: u32 id, then 256 x {r, g, b}.
std::optional<Palette> DecodeCPLT(std::span<const uint8_t> r) {
    if (r.size() < 4 + 256 * 3) return std::nullopt;
    Palette p;
    for (int i = 0; i < 256; ++i) p[i] = {r[4 + i * 3], r[5 + i * 3], r[6 + i * 3]};
    return p;
}

}  // namespace pax
