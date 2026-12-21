#include "../mocks.h"
#include "../test_policies.h"

#include "battle_state.h"
#include "end_of_turn_effects.h"
#include "move_execution.h"

#include "gtest/gtest.h"

TEST(
    MoveExecution,
    LastMoveDamageTakenIsSetAfterGettingDamaged
) {
    BattleState battle_state{Suicune_7_1, Suicune_7_1};

    EXPECT_EQ(
        (MoveDamage{.move = Move::MoveCount, .damage = 0}),
        battle_state.player.get_last_move_that_dealt_damage()
    );

    const uint16_t damage = execute_move(
        DEFAULT_POLICY_CONTAINER_WITHOUT_LOGGING,
        battle_state,
        Who::Opponent,
        Move::Surf
    );

    EXPECT_EQ(
        (MoveDamage{.move = Move::Surf, .damage = damage}),
        battle_state.player.get_last_move_that_dealt_damage()
    );
}

TEST(
    MoveExecution,
    LastMoveDamageTakenIsClearedAfterEndOfTurn
) {
    BattleState battle_state{Suicune_7_1, Suicune_7_1};

    EXPECT_EQ(
        (MoveDamage{.move = Move::MoveCount, .damage = 0}),
        battle_state.player.get_last_move_that_dealt_damage()
    );

    auto policy_container = DEFAULT_POLICY_CONTAINER_WITHOUT_LOGGING;
    const uint16_t damage = execute_move(
        policy_container,
        battle_state,
        Who::Opponent,
        Move::Surf
    );

    EXPECT_EQ(
        (MoveDamage{.move = Move::Surf, .damage = damage}),
        battle_state.player.get_last_move_that_dealt_damage()
    );

    apply_end_of_turn(
        policy_container,
        battle_state
    );

    EXPECT_EQ(
        (MoveDamage{.move = Move::MoveCount, .damage = 0}),
        battle_state.player.get_last_move_that_dealt_damage()
    );
}

TEST(
    MoveExecution,
    LastMoveDamageTakenStaysTheSameAfterAttackersMoveFails
) {
    BattleState battle_state{Suicune_7_1, Suicune_7_1};

    EXPECT_EQ(
        (MoveDamage{.move = Move::MoveCount, .damage = 0}),
        battle_state.player.get_last_move_that_dealt_damage()
    );

    const uint16_t damage = execute_move(
        DEFAULT_POLICY_CONTAINER_WITHOUT_LOGGING,
        battle_state,
        Who::Opponent,
        Move::Surf
    );

    EXPECT_EQ(
        (MoveDamage{.move = Move::Surf, .damage = damage}),
        battle_state.player.get_last_move_that_dealt_damage()
    );

    battle_state.opponent.set_status(Status::Flinched);

    EXPECT_EQ(
        0,
        execute_move(
            DEFAULT_POLICY_CONTAINER_WITHOUT_LOGGING,
            battle_state,
            Who::Opponent,
            Move::Surf
        )
    );

    EXPECT_EQ(
        (MoveDamage{.move = Move::Surf, .damage = damage}),
        battle_state.player.get_last_move_that_dealt_damage()
    );
}

TEST(
    MoveExecution,
    LastMoveDamageTakenStaysTheSameAfterAttackersHitsSubstitute
) {
    BattleState battle_state{Suicune_7_1, Suicune_7_1};

    EXPECT_EQ(
        (MoveDamage{.move = Move::MoveCount, .damage = 0}),
        battle_state.player.get_last_move_that_dealt_damage()
    );

    const uint16_t damage = execute_move(
        DEFAULT_POLICY_CONTAINER_WITHOUT_LOGGING,
        battle_state,
        Who::Opponent,
        Move::Surf
    );

    EXPECT_EQ(
        (MoveDamage{.move = Move::Surf, .damage = damage}),
        battle_state.player.get_last_move_that_dealt_damage()
    );

    battle_state.player.set_move_status_with_stage(
        MoveStatusWithStage::BehindSubstitute,
        Move::Substitute,
        1
    );

    EXPECT_EQ(
        0,
        execute_move(
            DEFAULT_POLICY_CONTAINER_WITHOUT_LOGGING,
            battle_state,
            Who::Opponent,
            Move::Surf
        )
    );

    EXPECT_EQ(
        (MoveDamage{.move = Move::Surf, .damage = damage}),
        battle_state.player.get_last_move_that_dealt_damage()
    );
}

TEST(
    MoveExecution,
    LastMoveDamageTakenIsSetToZeroAfterTypeInvalidationOfAttackerMove
) {
    BattleState battle_state{Articuno_7_3, Heatran_7_3};

    EXPECT_EQ(
        (MoveDamage{.move = Move::MoveCount, .damage = 0}),
        battle_state.player.get_last_move_that_dealt_damage()
    );

    const uint16_t damage = execute_move(
        DEFAULT_POLICY_CONTAINER_WITHOUT_LOGGING,
        battle_state,
        Who::Opponent,
        Move::EarthPower
    );

    EXPECT_EQ(0, damage);
    EXPECT_EQ(
        (MoveDamage{.move = Move::EarthPower, .damage = damage}),
        battle_state.player.get_last_move_that_dealt_damage()
    );
}

TEST(
    MoveExecution,
    LastMoveDamageTakenIsSetToZeroAfterDefenderAbilityInvalidatesAttackerMove
) {
    BattleState battle_state{Cresselia_7_2, Heatran_7_3};

    EXPECT_EQ(
        (MoveDamage{.move = Move::MoveCount, .damage = 0}),
        battle_state.player.get_last_move_that_dealt_damage()
    );

    const uint16_t damage = execute_move(
        DEFAULT_POLICY_CONTAINER_WITHOUT_LOGGING,
        battle_state,
        Who::Opponent,
        Move::EarthPower
    );

    EXPECT_EQ(0, damage);
    EXPECT_EQ(
        (MoveDamage{.move = Move::EarthPower, .damage = damage}),
        battle_state.player.get_last_move_that_dealt_damage()
    );
}