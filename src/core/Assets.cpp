#include "core/Assets.h"

#include <algorithm>

namespace pax {

bool Assets::load(const std::string& gameDir, std::string& err) {
    for (const char* name : {"Main", "Universe", "Empire", "Planets", "Surface", "Ships", "Combat", "Tech",
                             "Infra", "Advisors"}) {
        ResFile f;
        if (!f.open(gameDir + "/Image/" + name + ".img", &err)) return false;
        archives_.emplace(name, std::move(f));
    }
    ResFile pal;
    if (!pal.open(gameDir + "/Data/PalData", &err)) return false;
    for (uint32_t id : pal.ids(FourCC("CPLT")))
        if (auto p = DecodeCPLT(*pal.get(FourCC("CPLT"), id))) palettes_[id] = *p;
    if (palettes_.empty()) { err = "no palettes in PalData"; return false; }
    if (!viewData_.open(gameDir + "/Data/ViewData", &err)) return false;
    if (!fonts_.load(gameDir + "/Data")) { err = "failed to load Data/pft* fonts"; return false; }
    if (!strings_.load(gameDir + "/Data/StrData")) { err = "failed to load Data/StrData"; return false; }
    ResFile game;
    if (!game.open(gameDir + "/Data/GameData", &err)) return false;
    for (uint32_t id : game.ids(FourCC("RACE"))) {
        auto r = *game.get(FourCC("RACE"), id);
        if (r.size() < 8) continue;
        size_t o = 8;  // skip class id (7105) and record id
        if (auto sp = SpeciesDesign::Parse(r, o)) {
            sp->id = r[4] | (r[5] << 8) | (r[6] << 16) | (uint32_t(r[7]) << 24);
            species_.push_back(std::move(*sp));
        }
    }
    return true;
}

const ResFile* Assets::archive(const std::string& name) const {
    auto it = archives_.find(name);
    return it == archives_.end() ? nullptr : &it->second;
}

const IndexedImage* Assets::image(const std::string& archiveName, uint32_t id) {
    auto key = std::make_pair(archiveName, id);
    if (auto it = imageCache_.find(key); it != imageCache_.end()) return it->second.get();
    const ResFile* a = archive(archiveName);
    std::unique_ptr<IndexedImage> img;
    if (a)
        if (auto r = a->get(FourCC("PPIC"), id))
            if (auto dec = DecodePPIC(*r)) img = std::make_unique<IndexedImage>(std::move(*dec));
    return (imageCache_[key] = std::move(img)).get();
}

const Palette& Assets::palette(int index) const {
    if (auto* p = paletteById(1000 + index)) return *p;
    return palettes_.begin()->second;
}

const Palette* Assets::paletteById(uint32_t id) const {
    auto it = palettes_.find(id);
    return it == palettes_.end() ? nullptr : &it->second;
}

}  // namespace pax
