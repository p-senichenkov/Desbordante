#include <cassert>
#include <cstdlib>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "core/algorithms/algo_factory.h"
#include "core/algorithms/pac/pac_verifier/dim_ucc_pac_verifier/histogram_ucc_pac_verifier.h"
#include "core/config/names.h"
#include "tests/unit/ucc_pac_common.h"

namespace tests {
using namespace config::names;
using namespace pac::model;
using namespace tests::ucc_pac;

algos::StdParamsMap HistogramParams(algos::StdParamsMap params) {
    constexpr static unsigned kDefaultHistogramBucketCount = 250000;

    params[kHistogramBucketCount] = kDefaultHistogramBucketCount;
    return params;
}

class TestHistogramUCCPACVerifier : public testing::TestWithParam<UCCPACVerifyingParams> {};

TEST_P(TestHistogramUCCPACVerifier, DefaultTest) {
    auto const& p = GetParam();
    RunUCCPACVerifierTest<algos::pac_verifier::HistogramUCCPACVerifier>(HistogramParams(p.params),
                                                                        p.exp_epsilon, p.exp_delta);
}

INSTANTIATE_TEST_SUITE_P(Refinement, TestHistogramUCCPACVerifier,
                         testing::ValuesIn(kRefinementParams));

INSTANTIATE_TEST_SUITE_P(ParametrizedRefinement, TestHistogramUCCPACVerifier,
                         testing::ValuesIn(kParametrizedRefinementParams));

TEST(HistogramUCCPACVerifierTests, DefaultMetricFails) {
    TestDefaultMetricFails<algos::pac_verifier::HistogramUCCPACVerifier>();
}

class TestUCCPACVerifierModes : public ::testing::TestWithParam<UCCPACVerifierModesParams> {};

TEST_P(TestUCCPACVerifierModes, ValidationModes) {
    auto const& p = GetParam();
    RunUCCPACValidationModesTests<algos::pac_verifier::HistogramUCCPACVerifier>(
            HistogramParams(p.params), p.epsilon, p.delta);
}

INSTANTIATE_TEST_SUITE_P(ValidationModes, TestUCCPACVerifierModes,
                         testing::ValuesIn(MetricCoordsValidationModesParams()));
}  // namespace tests
