#pragma once
#include <cstdint>
#include <string>
#include <functional>
#include <bit>
#include <vector>
#include <optional>
#include <algorithm>
#include "hash.hpp"

template <class Key>
class RobinHood : public HashMultiMap<Key>{
    public:
        using bucket_value_type = typename HashMultiMap<Key>::bucket_value_type;

    private:
    
    
        struct Bucket {
            Key key{};
            std::vector<size_t> values;
            bool occupied = false;
            uint32_t psl = 0;

            //new addition
            Bucket(){
                values.reserve(4);
            }
        };
        //creating the hashtable
        std::vector<Bucket> hashtable;
        size_t sz = 0;
        size_t mask = 0;
        float max_load = 0.3;  // Lower load factor for better probe performance
    
    private:
        //function to round up to the nearest power of 2, for rehashing
        static size_t next_pow(size_t n){
            if(n<=1)return 2;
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
        //hash function with better mixing
        inline size_t bucket_hash_index(const Key& k) const{
            size_t hash = std::hash<Key>{}(k);
            //MurmurHash3 finalizer for better distribution
            hash ^= hash >> 33;
            hash *= 0xff51afd7ed558ccdULL;
            hash ^= hash >> 33;
            hash *= 0xc4ceb9fe1a85ec53ULL;
            hash ^= hash >> 33;
            return hash & mask;
        }

        //rehashing function, usually we put hashtable_size() * 2
        void rehash_to(size_t new_cap){
            new_cap = next_pow(new_cap);
            std::vector<Bucket> old = std::move(hashtable);
            hashtable.assign(new_cap, Bucket{});
            mask = new_cap -1;
            sz = 0;

            for(auto& i : old){
                if(!i.occupied) continue;
                
                insert_bulk(std::move(i.key), std::move(i.values));
            }
            
        }

        //function to safely transfer all values to the bigger table which we rehash to
        void insert_bulk(Key&& k, bucket_value_type&& values){
            size_t idx = bucket_hash_index(k);
            uint32_t psl = 0;

            Bucket curr;
            curr.key = std::move(k);
            curr.values = std::move(values);
            curr.psl = psl;
            curr.occupied = true;
            //classic Robin Hood logic
            while(true){
                Bucket &slot = hashtable[idx];
                if(!slot.occupied){
                    slot = std::move(curr);

                    ++sz;
                    return;
                }

                if(slot.key == curr.key){
                    slot.values.reserve(slot.values.size() + curr.values.size());//new addition
                    slot.values.insert(slot.values.end(),curr.values.begin(), curr.values.end());
                    return;
                }

                if(curr.psl > slot.psl){
                    std::swap(curr,slot);
                }
                ++curr.psl;
                idx = (idx + 1) & mask;
            }
        }

    public:

        //constructor 
        explicit RobinHood(size_t size = 1024,float max_ld = 0.3f) : max_load(max_ld) {
            size = std::max<size_t>(2,size);
            size_t cap = next_pow(size);
            hashtable.assign(cap, Bucket{});
            mask = cap - 1;
        }

        //find function, again taking into account Robin Hood logic
        const bucket_value_type* find(const Key& k) const override{
            if(hashtable.empty()) return nullptr;
            size_t idx = bucket_hash_index(k);
            uint32_t psl = 0;

            while(true){
                const Bucket &slot = hashtable[idx];

                if(!slot.occupied) return nullptr;

                if(slot.key == k) return &slot.values;

                if(psl > slot.psl) return nullptr;

                ++psl;
                idx = (idx + 1) & mask;

            }

        }

        //insert function, Robin Hood logic 
        void insert(const Key &k, size_t row) override{
            //if adding this key triggers rehash, do it 
            if((sz + 1) > static_cast<size_t>(hashtable.size() * max_load)){
                rehash_to(hashtable.size() * 2);
            }

            size_t idx = bucket_hash_index(k);
            uint32_t psl = 0;

            Bucket curr;
            curr.key = k;
            curr.values.reserve(1);//new addition
            curr.values.push_back(row);
            curr.psl = psl;
            curr.occupied = true;


            while(true){
                Bucket &slot = hashtable[idx];

                //if slot empty, add the key 
                if(!slot.occupied){
                    slot = std::move(curr);
                    ++sz;
                    return;
                }

                //if the same key gets added to the table, put it in the vector of values 
                if(slot.key == k){
                    slot.values.push_back(row);
                    return;
                }

                //if our psl is higher than the slot we are parsing, steal the position
                if(curr.psl > slot.psl){
                    std::swap(curr,slot);

                }

                ++curr.psl;
                idx = (idx + 1) & mask;
            }
        }

        size_t size() const{
            return sz;
        }

        //used for testing because the attributes and methods are private 
        #ifdef RH_TESTING
        public:
            size_t capacity_dgb() const {return hashtable.size();}
            size_t mask_dbg() const { return mask; }
            bool occupied_at(size_t i) const { return hashtable[i].occupied; }
            uint32_t psl_at(size_t i) const { return hashtable[i].psl; }
            const Key* key_at(size_t i) const { return hashtable[i].occupied ? &hashtable[i].key : nullptr; }
            static size_t next_pow_dbg(size_t n) { return next_pow(n); }
        #endif
};