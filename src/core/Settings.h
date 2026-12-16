// Persistent key/value settings (replaces the game's PrefData, which stored e.g. the Game Setup
// spinner values under their pane ids, "10,002"). Stored as text: key=value per line.
#pragma once
#include <map>
#include <string>

#include "game/SpeciesDesign.h"

namespace pax {

class Settings {
public:
    bool load(const std::string& path);
    bool save() const;
    int getInt(const std::string& key, int def) const;
    std::string get(const std::string& key, const std::string& def = {}) const;
    void set(const std::string& key, int v) { values_[key] = std::to_string(v); }
    void set(const std::string& key, const std::string& v) { values_[key] = v; }

private:
    std::string path_;
    std::map<std::string, std::string> values_;
};

// Choices made in the new-game screens, handed to game creation.
struct NewGameSettings {
    int species = 0;        // stock index, or -1 for a custom design
    SpeciesDesign design;   // the chosen species (stock copy or the player's design)
    std::string empireName;
    int stars = 20, opponents = 15, difficulty = 3;
    int fleet = 0, flag = 0;
    uint32_t seed = 0;      // galaxy seed shown in the Game Setup preview (0 = not chosen yet)
};

}  // namespace pax
