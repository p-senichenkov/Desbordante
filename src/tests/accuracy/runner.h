#pragma once

#include <cstddef>
#include <functional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "core/util/logger.h"
#include "tests/accuracy/epsilon_delta_error.h"

namespace accuracy {
using AccuracyTest = std::function<EpsilonDeltaResult(std::size_t)>;

class AccuracyTestRunner {
private:
    std::unordered_map<std::string, AccuracyTest> tests_;
    std::string const baseline_algo_;

    // N is arbitrary numeric characteristic of the test, displayed on axis X
    TestResultsSingleNumeric Run(std::size_t n) const {
        TestResultsSingleNumeric results;
        for (auto const& [name, test] : tests_) {
            results[name] = test(n);
        }
        return results;
    }

public:
    explicit AccuracyTestRunner(std::string&& baseline_algo)
        : baseline_algo_(std::move(baseline_algo)) {}

    void Register(std::string const& name, AccuracyTest test) {
        if (tests_.contains(name)) {
            throw std::runtime_error{"Test " + name + " already registered"};
        }
        tests_[name] = test;
    }

    AccuracyResults RunAll(std::vector<std::size_t> const& numerics) const {
        AccuracyResults results;
        for (auto const n : numerics) {
            LOG_INFO("[Numeric = {}]", n);
            results.results[n] = Run(n);
        }
        results.baseline_algo = baseline_algo_;
        return results;
    }
};
}  // namespace accuracy
