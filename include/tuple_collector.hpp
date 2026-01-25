// tuple_collector.hpp
// Bundle of structs and functions that do the tuple collecting using 
// parallelization and then hand each partition's tuples to PostProcessBuild()

#pragma once

#include <cstdint>
#include <cstddef>
#include <memory>
#include <vector>
#include <atomic>
#include "slab_allocator.hpp"
#include "Unchained.hpp"
#include "column_t.hpp" 

namespace Contest {

    // for work stealing
    constexpr size_t COLLECT_CHUNK_SIZE = 4096;

    // Helps iterate each partition's tuples
    // Holds the pointer to the first chunk of the partition
    struct PartitionTuples {

        SmallChunk* first_chunk;
        size_t tuple_count;

        // Tuple iterator that calls a function for each tuple
        template<typename Func>
        void for_each_tuple(Func function) const {
            SmallChunk* chunk = first_chunk;
            // At this point the partition's tuples have been merged to a linked list
            while (chunk != nullptr) {
                HashTuple* tuples = reinterpret_cast<HashTuple*>(chunk->tuple_area());
                size_t tuples_in_chunk = chunk->used_bytes / sizeof(HashTuple);
                for (size_t i = 0; i < tuples_in_chunk; i++) {
                    function(tuples[i]);
                }
                chunk = chunk->next;
            }
        }
    };

    // Holds all partitions with their tuples
    struct CollectedTuples{
        PartitionTuples partitions[PARTITION_NUM];
        size_t total_tuples;
    };

    ///// Collector Functions /////

    using Slabs = std::vector<std::unique_ptr<SlabAllocator>>;

    // Creates a slab allocator for each thread
    Slabs create_slabs(GlobalAllocator& level1);

    // Parallel tuple collection 
    void collect_tuples_parallel(Slabs& slabs, const column_t& build_key, size_t build_rows);

    // Single thread merge of the collected tuples to end up in partition lists
    CollectedTuples merge_partitions(Slabs& slabs);


}