#include "res/Strings.h"

namespace pax {

bool Strings::load(const std::string& path) {
    ResFile f;
    if (!f.open(path)) return false;
    const uint32_t type = FourCC("STR#");
    for (uint32_t id : f.ids(type)) {
        auto r = *f.get(type, id);
        if (r.size() < 12) continue;
        const uint32_t count = r[4] | (r[5] << 8) | (r[6] << 16) | (uint32_t(r[7]) << 24);
        auto& list = lists_[id];
        size_t o = 12;
        for (uint32_t i = 0; i < count && o + 2 <= r.size(); ++i) {
            const size_t len = r[o] | (r[o + 1] << 8);
            o += 2;
            if (o + len > r.size()) break;
            list.emplace_back(reinterpret_cast<const char*>(&r[o]), len);
            o += len;
        }
    }
    return !lists_.empty();
}

const std::string& Strings::get(uint32_t listId, uint32_t index) const {
    static const std::string empty;
    auto it = lists_.find(listId);
    if (it == lists_.end() || index >= it->second.size()) return empty;
    return it->second[index];
}

}  // namespace pax
