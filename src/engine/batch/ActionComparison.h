#pragma once

#include "engine/core/GameState.h"
#include "engine/game/CandidateAction.h"
#include "engine/policy/Policy.h"

#include <cstdint>
#include <vector>

namespace gridiron {

struct ActionDifference {
    CandidateAction first;
    CandidateAction second;
    double win_value_difference = 0.0; // first - second
    double ci95 = 0.0;                 // half-width, from the per-game paired differences
    double independent_ci95 = 0.0;     // half-width when treating the two action samples as independent
};

struct ActionResult {
    CandidateAction action;
    int games = 0;
    int wins = 0;
    int ties = 0;
    double win_value = 0.0;
};

struct ActionComparison {
    std::vector<ActionResult> actions;
    std::vector<ActionDifference> differences;
};

ActionDifference pairedDifference(CandidateAction first, CandidateAction second, const std::vector<double>& firstValues,
                                  const std::vector<double>& secondValues);

ActionComparison compareActions(const GameState& start, const Matchup& matchup, const Policies& policies,
                                const std::vector<CandidateAction>& actions, int games, std::uint32_t batchSeed,
                                int threads = 1);
} // namespace gridiron
