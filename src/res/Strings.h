// STR# string lists (Data/StrData): u32 ?, u32 count, u32 byte_size, count x {u16 len, bytes}.
// Text is Mac Roman, matching the glyph indices of the pft fonts, so it is kept as raw bytes.
#pragma once
#include <map>
#include <string>
#include <vector>

#include "res/ResFile.h"

namespace pax {

class Strings {
public:
    bool load(const std::string& path);
    const std::string& get(uint32_t listId, uint32_t index) const;

private:
    std::map<uint32_t, std::vector<std::string>> lists_;
};

}  // namespace pax
