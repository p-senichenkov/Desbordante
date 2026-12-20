#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <memory>
#include <utility>
#include <vector>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "core/algorithms/algo_factory.h"
#include "core/algorithms/pac/pac_verifier/ucc_pac_verifier/ucc_pac_verifier.h"
#include "core/config/indices/type.h"
#include "core/config/names.h"
#include "tests/common/all_csv_configs.h"
#include "tests/unit/ucc_pac_common.h"

using namespace tests;
using namespace tests::ucc_pac;

class TestUCCPACVerifier : public testing::TestWithParam<UCCPACVerifyingParams> {};

TEST_P(TestUCCPACVerifier, DefaultTest) {
    auto const& p = GetParam();
    RunUCCPACVerifierTest<algos::pac_verifier::UCCPACVerifier>(p.params, p.exp_epsilon,
                                                               p.exp_delta);
}

INSTANTIATE_TEST_SUITE_P(Refinement, TestUCCPACVerifier, testing::ValuesIn(kRefinementParams));

INSTANTIATE_TEST_SUITE_P(ParametrizedRefinement, TestUCCPACVerifier,
                         testing::ValuesIn(kParametrizedRefinementParams));

// TEST(UCCPACVerifierTests, DefaultMetricFails) {
//     TestDefaultMetricFails<algos::pac_verifier::UCCPACVerifier>();
// }

class TestUCCPACVerifierModes : public ::testing::TestWithParam<UCCPACVerifierModesParams> {};

TEST_P(TestUCCPACVerifierModes, ValidationModes) {
    auto const& p = GetParam();
    RunUCCPACValidationModesTests<algos::pac_verifier::UCCPACVerifier>(p.params, p.epsilon,
                                                                       p.delta);
}

INSTANTIATE_TEST_SUITE_P(ValidationModes, TestUCCPACVerifierModes,
                         testing::ValuesIn(MetricCoordsValidationModesParams()));

using IndexPairs = std::vector<std::pair<std::size_t, std::size_t>>;

// TODO: Support on-demand highlights in Histogram UCC PAC Verifier, and move these into common
struct UCCPACHighlightParams {
    algos::StdParamsMap params;
    double eps_1;
    double eps_2;
    IndexPairs expected_highlight;

    UCCPACHighlightParams(CSVConfig const& csv_config, config::IndicesType&& column_indices,
                          IndexPairs&& expected_highlight, double eps_1 = 0, double eps_2 = -1)
        : params({
                  {config::names::kCsvConfig, csv_config},
                  {config::names::kColumnIndices, column_indices},
          }),
          eps_1(eps_1),
          eps_2(eps_2),
          expected_highlight(std::move(expected_highlight)) {}
};

class TestUCCPACHighlight : public testing::TestWithParam<UCCPACHighlightParams> {};

TEST_P(TestUCCPACHighlight, DefaultTest) {
    auto const& p = GetParam();
    auto verifier = algos::CreateAndLoadAlgorithm<algos::pac_verifier::UCCPACVerifier>(p.params);
    verifier->Execute();

    auto highlight = verifier->GetHighlights(p.eps_1, p.eps_2);
    auto highlight_indices = highlight.RowIndices();
    EXPECT_THAT(highlight_indices, testing::UnorderedElementsAreArray(p.expected_highlight));
}

INSTANTIATE_TEST_SUITE_P(
        UCCPACHighlightTests, TestUCCPACHighlight,
        testing::ValuesIn({
                UCCPACHighlightParams(kMetricMovies, {2},
                                      {
                                              // NOTE: Highlights are (xx, xx]
                                              {2, 3},  {2, 4},  {2, 5},   {3, 2},   {3, 6}, {3, 8},
                                              {4, 2},  {4, 8},  {4, 10},  {5, 2},   {5, 9}, {6, 3},
                                              {6, 9},  {7, 10}, {8, 3},   {8, 4},   {9, 5}, {9, 6},
                                              {10, 4}, {10, 7}, {10, 11}, {11, 10},
                                      },
                                      5, 10),
        }));
// TODO: moar highlight tests!
