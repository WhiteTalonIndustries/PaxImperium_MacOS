#include "core/Settings.h"

#include <cstdlib>
#include <fstream>

namespace pax {

bool Settings::load(const std::string& path) {
    path_ = path;
    std::ifstream f(path);
    if (!f) return false;
    std::string line;
    while (std::getline(f, line)) {
        const auto eq = line.find('=');
        if (eq == std::string::npos || line.empty() || line[0] == '#') continue;
        values_[line.substr(0, eq)] = line.substr(eq + 1);
    }
    return true;
}

bool Settings::save() const {
    if (path_.empty()) return false;
    std::ofstream f(path_);
    if (!f) return false;
    for (auto& [k, v] : values_) f << k << '=' << v << '\n';
    return true;
}

int Settings::getInt(const std::string& key, int def) const {
    auto it = values_.find(key);
    return it == values_.end() ? def : std::atoi(it->second.c_str());
}

std::string Settings::get(const std::string& key, const std::string& def) const {
    auto it = values_.find(key);
    return it == values_.end() ? def : it->second;
}

}  // namespace pax
