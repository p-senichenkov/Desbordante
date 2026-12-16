#include "histogram_ucc_pac_verifier_base.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <utility>

#include "core/algorithms/pac/pac_verifier/dim_ucc_pac_verifier/histogram.h"
#include "core/algorithms/pac/pac_verifier/pac_man.h"
#include "core/algorithms/pac/pac_verifier/util/pac_verifier_utils.h"
#include "core/config/descriptions.h"
#include "core/config/names.h"
#include "core/config/option.h"
#include "core/config/option_using.h"
#include "core/util/logger.h"

using namespace algos::pac_verifier;

void HistogramUCCPACVerifierBase::BuildHistogram() {
    double upper_bound = max_epsilon_ > 0 ? max_epsilon_ : GetHistogramUpperBound();
    LOG_DEBUG("Histogram bounds: [{}, {}], {} buckets", 0, max_epsilon_, histogram_bucket_count_);
    histogram_ = utils::Histogram(histogram_bucket_count_, min_epsilon_, upper_bound, StripZeros());

    real_max_distance_ = 0;
    for (std::size_t i = 0; i < tuples_.size() - 1; ++i) {
        for (std::size_t j = i + 1; j < tuples_.size(); ++j) {
            auto dist = (*metric_)(tuples_[i], tuples_[j]);
            histogram_.Record(dist, 2);
            if (dist == 0) {
                zero_dist_pairs_ += 2;
            }
            real_max_distance_ = std::max(real_max_distance_, dist);
        }
    }

    // Diagonal
    histogram_.Record(0, tuples_.size());
    zero_dist_pairs_ += tuples_.size();
    LOG_DEBUG("Real max distance: {}, zero distance pairs: {}", real_max_distance_,
              zero_dist_pairs_);

    histogram_.Finalize();
}

std::vector<EpsilonDelta> HistogramUCCPACVerifierBase::CalculateEmpiricalProbabilities() {
    std::vector<EpsilonDelta> result;
    auto buckets = histogram_.Buckets();

    // TODO: Doesn't seem so necessary. Won't normal histogram walk cover this case?
    auto zero_dist_delta = GetDelta(zero_dist_pairs_);
    result.emplace_back(0, zero_dist_delta);

    std::vector<std::size_t> ecdf;
    std::vector<double> bucket_upper_bounds;
    ecdf.reserve(buckets.size());
    bucket_upper_bounds.reserve(buckets.size());
    std::size_t running_total = 0;
    double prev_upper_bound = 0;
    for (auto const& bucket : buckets) {
        running_total += bucket.elem_count;
        ecdf.push_back(running_total);
        bucket_upper_bounds.push_back(bucket.upper_bound);

        auto delta = GetDelta(running_total);
        if (delta >= max_delta_) {
            break;
        }
        auto epsilon = bucket.upper_bound;
        if (bucket.elem_count == 0) {
            epsilon = prev_upper_bound;
        }
        prev_upper_bound = bucket.upper_bound;
        result.emplace_back(epsilon, delta);
    }
    if (bucket_upper_bounds.empty()) {
        cached_ecdf_ = utils::Ecdf{{}, {running_total}};
    } else {
        // Make last bucket open
        bucket_upper_bounds.erase(std::prev(bucket_upper_bounds.end()));
        cached_ecdf_ = utils::Ecdf{bucket_upper_bounds, std::move(ecdf)};
    }

    // Ensure that (??, max delta) is always in empirical_probabilities
    if (max_delta_ > 1 - kDistThreshold) {
        // TODO: Seems strange
        result.emplace_back(real_max_distance_, 1);
    }
    return result;
}

// We don't have complex calculations with Greek letters now -- just explicitly count all pairs
double HistogramUCCPACVerifierBase::GetNumPairs(double delta) const {
    assert(0 <= delta && delta <= 1);
    return delta * total_pairs_;
}

double HistogramUCCPACVerifierBase::GetDelta(std::size_t num_pairs) const {
    assert(num_pairs <= total_pairs_);

    double delta = static_cast<double>(num_pairs) / total_pairs_;
    assert(delta >= 0 && delta <= 1);
    return delta;
}

EpsilonDelta HistogramUCCPACVerifierBase::GetEpsilonDeltaForEpsilon(double epsilon) const {
    assert(cached_ecdf_);

    auto [_, upper_bound, elem_count] = cached_ecdf_->Get(epsilon);
    auto delta = GetDelta(elem_count);
    if (histogram_.Get(epsilon).elem_count == 0) {
        // A little refinement: if bucket is empty, we can take arbitrary epsilon
        return {epsilon, delta};
    }
    if (!std::isfinite(upper_bound)) {
        // We shouldn't return infinity when every epsilon is finite
        return {real_max_distance_, delta};
    }
    return {upper_bound, delta};
}

EpsilonDelta HistogramUCCPACVerifierBase::FindPAC() {
    BuildHistogram();
    LOG_TRACE("Histogram: {}", histogram_.ToString());

    // CalculateEmpiricalProbabilities() must be called before GetEpsilonDeltaForEpsilon to cache
    // ECDF
    auto emp_probabilities = CalculateEmpiricalProbabilities();
    PACMan pac_man{
            min_epsilon_, max_epsilon_, 0, max_delta_, diagonal_threshold_, [this](double epsilon) {
                return GetEpsilonDeltaForEpsilon(epsilon);
            }};
    return pac_man.FindEpsilonDelta(std::move(emp_probabilities));
}

EpsilonDelta HistogramUCCPACVerifierBase::FindEpsilon() {
    std::size_t total_needed_pairs = std::ceil(GetNumPairs(delta_));
    // needed_pairs is total_needed_pairs \cap lower triangle
    // All next computations are performed only on the lower triangle
    // delta = (needed_pairs * 2 + tuples.size()) / total_pairs = total_needed_pairs / total_pairs
    std::size_t needed_pairs = std::ceil((total_needed_pairs - tuples_.size()) / 2) - 1;

    std::vector<double> distances;
    distances.reserve(tuples_.size() * (tuples_.size() - 1) / 2);
    for (std::size_t i = 0; i < tuples_.size() - 1; ++i) {
        for (std::size_t j = i + 1; j < tuples_.size(); ++j) {
            distances.push_back((*metric_)(tuples_[i], tuples_[j]));
        }
    }

    std::ranges::nth_element(distances, std::next(distances.begin(), needed_pairs));
    return {distances[needed_pairs], delta_};
}

EpsilonDelta HistogramUCCPACVerifierBase::FindDelta() {
    if (!std::isfinite(epsilon_)) {
        double max_dist = 0;
        for (std::size_t i = 0; i < tuples_.size() - 1; ++i) {
            for (std::size_t j = i + 1; j < tuples_.size(); ++j) {
                max_dist = std::max(max_dist, (*metric_)(tuples_[i], tuples_[j]));
            }
        }
        return {max_dist, 1};
    }

    std::size_t lower_count = tuples_.size();
    for (std::size_t i = 0; i < tuples_.size() - 1; ++i) {
        for (std::size_t j = i + 1; j < tuples_.size(); ++j) {
            auto dist = (*metric_)(tuples_[i], tuples_[j]);
            if (dist <= epsilon_) {
                lower_count += 2;
            }
        }
    }
    return {epsilon_, GetDelta(lower_count)};
}

HistogramUCCPACVerifierBase::HistogramUCCPACVerifierBase() {
    DESBORDANTE_OPTION_USING;

    RegisterOption(Option{&histogram_bucket_count_, kHistogramBucketCount, kDHistgoramBucketCount,
                          kDefaultHistogramBucketCount});
    MakeOptionsAvailable({kHistogramBucketCount});
}
