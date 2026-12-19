#ifndef GAME_TYPES_H
#define GAME_TYPES_H

#include "bn_fixed.h"

namespace sonny
{
    enum class ClassId : uint8_t { ASSASSIN = 0, DESTROYER = 1, GUARDIAN = 2 };
    enum class EffectType : uint8_t { DAMAGE, POISON, STUN, HEAL, SHIELD, FOCUS_STIM, MASS_HEAL, PURIFY };
    enum class BattleKind : uint8_t { STORY = 0, SIDE_PATROL = 1, SIDE_HAZARD = 2, OPT_BOSS = 3 };

    struct Skill
    {
        const char* name;
        int focus_cost;     // Negative restores Focus
        int power;          // Base % multiplier or flat heal
        int cooldown_max;
        EffectType effect;
    };

    struct ShopItem
    {
        const char* name;
        int cost;
        int atk_bonus;
        int def_bonus;
        int hp_bonus;
        bool is_weapon;
    };

    struct ConsumableDef
    {
        const char* name;
        const char* desc;
        int cost;
        int power;
    };

    struct Battler
    {
        const char* name;
        int hp, max_hp;
        int focus, max_focus;
        int atk, def;
        int xp_reward = 0;
        int gold_reward = 0;
        int poison_turns = 0;
        int stun_turns = 0;
        int shield_turns = 0;
        bool is_boss = false;
        bool phase2 = false;
        int cooldowns[4] = {0, 0, 0, 0};
        bool alive() const { return hp > 0; }
    };

    struct SaveData
    {
        uint32_t magic = 0x534F4E5D; // Compatible with v3 SRAM save!
        ClassId player_class = ClassId::ASSASSIN;
        int level = 1;
        int xp = 0;
        int gold = 110;
        int zone = 0;       // 0..3
        int stage = 0;      // 0 = Story Squad, 1 = Story Boss
        int skill_points = 3;

        uint8_t skill_ranks[3][4] = {
            {1, 1, 1, 1},
            {1, 1, 1, 1},
            {1, 1, 1, 1}
        };

        uint8_t owned_items = 0;
        int8_t equipped_weapon[3] = {-1, -1, -1};
        int8_t equipped_armor[3]  = {-1, -1, -1};

        uint8_t consumables[4] = {2, 1, 1, 1};
        uint8_t bounties_cleared = 0;

        bool manual_party  = false;
        bool bgm_enabled   = true;
        bool sfx_enabled   = true;
        bool shake_enabled = true;
    };

    inline constexpr int xp_to_next_level(int level)
    {
        return 100 + (level - 1) * 65;
    }

    inline constexpr const char* PARTY_NAMES[3] = { "SONNY", "LOUIS", "VERADUX" };

    inline constexpr const char* CLASS_NAMES[3] = { "ASSASSIN", "DESTROYER", "GUARDIAN" };

    inline constexpr const char* ZONE_NAMES[4] = {
        "WHITE NOVEMBER",
        "QUARANTINE DOCKS",
        "UNDERGROUND LAB",
        "ZPCI COMMAND"
    };

    inline constexpr const char* STORY_BOSS_NAMES[4] = {
        "WARDEN",
        "DOCK WARDEN",
        "ABOMINATION",
        "COMMANDER"
    };

    inline constexpr const char* BOUNTY_BOSS_NAMES[4] = {
        "IRON REAVER",
        "TOXIC STALKER",
        "BIO-JUGGERNAUT",
        "OMEGA DREADNOUGHT"
    };

    inline constexpr ShopItem SHOP_ITEMS[6] = {
        {"Rusty Cleaver",  60,  8,  0,  0, true},
        {"ZPCI Sabre",    140, 18,  2,  0, true},
        {"Bio-Edge",      260, 32,  4, 15, true},
        {"Riot Vest",      60,  0,  6, 25, false},
        {"ZPCI Plate",    150,  2, 14, 55, false},
        {"Exo-Chassis",   280,  5, 24, 95, false}
    };

    inline constexpr ConsumableDef CONSUMABLES[4] = {
        {"Medkit",      "HEAL LOWEST ALLY +80 HP",     35, 80},
        {"Focus Stim",  "RESTORE +50 FOCUS TO ACTOR",  30, 50},
        {"Antidote",    "CURE SQUAD + 2T SHIELD",      25,  0},
        {"Nano-Revive", "REVIVE FALLEN ALLY AT 60%",   75, 60}
    };

    inline constexpr Skill CLASS_SKILLS[3][4] = {
        { // ASSASSIN
            {"Strike",     -20, 100, 0, EffectType::DAMAGE},
            {"Venom Cut",   25, 115, 2, EffectType::POISON},
            {"Neuro-Stun",  35,  80, 3, EffectType::STUN},
            {"Mend",        30,  45, 2, EffectType::HEAL}
        },
        { // DESTROYER
            {"Smash",      -20, 115, 0, EffectType::DAMAGE},
            {"Break",       30, 160, 2, EffectType::DAMAGE},
            {"Shockwave",   40, 100, 3, EffectType::STUN},
            {"Adrenaline",  20,  35, 3, EffectType::HEAL}
        },
        { // GUARDIAN
            {"Pulse",      -25,  90, 0, EffectType::DAMAGE},
            {"Aegis",       25,   0, 3, EffectType::SHIELD},
            {"Bio-Drain",   30, 120, 2, EffectType::POISON},
            {"Reconstruct", 30,  65, 2, EffectType::HEAL}
        }
    };

    inline constexpr Skill LOUIS_SKILLS[4] = {
        {"Rifle Shot",  -20,  95, 0, EffectType::DAMAGE},
        {"Suppress",     25,  85, 3, EffectType::STUN},
        {"Field Med",    30,  50, 2, EffectType::HEAL},
        {"Focus Stim",   20,  40, 3, EffectType::FOCUS_STIM}
    };

    inline constexpr Skill VERADUX_SKILLS[4] = {
        {"Bio-Bolt",    -20,  85, 0, EffectType::DAMAGE},
        {"Rejuvenate",   25,  65, 2, EffectType::HEAL},
        {"Mass Mend",    45,  45, 3, EffectType::MASS_HEAL},
        {"Purify",       20,   0, 3, EffectType::PURIFY}
    };
}
#endif
