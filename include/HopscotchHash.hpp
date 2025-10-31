#pragma once
#include <cstdint>
#include <string>
#include <functional>
#include <bit>
#include <vector>
#include <optional>
#include <algorithm>
#include "hash.hpp"

// Hopscotch Hash Map implementation
template <class Key>
class Hopscotch : public HashMultiMap<Key>{
    public:
        // Type alias for the value stored in each bucket
        using bucket_value_type = typename HashMultiMap<Key>::bucket_value_type;

    private:

        // Neighborhood size - typically 32 
        static constexpr uint32_t NEIGHBORHOOD_SIZE = 32;
        
        // Structure for each bucket in the hash table
        struct Bucket {
            Key key{};
            std::vector<size_t> values;
            bool occupied = false;
            uint32_t hop_info = 0;  // Bitmap indicating which neighborhood slots contain items hashing to this bucket
        };
        
        // Creating the hashtable
        std::vector<Bucket> hashtable;
        size_t sz = 0;
        size_t mask = 0;
        float max_load = 0.7;
    
    private:

        // Function to round up to the nearest power of 2, for rehashing
        static size_t next_pow(size_t n){
            if(n<=1) return 2;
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
        
        // Hash function
        size_t bucket_hash_index(const Key& k) const{
            return std::hash<Key>{}(k) & mask;
        }

        // Rehashing function to the next power of two size
        void rehash_to(size_t new_cap){
            
            // new capacity of the hashtable
            new_cap = next_pow(new_cap);
            std::vector<Bucket> old = std::move(hashtable);
            // new hashtable initialization
            hashtable.assign(new_cap, Bucket{});
            mask = new_cap - 1;
            sz = 0;

            // inserts each occupied bucket's data to the new hashtable
            for(auto& bucket : old){
                if(!bucket.occupied) continue;
                
                insert_bulk(std::move(bucket.key), std::move(bucket.values));
            }
        }

        // Inserts all value-key pairs of a bucket to the new hashtable
        void insert_bulk(Key&& k, bucket_value_type&& values){
            
            // starting point in the new hashtable-home
            size_t home = bucket_hash_index(k);
            
            // Try to find free spot in neighborhood
            for (uint32_t offset = 0; offset < NEIGHBORHOOD_SIZE; ++offset) {
                size_t idx = (home + offset) & mask;
                // Move the key-values to the free spot
                f (!hashtable[idx].occupied) {
                    hashtable[idx].key = std::move(k);
                    hashtable[idx].values = std::move(values);
                    hashtable[idx].occupied = true;
                    hashtable[home].hop_info |= (1U << offset); // Update hop_info bitmap of home bucket
                    ++sz;
                    return;
                }
            }

            // If no free spot in neighborhood, displace buckets in neighborhoodthat hash elsewhere
            if (displace_items_for_home(home)) {
                insert_bulk(std::move(k), std::move(values));
            } else {
                // Couldn't displace any items to make room
                // Isn't supposed to happen in rehashing
                throw std::runtime_error("Rehash failed - this should not happen");
            }
        }

        // Displacement algorithm: slides the empty slot closer to 'home' by displacing items
        // until there is an empty slot in home's neighborhood
        bool displace_items_for_home(size_t home) {

            // Find an empty bucket after home's neighborhood (home + NEIGHBORHOOD_SIZE)
            size_t free_bucket = (home + NEIGHBORHOOD_SIZE) & mask;
            size_t max_distance = hashtable.size() / 2; // Prevent infinite loops
            
            // Linear search for next empty bucket
            for (size_t dist = 0; dist < max_distance; ++dist) {
                if (!hashtable[free_bucket].occupied) {
                    break;
                }
                free_bucket = (free_bucket + 1) & mask;
            }
            
            if (hashtable[free_bucket].occupied) {
                return false; // No free bucket found, impossible case as load factor is < 1
            }

            // Repeatedly displace items to slide free_bucket closer to home
            while (true) {

                // Calculate distance from home to free_bucket (with wraparound)
                size_t free_dist = (free_bucket >= home) ? 
                    (free_bucket - home) : (hashtable.size() - home + free_bucket);
                
                if (free_dist < NEIGHBORHOOD_SIZE) {
                    return true; // free_bucket is now within home's neighborhood
                }

                // Search backwards from free_bucket for an item to displace
                // Look for a bucket (move_home) whose item can move to free_bucket
                bool found = false;
                for (uint32_t move_dist = NEIGHBORHOOD_SIZE - 1; move_dist > 0; --move_dist) {
                    
                    // move_home = free_bucket - move_dist (with wraparound)
                    size_t move_home = (free_bucket + hashtable.size() - move_dist) & mask;

                    // Check hop_info bitmap to see if move_home has any items
                    uint32_t hop_info = hashtable[move_home].hop_info;
                    if (hop_info == 0) continue; // No items in this neighborhood, skip

                    // Search move_home's neighborhood for an item that can move to free_bucket
                    for (uint32_t offset = 0; offset < NEIGHBORHOOD_SIZE; ++offset) {
                        
                        if (!(hop_info & (1U << offset))) continue; // Bit not set, no item here
                        
                        // Found an item at position: move_home + offset that can be moved
                        size_t move_from = (move_home + offset) & mask;
                        
                        // Check if item is between move_home and free_bucket
                        size_t dist_to_free = (free_bucket >= move_from) ?
                            (free_bucket - move_from) : (hashtable.size() - move_from + free_bucket);
                        
                        // Can only displace if item is before free_bucket and stays in range
                        if (dist_to_free > 0 && dist_to_free < NEIGHBORHOOD_SIZE) {
                            
                            // Calculate new distance from move_home to free_bucket with wraparound
                            size_t new_dist = (free_bucket >= move_home) ?
                                (free_bucket - move_home) : (hashtable.size() - move_home + free_bucket);
                            
                            // Ensure item stays within move_home's neighborhood after displacement
                            if (new_dist < NEIGHBORHOOD_SIZE) {
                                
                                // move item from move_from to free_bucket
                                hashtable[free_bucket] = std::move(hashtable[move_from]);
                                hashtable[move_from].occupied = false;
                                
                                // Update hop_info bitmap for move_home
                                hashtable[move_home].hop_info &= ~(1U << offset);  // Clear old position bit
                                hashtable[move_home].hop_info |= (1U << new_dist); // Set new position bit
                                
                                // The vacated position (move_from) is now our new empty slot
                                free_bucket = move_from;
                                found = true;
                                break;
                            }
                        }
                    }
                    if (found) break;
                }

                // If no movable item found, table is too full
                if (!found) {
                    return false; // Cannot displace any items - need rehash
                }
            }
        }

    public:
        // Constructor 
        explicit Hopscotch(size_t size = 1024, float max_ld = 0.7f) : max_load(max_ld) {
            size = std::max<size_t>(2, size);
            size_t cap = next_pow(size);
            hashtable.assign(cap, Bucket{});
            mask = cap - 1;
        }

        // Find function - check only the neighborhood using hop_info bitmap
        const bucket_value_type* find(const Key& k) const override{
            if(hashtable.empty()) return nullptr;
            
            size_t home = bucket_hash_index(k);
            uint32_t hop_info = hashtable[home].hop_info;

            // Check each bit in hop_info
            for (uint32_t offset = 0; offset < NEIGHBORHOOD_SIZE; ++offset) {
                if (hop_info & (1U << offset)) {
                    size_t idx = (home + offset) & mask;
                    if (hashtable[idx].occupied && hashtable[idx].key == k) {
                        return &hashtable[idx].values;
                    }
                }
            }

            return nullptr;
        }

        // Insert function - Hopscotch hashing logic 
        void insert(const Key &k, size_t row) override{
            
            // If adding this key triggers rehash, do it 
            if((sz + 1) > static_cast<size_t>(hashtable.size() * max_load)){
                rehash_to(hashtable.size() * 2);
            }

            size_t home = bucket_hash_index(k);

            // Check if key already exists in neighborhood
            uint32_t hop_info = hashtable[home].hop_info;
            for (uint32_t offset = 0; offset < NEIGHBORHOOD_SIZE; ++offset) {
                if (hop_info & (1U << offset)) {
                    size_t idx = (home + offset) & mask;
                    // add key-value to the bucket's values vector
                    if (hashtable[idx].occupied && hashtable[idx].key == k) {
                        hashtable[idx].values.push_back(row);
                        return;
                    }
                }
            }

            // Try to find free spot in neighborhood
            for (uint32_t offset = 0; offset < NEIGHBORHOOD_SIZE; ++offset) {
                size_t idx = (home + offset) & mask;
                // add key-value to the free spot and update home's hop_info bitmap
                if (!hashtable[idx].occupied) {
                    hashtable[idx].key = k;
                    hashtable[idx].values.clear();
                    hashtable[idx].values.push_back(row);
                    hashtable[idx].occupied = true;
                    hashtable[home].hop_info |= (1U << offset);
                    ++sz;
                    return;
                }
            }

            // No free spot in neighborhood - displace other items to make room
            if (displace_items_for_home(home)) {
                // Try inserting again after displacement
                insert(k, row);
            } else {
                // Displacement failed - need to rehash
                rehash_to(hashtable.size() * 2);
                insert(k, row);
            }
        }

        size_t size() const{
            return sz;
        }

};