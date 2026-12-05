#pragma once

#include <optional>
#include <type_traits>
#include <utility>

#include <boost/any.hpp>
#include <gtest/gtest.h>

#include "core/algorithms/algo_factory.h"
#include "core/algorithms/pac/pac_verifier/util/pac_verifier_utils.h"
#include "core/algorithms/pac/pac_verifier/util/validation_mode.h"
#include "core/algorithms/pac/ucc_pac.h"
#include "core/config/custom_metric/custom_vector_metric/type.h"
#include "core/config/names.h"
#include "tests/common/all_csv_configs.h"

namespace tests::ucc_pac {
namespace detail {
template <typename T>
boost::any OptToAny(std::optional<T>&& opt) {
    return opt ? *opt : boost::any{};
}

void SanityCheck(model::UCCPAC const& pac, bool allow_infinite_eps = false) {
    ASSERT_GE(pac.GetEpsilon(), 0);
    if (!allow_infinite_eps) {
        ASSERT_TRUE(std::isfinite(pac.GetEpsilon()));
    }

    ASSERT_GE(pac.GetDelta(), 0);
    ASSERT_LE(pac.GetDelta(), 1);
}

constexpr static auto kThreshold = 1e-3;

template <typename Actual, typename Exp>
concept SameAsWithoutCVRef = std::same_as<std::remove_cvref_t<Actual>, Exp>;

template <typename Algo>
concept AnyUCCPACVerifier = requires(Algo const& algo) {
    { algo.GetPAC() } -> SameAsWithoutCVRef<model::UCCPAC>;
};

struct UCCPACVerifierTestOptions {
    std::optional<double> max_delta = std::nullopt;
    std::optional<double> min_eps = std::nullopt;
    std::optional<double> max_eps = std::nullopt;
    config::CustomVectorMetricOptionType&& metric = nullptr;
};
}  // namespace detail

template <detail::AnyUCCPACVerifier Algo>
void RunUCCPACVerifierTest(algos::StdParamsMap params, double exp_epsilon, double exp_delta,
                           algos::StdParamsMap const& extra_params = {}) {
    params.insert(extra_params.begin(), extra_params.end());
    auto algo = algos::CreateAndLoadAlgorithm<Algo>(params);
    algo->Execute();
    auto pac = algo->GetPAC();
    detail::SanityCheck(pac);
    EXPECT_NEAR(pac.GetEpsilon(), exp_epsilon, detail::kThreshold);
    EXPECT_NEAR(pac.GetDelta(), exp_delta, detail::kThreshold);
}

struct UCCPACVerifyingParams {
    algos::StdParamsMap params;
    double exp_epsilon;
    double exp_delta;

    UCCPACVerifyingParams(CSVConfig const& csv_config, config::IndicesType&& column_indices,
                          double expected_epsilon, double expected_delta,
                          detail::UCCPACVerifierTestOptions&& options = {})
        : params({
                  {config::names::kCsvConfig, csv_config},
                  {config::names::kColumnIndices, std::move(column_indices)},
                  {config::names::kMaxDelta, detail::OptToAny(std::move(options.max_delta))},
                  {config::names::kMinEpsilon, detail::OptToAny(std::move(options.min_eps))},
                  {config::names::kMaxEpsilon, detail::OptToAny(std::move(options.max_eps))},
                  {config::names::kMetric, std::move(options.metric)},
          }),
          exp_epsilon(expected_epsilon),
          exp_delta(expected_delta) {}

    UCCPACVerifyingParams(CSVConfig const& csv_config, config::IndicesType&& column_indices,
                          algos::pac_verifier::EpsilonDelta const& eps_delta,
                          detail::UCCPACVerifierTestOptions&& options = {})
        : UCCPACVerifyingParams(csv_config, std::move(column_indices), eps_delta.epsilon,
                                eps_delta.delta, std::move(options)) {}
};

// https://github.com/p-senichenkov/Domain-PAC-validation-comparison/blob/main/UCC-PAC/metirc-coords-annotated.pdf
// Unlike "dirty" MetricCoords, MetricCoordsClean table does not contain "thin" barely visible
// steps, that can be selected by the algorithm
static std::vector<algos::pac_verifier::EpsilonDelta> const kMetricCoordsKnees{
        {0, 0.313},      {34.9825, 0.5266}, {77.985, 0.597}, {108.17, 0.739},
        {120.06, 0.787}, {197.1585, 0.858}, {228.23, 1}};

static auto const kRefinementParams = {
        // Quite ordinary UCC PAC
        UCCPACVerifyingParams(kMetricMovies, {2}, 11, 0.43, {.max_delta = 0.5}),
        UCCPACVerifyingParams(kMetricCoordsClean, {2, 3}, kMetricCoordsKnees[1],
                              {.max_delta = 0.7}),
        // Custom metric (also check that passing a temporary metric is OK)
        UCCPACVerifyingParams(
                kMarineUrchins, {1, 2}, 46, 0.778,
                {.max_delta = 0.8,
                 .metric = std::make_shared<util::CustomVectorMetric>([](auto const&,
                                                                         auto const& first,
                                                                         auto const& second) {
                     assert(first.size() == 2 && second.size() == 2);

                     // Values should be remapped properly, i. e. Col1 becomes [0]
                     // and Col2 becomes [1]
                     double col1_dist = std::abs(model::Type::GetValue<model::Int>(first[0]) -
                                                 model::Type::GetValue<model::Int>(second[0]));

                     std::string col2_first_str = model::Type::GetValue<model::String>(first[1]);
                     assert(col2_first_str.size() == 1);
                     std::string col2_second_str = model::Type::GetValue<model::String>(second[1]);
                     assert(col2_second_str.size() == 1);
                     // "Alphabet distance"
                     double col2_dist = std::abs(col2_first_str.front() - col2_second_str.front());

                     return col1_dist * col2_dist;
                 })}),
        // TODO(p-senchenkov): Something more?
};

static auto const kParametrizedRefinementParams = {
        UCCPACVerifyingParams(kMetricCoordsClean, {2, 3}, kMetricCoordsKnees[2],
                              {.min_eps = 50, .max_eps = 180}),
        UCCPACVerifyingParams(kMetricCoordsClean, {2, 3}, kMetricCoordsKnees[1], {.max_eps = 180}),
        UCCPACVerifyingParams(kMetricCoordsClean, {2, 3}, kMetricCoordsKnees[5], {.min_eps = 175}),
        UCCPACVerifyingParams(kMetricCoordsClean, {2, 3}, {125, 0.787}, {.min_eps = 125}),
        UCCPACVerifyingParams(kMetricCoordsClean, {2, 3}, kMetricCoordsKnees[1],
                              {.max_delta = 0.6}),
        UCCPACVerifyingParams(kMetricCoordsClean, {2, 3}, kMetricCoordsKnees[2],
                              {.max_delta = 0.777, .min_eps = 50}),
        UCCPACVerifyingParams(kMetricCoordsClean, {2, 3}, kMetricCoordsKnees[1],
                              {.max_delta = 0.7, .max_eps = 110}),
        UCCPACVerifyingParams(kMetricCoordsClean, {2, 3}, kMetricCoordsKnees[2],
                              {.max_delta = 0.75, .min_eps = 50, .max_eps = 110}),
};

template <detail::AnyUCCPACVerifier Algo>
void RunUCCPACValidationModesTests(algos::StdParamsMap const& params, double epsilon,
                                   double delta) {
    using namespace config::names;
    using enum algos::pac_verifier::PACValidationMode;
    constexpr static auto kInfinity = std::numeric_limits<double>::infinity();

    // Explicit find-epsilon
    RunUCCPACVerifierTest<Algo>(params, epsilon, delta,
                                {{kPacValidationMode, kFindEpsilon}, {kDelta, delta}});
    // Implicit find-epsilon
    RunUCCPACVerifierTest<Algo>(
            params, epsilon, delta,
            {{kMinEpsilon, kInfinity}, {kMaxEpsilon, kInfinity}, {kMaxDelta, delta}});
    // Explicit find-delta
    RunUCCPACVerifierTest<Algo>(params, epsilon, delta,
                                {{kPacValidationMode, kFindDelta}, {kEpsilon, epsilon}});
    // Implicit find-delta
    RunUCCPACVerifierTest<Algo>(params, epsilon, delta,
                                {{kMinEpsilon, epsilon}, {kMaxEpsilon, epsilon}});
}

struct UCCPACVerifierModesParams {
    algos::StdParamsMap params;
    double epsilon;
    double delta;

    UCCPACVerifierModesParams(CSVConfig const& csv_config, config::IndicesType&& col_indices,
                              algos::pac_verifier::EpsilonDelta eps_delta)
        : params({
                  {config::names::kCsvConfig, csv_config},
                  {config::names::kColumnIndices, std::move(col_indices)},
          }),
          epsilon(eps_delta.epsilon),
          delta(eps_delta.delta) {}
};

std::vector<UCCPACVerifierModesParams> MetricCoordsValidationModesParams() {
    std::vector<UCCPACVerifierModesParams> params;
    params.reserve(kMetricCoordsKnees.size());
    std::ranges::transform(kMetricCoordsKnees, std::back_inserter(params), [](auto knee) {
        return UCCPACVerifierModesParams{kMetricCoordsClean, {2, 3}, knee};
    });
    return params;
}

template <detail::AnyUCCPACVerifier Algo>
void TestDefaultMetricFails() {
    using namespace config::names;

    // Check that an attempt to use default metric on non-metrizable column results in clear error
    algos::StdParamsMap params{
            {kCsvConfig, kMixedWithNulls},
            {kColumnIndices, config::IndicesType{0}},
    };
    EXPECT_THROW(algos::CreateAndLoadAlgorithm<Algo>(params), config::ConfigurationError);
}
}  // namespace tests::ucc_pac
