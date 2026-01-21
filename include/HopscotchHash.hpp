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
        
        // Structure for each bucket in the hash table
        struct Bucket {
            Key key{};
            std::vector<size_t> values;
            bool occupied = false;
            uint64_t hop_info = 0;  // Bitmap indicating which neighborhood slots contain items hashing to this bucket
        };
        
        // Creating the hashtable
        std::vector<Bucket> hashtable;
        size_t tsize = 0;
        size_t capacity = 0;  // Current capacity of the table
        size_t mask = 0;
        float max_load = 0.4;
        uint32_t H = 32;  // Neighborhood size
        bool rehashing = false;  // Flag to prevent recursive rehashing
    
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
            capacity = new_cap;
            mask = new_cap - 1;
            tsize = 0;

            // Set rehashing flag to prevent recursive rehashing
            rehashing = true;

            // inserts each occupied bucket's data to the new hashtable
            for(auto& bucket : old){
                
                if(!bucket.occupied) continue;
                
                // Insert all values for this key
                for(size_t row : bucket.values) {
                    insert(bucket.key, row);
                }
            }

            // Clear rehashing flag
            rehashing = false;
        }

        // Helper function: insert key-value into a free spot and update hop_info bitmap
        // Called only when we know idx is free (not for duplicate keys)
        void insert_at_free_spot(size_t home, size_t idx, const Key& k, size_t row) {
            hashtable[idx].key = k;
            hashtable[idx].values.clear();
            hashtable[idx].values.push_back(row);
            hashtable[idx].occupied = true;
            
            // Calculate offset from home to idx and set the bit in hop_info
            uint32_t offset = (idx >= home) ? (idx - home) : (hashtable.size() - home + idx);
            hashtable[home].hop_info |= (1ULL << offset);
            ++tsize; //update size
        }

        // Displacement algorithm: slides the empty slot closer to 'home' by displacing items
        // until there is an empty slot in home's neighborhood [home, home + H)]
        // Returns the offset of the free spot in home's neighborhood, or nullopt if failed
        std::optional<uint32_t> displace_items_for_home(size_t home) {
        
            // find first free bucket after home's neighborhood
            size_t free_bucket = (home + H) & mask;
            for (size_t dist = 0; dist < hashtable.size(); ++dist) {
                if (!hashtable[free_bucket].occupied) {
                    break;
                }
                free_bucket = (free_bucket + 1) & mask;
            }

            if (hashtable[free_bucket].occupied) { // No free bucket found
                return std::nullopt; 
            }

            // while free_bucket is not in home's neighborhood
            // we displace items to bring it closer
            // Add a maximum iteration limit to prevent infinite loops
            size_t max_displacement_hops = hashtable.size();
            for (size_t hop_count = 0; hop_count < max_displacement_hops; ++hop_count) {

                // Calculate distance from home to free_bucket (with wraparound)
                size_t free_dist = (free_bucket >= home) ? 
                    (free_bucket - home) : (hashtable.size() - home + free_bucket);
                
                if (free_dist < H) { // free_bucket is now in home's neighborhood, return its offset
                    return static_cast<uint32_t>(free_dist);
                }

                // Search backwards from free_bucket for an item to displace
                // Look for a bucket (candidate) whose neighborhood contains free_bucket
                // and that has an item we can move forward into free_bucket
                bool found = false;
                for (uint32_t dist_to_free = H - 1; dist_to_free > 0; --dist_to_free) {
                    
                    // candidate is a bucket where free_bucket is within its neighborhood
                    // candidate + dist_to_free = free_bucket, so candidate = free_bucket - dist_to_free
                    size_t candidate = (free_bucket + hashtable.size() - dist_to_free) & mask;
                    
                    uint64_t hop_info = hashtable[candidate].hop_info;
                    
                    // Skip if candidate has no items in its neighborhood
                    if (hop_info == 0) continue;
                    
                    // Look for ANY item in candidate's neighborhood that is BEFORE free_bucket
                    // Such an item can be moved forward into free_bucket
                    while (hop_info != 0) {
                        uint32_t item_offset = __builtin_ctzll(hop_info);  // Position of item relative to candidate
                        
                        // item_offset < dist_to_free means the item is BEFORE free_bucket
                        // (because free_bucket is at offset dist_to_free from candidate)
                        if (item_offset < dist_to_free) {
                            size_t move_from = (candidate + item_offset) & mask;
                            
                            // Move item from move_from to free_bucket
                            hashtable[free_bucket] = std::move(hashtable[move_from]);
                            hashtable[move_from].occupied = false;
                            
                            // Update hop_info bitmap for candidate
                            hashtable[candidate].hop_info &= ~(1ULL << item_offset);  // Clear old position bit
                            hashtable[candidate].hop_info |= (1ULL << dist_to_free);  // Set new position bit
                            
                            // The vacated position (move_from) is now our new empty slot
                            free_bucket = move_from;
                            found = true;
                            break;
                        }
                        
                        hop_info &= (hop_info - 1);  // Clear lowest set bit and continue
                    }
                    
                    if (found) break;
                }

                // If no movable item found, table is too full
                if (!found) {
                    return std::nullopt; // Cannot displace any items -> need rehash
                }
            }
            
            // If we reach here, we've exceeded max hops without finding a spot
            return std::nullopt;
        }

    public:
        
    // Constructor 
        explicit Hopscotch(size_t size = 1024, float max_ld = 0.4f, uint32_t neighborhood_size = 64) 
            : max_load(max_ld), H(neighborhood_size) {
            // Validate neighborhood size (must be <= 64 for uint64_t bitmap)
            if (H > 64 || H == 0) {
                throw std::invalid_argument("Neighborhood size H must be between 1 and 64");
            }
            size_t cap = next_pow(size);
            hashtable.assign(cap, Bucket{});
            capacity = cap;
            mask = cap - 1;
            rehashing = false;
        }

        // Find function - check only the neighborhood using hop_info bitmap
        const bucket_value_type* find(const Key& k) const override{
            
            // drop early if hashtable is empty
            if(hashtable.empty()) return nullptr;
            
            // get home's index and hop_info bitmap
            size_t home = bucket_hash_index(k);
            uint64_t hop_info = hashtable[home].hop_info;

            // Early exit if neighborhood is empty
            if (hop_info == 0) return nullptr;

            // iterate bits from lowest to highest set bit(bits equal to 1)
            // stop when all set bits have been processed
            while (hop_info != 0) {

                // Find the position of the lowest set bit (count trailing zeros)
                uint32_t offset = __builtin_ctzll(hop_info);
                
                // Check if this bucket contains our key
                size_t idx = (home + offset) & mask;
                if (hashtable[idx].key == k) {
                    return &hashtable[idx].values;
                }
                
                // Clear the lowest set bit and continue
                hop_info &= (hop_info - 1);
            }

            return nullptr;
        }

        // Insert function - Hopscotch hashing logic 
        void insert(const Key &k, size_t row) override{
            
            // If adding this key triggers rehash, do it (but not during rehashing)
            if(!rehashing && (tsize + 1) > static_cast<size_t>(hashtable.size() * max_load)){
                rehash_to(hashtable.size() * 2);
            }

            size_t home = bucket_hash_index(k); // hash value

            // Check if key already exists in neighborhood
            uint64_t hop_info = hashtable[home].hop_info;
            if (hop_info != 0) {      // only if there are items in neighborhood that hash to home
                // temporary copy of hop_info to iterate the set bits
                uint64_t temp_hop_info = hop_info;
                while (temp_hop_info != 0) {
                    uint32_t offset = __builtin_ctzll(temp_hop_info);
                    size_t idx = (home + offset) & mask;
                    if (hashtable[idx].key == k) {
                        // Key exists -> add value to existing bucket
                        hashtable[idx].values.push_back(row);
                        return;
                    }
                    temp_hop_info &= (temp_hop_info - 1);
                }
            }

            // Try to find free spot in neighborhood
            for (uint32_t offset = 0; offset < H; ++offset) {
                size_t idx = (home + offset) & mask;
                // add key-value to the free spot and update home's hop_info bitmap
                if (!hashtable[idx].occupied) {
                    insert_at_free_spot(home, idx, k, row);
                    return;
                }
            }

            // No free spot in neighborhood - displace other items to make room
            auto free_offset = displace_items_for_home(home);
            if (free_offset.has_value()) {
                // Displacement succeeded -> insert at the free spot
                size_t idx = (home + free_offset.value()) & mask;
                insert_at_free_spot(home, idx, k, row);
            } else {
                // Displacement failed -> need to rehash (but not during rehashing)
                if (!rehashing) {
                    rehash_to(hashtable.size() * 2);
                    insert(k, row);  // Retry insertion after rehash
                } else {
                    // During rehashing, throw error - this shouldn't happen with proper load factor
                    throw std::runtime_error("Rehash failed during rehashing - table may be too full");
                }
            }
        }

        size_t size() const{
            return tsize;
        }

        size_t get_capacity() const{
            return capacity;
        }

};