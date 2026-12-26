#ifndef GEN_IV_BATTLE_FRONTIER_ANALYZER_MOVE_EXECUTION_H
#define GEN_IV_BATTLE_FRONTIER_ANALYZER_MOVE_EXECUTION_H

#include "battle_state.h"
#include "battle_state_proxy.h"
#include "item.h"
#include "policies.h"

inline std::array<int16_t, LEVEL + 1> DAMAGE_CACHE = [] {
    std::array<int16_t, LEVEL + 1> array{};
    array.fill(-1);
    return array;
}();

inline uint8_t get_crit_stage_for_attacker(
    const PokemonState& attacker,
    const Move move
) {
    uint8_t crit_modifier_addition = 0;
    if (move == Move::StoneEdge) {
        crit_modifier_addition++;
    }
    return attacker.get_status_stage(StatusWithStage::CritChanceModifier) +
        crit_modifier_addition;
}

template <typename... Policies>
uint16_t get_damage_of_move(
    const PolicyContainer<Policies...>& policy_container,
    const BattleState& battle_state,
    const MoveInfo* move_info,
    const Who who_attacker_is
) {
    if (move_info->category == Category::STATUS) {
        return 0;
    }

    // NOTE: If you add a new damage modifier here,
    // check if it should apply to hit_from_confusion or struggle.

    const bool is_player_attacker = who_attacker_is == Who::Player;
    const PokemonState& attacker =
        is_player_attacker
            ? battle_state.player
            : battle_state.opponent;
    const PokemonState& defender =
        is_player_attacker
            ? battle_state.opponent
            : battle_state.player;
    const Move move = move_info->move;
    const Ability defender_ability = defender.get_current_ability();
    if (defender_ability == Ability::FlashFire &&
        move_info->type == PokemonType::Fire
    ) [[unlikely]] {
        return 0;
    }
    if (move == Move::MirrorCoat && move_info->name != "MirrorCoat") [[unlikely]] {
        return 0;
    }

    const uint8_t attacker_level = attacker.level;
    int32_t damage = DAMAGE_CACHE[attacker_level];
    if (damage < 0) [[unlikely]] {
        damage = 2 * attacker_level / 5 + 2;
        DAMAGE_CACHE[attacker_level] = static_cast<int16_t>(damage);
    }

    uint16_t power = move_info->power;
    if (move == Move::Twister &&
        defender.has_move_status_with_stage(MoveStatusWithStage::SkyHigh)
    ) {
        power *= 2;
    }

    if (attacker.get_current_item_for_effect() == Item::WiseGlasses &&
        move_info->category == Category::SPECIAL) [[unlikely]
    ] {
        power = power + (power / 10);
    }

    if (move == Move::Facade && (
            attacker.has_status_condition(StatusCondition::PoisonStatus) ||
            attacker.has_status_condition(StatusCondition::BadlyPoisoned) ||
            attacker.has_status_condition(StatusCondition::Paralysis) ||
            attacker.has_status_condition(StatusCondition::Burn)
        )
    ) [[unlikely]] {
        power *= 2;
    }
    if (move == Move::Avalanche && attacker.took_damage_this_turn()
    ) [[unlikely]] {
        power *= 2;
    }
    const bool is_special = move_info->category == Category::SPECIAL;
    const Stat attack_category =
        is_special ? Stat::SpecialAttack : Stat::Attack;
    const Stat defense_category = is_special
                                      ? Stat::SpecialDefense
                                      : Stat::Defense;

    const Ability attacker_ability = attacker.get_current_ability();

    const uint8_t crit_stage = get_crit_stage_for_attacker(attacker, move);
    const Who who_defender_is =
        is_player_attacker
            ? Who::Opponent
            : Who::Player;
    const bool is_crit =
        move != Move::FutureSight && move != Move::DoomDesire &&
        defender_ability != Ability::BattleArmor && defender_ability !=
        Ability::ShellArmor &&
        !defender.has_status_with_stage(StatusWithStage::LuckyChanted) &&
        policy_container.roll_for_crit(
            calculate_crit_chance_based_on_stage(crit_stage),
            who_defender_is
        );

    const uint16_t attacker_attack =
        is_crit && attacker.get_stat_stage(attack_category) < 0
            ? attacker.get_original_stat(attack_category)
            : attacker.get_current_stat(attack_category);
    const uint16_t defender_defense =
        is_crit && defender.get_stat_stage(defense_category) > 0
            ? defender.get_original_stat(defense_category)
            : defender.get_current_stat(defense_category);
    damage = damage * power * attacker_attack / defender_defense;
    const uint8_t screen =
    (!is_crit &&
        ((is_special && defender.has_status_with_stage(
                StatusWithStage::LightScreening))
            || (!is_special && defender.
                has_status_with_stage(StatusWithStage::Reflecting))))
        ? 2
        : 1;
    const uint8_t burn =
        attacker.has_status_condition(StatusCondition::Burn) &&
        !is_special &&
        defender_ability != Ability::Guts
            ? 2
            : 1;
    damage = damage / 50 / burn / screen;

    const PokemonType move_type = move_info->type;
    const Weather weather = battle_state.get_weather();
    if (weather == Weather::Rain) {
        if (move_type == PokemonType::Water) {
            damage = damage * 3 / 2;
        } else if (move_type == PokemonType::Fire) {
            damage = damage / 2;
        }
    } else if (weather == Weather::Sun) {
        if (move_type == PokemonType::Fire) {
            damage = damage * 3 / 2;
        } else if (move_type == PokemonType::Water) {
            damage = damage / 2;
        }
    }

    if (attacker.has_status(Status::FlashFired) &&
        move_type == PokemonType::Fire
    ) {
        damage = damage * 3 / 2;
    }
    if (move == Move::SolarBeam &&
        (battle_state.has_weather(Weather::Rain) ||
            battle_state.has_weather(Weather::Fog) ||
            battle_state.has_weather(Weather::Sandstorm) ||
            battle_state.has_weather(Weather::Hail))
    ) {
        damage = damage / 2;
    }

    damage = damage + 2;

    const uint8_t crit = is_crit ? 2 : 1;
    damage = damage * crit;

    const Item attacker_item = attacker.get_current_item_for_effect();
    if (attacker_item == Item::LifeOrb) {
        damage = damage * 13 / 10;
    } else if (const int8_t n =
            attacker.get_move_status_stage(
                MoveStatusWithStage::MetronomeActive
            );
        n > 0
    ) {
        damage = (damage * 10 + damage * n) / 10;
    }
    if (attacker.has_status(Status::StoleMoveByMeFirst)) [[unlikely]] {
        damage = damage * 3 / 2;
    }
    const uint8_t random =
        move == Move::SpitUp
            ? 100
            : policy_container.roll_random(who_attacker_is);
    damage = damage * random / 100;
    const bool is_stab = attacker.has_type(move_type);
    if (is_stab) {
        if (attacker_ability == Ability::Adaptability) [[unlikely]]{
            damage = damage * 2;
        } else {
            damage = damage * 3 / 2;
        }
    }

    const uint16_t effectiveness = get_effectiveness(
        defender.get_types(),
        move_type
    );
    if (move != Move::Struggle &&
        move != Move::FutureSight &&
        move != Move::BeatUp &&
        move != Move::DoomDesire
    ) [[likely]] {
        damage = damage * effectiveness / 16;
    }
    if (effectiveness > 16) {
        if (attacker_ability != Ability::MoldBreaker &&
            (defender_ability == Ability::SolidRock ||
                defender_ability == Ability::Filter)
        ) [[unlikely]] {
            damage = damage * 3 / 4;
        }

        if (attacker_item == Item::ExpertBelt) [[unlikely]] {
            damage = damage * 6 / 5;
        }
    }
    if (effectiveness < 16 &&
        attacker_ability == Ability::TintedLens
    ) [[unlikely]] {
        damage = damage * 2;
    }
    const auto defender_item = defender.get_current_item_for_effect();
    if (effectiveness > 16 &&
        DAMAGE_REDUCING_BERRIES.contains(defender_item) &&
        DAMAGE_REDUCING_BERRIES.at(defender_item) == move_info->type
    ) [[unlikely]] {
        damage = damage / 2;
    }

    if (effectiveness != 0) {
        damage = std::max(1, damage);
    }
    return static_cast<uint16_t>(damage);
}

template <typename... Policies>
uint16_t execute_power_move(
    const PolicyContainer<Policies...>& policy_container,
    BattleState& battle_state,
    const MoveInfo* move,
    const Who who_attacker_is
) {
    const bool is_player_attacker = who_attacker_is == Who::Player;
    PokemonState& defender =
        is_player_attacker
            ? battle_state.opponent
            : battle_state.player;
    const Who who_defender_is =
        is_player_attacker
            ? Who::Opponent
            : Who::Player;

    const uint16_t hp_before = defender.get_current_stat(Stat::Health);
    const uint16_t damage = get_damage_of_move(
        policy_container,
        battle_state,
        move,
        who_attacker_is
    );

    if (try_apply_damage_to_pokemon_state(
        policy_container,
        defender,
        who_defender_is,
        damage,
        DamageSource::OtherPokemonPowerMove
    )) {
        defender.set_last_move_that_dealt_damage(move->move, damage);
    }

    const auto defender_item = defender.get_current_item_for_effect();
    if (get_effectiveness(defender.get_types(), move->type) > 16 &&
        DAMAGE_REDUCING_BERRIES.contains(defender_item) &&
        DAMAGE_REDUCING_BERRIES.at(defender_item) == move->type
    ) [[unlikely]] {
        defender.clear_current_item();
    }
    return hp_before - defender.get_current_stat(Stat::Health);
}

template <typename... Policies>
uint16_t calculate_confused_hit_damage(
    const PolicyContainer<Policies...>& policy_container,
    const PokemonState& attacker,
    const Who who_attacker_is
) {
    const uint8_t attacker_level = attacker.level;
    int32_t damage = DAMAGE_CACHE[attacker_level];
    if (damage < 0) {
        damage = 2 * attacker_level / 5 + 2;
        DAMAGE_CACHE[attacker_level] = static_cast<uint16_t>(damage);
    }
    uint32_t power = 40;
    if (attacker.get_current_ability() == Ability::Technician) {
        power = static_cast<uint16_t>(power * 3u / 2u);
    }
    const Item attacker_item = attacker.get_current_item_for_effect();
    if (attacker_item == Item::SilkScarf) {
        power = static_cast<uint16_t>(power * 6u / 5u);
    }
    // TODO Power boosted by 50% if Helping Hand is in effect

    uint32_t attacker_attack = attacker.get_current_stat(Stat::Attack);
    if (attacker_item == Item::ChoiceBand) {
        attacker_attack = static_cast<uint16_t>(attacker_attack * 3u / 2u);
    }
    // TODO Attack possibly boosted by Thick Club or Light Ball; but do they?

    const uint16_t defender_defense = attacker.get_current_stat(Stat::Defense);
    damage = damage * power * attacker_attack / defender_defense;
    const uint8_t burn = attacker.get_current_status_condition() ==
                         StatusCondition::Burn
                             ? 2
                             : 1;
    damage = damage / 50 / burn;
    damage = damage + 2;
    const uint8_t random =
        policy_container.roll_random_confusion(who_attacker_is);
    damage = damage * random / 100;
    damage = std::max(1, damage);
    return static_cast<uint16_t>(damage);
}

template <typename... Policies>
void hit_from_confusion(
    const PolicyContainer<Policies...>& policy_container,
    PokemonState& attacker,
    const Who who_attacker_is
) {
    try_apply_damage_to_pokemon_state(
        policy_container,
        attacker,
        who_attacker_is,
        calculate_confused_hit_damage(
            policy_container,
            attacker,
            who_attacker_is
        ),
        DamageSource::HitInConfusion
    );
}

inline void execute_moonlight(PokemonState& player, const Weather weather) {
    const uint16_t max_hp = player.get_original_stat(Stat::Health);
    uint16_t hp_gained;
    if (weather == Weather::Clear) [[likely]] {
        hp_gained = static_cast<uint16_t>(max_hp / 2);
    } else if (weather == Weather::Sun) {
        hp_gained = static_cast<uint16_t>(max_hp * 2 / 3);
    } else {
        hp_gained = static_cast<uint16_t>(max_hp / 4);
    }
    player.add_hp(hp_gained);
}

template <typename... Policies>
void roll_confusion(
    const PolicyContainer<Policies...>& policy_container,
    PokemonState& defender,
    const Who who,
    const int8_t chance
) {
    if (policy_container.roll_for_confusion(chance, who)) {
        // 1 to 4 since the game decrements before acting,
        // but this engine decrements after the confusion check
        defender.set_confused(policy_container.roll_turns_confused(who));
    }
}

template <typename... Policies>
void roll_sleep(
    const PolicyContainer<Policies...>& policy_container,
    PokemonState& defender,
    const Who who,
    const int8_t chance
) {
    if (policy_container.roll_for_sleep(chance)) {
        // 1 to 4 since the game decrements before acting,
        // but this engine decrements after the sleep check
        defender.set_sleep(policy_container.roll_turns_asleep(who));
    }
}

template <typename... Policies>
void roll_freeze(
    const PolicyContainer<Policies...>& policy_container,
    const Weather weather,
    PokemonState& defender,
    const Who who,
    const int8_t chance
) {
    if (weather != Weather::Sun &&
        policy_container.roll_for_freeze(chance, who)
    ) {
        defender.try_set_status_condition(StatusCondition::Freeze);
    }
}

template <typename... Policies>
void roll_paralysis(
    const PolicyContainer<Policies...>& policy_container,
    PokemonState& defender,
    const Who who,
    const int8_t chance
) {
    if (defender.get_current_ability() != Ability::MagicGuard &&
        policy_container.roll_for_paralysis(chance, who)
    ) {
        defender.try_set_status_condition(StatusCondition::Paralysis);
    }
}

template <typename... Policies>
void roll_burn(
    const PolicyContainer<Policies...>& policy_container,
    PokemonState& defender,
    const Who who_defender_is,
    const int8_t chance
) {
    if (defender.get_current_ability() != Ability::MagicGuard &&
        policy_container.roll_for_burn(chance, who_defender_is)
    ) {
        defender.try_set_status_condition(StatusCondition::Burn);
    }
}

inline bool move_always_hits(
    const BattleState& battle_state,
    [[maybe_unused]] const Who who_attacker_is,
    const Move move
) {
    if ((move == Move::Blizzard &&
            battle_state.has_weather(Weather::Hail)) ||
        (move == Move::Thunder &&
            battle_state.has_weather(Weather::Rain))
    )[[unlikely]] {
        return true;
    }

    const bool is_player_attacker = who_attacker_is == Who::Player;
    const PokemonState defender_state =
        is_player_attacker
            ? battle_state.opponent
            : battle_state.player;
    if (move == Move::AerialAce && !defender_state.is_semi_invulnerable()) {
        return true;
    }

    return false;
}

enum class PreMoveExecutionResult {
    Missed,
    NoEffect,
    Hit,
    HitNoEffect
};

constexpr bool move_will_hit(const PreMoveExecutionResult result) {
    return result == PreMoveExecutionResult::Hit ||
        result == PreMoveExecutionResult::HitNoEffect;
}

constexpr bool move_will_hit_with_effect(const PreMoveExecutionResult result) {
    return result == PreMoveExecutionResult::Hit;
}

template <typename... Policies>
PreMoveExecutionResult check_move_pre_execution(
    const PolicyContainer<Policies...>& policy_container,
    const BattleState& battle_state,
    const MoveInfo* attacker_move_info,
    const Who who_attacker_is
) {
    const bool is_player_attacker = who_attacker_is == Who::Player;
    const auto move_type = attacker_move_info->type;
    const PokemonState* attacker_state =
        is_player_attacker
            ? &battle_state.player
            : &battle_state.opponent;
    const PokemonState* defender_state =
        is_player_attacker
            ? &battle_state.opponent
            : &battle_state.player;

    const auto attacker_move = attacker_move_info->move;
    if (policy_container.does_move_miss_due_to_accuracy_and_evasion(
            battle_state,
            attacker_move_info,
            who_attacker_is
        )
        &&
        !move_always_hits(
            battle_state,
            who_attacker_is,
            attacker_move
        )
    ) {
        return PreMoveExecutionResult::Missed;
    }

    if (attacker_move_info->category != Category::STATUS &&
        get_effectiveness(defender_state->get_types(), move_type) == 0
    ) {
        return PreMoveExecutionResult::HitNoEffect;
    }

    if ((attacker_move == Move::SunnyDay &&
            battle_state.has_weather(Weather::Sun)) ||
        (attacker_move == Move::Hail &&
            battle_state.has_weather(Weather::Hail)) ||
        (attacker_move == Move::RainDance &&
            battle_state.has_weather(Weather::Rain))
    ) {
        return PreMoveExecutionResult::NoEffect;
    }

    if (attacker_move == Move::LightScreen &&
        attacker_state->has_status_with_stage(StatusWithStage::LightScreening)
    ) {
        return PreMoveExecutionResult::NoEffect;
    }

    if ((attacker_move == Move::Twister || attacker_move == Move::Thunder) &&
        defender_state->is_semi_invulnerable()
    ) [[unlikely]] {
        return defender_state->has_move_status_with_stage(
                   MoveStatusWithStage::SkyHigh)
                   ? PreMoveExecutionResult::Hit
                   : PreMoveExecutionResult::NoEffect;
    }

    if (((attacker_move == Move::Blizzard &&
                battle_state.has_weather(Weather::Hail)) ||
            (attacker_move == Move::Thunder &&
                battle_state.has_weather(Weather::Rain))) &&
        defender_state->is_semi_invulnerable()
    ) [[unlikely]] {
        return
            attacker_move == Move::Thunder &&
            defender_state->has_move_status_with_stage(
                MoveStatusWithStage::SkyHigh
            )
                ? PreMoveExecutionResult::Hit
                : PreMoveExecutionResult::NoEffect;
    }

    const Ability defender_ability = defender_state->get_current_ability();
    if (defender_ability == Ability::Levitate &&
        move_type == PokemonType::Ground
    ) [[unlikely]] {
        return PreMoveExecutionResult::HitNoEffect;
    }

    if (attacker_move == Move::Rest &&
        (attacker_state->has_status_with_stage(StatusWithStage::Asleep) ||
            attacker_state->get_current_stat(Stat::Health) ==
            attacker_state->get_original_stat(Stat::Health))) {
        return PreMoveExecutionResult::NoEffect;
    }

    if (attacker_move == Move::Moonlight &&
        attacker_state->get_current_stat(Stat::Health) ==
        attacker_state->get_original_stat(Stat::Health)
    ) {
        return PreMoveExecutionResult::NoEffect;
    }

    // All cases where this is false should be above
    if (defender_state->is_semi_invulnerable()) {
        return PreMoveExecutionResult::NoEffect;
    }

    if (attacker_move == Move::MirrorCoat &&
        (attacker_state->get_last_move_that_dealt_damage().move ==
            Move::MoveCount ||
            get_move_info(
                attacker_state->get_last_move_that_dealt_damage().move
            )->category != Category::SPECIAL)
    ) {
        return PreMoveExecutionResult::NoEffect;
    }

    return PreMoveExecutionResult::Hit;
}

template <typename... Policies>
uint16_t get_struggle_damage(
    const PolicyContainer<Policies...>& policy_container,
    const PokemonState& attacker,
    const PokemonState& defender,
    const Who who_attacker_is
) {
    const auto attacker_level = attacker.level;
    int32_t damage = DAMAGE_CACHE[attacker_level];
    if (damage < 0) {
        damage = 2 * attacker_level / 5 + 2;
        DAMAGE_CACHE[attacker_level] = static_cast<int16_t>(damage);
    }

    constexpr uint16_t power = 50;
    constexpr auto attack_category = Stat::Attack;
    constexpr auto defense_category = Stat::Defense;

    const Ability defender_ability = defender.get_current_ability();
    const bool is_player_attacker = who_attacker_is == Who::Player;
    const Who who_defender_is =
        is_player_attacker
            ? Who::Opponent
            : Who::Player;
    const bool is_crit =
        defender_ability != Ability::BattleArmor &&
        defender_ability != Ability::ShellArmor &&
        !defender.has_status_with_stage(StatusWithStage::LuckyChanted) &&
        policy_container.roll_for_crit(
            calculate_crit_chance_based_on_stage(
                attacker.get_status_stage(StatusWithStage::CritChanceModifier)
            ),
            who_defender_is
        );

    const uint16_t attacker_attack =
        is_crit && attacker.get_stat_stage(attack_category) < 0
            ? attacker.get_original_stat(attack_category)
            : attacker.get_current_stat(attack_category);
    const uint16_t defender_defense =
        is_crit && defender.get_stat_stage(defense_category) > 0
            ? defender.get_original_stat(defense_category)
            : defender.get_current_stat(defense_category);
    damage = damage * power * attacker_attack / defender_defense;
    const uint8_t screen =
    (!is_crit && defender.
        has_status_with_stage(StatusWithStage::Reflecting))
        ? 2
        : 1;
    const uint8_t burn =
        attacker.get_current_status_condition() == StatusCondition::Burn
            ? 2
            : 1;
    damage = damage / 50 / burn / screen;
    damage = damage + 2;

    const uint8_t crit = is_crit ? 2 : 1;
    damage = damage * crit;

    const Item attacker_item = attacker.get_current_item_for_effect();
    if (attacker_item == Item::LifeOrb) {
        damage = damage * 13 / 10;
    } else if (const int8_t n =
            attacker.get_move_status_stage(MoveStatusWithStage::MetronomeActive)
        ;
        n > 0
    ) {
        damage = (damage * 10 + damage * n) / 10;
    }
    const uint8_t random = policy_container.roll_random(who_attacker_is);
    damage = damage * random / 100;
    damage = std::max(1, damage);
    return static_cast<uint16_t>(damage);
}

template <typename... Policies>
uint16_t execute_struggle(
    const PolicyContainer<Policies...>& policy_container,
    [[maybe_unused]] BattleState& battle_state,
    PokemonState& attacker,
    PokemonState& defender,
    const Who who_attacker_is
) {
    const PreMoveExecutionResult pre_move_execution_result =
        check_move_pre_execution(
            policy_container,
            battle_state,
            get_move_info(Move::Struggle),
            who_attacker_is
        );
    if (!move_will_hit(pre_move_execution_result)
    ) {
        return 0;
    }

    uint16_t damage = get_struggle_damage(
        policy_container,
        attacker,
        defender,
        who_attacker_is
    );
    const auto defender_item = defender.get_current_item_for_effect();
    if (defender_item == Item::ChilanBerry) {
        damage = damage / 2;
        defender.clear_current_item();
    }
    const Who who_defender_is =
        who_attacker_is == Who::Player
            ? Who::Opponent
            : Who::Player;

    const uint16_t hp_before = defender.get_current_stat(Stat::Health);
    if (try_apply_damage_to_pokemon_state(
        policy_container,
        defender,
        who_defender_is,
        damage,
        DamageSource::OtherPokemonPowerMove
    )) {
        defender.set_last_move_that_dealt_damage(
            Move::Struggle,
            hp_before - defender.get_current_stat(Stat::Health)
        );
    }
    try_apply_damage_to_pokemon_state(
        policy_container,
        attacker,
        who_attacker_is,
        attacker.get_original_stat(Stat::Health) / 4,
        DamageSource::Recoil
    );

    return hp_before - defender.get_current_stat(Stat::Health);
}

template <Stat stat, typename... Policies>
void roll_stat_drop(
    const PolicyContainer<Policies...>& policy_container,
    PokemonState& state,
    const Who whose_stat_dropped,
    const int8_t stage_diff,
    const uint8_t probability,
    const StatDropSource source
) {
    if (policy_container.roll_stat_drop(probability, whose_stat_dropped)) {
        state.decrease_stat_stage<stat>(stage_diff, source);
    }
}

template <typename... Policies>
void roll_flinch(
    const PolicyContainer<Policies...>& policy_container,
    PokemonState& state,
    const Who who,
    const uint8_t probability
) {
    if (policy_container.roll_for_flinch(probability, who)) {
        state.set_status(Status::Flinched);
    }
}

template <typename... Policies>
void apply_move_effects_to_defender(
    const PolicyContainer<Policies...>& policy_container,
    BattleState& battle_state,
    const Move attacker_move,
    const Who who_attacker_is,
    const uint16_t damage
) {
    const bool is_player_attacker = who_attacker_is == Who::Player;
    const Who who_defender_is =
        is_player_attacker
            ? Who::Opponent
            : Who::Player;
    PokemonState& defender =
        who_defender_is == Who::Opponent
            ? battle_state.opponent
            : battle_state.player;
    const Weather weather = battle_state.get_weather();
    if (move_has_flag(attacker_move, MoveFlag::CONFUSES_DEFENDER_10)
    ) [[unlikely]] {
        roll_confusion(
            policy_container,
            defender,
            who_defender_is,
            10
        );
    } else if (move_has_flag(attacker_move, MoveFlag::CONFUSES_DEFENDER_20)
    ) [[unlikely]] {
        roll_confusion(
            policy_container,
            defender,
            who_defender_is,
            20
        );
    } else if (move_has_flag(attacker_move, MoveFlag::CONFUSES_DEFENDER_100)
    ) [[unlikely]] {
        defender.set_confused(
            policy_container.roll_turns_confused(who_defender_is)
        );
    }

    if (move_has_flag(attacker_move, MoveFlag::FREEZES_DEFENDER_10)
    ) [[unlikely]] {
        roll_freeze(policy_container, weather, defender, who_defender_is, 10);
    }

    if (move_has_flag(attacker_move, MoveFlag::PARALYZES_DEFENDER_10)
    )[[unlikely]] {
        roll_paralysis(policy_container, defender, who_defender_is, 10);
    } else if (move_has_flag(attacker_move, MoveFlag::PARALYZES_DEFENDER_30)
    )[[unlikely]] {
        roll_paralysis(policy_container, defender, who_defender_is, 30);
    } else if (move_has_flag(attacker_move, MoveFlag::PARALYZES_DEFENDER_100)
    )[[unlikely]] {
        defender.try_set_status_condition(StatusCondition::Paralysis);
    }

    if (move_has_flag(attacker_move, MoveFlag::BURNS_DEFENDER_10)
    ) [[unlikely]] {
        roll_burn(policy_container, defender, who_defender_is, 10);
    }

    if (move_has_flag(attacker_move, MoveFlag::BADLY_POISONS_100)
    ) [[unlikely]] {
        defender.try_set_status_condition(StatusCondition::BadlyPoisoned);
    }

    if (move_has_flag(
            attacker_move,
            MoveFlag::LOWERS_DEFENDER_SPECIAL_ATTACK_ONE_STAGE_50
        )
    ) [[unlikely]] {
        roll_stat_drop<Stat::SpecialAttack, Policies...>(
            policy_container,
            defender,
            who_defender_is,
            1,
            50,
            StatDropSource::OtherMove
        );
    }

    if (move_has_flag(
            attacker_move,
            MoveFlag::LOWERS_DEFENDER_DEFENSE_ONE_STAGE_20
        )
    ) [[unlikely]] {
        roll_stat_drop<Stat::Defense, Policies...>(
            policy_container,
            defender,
            who_defender_is,
            1,
            20,
            StatDropSource::OtherMove
        );
    }

    if (move_has_flag(
            attacker_move,
            MoveFlag::LOWERS_DEFENDER_SPECIAL_DEFENSE_ONE_STAGE_10
        )
    ) [[unlikely]] {
        roll_stat_drop<Stat::SpecialDefense, Policies...>(
            policy_container,
            defender,
            who_defender_is,
            1,
            10,
            StatDropSource::OtherMove
        );
    }

    if (move_has_flag(
            attacker_move,
            MoveFlag::LOWERS_DEFENDER_SPECIAL_DEFENSE_ONE_STAGE_20
        )
    ) [[unlikely]] {
        roll_stat_drop<Stat::SpecialDefense, Policies...>(
            policy_container,
            defender,
            who_defender_is,
            1,
            20,
            StatDropSource::OtherMove
        );
    }


    if (move_has_flag(
            attacker_move,
            MoveFlag::LOWERS_DEFENDER_SPEED_ONE_STAGE_100
        )
    ) [[unlikely]] {
        defender.decrease_stat_stage<Stat::Speed>(
            1,
            StatDropSource::OtherMove
        );
    } else if (move_has_flag(
            attacker_move,
            MoveFlag::LOWERS_DEFENDER_SPEED_TWO_STAGES_100
        )
    ) [[unlikely]] {
        defender.decrease_stat_stage<Stat::Speed>(
            2,
            StatDropSource::OtherMove
        );
    }

    const MoveInfo* attacker_move_info = get_move_info(attacker_move);
    if (defender.get_current_ability() == Ability::FlashFire &&
        attacker_move_info->type == PokemonType::Fire
    ) [[unlikely]] {
        defender.set_status(Status::FlashFired);
    }

    if (damage > 0 &&
        attacker_move_info->type == PokemonType::Fire &&
        defender.get_current_status_condition() == StatusCondition::Freeze
    ) [[unlikely]] {
        defender.clear_status_condition();
    }

    // TODO see test_todo.txt for missing flinch related features
    const Ability defender_ability = defender.get_current_ability();
    if ((defender_ability != Ability::InnerFocus &&
            defender_ability != Ability::ShieldDust)
    ) [[unlikely]] {
        if (move_has_flag(attacker_move, MoveFlag::FLINCHES_DEFENDER_30)) {
            roll_flinch(policy_container, defender, who_defender_is, 30);
        } else if (move_has_flag(
                attacker_move,
                MoveFlag::FLINCHES_DEFENDER_20
            )
        ) {
            roll_flinch(policy_container, defender, who_defender_is, 20);
        } else if (
            move_has_flag(attacker_move, MoveFlag::FLINCHES_DEFENDER_10)
        ) {
            roll_flinch(policy_container, defender, who_defender_is, 10);
        }

        const PokemonState& attacker =
            is_player_attacker
                ? battle_state.player
                : battle_state.opponent;
        const auto attacker_item = attacker.get_current_item_for_effect();
        if (attacker_item == Item::KingsRock &&
            move_has_flag(attacker_move, MoveFlag::AFFECTED_BY_KINGS_ROCK)
        ) {
            roll_flinch(policy_container, defender, who_defender_is, 10);
        }
    }
}

template <typename... Policies>
uint16_t execute_mirror_coat(
    const PolicyContainer<Policies...>& policy_container,
    BattleState& battle_state,
    Who who_attacker_is
) {
    const PreMoveExecutionResult pre_move_execution_result =
        check_move_pre_execution(
            policy_container,
            battle_state,
            get_move_info(Move::MirrorCoat),
            who_attacker_is
        );
    if (!move_will_hit(pre_move_execution_result)
    ) {
        return 0;
    }

    const bool is_player_attacker = who_attacker_is == Who::Player;
    PokemonState& attacker =
        is_player_attacker
            ? battle_state.player
            : battle_state.opponent;
    static MoveInfo mirror_coat_when_no_damage_taken{
        .name = "MirrorCoat",
        .move = Move::MirrorCoat,
        .type = PokemonType::Psychic,
        .category = Category::SPECIAL,
        .power = 1,
        .accuracy = 100,
        .power_points = 99,
        .effect_percent = 100
    };
    const uint16_t damage =
        attacker.get_last_move_that_dealt_damage().damage > 0
            ? static_cast<uint16_t>(
                std::max(
                    1,
                    attacker.get_last_move_that_dealt_damage().damage * 2
                )
            )
            : get_damage_of_move(
                policy_container,
                battle_state,
                &mirror_coat_when_no_damage_taken,
                who_attacker_is
            );
    PokemonState& defender =
        is_player_attacker
            ? battle_state.opponent
            : battle_state.player;
    const Who who_defender_is =
        who_attacker_is == Who::Player
            ? Who::Opponent
            : Who::Player;

    const uint16_t hp_before = defender.get_current_stat(Stat::Health);
    if (move_will_hit_with_effect(pre_move_execution_result)) {
        if (try_apply_damage_to_pokemon_state(
            policy_container,
            defender,
            who_defender_is,
            damage,
            DamageSource::OtherPokemonPowerMove
        )) {
            defender.set_last_move_that_dealt_damage(
                Move::MirrorCoat,
                hp_before - defender.get_current_stat(Stat::Health)
            );
        }
    } else {
        defender.set_last_move_that_dealt_damage(Move::MirrorCoat, 0);
    }
    return hp_before - defender.get_current_stat(Stat::Health);
}

template <typename... Policies>
uint16_t execute_move(
    const PolicyContainer<Policies...>& policy_container,
    BattleState& battle_state,
    const Who who_attacker_is,
    const Move attacker_move
) {
    const MoveInfo* attacker_move_info = get_move_info(attacker_move);
    if (attacker_move == Move::MoveCount) [[unlikely]] {
        throw std::runtime_error("Unable to execute no move");
    }

    const bool is_player_attacker = who_attacker_is == Who::Player;
    PokemonState& attacker =
        is_player_attacker
            ? battle_state.player
            : battle_state.opponent;
    // A KO'd attacker can still execute a move; needed for hits to KO lookahead
    // if (attacker.get_current_stat(Stat::Health) <= 0) {
    //     return 0;
    // }

    PokemonState& defender =
        is_player_attacker
            ? battle_state.opponent
            : battle_state.player;

    if (defender.get_current_stat(Stat::Health) <= 0) {
        return 0;
    }
    const Ability defender_ability = defender.get_current_ability();

    attacker.set_last_used_move(Move::MoveCount);
    battle_state.set_last_used_move(Move::MoveCount);

    bool pressure_active = false;
    if (defender_ability == Ability::Pressure &&
        !(move_has_flag(attacker_move, MoveFlag::TARGETS_SELF) ||
            (!attacker.has_type(PokemonType::Ghost) &&
                attacker_move == Move::Curse))
    ) {
        pressure_active = true;
    }
    auto decrement_move_power_point = [&]() {
        attacker.decrement_power_point(attacker_move, pressure_active);
    };
    auto consume_power_point_if_solar_beam = [&]() {
        if (attacker_move == Move::SolarBeam &&
            battle_state.has_weather(Weather::Sun)
        ) {
            decrement_move_power_point();
        }
    };

    // The freeze check has to be before clearing the recharge flag
    if (attacker.get_current_status_condition() ==
        StatusCondition::Freeze
    ) [[unlikely]] {
        if (policy_container.roll_for_thaw(20, who_attacker_is) ||
            attacker_move == Move::FlameWheel ||
            attacker_move == Move::FlareBlitz ||
            attacker_move == Move::SacredFire
        ) [[unlikely]] {
            attacker.clear_status_condition();
        } else {
            consume_power_point_if_solar_beam();
            return 0;
        }
    }

    // The recharge flag can only be cleared after the freeze check
    if (attacker.has_status_with_stage(StatusWithStage::Recharging)) {
        attacker.clear_status_with_stage(StatusWithStage::Recharging);
        return 0;
    }

    if (attacker.has_status(Status::Flinched)) {
        attacker.clear_status(Status::Flinched);
        consume_power_point_if_solar_beam();
        return 0;
    }

    if (attacker.has_status_with_stage(StatusWithStage::Asleep))
    [[unlikely]] {
        consume_power_point_if_solar_beam();
        return 0;
    }

    if (attacker.get_current_status_condition() ==
        StatusCondition::Paralysis
    )[[unlikely]] {
        if (!policy_container.can_move_while_paralyzed(25, who_attacker_is)
        ) [[unlikely]] {
            consume_power_point_if_solar_beam();
            return 0;
        }
    }

    // Sleep, paralysis and flinching must be checked for before confusion!
    // "Being unable to attack for other reasons"
    // also must return before the confusion check!

    const auto attacker_item = attacker.get_current_item_for_effect();
    if (attacker.get_status_stage(StatusWithStage::Confused) > 0) {
        if (policy_container.roll_for_self_hit(50, who_attacker_is)) {
            hit_from_confusion(
                policy_container,
                attacker,
                who_attacker_is
            );
            attacker.decrement_status_with_stage_value(
                StatusWithStage::Confused
            );
            consume_power_point_if_solar_beam();
            return 0;
        }
    }

    // Moves should only be considered "executed" past this point!
    // =========================================================================
    auto commit_move_execution = [&]() {
        if (attacker.has_status_with_stage(StatusWithStage::Confused)) {
            attacker.decrement_status_with_stage_value(
                StatusWithStage::Confused
            );
        }
        decrement_move_power_point();
        attacker.set_last_used_move(attacker_move);
        battle_state.set_last_used_move(attacker_move);
    };

    // Struggle does it's own pre move execution check
    if (attacker_move == Move::Struggle) {
        return execute_struggle(
            policy_container,
            battle_state,
            attacker,
            defender,
            who_attacker_is
        );
    }

    const PreMoveExecutionResult pre_move_execution_result =
        check_move_pre_execution(
            policy_container,
            battle_state,
            attacker_move_info,
            who_attacker_is
        );
    if (!move_will_hit(pre_move_execution_result)) {
        commit_move_execution();
        return 0;
    }
    if (!move_will_hit_with_effect(pre_move_execution_result)) {
        defender.set_last_move_that_dealt_damage(attacker_move, 0);
        commit_move_execution();
        return 0;
    }

    if (attacker_move == Move::Curse) {
        if (attacker.has_type(PokemonType::Ghost)) {
            if (!defender.is_semi_invulnerable()) {
                try_apply_damage_to_pokemon_state(
                    policy_container,
                    attacker,
                    who_attacker_is,
                    attacker.get_original_stat(Stat::Health) / 2,
                    DamageSource::UsedCurse
                );
                defender.set_status(Status::Cursed);
            }
        } else {
            attacker.increase_stat_stage<Stat::Attack>(1);
            attacker.increase_stat_stage<Stat::Defense>(1);
            attacker.decrease_stat_stage<Stat::Speed>(
                1,
                StatDropSource::Self
            );
        }
    }

    if (move_has_flag(attacker_move, MoveFlag::REQUIRES_CHARGING_TURN)) {
        if (!attacker.get_move_status_stage(MoveStatusWithStage::Charging) &&
            !(attacker_move == Move::SolarBeam &&
                battle_state.has_weather(Weather::Sun))
        ) {
            attacker.set_move_status_with_stage(
                MoveStatusWithStage::Charging,
                attacker_move,
                1
            );
            return 0;
        }
        // Move will be executed
        attacker.clear_move_status_with_stage(MoveStatusWithStage::Charging);
    }

    if (attacker_move == Move::Hail) {
        uint8_t turns = 5;
        if (attacker_item == Item::IcyRock) {
            turns = 8;
        }
        battle_state.set_weather(Weather::Hail, turns);
    } else if (attacker_move == Move::SunnyDay) {
        uint8_t turns = 5;
        if (attacker_item == Item::HeatRock) {
            turns = 8;
        }
        battle_state.set_weather(Weather::Sun, turns);
    } else if (attacker_move == Move::RainDance) {
        uint8_t turns = 5;
        if (attacker_item == Item::DampRock) {
            turns = 8;
        }
        battle_state.set_weather(Weather::Rain, turns);
    }

    if (attacker_move == Move::LightScreen) {
        uint8_t turns = 5;
        if (attacker_item == Item::LightClay) {
            turns = 8;
        }
        attacker.set_status_with_stage(StatusWithStage::LightScreening, turns);
    }

    if (attacker_move == Move::Rest) {
        const auto attacker_ability = attacker.get_current_ability();
        if (attacker.has_status_with_stage(StatusWithStage::HealBlocked)) {
            bool use_struggle = true;
            for (const auto move :
                 attacker.get_moves(
                     policy_container.can_use_less_accurate_moves(
                         who_attacker_is
                     )
                 )
            ) {
                if (move != Move::Rest &&
                    attacker.has_power_points(move)
                ) {
                    use_struggle = false;
                }
            }
            if (use_struggle) {
                return execute_struggle(
                    policy_container,
                    battle_state,
                    attacker,
                    defender,
                    who_attacker_is
                );
            }
            commit_move_execution();
            return 0;
        }

        if (attacker.get_current_stat(Stat::Health) ==
            attacker.get_original_stat(Stat::Health) ||
            attacker_ability == Ability::Insomnia ||
            attacker_ability == Ability::VitalSpirit ||
            (attacker_ability != Ability::Soundproof &&
                battle_state.has_field_status(FieldStatus::UproarActive))
        ) {
            commit_move_execution();
            return 0;
        }

        // Rest is usable
        attacker.add_hp(attacker.get_original_stat(Stat::Health));
        const StatusCondition status_condition =
            attacker.get_current_status_condition();
        if (status_condition == StatusCondition::PoisonStatus ||
            status_condition == StatusCondition::BadlyPoisoned ||
            status_condition == StatusCondition::Paralysis ||
            status_condition == StatusCondition::Burn
        ) {
            attacker.clear_status_condition();
        }

        if (attacker_ability == Ability::EarlyBird)
        [[unlikely]] {
            attacker.set_sleep(2);
        } else {
            attacker.set_sleep(3);
        }
        commit_move_execution();
        return 0;
    }

    if (attacker_move == Move::Substitute &&
        !attacker.has_move_status_with_stage(
            MoveStatusWithStage::BehindSubstitute
        )
    ) [[unlikely]] {
        const uint8_t substitute_hp =
            static_cast<uint8_t>(attacker.get_original_stat(Stat::Health) / 4);
        if (attacker.get_current_stat(Stat::Health) > substitute_hp) {
            try_apply_damage_to_pokemon_state(
                policy_container,
                attacker,
                who_attacker_is,
                substitute_hp,
                DamageSource::Substitute
            );
            attacker.set_move_status_with_stage(
                MoveStatusWithStage::BehindSubstitute,
                Move::Substitute,
                substitute_hp
            );
        }
    }

    const Weather weather = battle_state.get_weather();
    if (attacker_move == Move::Moonlight) [[unlikely]] {
        execute_moonlight(attacker, weather);
    }

    uint16_t damage = 0;
    const bool defender_had_substitute =
        defender.has_move_status_with_stage(
            MoveStatusWithStage::BehindSubstitute
        );
    if (move_has_flag(attacker_move, MoveFlag::HAS_POWER)) {
        damage = execute_power_move(
            policy_container,
            battle_state,
            attacker_move_info,
            who_attacker_is
        );
    } else if (attacker_move == Move::MirrorCoat) {
        damage = execute_mirror_coat(
            policy_container,
            battle_state,
            who_attacker_is
        );
    }

    if (!defender_had_substitute) {
        apply_move_effects_to_defender(
            policy_container,
            battle_state,
            attacker_move,
            who_attacker_is,
            damage
        );
    }

    if (move_has_flag(
            attacker_move,
            MoveFlag::OMNI_BOOSTS_ATTACKER
        )
    )[[unlikely]] {
        if (policy_container.roll_stat_increase(10, who_attacker_is)) {
            attacker.increase_stat_stage<Stat::Attack>(1);
            attacker.increase_stat_stage<Stat::Defense>(1);
            attacker.increase_stat_stage<Stat::SpecialAttack>(1);
            attacker.increase_stat_stage<Stat::SpecialDefense>(1);
            attacker.increase_stat_stage<Stat::Speed>(1);
        }
    }

    if (move_has_flag(
            attacker_move,
            MoveFlag::BOOSTS_ATTACKERS_DEFENSE_ONE_STAGE_10
        )
    ) [[unlikely]] {
        if (policy_container.roll_stat_increase(10, who_attacker_is)) {
            attacker.increase_stat_stage<Stat::Defense>(1);
        }
    }

    if (move_has_flag(
            attacker_move,
            MoveFlag::BOOSTS_ATTACKERS_SPECIAL_ATTACK_ONE_STAGE_70
        )
    )[[unlikely]] {
        if (policy_container.roll_stat_increase(70, who_attacker_is)) {
            attacker.increase_stat_stage<Stat::SpecialAttack>(1);
        }
    } else if (move_has_flag(
            attacker_move,
            MoveFlag::BOOSTS_ATTACKERS_SPECIAL_ATTACK_ONE_STAGE_100
        )
    )[[unlikely]] {
        attacker.increase_stat_stage<Stat::SpecialAttack>(1);
    }

    if (move_has_flag(
            attacker_move,
            MoveFlag::LOWERS_ATTACKERS_SPEED_ONE_STAGE
        )
    )[[unlikely]] {
        attacker.decrease_stat_stage<Stat::Speed>(1, StatDropSource::Self);
    }

    if (move_has_flag(
            attacker_move,
            MoveFlag::LOWERS_ATTACKERS_SPECIAL_ATTACK_TWO_STAGES)
    ) [[unlikely]] {
        attacker.decrease_stat_stage<Stat::SpecialAttack>(
            2, StatDropSource::Self);
    } else if (move_has_flag(
            attacker_move,
            MoveFlag::BOOSTS_ATTACKERS_SPECIAL_DEFENSE_ONE_STAGE_100
        )
    )[[unlikely]] {
        attacker.increase_stat_stage<Stat::SpecialDefense>(1);
    } else if (move_has_flag(
            attacker_move,
            MoveFlag::BOOSTS_ATTACKERS_SPECIAL_DEFENSE_TWO_STAGES_100
        )
    )[[unlikely]] {
        attacker.increase_stat_stage<Stat::SpecialDefense>(2);
    }

    if (move_has_flag(
            attacker_move,
            MoveFlag::BOOSTS_ATTACKERS_EVASION)
    ) [[unlikely]] {
        const uint8_t current_evasion =
            attacker.get_status_stage(StatusWithStage::Evasion);
        attacker.set_status_with_stage(
            StatusWithStage::Evasion,
            static_cast<uint8_t>(std::min(current_evasion + 1, 6))
        );
    }

    if (move_has_flag(
            attacker_move,
            MoveFlag::REQUIRES_RECHARGE_TURN
        )
    ) {
        attacker.set_status_with_stage(StatusWithStage::Recharging, 1);
    }

    commit_move_execution();
    return damage;
}

#endif //GEN_IV_BATTLE_FRONTIER_ANALYZER_MOVE_EXECUTION_H
