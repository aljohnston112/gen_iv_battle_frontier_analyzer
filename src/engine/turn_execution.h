#ifndef GEN_IV_BATTLE_FRONTIER_ANALYZER_TURN_EXECUTER_H
#define GEN_IV_BATTLE_FRONTIER_ANALYZER_TURN_EXECUTER_H

#include "end_of_turn_effects.h"
#include "move.h"
#include "policies.h"
#include "thread_pool.h"

template <typename... Policies>
Who who_goes_first(
    const PolicyContainer<Policies...>& policy_container,
    const BattleState& battle_state,
    [[maybe_unused]] const Move player_move,
    [[maybe_unused]] const Move opponent_move
) {
    const bool player_faster =
        policy_container.is_player_faster(battle_state);

    const int8_t player_move_priority = get_move_priority(player_move);
    const int8_t opponent_move_priority = get_move_priority(opponent_move);
    if (player_move_priority != opponent_move_priority) {
        return player_move_priority > opponent_move_priority
                   ? Who::Player
                   : Who::Opponent;
    }
    return player_faster ? Who::Player : Who::Opponent;
}

template <typename... Policies, typename State>
TurnResult execute_turn(
    const PolicyContainer<Policies...>& policy_container,
    State&& battle_state,
    const Move player_move,
    const Move opponent_move
) {
    const bool player_goes_first =
        who_goes_first(
            policy_container,
            battle_state,
            player_move,
            opponent_move
        ) == Who::Player;
    const Who first = player_goes_first ? Who::Player : Who::Opponent;
    const Who second = player_goes_first ? Who::Opponent : Who::Player;
    const Move first_move =
        player_goes_first ? player_move : opponent_move;
    const Move second_move = player_goes_first
                                 ? opponent_move
                                 : player_move;

    if (battle_state.is_battle_over()) {
        throw std::runtime_error{"Battle is over at start of turn"};
    }
    const PokemonState& first_state =
        first == Who::Player
            ? battle_state.player
            : battle_state.opponent;
    const PokemonState& second_state =
        first == Who::Player
            ? battle_state.opponent
            : battle_state.player;
    // A KO'd attacker can still execute a move; needed for hits to KO lookahead
    // if (attacker.get_current_stat(Stat::Health) <= 0) {
    //     return 0;
    // }

    const uint16_t seconds_hp = second_state.get_current_stat(Stat::Health);
    execute_move(
        policy_container,
        battle_state,
        first,
        first_move
    );
    const uint16_t first_move_damage =
        seconds_hp - second_state.get_current_stat(Stat::Health);

    uint16_t second_move_damage = 0;
    if (!battle_state.is_battle_over()) {
        const uint16_t firsts_hp = first_state.get_current_stat(Stat::Health);
        execute_move(
            policy_container,
            battle_state,
            second,
            second_move
        );
        second_move_damage =
            firsts_hp - first_state.get_current_stat(Stat::Health);
    }
    apply_end_of_turn(policy_container, battle_state);

    return TurnResult{
        .battle_state = std::forward<State>(battle_state),
        .player_move_used = player_move,
        .player_move_damage =
        player_goes_first ? first_move_damage : second_move_damage,
        .opponent_move_used = opponent_move,
        .opponent_move_damage =
        player_goes_first ? second_move_damage : first_move_damage,
    };
}


#endif //GEN_IV_BATTLE_FRONTIER_ANALYZER_TURN_EXECUTER_H
