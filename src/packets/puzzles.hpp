#pragma once
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "world.hpp"

namespace GameTables { class Tables; }

// Puzzles the player solves while the overlay listens: torch puzzles, elemental
// monuments, Tri-Yana Seeds, time trials, Seelies, Prime Ice Constructs and the
// puzzles that end with their chest (CHEST_PUZZLES in puzzles.cpp). All parts of
// one puzzle share a group and the game sends each change of their state, so the
// group says when the puzzle is done. A Prime Ice Construct is done when a chest
// next to its parts is opened, or one unlocked by leading its snowland fae. A
// battle for a chest (First-Time Victory) is won when all its enemies are killed and
// its chest comes or unlocks. One that comes in done already is left alone.

namespace Puzzles {
    // HoYoLAB's types
    inline constexpr int SEELIE = 18, TRIAL = 64, MONUMENT = 70, TORCH = 71, SEEDS = 407, PRIME_ICE = 836, VICTORY = 79,
        MINI_PUZZLE = 77, PNEUMOUSIA = 499, ENERGY_TERMINAL = 542, JADEWATER_FRUIT = 544;

    enum class Part { None, Torch, Monument, TrialStart, Seed, Seelie, Court, PrimeIce, MeltableIce,
        SnowFae, EnergyOperator, ArkheLamp, JadewaterFruit };

    // what part of a puzzle a gadget is: a listed one, or any other gadget with
    // the same model name as one
    extern Part PartOf(uint32_t gadget, const GameTables::Tables& tables);

    struct Solved {
        int type = 0;
        uint64_t ms = 0;
        uint32_t group = 0;
        // more types its map item may be of, HoYoLAB files some puzzles under two
        std::vector<int> orTypes;
        // the parts its map item can sit at, where they were first seen
        std::vector<World::Object> at;
    };

    class Tracker {
    public:
        // Events of one moment belong together (a monument puzzle that failed
        // resets in the same moment its last monument lights), so what they
        // finish comes out once a later moment starts, or with Settle
        void Feed(const World::Event& event, const World::World& world, const GameTables::Tables& tables,
            std::vector<Solved>& out);
        void Settle(uint64_t ms, const World::World& world, const GameTables::Tables& tables, std::vector<Solved>& out);
        void Clear();
        // An enemy of the player's own world appeared or left, once that's known
        void FeedMonster(const World::Event& event, std::vector<Solved>& out);

    private:
        void finish(const World::World& world, const GameTables::Tables& tables, std::vector<Solved>& out);
        void check(uint32_t group, bool changed, bool opened, const World::World& world, const GameTables::Tables& tables,
            std::vector<Solved>& out);
        Part partOf(uint32_t gadget, const GameTables::Tables& tables);
        void addPrimeIce(const World::Object& o, Part part);
        void addChest(const World::Object& chest, uint64_t ms, const GameTables::Tables& tables, std::vector<Solved>& out);
        void win(uint32_t group, std::vector<Solved>& out);
        void addChestPuzzle(const World::Object& o, Part part, bool changed);

        std::unordered_map<uint32_t, Part> m_parts;
        // the listed gadgets' model names in m_namesOf
        std::unordered_map<std::string, Part> m_names;
        const GameTables::Tables* m_namesOf = nullptr;
        // the puzzle parts of each group, by entity
        std::unordered_map<uint32_t, std::set<uint64_t>> m_groups;
        // where each part was when it first showed up
        std::unordered_map<uint64_t, World::Object> m_first;
        // type, group and config of what came out, and of what came in done
        std::set<std::tuple<int, uint32_t, uint32_t>> m_done, m_doneBefore;
        // the moment being read and the groups it touched
        uint64_t m_ms = 0;
        std::unordered_set<uint32_t> m_arrived, m_changed;
        // the chests the moment opened, by group, as they were when opened (they leave right after)
        std::unordered_map<uint32_t, std::vector<World::Object>> m_opened;
        // where each group's Prime Ice Construct parts were when they showed up, by config,
        // and whether one of them is the construct or its stand
        struct PrimeIceGroup {
            bool construct = false;
            std::map<uint32_t, World::Vec3> parts;
        };
        std::unordered_map<uint32_t, PrimeIceGroup> m_primeIce;
        // the CHEST_PUZZLES parts of each group, and whether one of them changed its state
        std::unordered_map<uint32_t, std::map<Part, bool>> m_chestPuzzles;
        // the chests the game unlocked (group, config)
        std::set<std::pair<uint32_t, uint32_t>> m_unlocked;
        // each group's enemies: where they were born, by config, the ones still to kill,
        // when the last was killed, 0 while one is left, and when its chest came
        struct Battle {
            std::map<uint32_t, World::Object> enemies;
            std::set<uint32_t> left;
            uint64_t wonMs = 0, chestMs = 0;
        };
        std::unordered_map<uint32_t, Battle> m_battles;
    };
}
