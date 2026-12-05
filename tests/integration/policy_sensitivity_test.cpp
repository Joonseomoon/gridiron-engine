#include <gtest/gtest.h>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#include "engine/batch/ActionComparison.h"
#include "engine/game/CandidateAction.h"
#include "engine/game/GameRunner.h"
#include "engine/policy/AggressivePolicy.h"
#include "engine/policy/ConservativePolicy.h"
#include "engine/policy/DefaultPolicy.h"
#include "engine/policy/LateGamePolicy.h"

namespace {
const gridiron::TeamProfile kBal{"BAL", 0.8, 0.7, 0.8, 0.7, 0.05, 0.8};
const gridiron::TeamProfile kSea{"SEA", 0.7, 0.9, 0.9, 0.5, 0.05, 0.8};

constexpr unsigned kBatchSeed = 1000;
constexpr int kGames = 1000;

// The M4.md example: BAL (home) trails SEA 24-27, 3:14 left, 4th and 2 at SEA's 43.
gridiron::GameState exampleScenario() {
    return gridiron::GameState{.quarter = 4,
                               .time_remaining_seconds = 194,
                               .possession = gridiron::Possession::Home,
                               .down = 4,
                               .distance = 2,
                               .ball_position = 57,
                               .home_score = 24,
                               .away_score = 27};
}

// BAL's average win value (win 1, tie 0.5, loss 0) after the forced first action.
// Every action uses the same seeds, kBatchSeed + i, so the actions are compared on the same games.
double balWinValue(const gridiron::GameState& start, const gridiron::Matchup& matchup,
                   const gridiron::Policies& policies, gridiron::CandidateAction action) {
    double total = 0.0;
    for (int i = 0; i < kGames; ++i) {
        std::mt19937 rng(kBatchSeed + static_cast<unsigned>(i));
        const gridiron::GameState final = gridiron::resumeGame(start, matchup, policies, action, rng);
        if (final.home_score > final.away_score) {
            total += 1.0;
        } else if (final.home_score == final.away_score) {
            total += 0.5;
        }
    }
    return total / kGames;
}

struct NamedPolicies {
    std::string name; // "BAL policy v SEA policy"
    gridiron::Policies policies;
};

struct NamedAction {
    std::string name;
    gridiron::CandidateAction action;
};

const std::vector<NamedAction> kActions{{"GoForIt", gridiron::CandidateAction::GoForIt},
                                        {"FieldGoal", gridiron::CandidateAction::FieldGoal},
                                        {"Punt", gridiron::CandidateAction::Punt}};
} // namespace

// 4.3 A: the example's actions under each pair of continuation policies (BAL listed first).
TEST(PolicySensitivityTest, ExampleActionsUnderContinuationPolicies) {
    const gridiron::Matchup matchup{.home = kBal, .away = kSea};
    const gridiron::GameState start = exampleScenario();

    const gridiron::DefaultPolicy standard;
    const gridiron::LateGamePolicy lateGame;
    const gridiron::ConservativePolicy conservative;
    const gridiron::AggressivePolicy aggressive;
    const std::vector<NamedPolicies> pairs{
        {"Default v Default", {standard, standard}},
        {"LateGame v LateGame", {lateGame, lateGame}},
        {"Conservative v Conservative", {conservative, conservative}},
        {"Aggressive v Aggressive", {aggressive, aggressive}},
        {"Aggressive v Conservative", {aggressive, conservative}},
        {"Conservative v Aggressive", {conservative, aggressive}},
    };

    std::cout << std::fixed << std::setprecision(3);
    for (const auto& pair : pairs) {
        std::cout << std::left << std::setw(30) << pair.name;
        for (const auto& [name, action] : kActions) {
            const double value = balWinValue(start, matchup, pair.policies, action);
            EXPECT_GE(value, 0.0);
            EXPECT_LE(value, 1.0);
            std::cout << name << ' ' << value << "  ";
        }
        std::cout << '\n';
    }
}

// 4.3 A input sensitivity: BAL's field-goal rating, under LateGamePolicy for both teams.
// From SEA's 43 the kick is 60 yards, so the make chance is rating - 0.40.
TEST(PolicySensitivityTest, ExampleActionsUnderBalFieldGoalRating) {
    const gridiron::GameState start = exampleScenario();
    const gridiron::LateGamePolicy lateGame;
    const gridiron::Policies policies{lateGame, lateGame};

    std::cout << std::fixed << std::setprecision(3);
    for (double rating : {0.6, 0.8, 1.0}) {
        gridiron::TeamProfile bal = kBal;
        bal.field_goal_rating = rating;
        const gridiron::Matchup matchup{.home = bal, .away = kSea};

        std::cout << "BAL field_goal_rating " << std::setprecision(1) << rating << std::setprecision(3) << "     ";
        for (const auto& [name, action] : kActions) {
            const double value = balWinValue(start, matchup, policies, action);
            EXPECT_GE(value, 0.0);
            EXPECT_LE(value, 1.0);
            std::cout << name << ' ' << value << "  ";
        }
        std::cout << '\n';
    }
}

TEST(PolicySensitivityTest, ComparisonRunnerReproducesLateGameCheckpoint) {
    using gridiron::CandidateAction;

    const gridiron::Matchup matchup{.home = kBal, .away = kSea};
    const gridiron::LateGamePolicy policy;
    const gridiron::Policies policies{policy, policy};
    const std::vector<CandidateAction> actions{CandidateAction::GoForIt, CandidateAction::FieldGoal,
                                               CandidateAction::Punt};

    const auto result = gridiron::compareActions(exampleScenario(), matchup, policies, actions, kGames, kBatchSeed, 1);

    ASSERT_EQ(result.actions.size(), 3u);
    for (std::size_t i = 0; i < actions.size(); ++i) {
        const auto& row = result.actions[i];
        EXPECT_EQ(row.action, actions[i]);
        EXPECT_EQ(row.games, kGames);
        EXPECT_DOUBLE_EQ(row.win_value, (row.wins + 0.5 * row.ties) / kGames);
    }

    EXPECT_NEAR(result.actions[0].win_value, 0.378, 0.000501); // GoForIt
    EXPECT_NEAR(result.actions[1].win_value, 0.226, 0.000501); // FieldGoal
    EXPECT_NEAR(result.actions[2].win_value, 0.175, 0.000501);

    ASSERT_EQ(result.differences.size(), 3u);
    const auto& firstPair = result.differences[0];
    EXPECT_EQ(firstPair.first, CandidateAction::GoForIt);
    EXPECT_EQ(firstPair.second, CandidateAction::FieldGoal);
    EXPECT_DOUBLE_EQ(firstPair.win_value_difference, result.actions[0].win_value - result.actions[1].win_value);
}

TEST(PolicySensitivityTest, ComparisonIsIdenticalAcrossThreadCounts) {
    using gridiron::CandidateAction;

    const auto start = exampleScenario();
    const gridiron::Matchup matchup{.home = kBal, .away = kSea};
    const gridiron::LateGamePolicy policy;
    const gridiron::Policies policies{policy, policy};
    const std::vector<CandidateAction> actions{CandidateAction::GoForIt, CandidateAction::FieldGoal,
                                               CandidateAction::Punt};

    const auto baseline = gridiron::compareActions(start, matchup, policies, actions, kGames, kBatchSeed, 1);

    for (int threads : {2, 4, 8, 10}) {
        SCOPED_TRACE(threads);
        const auto result = gridiron::compareActions(start, matchup, policies, actions, kGames, kBatchSeed, threads);

        ASSERT_EQ(result.actions.size(), baseline.actions.size());
        for (std::size_t i = 0; i < baseline.actions.size(); ++i) {
            const auto& actual = result.actions[i];
            const auto& expected = baseline.actions[i];
            EXPECT_EQ(actual.action, expected.action);
            EXPECT_EQ(actual.games, expected.games);
            EXPECT_EQ(actual.wins, expected.wins);
            EXPECT_EQ(actual.ties, expected.ties);
            EXPECT_EQ(actual.win_value, expected.win_value);
        }

        ASSERT_EQ(result.differences.size(), baseline.differences.size());
        for (std::size_t i = 0; i < baseline.differences.size(); ++i) {
            const auto& actual = result.differences[i];
            const auto& expected = baseline.differences[i];
            EXPECT_EQ(actual.first, expected.first);
            EXPECT_EQ(actual.second, expected.second);
            EXPECT_EQ(actual.win_value_difference, expected.win_value_difference);
            EXPECT_EQ(actual.ci95, expected.ci95);
            EXPECT_EQ(actual.independent_ci95, expected.independent_ci95);
        }
    }
}

TEST(PolicySensitivityTest, AwayPossessionCountsAwayWins) {
    auto start = exampleScenario();
    start.possession = gridiron::Possession::Away;
    start.time_remaining_seconds = 1;
    start.home_score = 0;
    start.away_score = 30;

    const gridiron::Matchup matchup{.home = kBal, .away = kSea};
    const gridiron::LateGamePolicy policy;
    const gridiron::Policies policies{policy, policy};

    const auto result =
        gridiron::compareActions(start, matchup, policies, {gridiron::CandidateAction::Punt}, 2, kBatchSeed, 1);

    ASSERT_EQ(result.actions.size(), 1u);
    const auto& punt = result.actions[0];
    EXPECT_EQ(punt.games, 2);
    EXPECT_EQ(punt.wins, 2);
    EXPECT_EQ(punt.ties, 0);
    EXPECT_DOUBLE_EQ(punt.win_value, 1.0);
    EXPECT_TRUE(result.differences.empty());
}

TEST(PolicySensitivityTest, ComparisonRejectsInvalidInputs) {
    using gridiron::CandidateAction;

    const auto start = exampleScenario();
    const gridiron::Matchup matchup{.home = kBal, .away = kSea};
    const gridiron::LateGamePolicy policy;
    const gridiron::Policies policies{policy, policy};
    const std::vector<CandidateAction> actions{CandidateAction::Run};
    const std::vector<CandidateAction> duplicates{CandidateAction::Run, CandidateAction::Run};

    EXPECT_THROW(gridiron::compareActions(start, matchup, policies, {}, 2, kBatchSeed, 1), std::invalid_argument);
    EXPECT_THROW(gridiron::compareActions(start, matchup, policies, duplicates, 2, kBatchSeed, 1),
                 std::invalid_argument);
    EXPECT_THROW(gridiron::compareActions(start, matchup, policies, actions, 1, kBatchSeed, 1), std::invalid_argument);
    EXPECT_THROW(gridiron::compareActions(start, matchup, policies, actions, 2, kBatchSeed, 0), std::invalid_argument);

    auto invalidStart = start;
    invalidStart.down = 5;
    EXPECT_THROW(gridiron::compareActions(invalidStart, matchup, policies, actions, 2, kBatchSeed, 1),
                 std::invalid_argument);
}
