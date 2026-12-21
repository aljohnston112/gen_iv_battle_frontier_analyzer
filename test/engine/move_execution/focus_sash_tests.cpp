#include "../test_policies.h"
#include "../mocks.h"

#include "damage_util.h"
#include "end_of_turn_effects.h"

#include "gtest/gtest.h"

TEST(
    MoveExecution,
    FocusSashLeavesDefenderWithOneHealthIfFullHealthAndTakesEnoughDamageFromAttackerToGetKnockedOut
) {
    BattleState battle_state{
        Suicune_7_1,
        Raikou_7_3
    };

    execute_move(
        OPPONENT_OPTIMIZED_POLICY_CONTAINER,
        battle_state,
        Who::Opponent,
        Move::Thunder
    );

    ASSERT_EQ(
        1,
        battle_state.player.get_current_stat(Stat::Health)
    );
}

TEST(
    MoveExecution,
    FocusSashDisappersAfterItIsUsed
) {
    BattleState battle_state{
        Suicune_7_1,
        Raikou_7_3
    };

    execute_move(
        OPPONENT_OPTIMIZED_POLICY_CONTAINER,
        battle_state,
        Who::Opponent,
        Move::Thunder
    );

    ASSERT_EQ(
        Item::NoItem,
        battle_state.player.get_current_item_for_effect()
    );
}

TEST(
    MoveExecution,
    FocusSashLeavesHolderWithOneHealthIfFullHealthAndTakesEnoughDamageFromSelfConfusionToGetKnockedOut
) {
    BattleState battle_state{
        Suicune_7_1,
        Raikou_7_3
    };
    battle_state.player.increase_stat_stage<Stat::Attack>(6);
    battle_state.player.decrease_stat_stage<Stat::Defense>(
        6,
        StatDropSource::StatDropSourceCount
    );
    battle_state.player.set_status_with_stage(
        StatusWithStage::Confused,
        5
    );

    execute_move(
        ALWAYS_CONFUSE_HIGH_RANDOM_CONFUSION_POLICY_CONTAINER,
        battle_state,
        Who::Player,
        Move::Surf
    );

    ASSERT_EQ(
        1,
        battle_state.player.get_current_stat(Stat::Health)
    );
    ASSERT_EQ(
        Item::NoItem,
        battle_state.player.get_current_item_for_effect()
    );
}
