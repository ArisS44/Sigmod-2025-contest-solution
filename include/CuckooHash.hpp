// CuckooHash.hpp

#pragma once
#include "hash.hpp"
#include <cstdint>
#include <string>
#include <functional>
#include <bit>
#include <vector>
#include <optional>


template <class Key> 

class CuckooHash : public HashMultiMap<Key> {

    public:
        // Bucket value type from base class
        using bucket_value_type = typename HashMultiMap<Key>::bucket_value_type;

    private: 
        // Structures and members for Cuckoo Hashing
        struct Bucket {
            Key key{};
            bucket_value_type values; // Vector of size_t
            bool occupied = false;
        };

        // Two seperate tables t1 and t2
        std::vector<Bucket> table1;
        std::vector<Bucket> table2;

        size_t sz = 0;  // Number of unique keys saved
        size_t mask = 0; // Mask for quick modulo (table size-1), works for power of two sizes
        float max_load = 0.6f; // max load factor before rehash
        
        // Max number of kicks to avoid infinite loops
        // If we kickout more than sz, we surely have a cycle
        size_t max_kicks = 512; 
    
    private:
        // Function to compute next power of two
        static size_t next_pow(size_t n) {
            if (n <= 1) return 2;
            --n;
            n |= n >> 1;
            n |= n >> 2;
            n |= n >> 4;
            n |= n >> 8;
            n |= n >> 16;

            #if SIZE_MAX > UINT32_MAX
                n |= n >> 32;
            #endif

            return ++n;
        }

        // First hash function h1
        size_t h1(const Key& k) const {
            return std::hash<Key>{}(k) & mask;
        }

        // Second hash function h2 (using known splitmix64 mixing)
        size_t h2(const Key& k) const {
            // Basic hash value (64-bit)
            uint64_t x = static_cast<uint64_t>(std::hash<Key>{}(k));
            // splitmix64 mixing (ULL for unsigned long long)
            x += 0x9e3779b97f4a7c15ULL;
            x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
            x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
            x = x ^ (x >> 31);

            return static_cast<size_t>(x & mask); // Return size_t within table size
        }

        // Function to insert multiple values together (used during rehash)
        // using move semantics for efficiency
        void insert_bulk(Key&& k, bucket_value_type&& vals) {

            // Find the two possible positions
            size_t idx1 = h1(k);
            size_t idx2 = h2(k);

            // Check if key already exists in either position
            if (table1[idx1].occupied && table1[idx1].key == k) {
                table1[idx1].values.insert(table1[idx1].values.end(), vals.begin(), vals.end());
                return;
            }
            if (table2[idx2].occupied && table2[idx2].key == k) {
                table2[idx2].values.insert(table2[idx2].values.end(), vals.begin(), vals.end());
                return;
            }

            // Try to insert in either position if empty
            if (!table1[idx1].occupied) {
                table1[idx1].key = std::move(k);
                table1[idx1].values = std::move(vals);
                table1[idx1].occupied = true;
                ++sz;
                return;
            }
            if (!table2[idx2].occupied) {
                table2[idx2].key = std::move(k);
                table2[idx2].values = std::move(vals);
                table2[idx2].occupied = true;
                ++sz;
                return;
            }

            // Both positions occupied - start kick-out process
            // We'll start by placing in table1 and kicking out the old element
            Bucket curr;
            curr.key = std::move(k);
            curr.values = std::move(vals);
            curr.occupied = true;

            // Track which table we're currently working with
            // true = table1, false = table2
            bool in_table1 = true;
            size_t pos = idx1;
            size_t kicks = 0;
            
            while (kicks < max_kicks) {
                // Swap with the appropriate table
                if (in_table1) {
                    std::swap(table1[pos], curr);
                } else {
                    std::swap(table2[pos], curr);
                }
                
                // If curr became empty, we successfully placed everything
                if (!curr.occupied) {
                    ++sz;
                    return;
                }
                
                // Find alternative position for kicked-out element
                // If it was in table1 (h1), move to table2 (h2) and vice versa
                if (in_table1) {
                    // Was in table1, now goes to table2
                    pos = h2(curr.key);
                    in_table1 = false;
                } else {
                    // Was in table2, now goes to table1
                    pos = h1(curr.key);
                    in_table1 = true;
                }

                ++kicks;
            }

            // max_kicks exceeded - need to rehash
            rehash_to(table1.size() * 2);

            // After rehash, insert the remaining kicked-out element
            insert_bulk(std::move(curr.key), std::move(curr.values));
        }

        // Rehash function, doubles both tables and reinserts
        void rehash_to(size_t new_cap) {
            new_cap = next_pow(new_cap);

            // Keep old tables
            std::vector<Bucket> old_table1 = std::move(table1);
            std::vector<Bucket> old_table2 = std::move(table2);
            
            // Create new tables with new capacity
            table1.assign(new_cap, Bucket{});
            table2.assign(new_cap, Bucket{});
            mask = new_cap - 1;
            sz = 0;

            // Reinsert all occupied buckets from old tables
            for (auto& bucket : old_table1) {
                if (!bucket.occupied) continue;

                // Using insert_bulk to insert bucket (insert_bulk can trigger rehash again if cycles)
                insert_bulk(std::move(bucket.key), std::move(bucket.values));
            }
            for (auto& bucket : old_table2) {
                if (!bucket.occupied) continue;

                // Using insert_bulk to insert bucket (insert_bulk can trigger rehash again if cycles)
                insert_bulk(std::move(bucket.key), std::move(bucket.values));
            }
        }

    public:
        // Constructor (creates two tables with the next power of two of given size for each)
        explicit CuckooHash(size_t initial_size = 1024, float max_ld = 0.6f, size_t max_k = 512) : max_load(max_ld), max_kicks(max_k) {
            size_t s = std::max<size_t>(2, initial_size);
            size_t cap = next_pow(s);
            table1.assign(cap, Bucket{});
            table2.assign(cap, Bucket{});
            mask = cap - 1;
        }

        // Find function (check both hash positions)
        const bucket_value_type* find(const Key& k) const override {
            if (table1.empty()) return nullptr;

            // Check first hash position
            size_t idx1 = h1(k);
            if (table1[idx1].occupied && table1[idx1].key == k) {
                return &table1[idx1].values;
            }

            // Check second hash position
            size_t idx2 = h2(k);
            if (table2[idx2].occupied && table2[idx2].key == k) {
                return &table2[idx2].values;
            }

            return nullptr; // Not found
        }

        // Insert function (adds row index to key)
        void insert(const Key& k, size_t row_idx) override {
            // Check load factor and rehash if necessary
            if ((sz + 1) > static_cast<size_t>((table1.size() + table2.size()) * max_load)) {
                rehash_to(table1.size() * 2);
            }

            // Find the two possible positions
            size_t idx1 = h1(k);
            size_t idx2 = h2(k);

            // Check if key already exists in either position
            if (table1[idx1].occupied && table1[idx1].key == k) {
                table1[idx1].values.push_back(row_idx);
                return;
            }
            if (table2[idx2].occupied && table2[idx2].key == k) {
                table2[idx2].values.push_back(row_idx);
                return;
            }

            // Try to insert in either position if empty
            if (!table1[idx1].occupied) {
                table1[idx1].key = k;
                table1[idx1].values.clear();
                table1[idx1].values.push_back(row_idx);
                table1[idx1].occupied = true;
                ++sz;
                return;
            }
            if (!table2[idx2].occupied) {
                table2[idx2].key = k;
                table2[idx2].values.clear();
                table2[idx2].values.push_back(row_idx);
                table2[idx2].occupied = true;
                ++sz;
                return;
            }

            // If both positions occupied, kicking out process starts
            // (like in insert_bulk but for only one value)
            Bucket curr;
            curr.key = k;
            curr.values.clear();
            curr.values.push_back(row_idx);
            curr.occupied = true;

            bool in_table1 = true;  // Start with table1
            size_t pos = idx1;
            size_t kicks = 0;

            while (kicks < max_kicks) {
                // Swap with appropriate table
                if (in_table1) {
                    std::swap(table1[pos], curr);
                } else {
                    std::swap(table2[pos], curr);
                }
                
                // If curr became empty, insertion successful
                if (!curr.occupied) {
                    ++sz;
                    return;
                }
                
                // Move kicked element to its alternative table
                if (in_table1) {
                    pos = h2(curr.key);
                    in_table1 = false;
                } else {
                    pos = h1(curr.key);
                    in_table1 = true;
                }

                ++kicks;
            }

            // max_kicks exceeded - rehash needed
            rehash_to(table1.size() * 2);

            // Insert remaining element after rehash
            insert_bulk(std::move(curr.key), std::move(curr.values));
        }

        // Get total capacity (both tables combined)
        size_t total_capacity() const {
            return table1.size() + table2.size();
        }

        // Get number of unique keys
        size_t unique_size() const {
            return sz;
        }

        // Get number of max kicks for unit tests
        size_t get_max_kicks() const {
            return max_kicks;
        }
};