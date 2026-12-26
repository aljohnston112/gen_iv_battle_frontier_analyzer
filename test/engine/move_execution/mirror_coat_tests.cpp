#include "../test_policies.h"
#include "../mocks.h"

#include "damage_util.h"
#include "end_of_turn_effects.h"
#include "turn_execution.h"

#include "gtest/gtest.h"

TEST(
    MoveExecution,
    MirrorCoatDoesTwiceAsMuchDamageTakenFromDefenderThisTurn
) {
    BattleState battle_state{Suicune_7_1, Entei_7_3};

    const uint16_t damage =
        execute_move(
            DEFAULT_POLICY_CONTAINER_WITHOUT_LOGGING,
            battle_state,
            Who::Opponent,
            Move::FireBlast
        );

    EXPECT_LT(0, damage);
    EXPECT_EQ(
        damage * 2,
        execute_move(
            DEFAULT_POLICY_CONTAINER_WITHOUT_LOGGING,
            battle_state,
            Who::Player,
            Move::MirrorCoat
        )
    );
}

TEST(
    MoveExecution,
    MirrorCoatHasOneBasePowerIfDefenderSpecialMoveDidNoDamageThisTurn
) {
    BattleState battle_state{Suicune_7_1, Entei_7_3};

    battle_state.player.set_last_move_that_dealt_damage(
        Move::FireBlast,
        0
    );
    EXPECT_EQ(
        1,
        execute_move(
            DEFAULT_POLICY_CONTAINER_WITHOUT_LOGGING,
            battle_state,
            Who::Player,
            Move::MirrorCoat
        )
    );
}

TEST(
    MoveExecution,
    MirrorCoatFailsIfNotDamagedThisTurn
) {
    BattleState battle_state{Suicune_7_1, Entei_7_3};

    EXPECT_EQ(
        0,
        execute_move(
            DEFAULT_POLICY_CONTAINER_WITHOUT_LOGGING,
            battle_state,
            Who::Player,
            Move::MirrorCoat
        )
    );
}

TEST(
    MoveExecution,
    MirrorCoatFailsIfNotDefenderDidPhysicalDamgeThisTurn
) {
    BattleState battle_state{Suicune_7_1, Entei_7_2};
    const uint16_t damage =
        execute_move(
            DEFAULT_POLICY_CONTAINER_WITHOUT_LOGGING,
            battle_state,
            Who::Opponent,
            Move::FireFang
        );

    EXPECT_LT(0, damage);
    EXPECT_EQ(
        0,
        execute_move(
            DEFAULT_POLICY_CONTAINER_WITHOUT_LOGGING,
            battle_state,
            Who::Player,
            Move::MirrorCoat
        )
    );
}

TEST(
    MoveExecution,
    MirrorCoatDoesNotTakeTypeMultiplierIntoAccount
) {
    BattleState battle_state{Suicune_7_1, Cresselia_7_2};

    const uint16_t damage =
        execute_move(
            DEFAULT_POLICY_CONTAINER_WITHOUT_LOGGING,
            battle_state,
            Who::Opponent,
            Move::Psychic
        );

    EXPECT_LT(0, damage);
    EXPECT_EQ(
        damage * 2,
        execute_move(
            DEFAULT_POLICY_CONTAINER_WITHOUT_LOGGING,
            battle_state,
            Who::Player,
            Move::MirrorCoat
        )
    );
}

TEST(MoveExecution, MirrorCoatGoesAfterNegativeFourPriority) {
    const BattleState battle_state{
        PokemonState{&Suicune_7_1},
        PokemonState{&Regice_7_2}
    };

    EXPECT_EQ(
        Who::Opponent,
        who_goes_first(
            DEFAULT_POLICY_CONTAINER_WITHOUT_LOGGING,
            battle_state,
            Move::MirrorCoat,
            Move::Avalanche
        )
    );
}

TEST(
    MoveExecution,
    MirrorCoatFailsIfSubstituteTookDamage
) {
    BattleState battle_state{Suicune_7_1, Entei_7_3};
    battle_state.player.set_move_status_with_stage(
        MoveStatusWithStage::BehindSubstitute,
        Move::Substitute,
        1
    );
    const uint16_t damage =
        execute_move(
            DEFAULT_POLICY_CONTAINER_WITHOUT_LOGGING,
            battle_state,
            Who::Opponent,
            Move::FireBlast
        );

    EXPECT_EQ(0, damage);
    EXPECT_EQ(
        0,
        execute_move(
            DEFAULT_POLICY_CONTAINER_WITHOUT_LOGGING,
            battle_state,
            Who::Player,
            Move::MirrorCoat
        )
    );
}
