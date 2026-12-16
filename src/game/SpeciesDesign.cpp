#include "game/SpeciesDesign.h"

#include <fstream>

namespace pax {

namespace {
struct In {
    std::span<const uint8_t> d;
    size_t& o;
    bool ok = true;
    uint32_t u32() {
        if (o + 4 > d.size()) { ok = false; return 0; }
        const uint32_t v = d[o] | (d[o + 1] << 8) | (d[o + 2] << 16) | (uint32_t(d[o + 3]) << 24);
        o += 4;
        return v;
    }
    uint8_t u8() {
        if (o + 1 > d.size()) { ok = false; return 0; }
        return d[o++];
    }
    std::string str() {
        if (o + 2 > d.size()) { ok = false; return {}; }
        const size_t n = d[o] | (d[o + 1] << 8);
        o += 2;
        if (o + n > d.size()) { ok = false; return {}; }
        std::string s(reinterpret_cast<const char*>(&d[o]), n);
        o += n;
        return s;
    }
};
void put32(std::vector<uint8_t>& o, uint32_t v) { for (int i = 0; i < 4; ++i) o.push_back(uint8_t(v >> (8 * i))); }
void putStr(std::vector<uint8_t>& o, const std::string& s) {
    o.push_back(uint8_t(s.size()));
    o.push_back(uint8_t(s.size() >> 8));
    o.insert(o.end(), s.begin(), s.end());
}
}  // namespace

int SpeciesDesign::cost() const {
    int c = 0;
    if (!physical[Anaerobic]) {
        int n = 0;
        for (bool a : atmosphere) n += a;
        c = n - 1;
    }
    static constexpr int kPhysicalCost[kPhysical] = {5, 5, 3, 2, 2};
    for (int i = 0; i < kPhysical; ++i) c += physical[i] ? kPhysicalCost[i] : 0;
    for (bool b : cultural) c += b ? 2 : 0;
    for (int8_t v : characteristics) c += v;
    for (int8_t v : research) c += v;
    return c;
}

std::optional<SpeciesDesign> SpeciesDesign::Parse(std::span<const uint8_t> d, size_t& o) {
    In in{d, o};
    SpeciesDesign s;
    s.name = in.str();
    s.description = in.str();
    s.portrait = int(in.u32());
    s.temperature = int(in.u32());
    s.tolerance = int(in.u32());
    for (auto& b : s.atmosphere) b = in.u8() != 0;
    for (auto& b : s.physical) b = in.u8() != 0;
    for (auto& b : s.cultural) b = in.u8() != 0;
    for (auto& v : s.characteristics) v = int8_t(in.u8());
    for (auto& v : s.research) v = int8_t(in.u8());
    if (!in.ok) return std::nullopt;
    return s;
}

void SpeciesDesign::serialize(std::vector<uint8_t>& out) const {
    putStr(out, name);
    putStr(out, description);
    put32(out, uint32_t(portrait));
    put32(out, uint32_t(temperature));
    put32(out, uint32_t(tolerance));
    for (bool b : atmosphere) out.push_back(b);
    for (bool b : physical) out.push_back(b);
    for (bool b : cultural) out.push_back(b);
    for (int8_t v : characteristics) out.push_back(uint8_t(v));
    for (int8_t v : research) out.push_back(uint8_t(v));
}

std::vector<SpeciesDesign> SpeciesDesign::LoadSpecData(const std::string& path) {
    std::vector<SpeciesDesign> list;
    std::ifstream f(path, std::ios::binary);
    std::vector<uint8_t> d((std::istreambuf_iterator<char>(f)), {});
    if (d.size() < 2 || d[0] != 'I' || d[1] != 'I') return list;
    size_t o = 2;
    while (o < d.size()) {
        In in{d, o};
        const uint32_t id = in.u32();
        auto s = Parse(d, o);
        if (!in.ok || !s) break;
        s->id = id;
        // FUN_00472730: a template over budget is reset to defaults.
        if (s->cost() > kMaxPoints) *s = SpeciesDesign{};
        list.push_back(std::move(*s));
    }
    return list;
}

bool SpeciesDesign::SaveSpecData(const std::string& path, const std::vector<SpeciesDesign>& list) {
    std::vector<uint8_t> out{'I', 'I'};
    for (const auto& s : list) {
        put32(out, s.id);
        s.serialize(out);
    }
    std::ofstream f(path, std::ios::binary);
    f.write(reinterpret_cast<const char*>(out.data()), std::streamsize(out.size()));
    return bool(f);
}

}  // namespace pax
