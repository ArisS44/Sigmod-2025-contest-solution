// tuple_collector.cpp

#include "tuple_collector.hpp"
#include "inner_column.h"
#include "Unchained.hpp"
#include <thread>
#include <algorithm>

namespace Contest {


    Slabs create_slabs(GlobalAllocator& level1) {

        // create slab allocators for each thread
        Slabs slabs(THREADS_NUM);
        for (size_t i = 0; i < THREADS_NUM; i++) {
            slabs[i] = std::make_unique<SlabAllocator>(level1, i);
        }

        return slabs;
    }

    // Worker function for parallel tuple collection
    void collection_worker(SlabAllocator& slab, const column_t& build_key, size_t build_rows,
                           std::atomic<size_t>& next_work_chunk, size_t total_work_chunks) {
        while(true) {
            
            // get work chunk
            size_t work_chunk_id = next_work_chunk.fetch_add(1);
            if (work_chunk_id >= total_work_chunks) break;      // break if all work chunks are done
            
            // get work chunk's range
            size_t start = work_chunk_id * COLLECT_CHUNK_SIZE;
            size_t end = std::min(start + COLLECT_CHUNK_SIZE, build_rows);

            // collect tuples from work chunk
            for (size_t row = start; row < end; row++) {
                int32_t key = build_key[row].get_int32();
                HashTuple t;
                t.key = key;
                t.row_id = static_cast<uint32_t>(row);
                t.hash = UnchainedHashtable::hash32(key);
                slab.consume_tuple(t);
            }

        }
    }

    void collect_tuples_parallel(Slabs& slabs, const column_t& build_key, size_t build_rows) {

        if (build_rows == 0) return;
        
        // set up work stealing
        std::atomic<size_t> next_work_chunk{0};
        size_t total_work_chunks = (build_rows + COLLECT_CHUNK_SIZE - 1) / COLLECT_CHUNK_SIZE;

        // thread vector
        std::vector<std::thread> threads;
        threads.reserve(THREADS_NUM);

        for (size_t thread_id = 0; thread_id < THREADS_NUM; thread_id++) {

            // Thread start: each thread runs collection_worker(work stealing added too)
            threads.emplace_back(collection_worker, 
                                 std::ref(*slabs[thread_id]), 
                                 std::ref(build_key), 
                                 build_rows, 
                                 std::ref(next_work_chunk),
                                 total_work_chunks);
        }

        // Waiting for all threads to end
        for (auto& thread : threads) {
            thread.join();
        }
    }

    CollectedTuples merge_partitions(Slabs& slabs) {
        
        CollectedTuples result;
        result.total_tuples = 0;

        for (size_t i = 0; i < PARTITION_NUM; i++) {
            // Get the i-th partition of the first thread
            // The level3 allocator of this partition will hold
            // the merged list
            Level3BumpAllocator& merged = slabs[0]->get_level3(i);
            size_t count = slabs[0]->get_count(i);

            // Merge with the i-th partition of other threads
            for (size_t j = 1; j < THREADS_NUM; j ++) {
                count += slabs[j]->get_count(i);
                merged.merge(slabs[j]->get_level3(i));
            }

            result.partitions[i].first_chunk = merged.get_first();
            result.partitions[i].tuple_count = count;
            result.total_tuples += count;
        }

        return result;


    }

}