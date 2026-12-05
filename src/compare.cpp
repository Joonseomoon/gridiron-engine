#include "cli/CommandLine.h"
#include "cli/Teams.h"
#include "engine/batch/ActionComparison.h"
#include "engine/core/GameState.h"
#include "engine/game/CandidateAction.h"
#include "engine/game/ScenarioValidation.h"
#include "engine/policy/LateGamePolicy.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <string_view>
#include <vector>

namespace {
template <typename Integer> bool parseInteger(std::string_view text, Integer& value) {
    const char* end = text.data() + text.size();
    const auto [ptr, error] = std::from_chars(text.data(), end, value);
    return error == std::errc{} && ptr == end;
}
} // namespace

int main(int argc, char* argv[]) {
    if (argc < 3) {
        std::cerr
            << "usage: compare HOME AWAY [field=value ...] [--games N] [--seed N] [--threads N] [--action NAME ...]\n";
        return 1;
    }

    const auto home = gridiron::findTeam(argv[1]);
    const auto away = gridiron::findTeam(argv[2]);

    if (!home) {
        std::cerr << "unknown home team '" << argv[1] << "'\n";
    }
    if (!away) {
        std::cerr << "unknown away team '" << argv[2] << "'\n";
    }
    if (!home || !away) {
        return 1;
    }
    gridiron::GameState start;

    using gridiron::CandidateAction;

    int games = 100;
    std::uint32_t seed = 1000;
    int threads = 1;
    std::vector<CandidateAction> actions;
    std::set<std::string_view> seenOptions;

    const std::map<std::string_view, CandidateAction> actionNames{
        {"GoForIt", CandidateAction::GoForIt},     {"Run", CandidateAction::Run},
        {"Pass", CandidateAction::Pass},           {"Punt", CandidateAction::Punt},
        {"FieldGoal", CandidateAction::FieldGoal},
    };

    const std::map<std::string_view, int*> integerFields{
        {"quarter", &start.quarter},
        {"time_remaining_seconds", &start.time_remaining_seconds},
        {"down", &start.down},
        {"distance", &start.distance},
        {"ball_position", &start.ball_position},
        {"home_score", &start.home_score},
        {"away_score", &start.away_score},
        {"home_timeouts", &start.home_timeouts},
        {"away_timeouts", &start.away_timeouts},
    };
    for (int i = 3; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg.starts_with("--")) {
            if (arg != "--games" && arg != "--seed" && arg != "--threads" && arg != "--action") {
                std::cerr << "unknown option '" << arg << "'\n";
                return 1;
            }

            if (arg != "--action" && !seenOptions.insert(arg).second) {
                std::cerr << arg << " was given more than once\n";
                return 1;
            }

            if (i + 1 >= argc || std::string_view(argv[i + 1]).starts_with("--")) {
                std::cerr << arg << " needs a value\n";
                return 1;
            }
            const std::string_view value = argv[++i];

            if (arg == "--games") {
                if (!parseInteger(value, games) || games < 2 || games > gridiron::kMaxGames) {
                    std::cerr << "--games must be between 2 and " << gridiron::kMaxGames << '\n';
                    return 1;
                }
            } else if (arg == "--seed") {
                if (!parseInteger(value, seed)) {
                    std::cerr << "--seed must be an unsigned 32-bit integer\n";
                    return 1;
                }
            } else if (arg == "--threads") {
                if (!parseInteger(value, threads) || threads < 1 ||
                    static_cast<unsigned int>(threads) > gridiron::maxThreads()) {
                    std::cerr << "--threads must be between 1 and " << gridiron::maxThreads() << "\n";
                    return 1;
                }
            } else {
                const auto found = actionNames.find(value);
                if (found == actionNames.end()) {
                    std::cerr << "unknown action '" << value << "' (expected GoForIt, Run, Pass, Punt, or FieldGoal)\n";
                    return 1;
                }
                if (std::find(actions.begin(), actions.end(), found->second) != actions.end()) {
                    std::cerr << "duplicate action '" << value << "'\n";
                    return 1;
                }
                actions.push_back(found->second);
            }
            continue;
        }
        const auto equals = arg.find('=');
        if (equals == std::string_view::npos) {
            std::cerr << "expected field=value, got '" << arg << "'\n";
            return 1;
        }

        const auto field = arg.substr(0, equals);
        const auto value = arg.substr(equals + 1);
        if (field == "possession" || field == "opening_possession") {
            gridiron::Possession side;
            if (value == "Home") {
                side = gridiron::Possession::Home;
            } else if (value == "Away") {
                side = gridiron::Possession::Away;
            } else {
                std::cerr << field << " must be Home or Away, got '" << value << "'\n";
                return 1;
            }

            if (field == "possession") {
                start.possession = side;
            } else {
                start.opening_possession = side;
            }
            continue;
        }
        const auto entry = integerFields.find(field);
        if (entry == integerFields.end()) {
            std::cerr << "unknown scenario field '" << field << "'\n";
            return 1;
        }
        int parsed = 0;
        const char* end = value.data() + value.size();
        const auto [ptr, error] = std::from_chars(value.data(), end, parsed);
        if (error != std::errc{} || ptr != end) {
            std::cerr << "invalid integer for " << field << ": '" << value << "'\n";
            return 1;
        }
        *entry->second = parsed;
    }
    if (actions.empty()) {
        actions = {CandidateAction::Run, CandidateAction::Pass, CandidateAction::Punt, CandidateAction::FieldGoal,
                   CandidateAction::GoForIt};
    }

    const auto problems = gridiron::validateScenario(start);
    for (const auto& problem : problems) {
        std::cerr << problem << '\n';
    }
    if (!problems.empty()) {
        return 1;
    }
    const gridiron::Matchup matchup{.home = *home, .away = *away};
    const gridiron::LateGamePolicy lateGame;
    const gridiron::Policies policies{lateGame, lateGame};

    const auto result = gridiron::compareActions(start, matchup, policies, actions, games, seed, threads);

    const auto& offense = start.possession == gridiron::Possession::Home ? *home : *away;

    std::cout << home->name << " vs " << away->name << ", down " << start.down << ", ball with " << offense.name
              << ", games " << games << ", seed " << seed << ", threads " << threads << ", actions "
              << result.actions.size() << ", pairs " << result.differences.size() << '\n';

    const auto actionName = [&](CandidateAction action) -> std::string_view {
        for (const auto& [name, candidate] : actionNames) {
            if (candidate == action) {
                return name;
            }
        }
        return "Unknown";
    };

    std::cout << std::fixed << std::setprecision(6);
    std::cout << "\nAction  Games  Wins  Ties  Win value\n";
    for (const auto& row : result.actions) {
        std::cout << actionName(row.action) << " " << row.games << " " << row.wins << " " << row.ties << " "
                  << row.win_value << '\n';
    }

    std::cout << "\nPair  Difference  Paired 95% CI  Independent half-width  Pairing\n";
    for (const auto& pair : result.differences) {
        const double lower = pair.win_value_difference - pair.ci95;
        const double upper = pair.win_value_difference + pair.ci95;

        std::string_view effect = "equal width";
        if (pair.ci95 < pair.independent_ci95) {
            effect = "narrower";
        } else if (pair.ci95 > pair.independent_ci95) {
            effect = "wider";
        }

        std::cout << actionName(pair.first) << " - " << actionName(pair.second) << "  " << pair.win_value_difference
                  << "  [" << lower << ", " << upper << "]" << "  " << pair.independent_ci95 << "  " << effect << '\n';
    }
    return 0;
}
