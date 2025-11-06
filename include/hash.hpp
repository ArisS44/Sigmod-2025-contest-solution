#pragma once
#include <cstdint>
#include <string>
#include <functional>
#include <bit>
#include <vector>
#include <optional>
#include <algorithm>
#include <cstddef>


// Abstract base class for Hash Multi-Map implementations
template <class Key>
class HashMultiMap {
public:

    // type alias for the value stored in each bucket
    // since this we store indices, we have vectors of size_t
    using bucket_value_type = std::vector<size_t>;

    // virtual destructor
    virtual ~HashMultiMap() = default;

    // insert a key value pair into the hash map
    // values will be row indices and keys will be attributes of the tables
    virtual void insert(const Key& k, size_t row_idx) =0;

    // find all row indices associated with a key
    virtual const bucket_value_type* find(const Key& k) const =0;
};


