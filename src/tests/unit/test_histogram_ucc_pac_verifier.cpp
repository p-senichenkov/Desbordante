#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <format>
#include <iterator>
#include <limits>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "core/algorithms/algo_factory.h"
#include "core/algorithms/pac/pac_verifier/dim_ucc_pac_verifier/approximate_histogram_ucc_pac_verifier.h"
#include "core/algorithms/pac/pac_verifier/dim_ucc_pac_verifier/histogram.h"
#include "core/algorithms/pac/pac_verifier/dim_ucc_pac_verifier/histogram_ucc_pac_verifier.h"
#include "core/config/names.h"
#include "tests/unit/ucc_pac_common.h"

namespace tests {
using namespace config::names;
using namespace pac::model;
using namespace tests::ucc_pac;
using namespace algos::pac_verifier::utils::detail;

// -- Histogram --
BucketStorage FromBuckets(std::vector<Bucket> const& buckets) {
    std::vector<double> bucket_bounds(buckets.size() - 1);
    std::vector<std::size_t> bucket_counts(buckets.size());
    std::ranges::transform(buckets.begin(), std::prev(buckets.end()), bucket_bounds.begin(),
                           &Bucket::upper_bound);
    std::ranges::transform(buckets, bucket_counts.begin(), &Bucket::elem_count);
    return BucketStorage{std::move(bucket_bounds), std::move(bucket_counts)};
}

struct StripBucketsParams {
    BucketStorage initial;
    std::vector<DetailedBucket> expected;
};

class TestStripBuckets : public testing::TestWithParam<StripBucketsParams> {};

std::string DetailedBucketsToString(std::vector<DetailedBucket> const& buckets) {
    std::ostringstream oss;
    for (auto it = buckets.begin(); it != buckets.end(); ++it) {
        if (it != buckets.begin()) {
            oss << ", ";
        }
        oss << '(' << it->lower_bound << ' ' << it->elem_count << ' ' << it->upper_bound << ']';
    }
    return oss.str();
}

void ExpectBoundsEq(double a, double b, std::string const& msg) {
    if (std::isfinite(a) && std::isfinite(b)) {
        EXPECT_NEAR(a, b, 1e-5) << msg;
    }
}

std::string DetailedBucketsIneqMsg(std::vector<DetailedBucket> const& a,
                                   std::vector<DetailedBucket> const& b) {
    return std::format("\tExpected: {}\n\tActual: {}", DetailedBucketsToString(a),
                       DetailedBucketsToString(b));
}

void ExpectDetailedBucketsEq(std::vector<DetailedBucket> const& a,
                             std::vector<DetailedBucket> const& b) {
    ASSERT_EQ(a.size(), b.size()) << DetailedBucketsIneqMsg(a, b);
    for (std::size_t i = 0; i < a.size(); ++i) {
        ExpectBoundsEq(a[i].lower_bound, b[i].lower_bound, DetailedBucketsIneqMsg(a, b));
        EXPECT_EQ(a[i].elem_count, b[i].elem_count) << DetailedBucketsIneqMsg(a, b);
        ExpectBoundsEq(a[i].upper_bound, b[i].upper_bound, DetailedBucketsIneqMsg(a, b));
    }
}

TEST_P(TestStripBuckets, StripBuckets) {
    auto const& [initial, expected] = GetParam();
    auto actual = initial.StrippedBuckets();
    ExpectDetailedBucketsEq(expected, actual);
}

constexpr static double kInf = std::numeric_limits<double>::infinity();

INSTANTIATE_TEST_SUITE_P(
        Strip, TestStripBuckets,
        testing::ValuesIn({
                StripBucketsParams{BucketStorage{{0.1, 0.2, 0.3}, {1, 2, 3, 0}},
                                   {{-kInf, 0.1, 1}, {0.1, 0.2, 2}, {0.2, 0.3, 3}, {0.3, kInf, 0}}},
                StripBucketsParams{FromBuckets({{0.1, 0}, {0.2, 1}, {0.3, 0}}),
                                   {{-kInf, 0.1, 0}, {0.1, 0.2, 1}, {0.2, kInf, 0}}},
                StripBucketsParams{FromBuckets({{0.1, 0}, {0.2, 0}, {0.3, 0}}), {{-kInf, kInf, 0}}},
                StripBucketsParams{BucketStorage{{0.1, 0.2, 0.3}, {0, 0, 0, 1}},
                                   {{-kInf, 0.3, 0}, {0.3, kInf, 1}}},
                StripBucketsParams{BucketStorage{{0.1, 0.2, 0.3}, {0, 0, 1, 0}},
                                   {{-kInf, 0.2, 0}, {0.2, 0.3, 1}, {0.3, kInf, 0}}},
                StripBucketsParams{FromBuckets({{0.1, 1}, {0.2, 0}, {0.3, 0}, {0.4, 0}}),
                                   {{-kInf, 0.1, 1}, {0.1, kInf, 0}}},
        }));

struct HistogramParams {
    BucketStorage initial, expected;
};

class TestHistogram : public testing::TestWithParam<HistogramParams> {};

TEST_P(TestHistogram, StripZeros) {
    auto const& [initial, expected] = GetParam();
    auto actual = initial.StripZeros();
    ExpectDetailedBucketsEq(expected.DetailedBuckets(), actual.DetailedBuckets());
}

INSTANTIATE_TEST_SUITE_P(
        StripZerosTests, TestHistogram,
        testing::ValuesIn({HistogramParams{FromBuckets({{0.1, 1}, {0.2, 2}, {0.3, 3}}),
                                           FromBuckets({{0.1, 1}, {0.2, 2}, {0.3, 3}})},
                           HistogramParams{FromBuckets({{0.1, 0}, {0.2, 1}, {0.3, 0}}),
                                           FromBuckets({{0.1, 0}, {0.2, 1}, {0.3, 0}})},
                           HistogramParams{FromBuckets({{0.1, 0}, {0.2, 0}, {0.3, 0}}),
                                           BucketStorage({}, {0})},
                           HistogramParams{BucketStorage{{0.1, 0.2, 0.3}, {0, 0, 1, 0}},
                                           BucketStorage{{0.2, 0.3}, {0, 1, 0}}},
                           HistogramParams{
                                   FromBuckets({{0.1, 1}, {0.2, 0}, {0.3, 0}, {0.4, 0}}),
                                   BucketStorage{{0.1}, {1, 0}},
                           }}));

// -- Histogram UCC PAC verifier --
// - Strip zeros: false -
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

TEST_P(TestUCCPACVerifierModes, HistgoramValidationModes) {
    auto const& p = GetParam();
    RunUCCPACValidationModesTests<algos::pac_verifier::HistogramUCCPACVerifier>(
            HistogramParams(p.params), p.epsilon, p.delta);
}

INSTANTIATE_TEST_SUITE_P(HistgoramValidationModes, TestUCCPACVerifierModes,
                         testing::ValuesIn(MetricCoordsValidationModesParams()));

// - Strip zeros: true
class TestHistogramUCCPACVerifierStripZeros : public testing::TestWithParam<UCCPACVerifyingParams> {
};

TEST_P(TestHistogramUCCPACVerifierStripZeros, DefaultTest) {
    auto const& p = GetParam();
    RunUCCPACVerifierTest<algos::pac_verifier::HistogramUCCPACVerifierStripZeros>(
            HistogramParams(p.params), p.exp_epsilon, p.exp_delta);
}

INSTANTIATE_TEST_SUITE_P(Refinement, TestHistogramUCCPACVerifierStripZeros,
                         testing::ValuesIn(kRefinementParams));

INSTANTIATE_TEST_SUITE_P(ParametrizedRefinement, TestHistogramUCCPACVerifierStripZeros,
                         testing::ValuesIn(kParametrizedRefinementParams));

class TestUCCPACVerifierModesStripZeros
    : public ::testing::TestWithParam<UCCPACVerifierModesParams> {};

TEST_P(TestUCCPACVerifierModesStripZeros, HistgoramValidationModes) {
    auto const& p = GetParam();
    RunUCCPACValidationModesTests<algos::pac_verifier::HistogramUCCPACVerifierStripZeros>(
            HistogramParams(p.params), p.epsilon, p.delta);
}

INSTANTIATE_TEST_SUITE_P(HistgoramValidationModes, TestUCCPACVerifierModesStripZeros,
                         testing::ValuesIn(MetricCoordsValidationModesParams()));

// -- Approximate histogram UCC PAC verifier --
algos::StdParamsMap ApproximateHistogramParams(algos::StdParamsMap params) {
    constexpr static unsigned kDefaultHistogramBucketCount = 500'005;

    params[kHistogramBucketCount] = kDefaultHistogramBucketCount;
    return params;
}

class TestApproximateHistogramUCCPACVerifier
    : public testing::TestWithParam<UCCPACVerifyingParams> {};

TEST_P(TestApproximateHistogramUCCPACVerifier, DefaultTest) {
    auto const& p = GetParam();
    RunUCCPACVerifierTest<algos::pac_verifier::ApproximateHistogramUCCPACVerifier>(
            ApproximateHistogramParams(p.params), p.exp_epsilon, p.exp_delta);
}

INSTANTIATE_TEST_SUITE_P(Refinement, TestApproximateHistogramUCCPACVerifier,
                         testing::ValuesIn(kRefinementParams));

INSTANTIATE_TEST_SUITE_P(ParametrizedRefinement, TestApproximateHistogramUCCPACVerifier,
                         testing::ValuesIn(kParametrizedRefinementParams));

TEST(ApproximateHistogramUCCPACVerifierTests, DefaultMetricFails) {
    TestDefaultMetricFails<algos::pac_verifier::HistogramUCCPACVerifier>();
}

TEST_P(TestUCCPACVerifierModes, ApproximateHistgoramValidationModes) {
    auto const& p = GetParam();
    RunUCCPACValidationModesTests<algos::pac_verifier::HistogramUCCPACVerifier>(
            ApproximateHistogramParams(p.params), p.epsilon, p.delta);
}

INSTANTIATE_TEST_SUITE_P(ApproximateHistgoramValidationModes, TestUCCPACVerifierModes,
                         testing::ValuesIn(MetricCoordsValidationModesParams()));

}  // namespace tests
