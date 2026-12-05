#include "engine/batch/ActionComparison.h"
#include "engine/batch/ParallelFor.h"
#include "engine/game/GameRunner.h"
#include "engine/game/ScenarioValidation.h"

#include <cmath>
#include <numeric>
#include <random>
#include <set>
#include <stdexcept>
#include <string>

namespace gridiron {

ActionDifference pairedDifference(CandidateAction first, CandidateAction second, const std::vector<double>& firstValues,
                                  const std::vector<double>& secondValues) {
    if (firstValues.size() != secondValues.size() || firstValues.size() < 2) {
        throw std::invalid_argument("pairedDifference requires equal sample sizes of at least two");
    }

    const double n = static_cast<double>(firstValues.size());
    const double firstMean = std::accumulate(firstValues.begin(), firstValues.end(), 0.0) / n;
    const double secondMean = std::accumulate(secondValues.begin(), secondValues.end(), 0.0) / n;
    const double meanDifference = firstMean - secondMean;

    double pairedSquares = 0.0;
    double independentSquares = 0.0;

    for (std::size_t i = 0; i < firstValues.size(); ++i) {
        const double gameDifference = firstValues[i] - secondValues[i];
        const double pairedDeviation = gameDifference - meanDifference;
        pairedSquares += pairedDeviation * pairedDeviation;

        const double firstDeviation = firstValues[i] - firstMean;
        const double secondDeviation = secondValues[i] - secondMean;
        independentSquares += firstDeviation * firstDeviation + secondDeviation * secondDeviation;
    }

    constexpr double kZ95 = 1.96;
    const double denominator = n * (n - 1.0);
    return {
        .first = first,
        .second = second,
        .win_value_difference = meanDifference,
        .ci95 = kZ95 * std::sqrt(pairedSquares / denominator),
        .independent_ci95 = kZ95 * std::sqrt(independentSquares / denominator),
    };
}

ActionComparison compareActions(const GameState& start, const Matchup& matchup, const Policies& policies,
                                const std::vector<CandidateAction>& actions, int games, std::uint32_t batchSeed,
                                int threads) {
    const auto problems = validateScenario(start);
    if (!problems.empty()) {
        std::string message = "Invalid scenario";
        for (const auto& problem : problems) {
            message += "\n" + problem;
        }
        throw std::invalid_argument(message);
    }

    if (games < 2) {
        throw std::invalid_argument("comparison requires at least two games");
    }
    if (threads < 1) {
        throw std::invalid_argument("threads must be positive");
    }
    if (actions.empty()) {
        throw std::invalid_argument("provide at least one candidate action");
    }

    std::set<CandidateAction> seen;
    for (const auto action : actions) {
        if (!seen.insert(action).second) {
            throw std::invalid_argument("duplicate candidate action");
        }
    }

    std::vector<std::vector<double>> values(actions.size(), std::vector<double>(static_cast<std::size_t>(games)));
    const bool homeDecides = start.possession == Possession::Home;

    parallelFor(games, threads, [&](int begin, int end) {
        for (int i = begin; i < end; ++i) {
            const auto seed = batchSeed + static_cast<std::uint32_t>(i);
            const auto gameIndex = static_cast<std::size_t>(i);

            for (std::size_t a = 0; a < actions.size(); ++a) {
                std::mt19937 rng(seed);
                const auto final = resumeGame(start, matchup, policies, actions[a], rng);

                const int decidingScore = homeDecides ? final.home_score : final.away_score;
                const int opponentScore = homeDecides ? final.away_score : final.home_score;

                if (decidingScore > opponentScore) {
                    values[a][gameIndex] = 1.0;
                } else if (decidingScore == opponentScore) {
                    values[a][gameIndex] = 0.5;
                } else {
                    values[a][gameIndex] = 0.0;
                }
            }
        }
    });
    ActionComparison result;

    for (std::size_t a = 0; a < actions.size(); ++a) {
        ActionResult summary{.action = actions[a], .games = games};

        for (double value : values[a]) {
            if (value == 1.0) {
                ++summary.wins;
            } else if (value == 0.5) {
                ++summary.ties;
            }
        }

        summary.win_value = (summary.wins + 0.5 * summary.ties) / games;
        result.actions.push_back(summary);
    }

    for (std::size_t a = 0; a < actions.size(); ++a) {
        for (std::size_t b = a + 1; b < actions.size(); ++b) {
            result.differences.push_back(pairedDifference(actions[a], actions[b], values[a], values[b]));
        }
    }
    return result;
}

} // namespace gridiron
