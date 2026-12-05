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
    double win_value_difference;
    double ci95;
    double independent_ci95;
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
                                const std::vector<CandidateAction>& actions, int games, std::uint32_t batchseed,
                                int threads = 1);
} // namespace gridiron
