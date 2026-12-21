#pragma once

#include "pokemon.h"
#include "serebii_pokemon_data_source.h"

enum class Weather {
    Sun,
    Rain,
    Sandstorm,
    Hail,
    Fog,
    Clear
};

enum class FieldStatus {
    GravityActive,
    TrickRoomActive,
    UproarActive,
    FieldStatusCount
};

struct FieldStatusStage {
    FieldStatus status;
    int8_t stage;
};

enum class Status {
    AquaRingActive,
    PowerTrickActive,
    DestinyBound,
    FlashFired,
    Ingrained,
    MagnetRisen,
    Minimized,
    Imprisoned,
    CanNotEscape,
    Cursed,
    Flinched,
    Identified,
    Infatuated,
    LeechSeeded,
    Nightmared,
    AbilityDisabled,
    Tormented,
    StealthRocked,
    StoleMoveByMeFirst,
    StatusCount
};

enum class StatusWithStage {
    SlowStarting,
    Recharging,
    ElectricBoosted,
    CritChanceModifier,
    Rampaging,
    Stockpiling,
    Uproaring,
    Wished,
    LightScreening,
    Reflecting,
    Safeguarding,
    Tailwinded,
    Bounded,
    Asleep,
    Confused,
    Drowsy,
    Embargoed,
    FutureSighted,
    HealBlocked,
    LockedOn,
    Taunted,
    Spiked,
    ToxicSpiked,
    Perishing,
    LuckyChanted,
    Accuracy,
    Evasion,
    BadlyPoisoned,
    StatusWithStageCount
};

enum class MoveStatusWithStage {
    Concealed,
    SkyHigh,
    Submerged,
    Underground,
    Encored,
    MoveDisabled,
    MetronomeActive,
    Charging,
    BehindSubstitute,
    MoveStatusWithStageCount
};

struct MoveStatusStage {
    uint8_t stage;
    Move move;
};

template <>
struct std::hash<MoveStatusStage> {
    size_t operator()(const MoveStatusStage& value) const noexcept {
        return hash_combine(
            0,
            std::hash<int>{}(value.stage),
            std::hash<int>{}(to_int(value.move))
        );
    }
};

enum class StatDropSource {
    Burn,
    Item,
    GuardSwap,
    Paralysis,
    PowerSwap,
    Self,
    OtherAbility,
    OtherMove,
    StatDropSourceCount
};

enum class DamageSource {
    OtherPokemonPowerMove,
    Recoil,
    HitInConfusion,
    Substitute,
    UsedCurse,
    CurseStatus,
    Weather,
    Burn,
    BadPoison,
    DontCare
};

struct MoveDamage {
    Move move = Move::MoveCount;
    uint16_t damage = 0;

    bool operator==(const MoveDamage&) const = default;
};

class PokemonState {
    const CustomPokemon* pokemon;

    Item current_item;
    StatusCondition current_status_condition;
    std::array<uint16_t, to_int(Stat::NoStat)> current_stats{};
    std::array<bool, to_int(Status::StatusCount)> statuses{};
    std::array<
        bool,
        to_int(StatusWithStage::StatusWithStageCount)
    > statuses_with_stage{};
    std::array<
        int8_t,
        to_int(StatusWithStage::StatusWithStageCount)
    > status_stages{};
    std::array<
        bool,
        to_int(MoveStatusWithStage::MoveStatusWithStageCount)
    > move_statuses_with_stage{};
    std::array<
        MoveStatusStage,
        to_int(MoveStatusWithStage::MoveStatusWithStageCount)
    > move_status_stages{};
    std::array<int8_t, to_int(Stat::NoStat)> stat_stages = {0, 0, 0, 0, 0, 0};
    std::array<int8_t, to_int(Move::MoveCount)> power_points;
    std::vector<Move> current_moves;
    std::vector<Move> current_accurate_moves;

    std::array<PokemonType, 2> current_types;
    Move last_used_move = Move::MoveCount;
    bool was_damaged_this_turn = false;
    MoveDamage last_move_that_dealt_damage{
        .move = Move::MoveCount,
        .damage = 0
    };
    // If any fields are added, UPDATE THE HASH

    void set_stat(const Stat stat, const uint16_t new_stat) {
        current_stats[to_int(stat)] = new_stat;
    }

    template <Stat stat>
    void set_stat_based_on_current_state() {
        uint16_t new_stat = calculate_stat_based_on_stage<stat>(
            pokemon->get_stat(stat),
            get_stat_stage(stat),
            current_status_condition
        );
        if (has_status_with_stage(StatusWithStage::SlowStarting) &&
            (stat == Stat::Attack || stat == Stat::Speed)
        ) {
            new_stat /= 2;
        }
        set_stat(
            stat,
            new_stat
        );
    }

    void refresh_current_accurate_moves(const Weather current_weather) {
        current_accurate_moves.clear();
        for (const auto move : current_moves) {
            if (get_move_info(move)->accuracy == 100 ||
                (move == Move::Blizzard && current_weather == Weather::Hail) ||
                (move == Move::Thunder && current_weather == Weather::Rain)
            ) {
                current_accurate_moves.emplace_back(move);
            }
        }
    }

public:
    const uint8_t level;

    explicit PokemonState(const CustomPokemon* pokemon_in)
        : pokemon(pokemon_in),
          current_item(pokemon_in->item),
          current_status_condition(StatusCondition::NoCondition),
          current_moves(pokemon_in->moves),
          current_types(pokemon_in->types),
          level(pokemon_in->level) {
        for (int i = 0; i < to_int(Stat::NoStat); i++) {
            current_stats[to_int(i)] =
                pokemon_in->get_stat(static_cast<Stat>(i));
        }

        power_points.fill(0);
        for (const auto& move : pokemon->moves) {
            power_points[to_int(move)] =
                static_cast<uint8_t>(get_move_info(move)->power_points);
        }

        if (pokemon_in->ability == Ability::SlowStart) [[unlikely]] {
            set_status_with_stage(StatusWithStage::SlowStarting, 5);
            current_stats[to_int(Stat::Attack)] /= 2;
            current_stats[to_int(Stat::Speed)] /= 2;
        }

        refresh_current_accurate_moves(Weather::Clear);
    }

    void set_type(const PokemonType type) {
        current_types[0] = type;
        current_types[1] = PokemonType::NoType;
    }

    [[nodiscard]] Ability get_current_ability() const {
        return pokemon->ability;
    }

    [[nodiscard]] const std::vector<Move>& get_moves(
        const bool can_use_less_accurate) const {
        if (!can_use_less_accurate && !current_accurate_moves.empty()) {
            return current_accurate_moves;
        }
        return current_moves;
    }

    [[nodiscard]] const std::array<PokemonType, 2>& get_types() const {
        return current_types;
    }

    void add_hp(const uint16_t hp_gained) {
        current_stats[to_int(Stat::Health)] = std::min(
            pokemon->get_stat(Stat::Health),
            static_cast<uint16_t>(get_current_stat(Stat::Health) + hp_gained)
        );
    }

    void add_damage(const int16_t hp_lost, const DamageSource damage_source) {
        if (damage_source == DamageSource::OtherPokemonPowerMove) {
            was_damaged_this_turn = true;
        }
        current_stats[to_int(Stat::Health)] =
            static_cast<uint16_t>(
                std::max(
                    0,
                    get_current_stat(Stat::Health) - hp_lost
                )
            );
    }


    [[nodiscard]] MoveDamage get_last_move_that_dealt_damage() const {
        return last_move_that_dealt_damage;
    }

    void set_last_move_that_dealt_damage(
        const Move move,
        const uint16_t damage
    ) {
        last_move_that_dealt_damage =
            MoveDamage{.move = move, .damage = damage};
    }

    [[nodiscard]] bool has_status(const Status status) const {
        return statuses[to_int(status)];
    }

    void set_status(const Status status) {
        statuses[to_int(status)] = true;
    }

    void clear_status(const Status status) {
        statuses[to_int(status)] = false;
    }

    [[nodiscard]] bool
    has_status_with_stage(const StatusWithStage status) const {
        return statuses_with_stage[to_int(status)];
    }

    [[nodiscard]] uint8_t get_status_stage(const StatusWithStage status) const {
        if (!has_status_with_stage(status)) {
            return 0;
        }
        return static_cast<uint8_t>(status_stages[to_int(status)]);
    }

    void set_status_with_stage(
        const StatusWithStage status_with_stage,
        const int8_t value
    ) {
        if ((status_with_stage == StatusWithStage::Asleep ||
                status_with_stage == StatusWithStage::Confused) &&
            (get_current_item_for_effect() == Item::ChestoBerry ||
                get_current_item_for_effect() == Item::LumBerry)
        ) {
            clear_current_item();
        } else {
            statuses_with_stage[to_int(status_with_stage)] = true;
            status_stages[to_int(status_with_stage)] = value;
        }
    }

    void decrement_status_with_stage_value(const StatusWithStage status) {
        status_stages[to_int(status)] =
            static_cast<int8_t>(
                std::max(0, status_stages[to_int(status)] - 1)
            );
        if (status_stages[to_int(status)] == 0) {
            statuses_with_stage[to_int(status)] = false;
            if (status == StatusWithStage::SlowStarting) [[unlikely]] {
                set_stat_based_on_current_state<Stat::Attack>();
                set_stat_based_on_current_state<Stat::Speed>();
            }
        }
    }

    [[nodiscard]] bool has_move_status_with_stage(
        const MoveStatusWithStage status
    ) const {
        return move_statuses_with_stage[to_int(status)];
    }

    [[nodiscard]] uint8_t get_move_status_stage(
        const MoveStatusWithStage status
    ) const {
        if (!has_move_status_with_stage(status)) {
            return 0;
        }
        return move_status_stages[to_int(status)].stage;
    }

    [[nodiscard]] Move get_move_status_move(
        const MoveStatusWithStage status
    ) const {
        if (!has_move_status_with_stage(status)) {
            throw std::runtime_error{
                "Status does not have an attached move"
            };
        }
        return move_status_stages[to_int(status)].move;
    }

    void set_move_status_with_stage(
        const MoveStatusWithStage status_with_stage,
        const Move move,
        const int8_t value
    ) {
        move_statuses_with_stage[to_int(status_with_stage)] = true;
        move_status_stages[to_int(status_with_stage)].move = move;
        move_status_stages[to_int(status_with_stage)].stage = value;
    }

    void clear_move_status_with_stage(
        const MoveStatusWithStage status_with_stage
    ) {
        move_statuses_with_stage[to_int(status_with_stage)] = false;
        move_status_stages[to_int(status_with_stage)].move = Move::MoveCount;
        move_status_stages[to_int(status_with_stage)].stage = 0;
    }

    bool is_semi_invulnerable() const {
        return move_statuses_with_stage[
                to_int(MoveStatusWithStage::Concealed)
            ] > 0 ||
            move_statuses_with_stage[
                to_int(MoveStatusWithStage::SkyHigh)
            ] > 0 ||
            move_statuses_with_stage[
                to_int(MoveStatusWithStage::Submerged)
            ] > 0 ||
            move_statuses_with_stage[
                to_int(MoveStatusWithStage::Underground)
            ] > 0;
    }

    void clear_status_with_stage(const StatusWithStage status) {
        statuses_with_stage[to_int(status)] = false;
    }

    [[nodiscard]] int8_t get_stat_stage(const Stat stat) const {
        return stat_stages[to_int(stat)];
    }

    [[nodiscard]] bool has_type(const PokemonType type) const {
        return current_types[0] == type || current_types[1] == type;
    }

    void set_confused(const uint8_t n) {
        set_status_with_stage(StatusWithStage::Confused, n);
    }

    void set_sleep(const uint8_t n) {
        set_status_with_stage(StatusWithStage::Asleep, n);
    }

    [[nodiscard]] uint16_t get_original_stat(const Stat stat) const {
        return pokemon->get_stat(stat);
    }


    [[nodiscard]] uint16_t get_current_stat(const Stat stat) const {
        return current_stats[to_int(stat)];
    }

    template <Stat stat>
    void increase_stat_stage(const int n) {
        stat_stages[to_int(stat)] =
            static_cast<int8_t>(std::min(6, get_stat_stage(stat) + n));
        set_stat_based_on_current_state<stat>();
    }

    template <Stat stat>
    void decrease_stat_stage(const int n, const StatDropSource source) {
        if (stat == Stat::Health) {
            throw std::runtime_error{"Health does not have a state stage"};
        }
        if (get_current_ability() == Ability::ClearBody &&
            (source == StatDropSource::OtherAbility ||
                source == StatDropSource::OtherMove)
        ) {
            return;
        }
        stat_stages[to_int(stat)] =
            static_cast<int8_t>(std::max(-6, get_stat_stage(stat) - n));
        set_stat_based_on_current_state<stat>();
        if (current_item == Item::WhiteHerb && stat_stages[to_int(stat)] < 0) {
            stat_stages[to_int(stat)] = 0;
            clear_current_item();
            set_stat_based_on_current_state<stat>();
        }
    }

    [[nodiscard]] bool has_status_condition(
        const StatusCondition condition
    ) const {
        return get_current_status_condition() == condition;
    }

    [[nodiscard]] StatusCondition get_current_status_condition() const {
        return current_status_condition;
    }

    void try_set_status_condition(
        const StatusCondition status_condition
    ) {
        if (current_status_condition == StatusCondition::NoCondition &&
            !(status_condition == StatusCondition::Burn &&
                has_type(PokemonType::Fire))
        ) {
            current_status_condition = status_condition;
            if (status_condition == StatusCondition::Paralysis) {
                set_stat_based_on_current_state<Stat::Speed>();
            } else if (status_condition == StatusCondition::BadlyPoisoned) {
                set_status_with_stage(StatusWithStage::BadlyPoisoned, 1);
            }
        }
        if (get_current_item_for_effect() == Item::LumBerry) {
            clear_current_item();
            clear_status_condition();
        }
    }

    void clear_status_condition() {
        const bool was_paralysis =
            current_status_condition == StatusCondition::Paralysis;
        const bool was_badly_poisoned =
            current_status_condition == StatusCondition::BadlyPoisoned;
        current_status_condition = StatusCondition::NoCondition;
        if (was_paralysis) {
            set_stat_based_on_current_state<Stat::Speed>();
        } else if (was_badly_poisoned) {
            clear_status_with_stage(StatusWithStage::BadlyPoisoned);
        }
    }

    [[nodiscard]] Item get_current_item_for_effect() const {
        return current_item;
    }

    void clear_current_item() {
        [[maybe_unused]] const Item held_item = current_item;
        // Make sure to update any state if the old item set any!

        current_item = Item::NoItem;
    }

    [[nodiscard]] int8_t get_power_points(const Move move) const {
        return power_points[to_int(move)];
    }

    [[nodiscard]] bool has_power_points() const {
        bool result = false;
        for (size_t i = 0; i < current_moves.size(); ++i) {
            result |= has_power_points(current_moves[i]);
        }
        return result;
    }

    [[nodiscard]] bool has_power_points(const Move move) const {
        if (move == Move::Struggle) {
            return true;
        }
        return power_points[to_int(move)] > 0;
    }

    void increment_power_point(const Move move, const int8_t n) {
        power_points[to_int(move)] += n;
    }

    void decrement_power_point(const Move move, const bool pressure) {
        if (
            power_points[to_int(move)] < 1 &&
            !(move == Move::Struggle &&
                (current_moves.size() == 1 &&
                    current_accurate_moves.size() == 1 &&
                    current_moves[0] == Move::Struggle &&
                    current_accurate_moves[0] == Move::Struggle))
        ) [[unlikely]] {
            throw std::runtime_error{
                "Out of PP or struggled depsite having PP"
            };
        }
        if (move != Move::Struggle) [[likely]] {
            power_points[to_int(move)]--;
            if (pressure && power_points[to_int(move)] > 0) {
                power_points[to_int(move)]--;
            }
            if (power_points[to_int(move)] == 0) [[unlikely]] {
                std::erase(current_moves, move);
                std::erase(current_accurate_moves, move);
                if (current_moves.empty()) [[unlikely]] {
                    current_moves.emplace_back(Move::Struggle);
                    if (!current_accurate_moves.empty()) [[unlikely]] {
                        throw std::runtime_error{
                            "Accurate moves out of sync"
                        };
                    }
                    current_accurate_moves.emplace_back(Move::Struggle);
                }
            }
        }
    }

    void clear_power_points(const Move move) {
        power_points[to_int(move)] = 0;
        std::erase(current_moves, move);
        std::erase(current_accurate_moves, move);
        if (current_moves.empty()) [[unlikely]] {
            current_moves.emplace_back(Move::Struggle);
            if (!current_accurate_moves.empty()) [[unlikely]] {
                throw std::runtime_error{"Accurate moves out of sync"};
            }
            current_accurate_moves.emplace_back(Move::Struggle);
        }
    }

    void clear_power_points() {
        for (const Move move : pokemon->moves) {
            clear_power_points(move);
        }
    }

    void apply_end_of_turn() {
        was_damaged_this_turn = false;
        if (has_status_with_stage(StatusWithStage::SlowStarting)) [[unlikely]] {
            decrement_status_with_stage_value(StatusWithStage::SlowStarting);
        }
        if (has_status_with_stage(StatusWithStage::Asleep)) {
            decrement_status_with_stage_value(StatusWithStage::Asleep);
        }
        last_move_that_dealt_damage =
            MoveDamage{.move = Move::MoveCount, .damage = 0};
    }

    void set_item(const Item item) {
        current_item = item;
    }

    void on_new_weather(const Weather weather) {
        refresh_current_accurate_moves(weather);
    }

    [[nodiscard]] Move get_last_used_move() const {
        return last_used_move;
    }

    void set_last_used_move(const Move move) {
        last_used_move = move;
    }

    bool took_damage_this_turn() const {
        return was_damaged_this_turn;
    }

    friend struct std::hash<PokemonState>;
};

// template <typename T>
// std::size_t hash_vector_of_enums(const std::vector<T>& values) noexcept {
//     std::size_t hash = 0;
//     for (const auto& value : values) {
//         hash = hash_combine(
//             hash,
//             std::hash<int>{}(to_int(value))
//         );
//     }
//
//     return hash;
// }
//
// template <typename T, size_t N>
// size_t hash_array_of_enums(
//     const std::array<T, N>& array
// ) noexcept {
//     size_t hash = 0;
//     for (const auto& value : array) {
//         hash = hash_combine(
//             hash,
//             std::hash<int>{}(to_int(value))
//         );
//     }
//     return hash;
// }
//
// template <typename T, size_t N>
// size_t hash_array(const std::array<T, N>& array) {
//     size_t hash = 0;
//     for (const auto& value : array) {
//         hash = hash_combine(hash, std::hash<T>{}(value));
//     }
//     return hash;
// }
//
// template <>
// struct std::hash<PokemonState> {
//     size_t operator()(const PokemonState& state) const noexcept {
//         return hash_combine(
//             0,
//             std::hash<std::string>{}(state.pokemon->unique_id),
//             std::hash<int>{}(to_int(state.current_item)),
//             std::hash<int>{}(to_int(state.current_status_condition)),
//             hash_array(state.current_stats),
//             hash_array(state.statuses),
//             hash_array(state.statuses_with_stage),
//             hash_array(state.status_stages),
//             hash_array(state.move_statuses_with_stage),
//             hash_array(state.move_status_stages),
//             hash_array(state.stat_stages),
//             hash_array(state.power_points),
//             hash_vector_of_enums(state.current_moves),
//             hash_array_of_enums(state.current_types),
//             std::hash<int>{}(to_int(state.last_used_move)),
//             std::hash<bool>{}(state.was_damaged_this_turn),
//             std::hash<int>{}(to_int(state.last_move_that_dealt_damage.move)),
//             std::hash<int>{}(state.last_move_that_dealt_damage.damage)
//         );
//     }
// };

class BattleState {
    std::array<bool, to_int(FieldStatus::FieldStatusCount)> field_statuses{};
    std::array<
        FieldStatusStage,
        to_int(FieldStatus::FieldStatusCount)
    > field_status_stages{};
    Weather current_weather = Weather::Clear;
    uint8_t weather_turns_left = 0;
    Move last_used_move = Move::MoveCount;

public:
    PokemonState player;
    PokemonState opponent;

    // If any fields are added, UPDATE THE HASH

    BattleState(
        const CustomPokemon& player_in,
        const CustomPokemon& opponent_in
    ) : player(PokemonState{&player_in}),
        opponent(PokemonState{&opponent_in}) {}

    BattleState(
        PokemonState&& player_in,
        PokemonState&& opponent_in
    ) : player(player_in),
        opponent(opponent_in) {}

    [[nodiscard]] Weather get_weather() const {
        return current_weather;
    }

    void set_weather(const Weather weather, const uint8_t turns) {
        if (this->current_weather == weather) {
            return;
        }
        this->current_weather = weather;
        this->weather_turns_left = turns;
        send_weather_update();
    }

    bool is_battle_over() const {
        return player.get_current_stat(Stat::Health) == 0 ||
            opponent.get_current_stat(Stat::Health) == 0;
    }

    void set_field_status(const FieldStatus field_status) {
        field_statuses[to_int(field_status)] = true;
    }

    bool has_field_status(const FieldStatus field_status) const {
        return field_statuses[to_int(field_status)];
    }

    void apply_end_of_turn() {
        if (weather_turns_left > 0) {
            weather_turns_left--;
            if (weather_turns_left == 0) {
                current_weather = Weather::Clear;
                send_weather_update();
            }
        }
    }

    [[nodiscard]] bool has_weather(const Weather weather) const {
        return current_weather == weather;
    }

    [[nodiscard]] Move get_last_used_move() const {
        return last_used_move;
    }

    void set_last_used_move(const Move move) {
        last_used_move = move;
    }

private:
    void send_weather_update() {
        player.on_new_weather(current_weather);
        opponent.on_new_weather(current_weather);
    }

    // friend struct std::hash<BattleState>;
};

// template <>
// struct std::hash<BattleState> {
//     size_t operator()(const BattleState& state) const noexcept {
//         return hash_combine(
//             0,
//             std::hash<int>{}(to_int(state.current_weather)),
//             std::hash<int>{}(state.weather_turns_left),
//             std::hash<PokemonState>{}(state.player),
//             std::hash<PokemonState>{}(state.opponent),
//             std::hash<int>{}(to_int(state.last_used_move))
//         );
//     }
// };
