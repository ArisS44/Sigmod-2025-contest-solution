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

        // Main table with buckets
        std::vector<Bucket> table;

        size_t sz = 0;  // Number of unique keys saved
        size_t mask = 0; // Mask for quick modulo (table size-1), works for power of two sizes
        float max_load = 0.6; // max load factor before rehash
        
        // Max number of kicks to avoid infinite loops
        // If we kickout more than sz, we surely have a cycle
        static constexpr size_t MAX_KICKS = 512; 
    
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
            if (table[idx1].occupied && table[idx1].key == k) {
                table[idx1].values.insert(table[idx1].values.end(), vals.begin(), vals.end());
                return;
            }
            if (table[idx2].occupied && table[idx2].key == k) {
                table[idx2].values.insert(table[idx2].values.end(), vals.begin(), vals.end());
                return;
            }

            // Try to insert in either position if empty
            if (!table[idx1].occupied) {
                table[idx1].key = std::move(k);
                table[idx1].values = std::move(vals);
                table[idx1].occupied = true;
                ++sz;
                return;
            }
            if (!table[idx2].occupied) {
                table[idx2].key = std::move(k);
                table[idx2].values = std::move(vals);
                table[idx2].occupied = true;
                ++sz;
                return;
            }

            // If both positions occupied, kicking out process starts
            // Create a temp bucket for the new key
            Bucket curr;
            curr.key = std::move(k);
            curr.values = std::move(vals);
            curr.occupied = true;

            size_t pos = idx1; // Start with first hash position
            size_t kicks = 0; // Kick counter
            
            while (kicks < MAX_KICKS) {
                // Swap current bucket with the old one at pos
                std::swap(table[pos], curr);
                
                // If the kicked out bucket is empty now, we are done
                if (!curr.occupied) {++sz; return;}
                
                // Compute new position for the kicked out bucket
                size_t alt_pos;
                size_t h1_pos = h1(curr.key);
                size_t h2_pos = h2(curr.key);

                // if current position is h1, move to h2, else to h1
                if (pos == h1_pos) {
                    alt_pos = h2_pos;
                } 
                else {
                    alt_pos = h1_pos;
                }

                pos = alt_pos; // Update position for next iteration
                ++kicks; // Update kick counter
            }

            // If we reach here, MAX_KICKS exceeded, need to rehash
            rehash_to(table.size() * 2);

            // After rehash, insert the kicked out bucket
            insert_bulk(std::move(curr.key), std::move(curr.values));

        }

        // Rehash function, doubles table size and reinserts
        void rehash_to(size_t new_cap) {
            new_cap = next_pow(new_cap);

            // Keep old table
            std::vector<Bucket> old_table = std::move(table);
            
            // Create new table with new capacity
            table.assign(new_cap, Bucket{});
            mask = new_cap - 1;
            sz = 0;

            // Reinsert all occupied buckets from old table
            for (auto& bucket : old_table) {
                if (!bucket.occupied) continue;

                // Using insert_bulk to insert bucket (insert_bulk can trigger rehash again if cycles)
                insert_bulk(std::move(bucket.key), std::move(bucket.values));
            }
        }

    public:
        // Constructor (creates table with initial size)
        explicit CuckooHash(size_t size = 1024, float max_ld = 0.6f) : max_load(max_ld) {
            size = std::max<size_t>(2, size);
            size_t cap = next_pow(size);
            table.assign(cap, Bucket{});
            mask = cap - 1;
        }

        // Find function (check both hash positions)
        const bucket_value_type* find(const Key& k) const override {
            if (table.empty()) return nullptr;

            // Check first hash position
            size_t idx1 = h1(k);
            if (table[idx1].occupied && table[idx1].key == k) {
                return &table[idx1].values;
            }

            // Check second hash position
            size_t idx2 = h2(k);
            if (table[idx2].occupied && table[idx2].key == k) {
                return &table[idx2].values;
            }

            return nullptr; // Not found
        }

        // Insert function (adds row index to key)
        void insert(const Key& k, size_t row_idx) override {
            // Check load factor and rehash if necessary
            if ((sz + 1) > static_cast<size_t>(table.size() * max_load)) {
                rehash_to(table.size() * 2);
            }

            // Find the two possible positions
            size_t idx1 = h1(k);
            size_t idx2 = h2(k);

            // Check if key already exists in either position
            if (table[idx1].occupied && table[idx1].key == k) {
                table[idx1].values.push_back(row_idx);
                return;
            }
            if (table[idx2].occupied && table[idx2].key == k) {
                table[idx2].values.push_back(row_idx);
                return;
            }

            // Try to insert in either position if empty
            if (!table[idx1].occupied) {
                table[idx1].key = k;
                table[idx1].values.clear();
                table[idx1].values.push_back(row_idx);
                table[idx1].occupied = true;
                ++sz;
                return;
            }
            if (!table[idx2].occupied) {
                table[idx2].key = k;
                table[idx2].values.clear();
                table[idx2].values.push_back(row_idx);
                table[idx2].occupied = true;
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

            size_t pos = idx1; // Start with first hash position
            size_t kicks = 0; // Kick counter

            while (kicks < MAX_KICKS) {
                // Swap current bucket with the old one at pos
                std::swap(table[pos], curr);
                
                // If the kicked out bucket is empty now, we are done
                if (!curr.occupied) {++sz; return;}
                
                // Compute new position for the kicked out bucket
                size_t alt_pos;
                size_t h1_pos = h1(curr.key);
                size_t h2_pos = h2(curr.key);

                // if current position is h1, move to h2, else to h1
                if (pos == h1_pos) {
                    alt_pos = h2_pos;
                } 
                else {
                    alt_pos = h1_pos;
                }

                pos = alt_pos; // Update position for next iteration
                ++kicks; // Update kick counter
            }

            // If we reach here, MAX_KICKS exceeded, need to rehash
            rehash_to(table.size() * 2);

            // After rehash, insert the kicked out bucket
            insert_bulk(std::move(curr.key), std::move(curr.values));
        }

        // Size function to get number of unique keys (for testing/debugging)
        size_t size() const {
            return sz;
        }

};