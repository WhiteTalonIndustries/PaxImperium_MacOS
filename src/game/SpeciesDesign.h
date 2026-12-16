// A species "race template": the 8 stock species (GameData RACE) and player-designed ones
// (Data/SpecData). Field layout, defaults and point costs follow the original class:
// reader FUN_00472730, writer FUN_004728f0, defaults FUN_004725e0, cost FUN_00472a70.
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace pax {

struct SpeciesDesign {
    enum Atmosphere { CarbonDioxide, MethaneAmmonia, OxygenNitrogen, SulfurDioxide, kAtmospheres };
    enum Physical { Anaerobic, Subterranean, Psychic, Predator, Aquatic, kPhysical };
    enum Cultural { Warrior, Scientist, Politician, Spy, Builder, Nomad, Merchant, kCultural };
    enum Characteristic { Research, Reproduction, Construction, Espionage, Finance, kCharacteristics };
    enum ResearchField { Weapons, Shielding, Ship, Colonial, Space, kResearch };

    static constexpr int kMaxPoints = 10;
    // Valid temperature preferences (Very Hot … Very Cold) and tolerances (FUN_00472c10 / c40).
    static constexpr int kTemperatures[6] = {160, 130, 100, 70, 40, 10};
    static constexpr int kTolerances[3] = {20, 40, 60};

    uint32_t id = 0;
    std::string name = "Unnamed";              // STR# 100 index 3
    std::string description = "No Description";  // STR# 85 index 0
    int portrait = 0;      // 0..17 → Advisors.img (portrait+1)*1000
    int temperature = 160;
    int tolerance = 60;
    std::array<bool, kAtmospheres> atmosphere{true, false, false, false};
    std::array<bool, kPhysical> physical{};
    std::array<bool, kCultural> cultural{};
    std::array<int8_t, kCharacteristics> characteristics{};  // −5..+5 (50%..150%)
    std::array<int8_t, kResearch> research{};                // −1..+1 (Low/Normal/High)

    // FUN_00472a70. Atmospheres: first free, each extra costs 1 (none needed when Anaerobic).
    int cost() const;
    int pointsRemaining() const { return kMaxPoints - cost(); }

    // Body after the class id/record id: name, description, portrait, temperature, tolerance, traits.
    static std::optional<SpeciesDesign> Parse(std::span<const uint8_t> body, size_t& offset);
    void serialize(std::vector<uint8_t>& out) const;

    // Data/SpecData: u16 'II' then records {u32 id, body}.
    static std::vector<SpeciesDesign> LoadSpecData(const std::string& path);
    static bool SaveSpecData(const std::string& path, const std::vector<SpeciesDesign>& list);
};

}  // namespace pax
