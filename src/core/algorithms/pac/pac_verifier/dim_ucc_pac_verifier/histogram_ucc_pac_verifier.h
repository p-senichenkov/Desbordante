#pragma once

#include "core/algorithms/pac/pac_verifier/dim_ucc_pac_verifier/histogram_ucc_pac_verifier_base.h"

namespace algos::pac_verifier {
namespace detail {
class HistogramUCCPACVerifierImpl : public HistogramUCCPACVerifierBase {
private:
    double GetHistogramUpperBound() const override {
        double max_dist = 0;
        for (std::size_t i = 0; i < tuples_.size() - 1; ++i) {
            for (std::size_t j = i + 1; j < tuples_.size(); ++j) {
                auto dist = (*metric_)(tuples_[i], tuples_[j]);
                max_dist = std::max(max_dist, dist);
            }
        }
        return max_dist;
    }
};
}  // namespace detail

class HistogramUCCPACVerifier final : public detail::HistogramUCCPACVerifierImpl {
    bool StripZeros() const override {
        return false;
    }
};

class HistogramUCCPACVerifierStripZeros final : public detail::HistogramUCCPACVerifierImpl {
    bool StripZeros() const override {
        return true;
    }
};
}  // namespace algos::pac_verifier
