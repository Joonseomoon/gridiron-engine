// Regenerates the "4.3 integration report" tables in docs/decisions/M4.md. Run with
//   ./build/gridiron_tests --gtest_filter='PolicySensitivityTest.*'
#include <gtest/gtest.h>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "engine/batch/ActionComparison.h"
#include "engine/game/CandidateAction.h"
#include "engine/policy/AggressivePolicy.h"
#include "engine/policy/ConservativePolicy.h"
#include "engine/policy/DefaultPolicy.h"
#include "engine/policy/LateGamePolicy.h"

namespace {
using gridiron::CandidateAction;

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

// Report order. GoForIt is index 2, FieldGoal 3, Punt 4.
const std::vector<CandidateAction> kActions{CandidateAction::Run, CandidateAction::Pass, CandidateAction::GoForIt,
                                            CandidateAction::FieldGoal, CandidateAction::Punt};

const char* actionName(CandidateAction action) {
    switch (action) {
    case CandidateAction::GoForIt: return "GoForIt";
    case CandidateAction::Run: return "Run";
    case CandidateAction::Pass: return "Pass";
    case CandidateAction::Punt: return "Punt";
    case CandidateAction::FieldGoal: return "FieldGoal";
    }
    return "Unknown";
}

struct Setting {
    std::string name; // "BAL policy / SEA policy, kicker rating"
    gridiron::Policies policies;
    double balFieldGoalRating;
};

void print(const Setting& setting, const gridiron::ActionComparison& result) {
    std::cout << std::fixed << std::setprecision(4) << "\n" << setting.name << "\n";
    for (const auto& row : result.actions) {
        std::cout << "  " << std::left << std::setw(10) << actionName(row.action) << " wins " << row.wins << " ties "
                  << row.ties << " win value " << row.win_value << "\n";
    }
    for (const auto& pair : result.differences) {
        std::cout << "  " << std::setw(22) << (std::string(actionName(pair.first)) + " - " + actionName(pair.second))
                  << std::right << std::setw(8) << pair.win_value_difference << "  ["
                  << pair.win_value_difference - pair.ci95 << ", " << pair.win_value_difference + pair.ci95
                  << "]  independent " << pair.independent_ci95 << std::left << "\n";
    }
}

// The difference for (first, second), whichever order compareActions listed the pair in.
const gridiron::ActionDifference& findPair(const gridiron::ActionComparison& result, CandidateAction first,
                                           CandidateAction second) {
    for (const auto& pair : result.differences) {
        if (pair.first == first && pair.second == second) {
            return pair;
        }
    }
    throw std::logic_error("pair not compared");
}
} // namespace

// The eight report settings: six continuation-policy pairs, then BAL's kicker rating at 0.6 and 1.0.
// Checks the report's headline: going for it beats both kicks, with the whole paired 95% CI above zero.
TEST(PolicySensitivityTest, ReportSettings) {
    const gridiron::DefaultPolicy standard;
    const gridiron::LateGamePolicy lateGame;
    const gridiron::ConservativePolicy conservative;
    const gridiron::AggressivePolicy aggressive;
    const std::vector<Setting> settings{
        {"LateGame / LateGame, 0.8", {lateGame, lateGame}, 0.8},
        {"Default / Default, 0.8", {standard, standard}, 0.8},
        {"Conservative / Conservative, 0.8", {conservative, conservative}, 0.8},
        {"Aggressive / Aggressive, 0.8", {aggressive, aggressive}, 0.8},
        {"Aggressive / Conservative, 0.8", {aggressive, conservative}, 0.8},
        {"Conservative / Aggressive, 0.8", {conservative, aggressive}, 0.8},
        {"LateGame / LateGame, 0.6", {lateGame, lateGame}, 0.6},
        {"LateGame / LateGame, 1.0", {lateGame, lateGame}, 1.0},
    };

    for (const auto& setting : settings) {
        SCOPED_TRACE(setting.name);
        gridiron::TeamProfile bal = kBal;
        bal.field_goal_rating = setting.balFieldGoalRating;
        const gridiron::Matchup matchup{.home = bal, .away = kSea};

        const auto result =
            gridiron::compareActions(exampleScenario(), matchup, setting.policies, kActions, kGames, kBatchSeed);
        print(setting, result);

        for (CandidateAction kick : {CandidateAction::FieldGoal, CandidateAction::Punt}) {
            const auto& pair = findPair(result, CandidateAction::GoForIt, kick);
            EXPECT_GT(pair.win_value_difference - pair.ci95, 0.0) << "GoForIt - " << actionName(kick);
        }
    }
}

// The report's baseline table (LateGamePolicy for both teams, kicker rating 0.8), exactly.
TEST(PolicySensitivityTest, BaselineMatchesTheReport) {
    const gridiron::LateGamePolicy lateGame;
    const gridiron::Matchup matchup{.home = kBal, .away = kSea};
    const auto result =
        gridiron::compareActions(exampleScenario(), matchup, {lateGame, lateGame}, kActions, kGames, kBatchSeed);

    struct Expected {
        int wins;
        int ties;
    };
    const std::vector<Expected> expected{{434, 35}, {331, 35}, {358, 40}, {186, 80}, {168, 15}};
    ASSERT_EQ(result.actions.size(), expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        SCOPED_TRACE(actionName(kActions[i]));
        EXPECT_EQ(result.actions[i].wins, expected[i].wins);
        EXPECT_EQ(result.actions[i].ties, expected[i].ties);
    }
}
