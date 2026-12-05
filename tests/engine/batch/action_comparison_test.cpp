#include <gtest/gtest.h>
#include <stdexcept>
#include <vector>

#include "engine/batch/ActionComparison.h"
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
} // namespace

TEST(ActionComparisonTest, ConstantPairedDifferenceHasZeroWidth) {
    const std::vector<double> runValues{1.0, 0.5, 1.0, 0.5};
    const std::vector<double> puntValues{0.5, 0.0, 0.5, 0.0};

    const auto result = gridiron::pairedDifference(gridiron::CandidateAction::Run, gridiron::CandidateAction::Punt,
                                                   runValues, puntValues);

    EXPECT_DOUBLE_EQ(result.win_value_difference, 0.5);
    EXPECT_DOUBLE_EQ(result.ci95, 0.0);
    EXPECT_NEAR(result.independent_ci95, 0.4000833, 1e-6);
}

TEST(ActionComparisonTest, PairingCanWidenInterval) {
    const std::vector<double> runValues{1.0, 0.0, 1.0, 0.0};
    const std::vector<double> puntValues{0.0, 1.0, 0.0, 1.0};

    const auto result = gridiron::pairedDifference(gridiron::CandidateAction::Run, gridiron::CandidateAction::Punt,
                                                   runValues, puntValues);

    EXPECT_DOUBLE_EQ(result.win_value_difference, 0.0);
    EXPECT_NEAR(result.ci95, 1.1316065, 1e-6);
    EXPECT_NEAR(result.independent_ci95, 0.8001666, 1e-6);
    EXPECT_GT(result.ci95, result.independent_ci95);
}

TEST(ActionComparisonTest, ComparisonIsIdenticalAcrossThreadCounts) {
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

TEST(ActionComparisonTest, AwayPossessionCountsAwayWins) {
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

TEST(ActionComparisonTest, ComparisonRejectsInvalidInputs) {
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
