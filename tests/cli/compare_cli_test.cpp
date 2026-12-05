#include <gtest/gtest.h>

#include <cstdio>
#include <stdexcept>
#include <string>
#include <sys/wait.h>

namespace {

struct CommandResult {
    int exitCode;
    std::string output;
};

std::string quotePath(const std::string& path) {
    std::string quoted = "'";
    for (char ch : path) {
        if (ch == '\'') {
            quoted += "'\\''";
        } else {
            quoted += ch;
        }
    }
    return quoted + "'";
}

CommandResult runCompare(const std::string& arguments) {
    const std::string command = quotePath(COMPARE_PATH) + " " + arguments + " 2>&1";
    FILE* pipe = popen(command.c_str(), "r");
    if (pipe == nullptr) {
        throw std::runtime_error("could not start compare");
    }

    std::string output;
    char buffer[512];
    while (std::fgets(buffer, sizeof(buffer), pipe) != nullptr) {
        output += buffer;
    }

    const int status = pclose(pipe);
    if (status == -1 || !WIFEXITED(status)) {
        throw std::runtime_error("compare did not exit normally");
    }
    return {WEXITSTATUS(status), output};
}

TEST(CompareCliTest, PrintsCheckpointActionValuesAndPairedInterval) {
    const auto result = runCompare("BAL SEA quarter=4 time_remaining_seconds=194 down=4 distance=2 "
                                   "ball_position=57 home_score=24 away_score=27 --games 1000 --seed 1000 "
                                   "--action GoForIt --action FieldGoal");

    ASSERT_EQ(result.exitCode, 0) << result.output;
    EXPECT_NE(result.output.find("actions 2, pairs 1"), std::string::npos);
    EXPECT_NE(result.output.find("GoForIt 1000 318 61 0.348500"), std::string::npos);
    EXPECT_NE(result.output.find("FieldGoal 1000 165 78 0.204000"), std::string::npos);
    EXPECT_NE(result.output.find("Paired 95% CI"), std::string::npos);
    EXPECT_NE(result.output.find("GoForIt - FieldGoal  0.144500"), std::string::npos);
    EXPECT_NE(result.output.find("[0.106029, 0.182971]"), std::string::npos);
    EXPECT_NE(result.output.find("0.036931  wider"), std::string::npos);
}

TEST(CompareCliTest, OmittedActionsCompareAllFive) {
    const auto result = runCompare("BAL SEA --games 2 --seed 7");

    ASSERT_EQ(result.exitCode, 0) << result.output;
    EXPECT_NE(result.output.find("actions 5, pairs 10"), std::string::npos);
}

TEST(CompareCliTest, OneExplicitActionProducesNoPairs) {
    const auto result = runCompare("BAL SEA possession=Away opening_possession=Home --action Punt --games 2");

    ASSERT_EQ(result.exitCode, 0) << result.output;
    EXPECT_NE(result.output.find("ball with SEA"), std::string::npos);
    EXPECT_NE(result.output.find("actions 1, pairs 0"), std::string::npos);
    EXPECT_NE(result.output.find("\nPunt 2 "), std::string::npos);
}

TEST(CompareCliTest, ReportsBothUnknownTeams) {
    const auto result = runCompare("XYZ ABC");

    ASSERT_EQ(result.exitCode, 1) << result.output;
    EXPECT_NE(result.output.find("unknown home team 'XYZ'"), std::string::npos);
    EXPECT_NE(result.output.find("unknown away team 'ABC'"), std::string::npos);
}

TEST(CompareCliTest, ReportsEveryScenarioProblem) {
    const auto result = runCompare("BAL SEA quarter=7 down=5");

    ASSERT_EQ(result.exitCode, 1) << result.output;
    EXPECT_NE(result.output.find("quarter must be 1-4, got 7"), std::string::npos);
    EXPECT_NE(result.output.find("down must be 1-4, got 5"), std::string::npos);
}

TEST(CompareCliTest, RejectsInvalidFieldsActionsAndOptions) {
    struct ErrorCase {
        const char* arguments;
        const char* expectedMessage;
    };

    const ErrorCase cases[] = {
        {"BAL SEA downs=4", "unknown scenario field 'downs'"},
        {"BAL SEA down=4x", "invalid integer for down"},
        {"BAL SEA quarter=x", "invalid integer for quarter"},
        {"BAL SEA possession=SEA", "possession must be Home or Away"},
        {"BAL SEA --action Kick", "unknown action 'Kick'"},
        {"BAL SEA --action Run --action Run", "duplicate action 'Run'"},
        {"BAL SEA --games 1", "--games must be"},
        {"BAL SEA --games", "--games needs a value"},
        {"BAL SEA --seed -1", "--seed must be an unsigned 32-bit integer"},
        {"BAL SEA --threads 0", "--threads must be between"},
        {"BAL SEA --seed 7 --seed 8", "--seed was given more than once"},
        {"BAL SEA --unknown 3", "unknown option '--unknown'"},
    };

    for (const auto& testCase : cases) {
        SCOPED_TRACE(testCase.arguments);
        const auto result = runCompare(testCase.arguments);
        EXPECT_EQ(result.exitCode, 1) << result.output;
        EXPECT_NE(result.output.find(testCase.expectedMessage), std::string::npos) << result.output;
    }
}

} // namespace
