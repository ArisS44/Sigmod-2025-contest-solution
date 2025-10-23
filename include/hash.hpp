#pragma once
#include <cstdint>
#include <string>
#include <functional>
#include <bit>
#include <vector>
#include <optional>
#include <algorithm>
#include <cstddef>

template <class Key>
class HashMultiMap {
public:
    using bucket_value_type = std::vector<size_t>;

    virtual ~HashMultiMap() = default;

    virtual void insert(const Key& k, size_t row_idx) =0;

    virtual const bucket_value_type* find(const Key& k) const =0;
};


