#include "res/ResFile.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <set>

namespace pax {

static uint32_t rd32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (uint32_t(p[3]) << 24); }

bool ResFile::open(const std::string& path, std::string* err) {
    auto fail = [&](const std::string& m) { if (err) *err = path + ": " + m; return false; };
    std::ifstream f(path, std::ios::binary);
    if (!f) return fail("cannot open");
    data_.assign(std::istreambuf_iterator<char>(f), {});
    path_ = path;
    types_.clear();
    const size_t n = data_.size();
    if (n < 6 || data_[0] != 'I' || data_[1] != 'I') return fail("not an II resource file");

    uint32_t ntypes = rd32(&data_[2]);
    size_t o = 6;
    std::vector<std::pair<uint32_t, std::vector<std::pair<uint32_t, uint32_t>>>> raw;
    std::set<uint32_t> offsets;
    for (uint32_t t = 0; t < ntypes; ++t) {
        if (o + 8 > n) return fail("truncated type table");
        // Tag bytes are stored reversed (little-endian u32 of the Mac OSType).
        uint32_t tag = rd32(&data_[o]);
        uint32_t cnt = rd32(&data_[o + 4]);
        o += 8;
        if (o + size_t(cnt) * 8 > n) return fail("truncated entry table");
        auto& ents = raw.emplace_back(tag, std::vector<std::pair<uint32_t, uint32_t>>{}).second;
        for (uint32_t i = 0; i < cnt; ++i, o += 8) {
            uint32_t id = rd32(&data_[o]), off = rd32(&data_[o + 4]);
            if (off > n) return fail("entry offset out of range");
            ents.emplace_back(id, off);
            offsets.insert(off);
        }
    }
    offsets.insert(uint32_t(n));
    for (auto& [tag, ents] : raw)
        for (auto [id, off] : ents)
            types_[tag][id] = Entry{off, *offsets.upper_bound(off) - off};
    return true;
}

std::optional<std::span<const uint8_t>> ResFile::get(uint32_t type, uint32_t id) const {
    auto t = types_.find(type);
    if (t == types_.end()) return std::nullopt;
    auto e = t->second.find(id);
    if (e == t->second.end()) return std::nullopt;
    return std::span<const uint8_t>(data_.data() + e->second.offset, e->second.size);
}

std::vector<uint32_t> ResFile::ids(uint32_t type) const {
    std::vector<uint32_t> out;
    if (auto t = types_.find(type); t != types_.end())
        for (auto& [id, _] : t->second) out.push_back(id);
    return out;
}

}  // namespace pax
