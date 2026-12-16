// All loaded game data, shared by screens.
#pragma once
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "gfx/Font.h"
#include "game/SpeciesDesign.h"
#include "gfx/Image.h"
#include "res/ResFile.h"
#include "res/Strings.h"

namespace pax {

// RACE resources in Data/GameData: u32 class (7105), u32 id, then a SpeciesDesign body.
using Species = SpeciesDesign;

class Assets {
public:
    bool load(const std::string& gameDir, std::string& err);

    // Image archives by name ("Main", "Ships", ...). Images are decoded on demand and cached.
    const ResFile* archive(const std::string& name) const;
    const IndexedImage* image(const std::string& archive, uint32_t id);
    // CLUT by game palette index (0..15) — the game's table at DAT_004da308 holds CPLT 1000+index.
    const Palette& palette(int index) const;
    const Palette* paletteById(uint32_t cpltId) const;
    const std::map<uint32_t, Palette>& palettes() const { return palettes_; }

    const ResFile& viewData() const { return viewData_; }
    const Fonts& fonts() const { return fonts_; }
    const Strings& strings() const { return strings_; }
    const std::vector<Species>& species() const { return species_; }

private:
    std::map<std::string, ResFile> archives_;
    std::map<std::pair<std::string, uint32_t>, std::unique_ptr<IndexedImage>> imageCache_;
    std::map<uint32_t, Palette> palettes_;
    ResFile viewData_;
    Fonts fonts_;
    Strings strings_;
    std::vector<Species> species_;
};

}  // namespace pax
