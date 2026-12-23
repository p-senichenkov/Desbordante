#pragma once

#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/algorithms/algo_factory.h"
#include "core/algorithms/pac/pac_verifier/dim_ucc_pac_verifier/approximate_histogram_ucc_pac_verifier.h"
#include "core/algorithms/pac/pac_verifier/dim_ucc_pac_verifier/histogram_ucc_pac_verifier.h"
#include "core/algorithms/pac/pac_verifier/ucc_pac_verifier/ucc_pac_verifier.h"
#include "core/algorithms/pac/pac_verifier/util/pac_verifier_utils.h"
#include "core/algorithms/pac/pac_verifier/util/validation_mode.h"
#include "core/algorithms/pac/ucc_pac.h"
#include "core/config/names.h"
#include "tests/accuracy/epsilon_delta_error.h"
#include "tests/accuracy/runner.h"
#include "tests/unit/ucc_pac_common.h"

namespace accuracy {
namespace ucc_pac {

constexpr static auto kBaselineName = "UCC PAC verifier";
constexpr static auto kHistogramName = "Histogram UCC PAC verifier";
constexpr static auto kHistogramStripZerosName = "Histogram UCC PAC verifier (strip zeros)";
constexpr static auto kApproximateHistogramName = "Approximate histogram UCC PAC verifier";

constexpr static auto kNumericOption = config::names::kHistogramBucketCount;
using NumericOptionType = unsigned;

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
algos::pac_verifier::EpsilonDelta Execute(algos::StdParamsMap const& params) {
    auto algo = algos::CreateAndLoadAlgorithm<Algo>(params);
    algo->Execute();
    auto const& pac = algo->GetPAC();
    SanityCheck(pac);
    return {pac.GetEpsilon(), pac.GetDelta()};
}

EpsilonDeltaResult RunUCCPACVerifiers(algos::StdParamsMap&& params, std::size_t numeric) {
    auto baseline = Execute<algos::pac_verifier::UCCPACVerifier>(params);

    params[kNumericOption] = static_cast<NumericOptionType>(numeric);
    auto histogram = Execute<algos::pac_verifier::HistogramUCCPACVerifier>(params);

    // TODO: Something more convenient
#if 0
    auto histogram_strip_zeros =
            Execute<algos::pac_verifier::HistogramUCCPACVerifierStripZeros>(params);
#endif

#if 1
    auto approx_histogram =
            Execute<algos::pac_verifier::ApproximateHistogramUCCPACVerifier>(params);
#endif

    return {
            {kBaselineName, baseline},
            {kHistogramName, histogram},
#if 0
            {kHistogramStripZerosName, histogram_strip_zeros},
#endif
#if 1
            {kApproximateHistogramName, approx_histogram},
#endif
    };
}

AccuracyTest MakeUCCPACVerifierAccuracyTest(algos::StdParamsMap&& params) {
    return [params = std::move(params)](std::size_t numeric) mutable {
        return RunUCCPACVerifiers(std::move(params), numeric);
    };
}

AccuracyTest MakeUCCPACVerifierAccuracyTest(algos::StdParamsMap const& params) {
    // Somehow it's the only acceptable signature -_-
    return [params = params](std::size_t numeric) mutable {
        return RunUCCPACVerifiers(std::move(params), numeric);
    };
}

void RegisterAccuracyUnitSuite(AccuracyTestRunner& runner,
                               std::vector<tests::ucc_pac::UCCPACVerifyingParams> const& suite,
                               std::string_view const& suite_name) {
    for (std::size_t i = 0; i < suite.size(); ++i) {
        runner.Register(std::format("{}-{}", suite_name, i),
                        MakeUCCPACVerifierAccuracyTest(suite[i].params));
    }
}

std::pair<AccuracyTest, AccuracyTest> ValidationModesAccuracyTests(
        tests::ucc_pac::UCCPACVerifierModesParams const& p) {
    using namespace config::names;
    using enum algos::pac_verifier::PACValidationMode;

    auto find_eps_params = p.params;
    find_eps_params[kPacValidationMode] = kFindEpsilon;
    find_eps_params[kDelta] = p.delta;

    auto find_delta_params = p.params;
    find_delta_params[kPacValidationMode] = kFindDelta;
    find_delta_params[kEpsilon] = p.epsilon;

    return {MakeUCCPACVerifierAccuracyTest(std::move(find_eps_params)),
            MakeUCCPACVerifierAccuracyTest(std::move(find_delta_params))};
}

void RegisterAccuracyUnitValidationModesSuite(
        AccuracyTestRunner& runner,
        std::vector<tests::ucc_pac::UCCPACVerifierModesParams> const& suite,
        std::string_view const& suite_name) {
    for (std::size_t i = 0; i < suite.size(); ++i) {
        auto [find_eps_test, find_delta_test] = ValidationModesAccuracyTests(suite[i]);
        runner.Register(std::format("{}-{}-find-eps", suite_name, i), find_eps_test);
        runner.Register(std::format("{}-{}-find-delta", suite_name, i), find_delta_test);
    }
}
}  // namespace ucc_pac

void RegisterUCCPACAccuracyTests(AccuracyTestRunner& runner) {
    using namespace tests::ucc_pac;

    ucc_pac::RegisterAccuracyUnitSuite(runner, kRefinementParams, "Refinement");
    ucc_pac::RegisterAccuracyUnitSuite(runner, kParametrizedRefinementParams,
                                       "Parametrized refinement");
    ucc_pac::RegisterAccuracyUnitValidationModesSuite(runner, MetricCoordsValidationModesParams(),
                                                      "Validation modes");
}
}  // namespace accuracy
