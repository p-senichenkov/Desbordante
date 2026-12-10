#pragma once

#include "core/algorithms/pac/pac_verifier/dim_ucc_pac_verifier/histogram_ucc_pac_verifier_base.h"

namespace algos::pac_verifier {
class ApproximateHistogramUCCPACVerifier final : public HistogramUCCPACVerifierBase {
private:
    double GetHistogramUpperBound() const override {
        // d(first, tuples[i]) + d(tuples[i], tuples[j]) >= d(first, tuples[j])
        // d(tuples[i], tuples[j]) <= 2 * max{d(first, tuples[i]), d(first, tuples[j])}
        double max_dist_single_dim = 0;
        auto const& first = tuples_.front();
        for (auto it = std::next(tuples_.begin()); it != tuples_.end(); ++it) {
            auto dist = (*metric_)(first, *it);
            // TODO: We can store real max distance for each bucket for relatively no cost
            // Should experiment with this
            max_dist_single_dim = std::max(max_dist_single_dim, dist);
        }
        return max_dist_single_dim * 2;
    }
};
}  // namespace algos::pac_verifier
