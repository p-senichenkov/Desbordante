#pragma once

#include <cstddef>
#include <fstream>
#include <string>

#include <boost/json/src.hpp>

#include "core/algorithms/pac/pac_verifier/util/pac_verifier_utils.h"
#include "tests/accuracy/epsilon_delta_error.h"

/*
Output format:
{
    "results": {
        "<n>": {
            "<test-name>": {
                "<algo>": {"epsilon": float, "delta": float},
                ...
            },
            ...
        },
        ...
    },
    "baseline_algo": string
}
*/

namespace accuracy {
namespace detail {
inline boost::json::object Serialize(algos::pac_verifier::EpsilonDelta const& eps_delta) {
    return {{"epsilon", eps_delta.epsilon}, {"delta", eps_delta.delta}};
}

inline boost::json::object Serialize(EpsilonDeltaResult const& eps_delta_res) {
    boost::json::object obj;
    for (auto const& [algo, eps_delta] : eps_delta_res) {
        obj[algo] = Serialize(eps_delta);
    }
    return obj;
}

inline boost::json::object Serialize(TestResultsSingleNumeric const& single_numeric) {
    boost::json::object obj;
    for (auto const& [test_name, res] : single_numeric) {
        obj[test_name] = Serialize(res);
    }
    return obj;
}

inline boost::json::object Serialize(AccuracyResults const& results) {
    boost::json::object obj;
    boost::json::object results_obj;
    for (auto const& [n, res] : results.results) {
        results_obj[std::to_string(n)] = Serialize(res);
    }
    obj["results"] = results_obj;
    obj["baseline_algo"] = results.baseline_algo;
    return obj;
}
}  // namespace detail

inline void Save(AccuracyResults const& results, std::string const& filename) {
    std::ofstream{filename} << detail::Serialize(results) << '\n';
}
}  // namespace accuracy
