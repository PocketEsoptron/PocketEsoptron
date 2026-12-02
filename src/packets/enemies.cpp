#include "enemies.hpp"
#include <map>
#include <string>
#include "../game_tables.hpp"
#include "../item_catalog.hpp"
#include "links.hpp"

namespace Enemies {
    // the handbook's names HoYoLAB writes another way
    static const std::map<std::string, std::string> RENAMED = {
        { "Fatui: Snezhnayan Maiden", "Fatui Mirror Maiden" },
        { "Fungus", "Fungi" },
        { "Natlan's Saurians", "Natlan Saurians" },
        { "Fatui Oprichnik", "Fatui Oprichniki" },
    };
    // families (a monster's id / 100) the handbook puts with another kind and
    // HoYoLAB doesn't
    static const std::map<uint32_t, std::string> SPLIT = {
        { 240103, "Ruin Grader" },
    };

    // families the handbook hasn't, elites both
    static const std::map<uint32_t, std::string> MISSING = {
        { 200201, "Eye of the Storm" },
        { 220201, "Abyss Herald" },
        { 220202, "Abyss Herald" },
    };

    Kinds::Kinds(const ItemCatalog::Catalog& catalog) : m_tables(&catalog.game) {
        std::map<std::string, int> types;
        for (const ItemCatalog::TypeGroup& group : catalog.groups)
            if (group.id == GROUP)
                for (const ItemCatalog::Type& type : group.types) {
                    // two of one name are no type
                    auto [at, added] = types.emplace(Links::NameKey(type.name), type.id);
                    if (!added && at->second != type.id) at->second = 0;
                }
        // HoYoLAB has a type without a name
        types.erase("");
        auto typeOf = [&](const std::string& name) {
            auto found = types.find(Links::NameKey(name));
            return found == types.end() ? 0 : found->second;
        };
        for (const GameTables::Enemy& kind : m_tables->enemies()) {
            auto renamed = RENAMED.find(kind.name);
            int kindType = kind.category == "Boss" ? 0 : typeOf(renamed == RENAMED.end() ? kind.name : renamed->second);
            for (uint32_t monster : kind.monsters) {
                auto split = SPLIT.find(monster / 100);
                int type = split == SPLIT.end() ? kindType : typeOf(split->second);
                auto [own, added] = m_byMonster.emplace(monster, type);
                if (!added && own->second != type)
                    own->second = 0;
                auto [family, first] = m_byFamily.emplace(monster / 100, type);
                if (!first && family->second != type)
                    family->second = 0;
                if (kind.category == "Elite") {
                    m_elite.insert(monster);
                    m_eliteFamilies.insert(monster / 100);
                }
            }
        }
        if (m_byMonster.empty())
            return;
        for (const auto& [family, name] : MISSING)
            if (m_byFamily.emplace(family, typeOf(name)).second)
                m_eliteFamilies.insert(family);
        for (const auto& [monster, type] : m_byMonster)
            if (type)
                m_types.insert(type);
        for (const auto& [family, name] : MISSING)
            if (int type = m_byFamily.at(family))
                m_types.insert(type);
    }

    bool Kinds::IsElite(const Learner::Monster& monster) const {
        if (m_byMonster.count(monster.id))
            return m_elite.count(monster.id) > 0;
        return m_eliteFamilies.count(monster.id / 100) > 0;
    }

    int Kinds::TypeOf(const Learner::Monster& monster) const {
        if (!m_tables || m_tables->namesOne(monster.title))
            return 0;
        auto own = m_byMonster.find(monster.id);
        if (own != m_byMonster.end())
            return own->second;
        auto family = m_byFamily.find(monster.id / 100);
        return family != m_byFamily.end() ? family->second : 0;
    }
}
