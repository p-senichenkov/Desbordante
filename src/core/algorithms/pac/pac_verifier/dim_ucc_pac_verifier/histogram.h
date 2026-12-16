#pragma once

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <format>
#include <iterator>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace algos::pac_verifier::utils {
namespace detail {
struct Bucket {
    double upper_bound;
    std::size_t elem_count;
};

struct DetailedBucket {
    double lower_bound;
    double upper_bound;
    std::size_t elem_count;
};

class BucketStorage {
private:
    constexpr static auto kInfinity = std::numeric_limits<double>::infinity();

    // Upper bounds of buckets. N - 1 elements (first and last ones are infinite)
    // Bucket is (,]
    std::vector<double> bucket_bounds_;
    // N buckets
    std::vector<std::size_t> buckets_;

    static std::vector<DetailedBucket> Strip(std::vector<DetailedBucket> const& orig_buckets) {
        std::vector<DetailedBucket> new_buckets;
        for (auto const& bucket : orig_buckets) {
            if (bucket.elem_count > 0) {
                new_buckets.push_back(bucket);
            } else {
                if (new_buckets.empty() || new_buckets.back().elem_count > 0) {
                    new_buckets.push_back(bucket);
                } else {
                    new_buckets.back().upper_bound = bucket.upper_bound;
                }
            }
        }
        return new_buckets;
    }

public:
    BucketStorage() : bucket_bounds_(), buckets_{0} {}

    explicit BucketStorage(std::vector<double>&& bucket_bounds)
        : bucket_bounds_(std::move(bucket_bounds)),
          buckets_(std::vector<std::size_t>(bucket_bounds_.size() + 1, 0)) {}

    BucketStorage(std::vector<double>&& bucket_bounds, std::vector<std::size_t>&& buckets)
        : bucket_bounds_(std::move(bucket_bounds)), buckets_(std::move(buckets)) {
        assert(bucket_bounds_.size() + 1 == buckets_.size());
        assert(std::ranges::is_sorted(bucket_bounds_));
    }

    BucketStorage(std::vector<DetailedBucket> detailed_buckets) {
        assert(!detailed_buckets.empty());

        buckets_.reserve(detailed_buckets.size());
        bucket_bounds_.reserve(detailed_buckets.size() - 1);
        std::ranges::transform(detailed_buckets, std::back_inserter(buckets_),
                               &DetailedBucket::elem_count);
        std::ranges::transform(detailed_buckets.begin(), std::prev(detailed_buckets.end()),
                               std::back_inserter(bucket_bounds_), &DetailedBucket::upper_bound);
    }

    std::vector<std::size_t>& ElemCounts() {
        return buckets_;
    }

    std::size_t FindBucket(double val) const {
        auto next_bound = std::ranges::upper_bound(bucket_bounds_, val);
        std::size_t bucket_idx;
        // Buckets are "left-aligned", i. e. bucket_bounds_[0] is upper bound for buckets_[0]
        if (next_bound == bucket_bounds_.begin()) {
            bucket_idx = 0;
        } else if (next_bound == bucket_bounds_.end()) {
            // Last bucket is open
            bucket_idx = buckets_.size() - 1;
        } else {
            assert(std::distance(bucket_bounds_.begin(), next_bound) > 0);
            bucket_idx = std::distance(bucket_bounds_.begin(), next_bound) - 1;
        }
        assert(bucket_idx < buckets_.size());
        return bucket_idx;
    }

    DetailedBucket Get(double val) const {
        auto const bucket_idx = FindBucket(val);
        double upper_bound =
                bucket_idx < bucket_bounds_.size() ? bucket_bounds_[bucket_idx] : kInfinity;
        double lower_bound = bucket_idx > 0 ? bucket_bounds_[bucket_idx - 1] : -kInfinity;
        return DetailedBucket{lower_bound, upper_bound, buckets_[bucket_idx]};
    }

    void Add(double val, std::size_t elem_count) {
        buckets_[FindBucket(val)] += elem_count;
    }

#if 0
    BucketStorage StripZeros() const {
        assert(!buckets_.empty());

        std::vector<double> new_bucket_bounds;
        std::vector<std::size_t> new_buckets;

        for (std::size_t i = 0; i < buckets_.size(); ++i) {
            bool is_last_bucket = i == buckets_.size() - 1;
            if (buckets_[i] > 0) {
                new_buckets.push_back(buckets_[i]);
                if (!is_last_bucket) {
                    new_bucket_bounds.push_back(bucket_bounds_[i]);
                }
            } else {
                if (!new_buckets.empty() && new_buckets.back() == 0) {
                    if (!is_last_bucket) {
                        new_bucket_bounds.back() = new_bucket_bounds[i];
                    }
                } else {
                    new_buckets.push_back(buckets_[i]);
                    if (!is_last_bucket) {
                        new_bucket_bounds.push_back(bucket_bounds_[i]);
                    }
                }
            }
        }
        if (new_buckets == std::vector<std::size_t>{0}) {
            // Multiple zero buckets may give extra zero in bucket_boudns
            // TODO: Looks fragile
            return BucketStorage{{}, {0}};
        }
        if (new_buckets.empty()) {
            return BucketStorage{{}, {0}};
        }
        return BucketStorage{std::move(new_bucket_bounds), std::move(new_buckets)};
    }
#endif

    BucketStorage StripZeros() const {
        // I can't get direct version working, so I'll make a temporary crutch just to check
        // accuracy
        // TODO: Fix direct version
        return BucketStorage{StrippedBuckets()};
    }

    std::vector<Bucket> GetBuckets() const {
        std::vector<detail::Bucket> result;
        result.reserve(buckets_.size());
        for (std::size_t i = 0; i < bucket_bounds_.size(); ++i) {
            result.push_back(Bucket{bucket_bounds_[i], buckets_[i]});
        }
        result.push_back(Bucket{kInfinity, buckets_.back()});
        return result;
    }

    std::vector<DetailedBucket> DetailedBuckets() const {
        std::vector<DetailedBucket> result;
        result.reserve(buckets_.size());
        double prev_bound = -kInfinity;
        for (std::size_t i = 0; i < bucket_bounds_.size(); ++i) {
            result.emplace_back(prev_bound, bucket_bounds_[i], buckets_[i]);
            prev_bound = bucket_bounds_[i];
        }
        result.emplace_back(prev_bound, kInfinity, buckets_.back());
        return result;
    }

    std::vector<DetailedBucket> StrippedBuckets() const {
        return Strip(DetailedBuckets());
    }
};
}  // namespace detail

class Histogram {
private:
    detail::BucketStorage storage_;

    bool strip_zeros_;

public:
    Histogram() = default;

    Histogram(std::size_t bucket_count, double min, double max, bool strip_zeros = false)
        : strip_zeros_(strip_zeros) {
        // Lower and upper bounds are explicit (i. e. N = bucket_count + 2)
        assert(bucket_count >= 1);
        std::vector<double> bucket_bounds(bucket_count);
        double step = (max - min) / bucket_count;
        for (std::size_t i = 0; i <= bucket_count; ++i) {
            bucket_bounds.push_back(min + step * i);
        }

        storage_ = detail::BucketStorage{std::move(bucket_bounds)};
    }

    void Record(double val, std::size_t count = 1) {
        storage_.Add(val, count);
    }

    void Finalize() {
        if (strip_zeros_) {
            storage_ = storage_.StripZeros();
        }
    }

    detail::DetailedBucket Get(double val) const {
        return storage_.Get(val);
    }

    std::string ToString() const {
        std::ostringstream out;
        for (auto const& bucket : storage_.StrippedBuckets()) {
            out << std::format("({} {} {}]  ", bucket.lower_bound, bucket.elem_count,
                               bucket.upper_bound);
        }
        return out.str();
    }

    std::vector<detail::Bucket> Buckets() const {
        return storage_.GetBuckets();
    }
};

// ECDF is basically the same thing as histogram, but meaning is different
class Ecdf {
private:
    detail::BucketStorage storage_;

public:
    Ecdf(std::vector<double> bucket_bounds, std::vector<std::size_t>&& elem_counts)
        : storage_(std::move(bucket_bounds), std::move(elem_counts)) {}

    detail::DetailedBucket Get(double val) const {
        return storage_.Get(val);
    }
};
}  // namespace algos::pac_verifier::utils
