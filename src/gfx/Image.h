// 8-bit indexed images (PPIC) and palettes (CPLT). See docs/FORMATS.md.
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace pax {

constexpr uint8_t kTransparentIndex = 1;  // skipped by the original blitter (FUN_004438c0)

struct Rgb { uint8_t r, g, b; };
using Palette = std::array<Rgb, 256>;

struct IndexedImage {
    int width = 0, height = 0;
    int originX = 0, originY = 0;
    std::vector<uint8_t> pixels;  // width*height palette indices
};

std::optional<IndexedImage> DecodePPIC(std::span<const uint8_t> res);
std::optional<Palette> DecodeCPLT(std::span<const uint8_t> res);

}  // namespace pax
