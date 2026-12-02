#pragma once
#include <cstdint>
#include <set>
#include <unordered_map>
#include "learner.hpp"

namespace GameTables { class Tables; }
namespace ItemCatalog { class Catalog; }

// Which map item type each monster is: the game's handbook lists the monsters
// of each kind of enemy, and HoYoLAB has a type for each kind by the same name.

namespace Enemies {
    // HoYoLAB's Enemies group
    inline constexpr int GROUP = 50;

    // the catalog must outlive it
    class Kinds {
    public:
        Kinds() = default;
        explicit Kinds(const ItemCatalog::Catalog& catalog);

        // 0 for the world bosses that cost resin, for one there's only one of (a Local
        // Legend or a quest's) and for what isn't in the handbook (animals, summons)
        int TypeOf(const Learner::Monster& monster) const;
        // the handbook's, its kind has the stronger enemies
        bool IsElite(const Learner::Monster& monster) const;
        const std::set<int>& Types() const { return m_types; }

    private:
        const GameTables::Tables* m_tables = nullptr;
        std::unordered_map<uint32_t, int> m_byMonster;
        // a monster's id without its last two digits, its variant; 0 when two kinds share it
        std::unordered_map<uint32_t, int> m_byFamily;
        // of the handbook's kinds, and families whole
        std::set<uint32_t> m_elite, m_eliteFamilies;
        std::set<int> m_types;
    };
}
