// Bitmap fonts (Data/pftN). See docs/FORMATS.md.
// Font ids used by the game (FUN_004640f0): 0 pft9, 1 pft10, 2 pft11, 3 pft12, 4 pft14, 6 pft8;
// +0x80 selects the bold face. pft18 is referenced directly.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "gfx/Screen.h"

namespace pax {

class Font {
public:
    bool load(const std::string& path);
    int height() const { return height_; }
    int ascent(bool bold = false) const { return face(bold).ascent; }
    int measure(std::string_view text, bool bold = false) const;
    // Draws 1-bit glyphs in palette colour `color`; (x, baseline) like QuickDraw's MoveTo/DrawString.
    void draw(Screen& s, std::string_view text, int x, int baseline, uint8_t color, bool bold = false) const;

private:
    struct Glyph { int width = 0, rowBytes = 0; std::vector<uint8_t> bits; };
    static int advance(const Glyph& g);
    struct Face { int ascent = 0; bool present = false; std::array<Glyph, 256> glyphs; };
    const Face& face(bool bold) const { return (bold && faces_[1].present) || !faces_[0].present ? faces_[1] : faces_[0]; }
    int height_ = 0;
    std::array<Face, 2> faces_;
};

class Fonts {
public:
    bool load(const std::string& dataDir);
    // Resolve a game font id (see header comment). Bold flag is returned via `bold`.
    const Font& byId(int id, bool* bold = nullptr) const;
    const Font& large() const { return fonts_[6]; }  // pft18

private:
    std::array<Font, 7> fonts_;  // pft8, 9, 10, 11, 12, 14, 18
};

}  // namespace pax
