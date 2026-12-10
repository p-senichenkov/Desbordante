#pragma once

#include <cstddef>
#include <string>
#include <unordered_map>

#include "core/algorithms/pac/pac_verifier/util/pac_verifier_utils.h"

namespace accuracy {
// Algo name -> eps-delta
using EpsilonDeltaResult = std::unordered_map<std::string, algos::pac_verifier::EpsilonDelta>;
// Test name -> eps-delta result
using TestResultsSingleNumeric = std::unordered_map<std::string, EpsilonDeltaResult>;
// Numeric -> test results single-numeric
using TestResults = std::unordered_map<std::size_t, TestResultsSingleNumeric>;

struct AccuracyResults {
    TestResults results;
    std::string baseline_algo;
};
}  // namespace accuracy
