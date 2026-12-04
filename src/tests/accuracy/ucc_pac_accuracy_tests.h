#pragma once

#include <cmath>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/algorithms/algo_factory.h"
#include "core/algorithms/pac/pac_verifier/dim_ucc_pac_verifier/histogram_ucc_pac_verifier.h"
#include "core/algorithms/pac/pac_verifier/ucc_pac_verifier/ucc_pac_verifier.h"
#include "core/algorithms/pac/pac_verifier/util/pac_verifier_utils.h"
#include "core/algorithms/pac/pac_verifier/util/validation_mode.h"
#include "core/algorithms/pac/ucc_pac.h"
#include "core/config/custom_metric/custom_vector_metric/type.h"
#include "core/config/indices/type.h"
#include "core/config/names.h"
#include "tests/accuracy/epsilon_delta_error.h"
#include "tests/accuracy/runner.h"
#include "tests/common/all_csv_configs.h"

namespace accuracy {
namespace ucc_pac {

using BaselineAlgo = algos::pac_verifier::UCCPACVerifier;
using TestedAlgo = algos::pac_verifier::HistogramUCCPACVerifier;
constexpr static auto kNumericOption = config::names::kHistogramMultiplier;
using NumericOptionType = unsigned;

template <typename T>
boost::any OptToAny(std::optional<T>&& opt) {
    return opt ? *opt : boost::any{};
}

void SanityCheck(model::UCCPAC const& pac) {
    if (std::isnan(pac.GetEpsilon()) || pac.GetEpsilon() < 0 || !std::isfinite(pac.GetEpsilon())) {
        throw std::runtime_error("Epsilon must be in [0, ∞), got " +
                                 std::to_string(pac.GetEpsilon()));
    }
    if (std::isnan(pac.GetDelta()) || pac.GetDelta() < 0 || pac.GetDelta() > 1) {
        throw std::runtime_error("Delta must be in [0, 1], got " + std::to_string(pac.GetDelta()));
    }
}

template <typename Algo>
std::pair<double, double> Execute(algos::StdParamsMap const& params) {
    auto algo = algos::CreateAndLoadAlgorithm<Algo>(params);
    algo->Execute();
    auto const& pac = algo->GetPAC();
    SanityCheck(pac);
    return {pac.GetEpsilon(), pac.GetDelta()};
}

EpsilonDeltaError RunUCCPACVerifiers(algos::StdParamsMap&& params, std::size_t numeric) {
    auto [baseline_eps, baseline_delta] = Execute<BaselineAlgo>(params);

    params[kNumericOption] = static_cast<NumericOptionType>(numeric);
    auto [actual_eps, actual_delta] = Execute<TestedAlgo>(params);

    return {.epsilon = {.baseline = baseline_eps, .actual = actual_eps},
            .delta = {.baseline = baseline_delta, .actual = actual_delta}};
}

AccuracyTest MakeUCCPACVerifierAccuracyTest(algos::StdParamsMap&& params) {
    return [params = std::move(params)](std::size_t numeric) mutable {
        return RunUCCPACVerifiers(std::move(params), numeric);
    };
}

struct UCCPACAccuracyTestOptions {
    std::optional<double> max_delta = std::nullopt;
    std::optional<double> min_epsilon = std::nullopt;
    std::optional<double> max_epsilon = std::nullopt;
    config::CustomVectorMetricOptionType&& metric = nullptr;
};

AccuracyTest UCCPACAccuracyTest(CSVConfig const& csv_config, config::IndicesType&& column_indices,
                                UCCPACAccuracyTestOptions&& options = {}) {
    using namespace config::names;

    return MakeUCCPACVerifierAccuracyTest({
            {kCsvConfig, csv_config},
            {kColumnIndices, std::move(column_indices)},
            {kMaxDelta, OptToAny(std::move(options.max_delta))},
            {kMinEpsilon, OptToAny(std::move(options.min_epsilon))},
            {kMaxEpsilon, OptToAny(std::move(options.max_epsilon))},
            {kMetric, std::move(options.metric)},
    });
}

static std::vector<algos::pac_verifier::EpsilonDelta> const kMetricCoordsKnees{
        {0, 0.313},      {34.9825, 0.526},  {77.985, 0.597}, {108.17, 0.739},
        {120.06, 0.787}, {197.1585, 0.858}, {228.23, 1}};

std::pair<AccuracyTest, AccuracyTest> ValidationModesAccuracyTests(
        CSVConfig const& csv_config, config::IndicesType&& column_indices, double epsilon,
        double delta) {
    using namespace config::names;

    return {MakeUCCPACVerifierAccuracyTest({
                    {kCsvConfig, csv_config},
                    {kColumnIndices, column_indices},
                    {kPacValidationMode, algos::pac_verifier::PACValidationMode::kFindEpsilon},
                    {kDelta, delta},
            }),
            MakeUCCPACVerifierAccuracyTest({
                    {kCsvConfig, csv_config},
                    {kColumnIndices, std::move(column_indices)},
                    {kPacValidationMode, algos::pac_verifier::PACValidationMode::kFindDelta},
                    {kEpsilon, epsilon},
            })};
}

using namespace tests;

// Test from Refinement unit-test suite
void RegisterUCCPACRefinementAccuracyTests(AccuracyTestRunner& runner) {
    auto urchins_metric = std::make_shared<util::CustomVectorMetric>(
            [](auto const&, auto const& first, auto const& second) {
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
            });

    runner.Register("Refinement-0", UCCPACAccuracyTest(kMetricMovies, {2}, {.max_delta = 0.5}));
    runner.Register("Refinement-1", UCCPACAccuracyTest(kMetricCoords, {2, 3}, {.max_delta = 0.7}));
    runner.Register("Refinement-2",
                    UCCPACAccuracyTest(kMarineUrchins, {1, 2},
                                       {.max_delta = 0.8, .metric = std::move(urchins_metric)}));
}

struct MetricCoordsBoundsOptions {
    std::optional<double> max_delta;
    std::optional<double> min_eps = std::nullopt;
    std::optional<double> max_eps = std::nullopt;
};

AccuracyTest MetricCoordsBounds(MetricCoordsBoundsOptions&& options = {}) {
    return UCCPACAccuracyTest(kMetricCoords, {2, 3},
                              {.max_delta = std::move(options.max_delta),
                               .min_epsilon = std::move(options.min_eps),
                               .max_epsilon = std::move(options.max_eps)});
}

// Tests from ParamethrizedRefinement unit-test suite
void RegisterUCCPACParamethrizedRefinementAccuracyTests(AccuracyTestRunner& runner) {
    runner.Register("ParamethrizedRefinement-min-max-eps",
                    MetricCoordsBounds({.max_delta = 1, .min_eps = 50, .max_eps = 180}));
    runner.Register("ParamethrizedRefinement-max-eps",
                    MetricCoordsBounds({.max_delta = 1, .max_eps = 180}));
    runner.Register("ParamethrizedRefinement-min-eps",
                    MetricCoordsBounds({.max_delta = 1, .min_eps = 175}));
    runner.Register("ParamethrizedRefinement-min-eps-2",
                    MetricCoordsBounds({.max_delta = 1, .min_eps = 125}));
    runner.Register("ParamethrizedRefinement-max-delta", MetricCoordsBounds({.max_delta = 0.6}));
    runner.Register("ParamethrizedRefinement-min-eps-max-delta",
                    MetricCoordsBounds({.max_delta = 0.777, .min_eps = 50}));
    runner.Register("ParamethrizedRefinement-max-eps-max-delta",
                    MetricCoordsBounds({.max_delta = 0.7, .max_eps = 110}));
    runner.Register("ParamethrizedRefinement-all-bounds",
                    MetricCoordsBounds({.max_delta = 0.75, .min_eps = 50, .max_eps = 110}));
}

// Tests from Validation unit-test suite
void RegisterUCCPACValidationAccuracyTests(AccuracyTestRunner& runner) {
    auto register_tests = [&runner](std::string&& name,
                                    algos::pac_verifier::EpsilonDelta const& eps_delta) {
        auto tests = ValidationModesAccuracyTests(kMetricCoords, {2, 3}, eps_delta.epsilon,
                                                  eps_delta.delta);
        runner.Register(name + "-find-eps", tests.first);
        runner.Register(name + "-find-delta", tests.second);
    };

    for (std::size_t i = 0; i < kMetricCoordsKnees.size(); ++i) {
        register_tests("MetricCoordsKnees-" + std::to_string(i), kMetricCoordsKnees[i]);
    }
}
}  // namespace ucc_pac

void RegisterUCCPACAccuracyTests(AccuracyTestRunner& runner) {
    ucc_pac::RegisterUCCPACRefinementAccuracyTests(runner);
    ucc_pac::RegisterUCCPACParamethrizedRefinementAccuracyTests(runner);
    ucc_pac::RegisterUCCPACValidationAccuracyTests(runner);
}
}  // namespace accuracy
