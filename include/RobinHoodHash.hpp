#pragma once
#include <cstdint>
#include <string>
#include <functional>
#include <bit>
#include <vector>
#include <optional>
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
        };

        std::vector<Bucket> hashtable;
        size_t sz = 0;
        size_t mask = 0;
        float max_load = 0.5;
    
    private:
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

        size_t bucket_hash_index(const Key& k) const{
            return std::hash<Key>{}(k) & mask;
        }


        void rehash_to(size_t new_cap){
            new_cap = next_pow(new_cap);
            std::vector<Bucket> old = std::move(hashtable);
            hashtable.assign(new_cap, Bucket{});
            mask = new_cap -1;
            sz = 0;

            for(auto& i : old){
                if(!i.occupied) continue;
                
                insert_bulk(std::move(i.key), std::move(i.values));
                //!!!!!! INSERT BULK HERE !!!!!!!
            }
            
        }

        void insert_bulk(Key&& k, bucket_value_type&& values){
            size_t idx = bucket_hash_index(k);
            uint32_t psl = 0;

            Bucket curr;
            curr.key = std::move(k);
            curr.values = std::move(values);
            curr.psl = psl;
            curr.occupied = true;

            while(true){
                Bucket &slot = hashtable[idx];
                if(!slot.occupied){
                    slot = std::move(curr);

                    ++sz;
                    return;
                }

                if(slot.key == curr.key){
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


        explicit RobinHood(size_t size = 1024,float max_ld = 0.5f) : max_load(max_ld) {
            size = std::max<size_t>(2,size);
            size_t cap = next_pow(size);
            hashtable.assign(cap, Bucket{});
            mask = cap - 1;
        }

        const bucket_value_type* find(const Key& k) const override{
            if(hashtable.empty()) return nullptr;
            size_t idx = bucket_hash_index(k);
            uint32_t psl = 0;

            while(true){
                //Bucket &slot = hashtable[idx];
                const Bucket &slot = hashtable[idx];

                if(!slot.occupied) return nullptr;

                if(slot.key == k) return &slot.values;

                if(psl > slot.psl) return nullptr;

                ++psl;
                idx = (idx + 1) & mask;

            }

        }


        void insert(const Key &k, size_t row) override{
            if((sz + 1) > static_cast<size_t>(hashtable.size() * max_load)){
                rehash_to(hashtable.size() * 2);
            }

            size_t idx = bucket_hash_index(k);
            uint32_t psl = 0;

            Bucket curr;
            curr.key = k;
            curr.values.clear();
            curr.values.push_back(row);
            curr.psl = psl;
            curr.occupied = true;

            while(true){
                Bucket &slot = hashtable[idx];

                if(!slot.occupied){
                    slot = std::move(curr);
                    ++sz;
                    return;
                }

                if(slot.key == k){
                    slot.values.push_back(row);
                    return;
                }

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

        
    

};