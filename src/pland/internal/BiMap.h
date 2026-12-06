#pragma once

#include <absl/container/flat_hash_map.h>
#include <concepts>
#include <utility>

namespace land::internal {

template <typename K, typename V>
class BiMap {
public:
    using key_type   = K;
    using value_type = V;

    using forward_map_t = absl::flat_hash_map<key_type, value_type>; // key -> value
    using reverse_map_t = absl::flat_hash_map<value_type, key_type>; // value -> key

    BiMap() = default;

    forward_map_t const& forward_map() const { return forward_map_; }
    reverse_map_t const& reverse_map() const { return reverse_map_; }

    bool contains_key(key_type const& key) const { return forward_map_.contains(key); }
    bool contains_value(value_type const& value) const { return reverse_map_.contains(value); }

    value_type const& forward_at(key_type const& key) const { return forward_map_.at(key); }
    key_type const&   reverse_at(value_type const& value) const { return reverse_map_.at(value); }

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

    template <typename KArg, typename VArg>
        requires std::constructible_from<key_type, KArg&&> && std::constructible_from<value_type, VArg&&>
    void emplace(KArg&& key, VArg&& value) {
        key_type const   k(std::forward<KArg>(key));
        value_type const v(std::forward<VArg>(value));

        erase_by_key(k);
        erase_by_value(v);

        forward_map_.emplace(k, v);
        try {
            reverse_map_.emplace(v, k);
        } catch (...) {
            forward_map_.erase(k);
            throw;
        }
    }

    void insert(key_type const& key, value_type const& value) { emplace(key, value); }

    void erase_by_key(key_type const& key) {
        if (auto it = forward_map_.find(key); it != forward_map_.end()) {
            reverse_map_.erase(it->second);
            forward_map_.erase(it);
        }
    }

    void erase_by_value(value_type const& value) {
        if (auto it = reverse_map_.find(value); it != reverse_map_.end()) {
            forward_map_.erase(it->second);
            reverse_map_.erase(it);
        }
    }

private:
    forward_map_t forward_map_;
    reverse_map_t reverse_map_;
};

} // namespace land::internal
