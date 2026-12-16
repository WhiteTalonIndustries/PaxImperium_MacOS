#include "ui/AssetBrowser.h"

#include <cmath>
#include <cstdio>
#include <iterator>

namespace pax {

namespace {
// Mean colour distance between horizontally adjacent pixels: lower = the palette "fits".
double PaletteRoughness(const IndexedImage& img, const Palette& p) {
    double s = 0;
    size_t n = 0;
    for (int y = 0; y < img.height; y += 2) {
        const uint8_t* row = &img.pixels[size_t(y) * img.width];
        for (int x = 0; x + 1 < img.width; x += 2) {
            if (row[x] == kTransparentIndex || row[x + 1] == kTransparentIndex) continue;
            const Rgb a = p[row[x]], b = p[row[x + 1]];
            s += std::abs(a.r - b.r) + std::abs(a.g - b.g) + std::abs(a.b - b.b);
            ++n;
        }
    }
    return n ? s / n : 1e9;
}
}  // namespace

void AssetBrowser::init(Assets& assets, const std::string& archive, int imageId, uint32_t paletteId) {
    assets_ = &assets;
    names_ = {"Main", "Universe", "Empire", "Planets", "Surface", "Ships", "Combat", "Tech", "Infra", "Advisors"};
    int a = 0;
    for (int i = 0; i < int(names_.size()); ++i)
        if (names_[i] == archive) a = i;
    selectArchive(a);
    for (int i = 0; i < int(ids_.size()); ++i)
        if (int(ids_[i]) == imageId) index_ = i;
    paletteId_ = assets.paletteById(paletteId) ? paletteId : 1005;
}

void AssetBrowser::selectArchive(int i) {
    archive_ = i;
    ids_ = assets_->archive(names_[i])->ids(FourCC("PPIC"));
    index_ = 0;
}

const IndexedImage* AssetBrowser::current() {
    return ids_.empty() ? nullptr : assets_->image(names_[archive_], ids_[index_]);
}

void AssetBrowser::autoPalette() {
    const IndexedImage* img = current();
    if (!img) return;
    double best = 1e18;
    for (auto& [id, p] : assets_->palettes())
        if (double s = PaletteRoughness(*img, p); s < best) { best = s; paletteId_ = id; }
}

void AssetBrowser::key(SDL_Keycode k, SDL_Keymod mod, Screen& screen) {
    const int n = int(ids_.size());
    const int step = (mod & SDL_KMOD_SHIFT) ? 50 : 1;
    const auto& pals = assets_->palettes();
    switch (k) {
        case SDLK_RIGHT: if (n) index_ = (index_ + step) % n; break;
        case SDLK_LEFT: if (n) index_ = ((index_ - step) % n + n) % n; break;
        case SDLK_DOWN: selectArchive((archive_ + 1) % int(names_.size())); break;
        case SDLK_UP: selectArchive((archive_ + int(names_.size()) - 1) % int(names_.size())); break;
        case SDLK_P: {
            auto it = pals.find(paletteId_);
            if (mod & SDL_KMOD_SHIFT) paletteId_ = (it == pals.begin() ? std::prev(pals.end()) : std::prev(it))->first;
            else paletteId_ = (++it == pals.end() ? pals.begin() : it)->first;
            break;
        }
        case SDLK_A: autoPalette(); break;
        case SDLK_F: screen.setFilter(Screen::Filter((int(screen.filter()) + 1) % 3)); break;
        default: break;
    }
}

void AssetBrowser::draw(Screen& screen) {
    screen.setPalette(*assets_->paletteById(paletteId_));
    screen.clear(0);
    if (const IndexedImage* img = current()) {
        const int x = img->width >= Screen::kWidth ? 0 : (Screen::kWidth - img->width) / 2;
        const int y = img->height >= Screen::kHeight ? 0 : (Screen::kHeight - img->height) / 2;
        screen.blit(*img, x, y);
    }
}

std::string AssetBrowser::status(const Screen& screen) const {
    const IndexedImage* img = ids_.empty() ? nullptr : const_cast<AssetBrowser*>(this)->current();
    char buf[256];
    std::snprintf(buf, sizeof buf, "%s.img  #%u  (%d/%zu)  %dx%d  pal %u  %s", names_[archive_].c_str(),
                  ids_.empty() ? 0 : ids_[index_], index_ + 1, ids_.size(), img ? img->width : 0,
                  img ? img->height : 0, paletteId_, Screen::filterName(screen.filter()));
    return buf;
}

}  // namespace pax
