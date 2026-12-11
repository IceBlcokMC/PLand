#pragma once

#include <absl/container/flat_hash_map.h>
#include <absl/container/flat_hash_set.h>

namespace land::internal {

template <typename K, typename V>
class BiMultimap {
public:
    using key_type   = K;
    using value_type = V;

    using key_set_t   = absl::flat_hash_set<key_type>;
    using value_set_t = absl::flat_hash_set<value_type>;

    using forward_map_t = absl::flat_hash_map<key_type, value_set_t>; // key -> values
    using reverse_map_t = absl::flat_hash_map<value_type, key_set_t>; // value -> keys

    BiMultimap() = default;

    forward_map_t const& forward_map() const { return forward_map_; }
    reverse_map_t const& reverse_map() const { return reverse_map_; }

    bool contains_key(key_type const& key) const { return forward_map_.contains(key); }
    bool contains_value(value_type const& value) const { return reverse_map_.contains(value); }

    value_set_t const& forward_at(key_type const& key) const { return forward_map_.at(key); }
    key_set_t const&   reverse_at(value_type const& value) const { return reverse_map_.at(value); }

    template <typename F>
    void forward_get(key_type const& key, F&& f) const {
        if (auto it = forward_map_.find(key); it != forward_map_.end()) {
            f(it->second);
        }
    }

    template <typename F>
    void reverse_get(value_type const& value, F&& f) const {
        if (auto it = reverse_map_.find(value); it != reverse_map_.end()) {
            f(it->second);
        }
    }

    bool insert(key_type const& key, value_type const& value) { return emplace(key, value); }

    // 重复关联返回 false，不修改容器。
    bool emplace(key_type const& key, value_type const& value) {
        if (auto it = forward_map_.find(key); it != forward_map_.end() && it->second.contains(value)) {
            return false;
        }

        auto [fit, key_created] = forward_map_.try_emplace(key);
        bool value_added        = false;

        try {
            value_added = fit->second.insert(value).second;
            if (!value_added) {
                if (key_created) {
                    forward_map_.erase(fit);
                }
                return false;
            }

            auto [rit, value_created] = reverse_map_.try_emplace(value);
            try {
                if (!rit->second.insert(key).second) {
                    // 正常仅可能由并发修改或原有数据损坏导致。
                    if (value_created) {
                        reverse_map_.erase(rit);
                    }

                    fit->second.erase(value);
                    if (key_created) {
                        forward_map_.erase(fit);
                    }
                    return false;
                }
            } catch (...) {
                if (value_created) {
                    reverse_map_.erase(rit);
                }
                throw;
            }

            return true;
        } catch (...) {
            // 回滚正向表，避免插入失败后留下数据或空 set。
            if (value_added) {
                fit->second.erase(value);
            }
            if (key_created) {
                forward_map_.erase(fit);
            }
            throw;
        }
    }

    // 删除 key 及其所有关联，返回删除的关联数。
    std::size_t erase_by_key(key_type const& key) {
        auto fit = forward_map_.find(key);
        if (fit == forward_map_.end()) {
            return 0;
        }

        std::size_t const removed = fit->second.size();
        for (auto const& value : fit->second) {
            auto rit = reverse_map_.find(value);
            rit->second.erase(key);
            if (rit->second.empty()) {
                reverse_map_.erase(rit);
            }
        }

        forward_map_.erase(fit);
        return removed;
    }

    // 删除 value 及其所有关联，返回删除的关联数。
    std::size_t erase_by_value(value_type const& value) {
        auto rit = reverse_map_.find(value);
        if (rit == reverse_map_.end()) {
            return 0;
        }

        std::size_t const removed = rit->second.size();
        for (auto const& key : rit->second) {
            auto fit = forward_map_.find(key);
            fit->second.erase(value);
            if (fit->second.empty()) {
                forward_map_.erase(fit);
            }
        }

        reverse_map_.erase(rit);
        return removed;
    }

    bool erase(key_type const& key, value_type const& value) {
        auto fit = forward_map_.find(key);
        if (fit == forward_map_.end() || !fit->second.contains(value)) {
            return false;
        }

        auto rit = reverse_map_.find(value);
        rit->second.erase(key);
        if (rit->second.empty()) {
            reverse_map_.erase(rit);
        }

        fit->second.erase(value);
        if (fit->second.empty()) {
            forward_map_.erase(fit);
        }

        return true;
    }


private:
    forward_map_t forward_map_;
    reverse_map_t reverse_map_;
};

} // namespace land::internal