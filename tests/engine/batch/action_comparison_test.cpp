#include <gtest/gtest.h>
#include <vector>

#include "engine/batch/ActionComparison.h"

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
