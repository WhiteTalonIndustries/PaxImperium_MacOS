// "II" resource files: little-endian port of a Mac resource fork. See docs/FORMATS.md.
#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace pax {

// Four-char code as written in Mac sources, e.g. FourCC("PPIC").
constexpr uint32_t FourCC(const char (&s)[5]) {
    return (uint32_t(uint8_t(s[0])) << 24) | (uint32_t(uint8_t(s[1])) << 16) |
           (uint32_t(uint8_t(s[2])) << 8) | uint32_t(uint8_t(s[3]));
}

class ResFile {
public:
    bool open(const std::string& path, std::string* err = nullptr);
    const std::string& path() const { return path_; }

    std::optional<std::span<const uint8_t>> get(uint32_t type, uint32_t id) const;
    std::vector<uint32_t> ids(uint32_t type) const;

private:
    struct Entry { uint32_t offset, size; };
    std::string path_;
    std::vector<uint8_t> data_;
    std::map<uint32_t, std::map<uint32_t, Entry>> types_;
};

}  // namespace pax
