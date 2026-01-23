#include "../include/parallel_probing.hpp"

namespace Contest{

//its implementation matches probing in execute.cpp
void probe_worker(size_t thread_id,
                  const UnchainedHashtable &hash_table,
                  const column_t& probe_key_col,
                  size_t probe_rows,
                  std::vector<column_t>& left,
                  std::vector<column_t>& right,
                  bool build_left,
                  const std::vector<std::tuple<size_t, DataType>>& output_attrs,
                  std::atomic<size_t>& next_chunk,
                  size_t total_chunks,
                  thread_results &result)
{
    std::vector<uint32_t> matches;

    while(true){
        //atomically grab next chunk (work stealing)
        size_t chunk_idx = next_chunk.fetch_add(1);
        if(chunk_idx >= total_chunks) break;

        //calculate row range for this chunk
        size_t start_row = chunk_idx * WORK_CHUNK_SIZE;
        size_t end_row = std::min(start_row + WORK_CHUNK_SIZE, probe_rows);

        //process all rows for this chunk
        for(size_t probe_idx = start_row; probe_idx < end_row; ++probe_idx){
            value_t key_value = probe_key_col[probe_idx];
            if(!key_value.is_int32()) continue;

            int32_t key = key_value.get_int32();
            matches.clear();
            hash_table.probe(key,matches);

            if(matches.empty()) continue;

            //materialize results into single threaded local buffer
            for(uint32_t build_idx : matches){
                for(size_t col = 0; col < output_attrs.size(); ++col){
                    auto[col_idx, _] = output_attrs[col];

                    if(build_left){
                        if(col_idx < left.size()){
                            result.columns[col].push_back(left[col_idx][build_idx]);
                        }else{
                            size_t right_col = col_idx - left.size();
                            result.columns[col].push_back(right[right_col][probe_idx]);
                        }
                    }else{
                        if(col_idx < left.size()){
                            result.columns[col].push_back(left[col_idx][probe_idx]);
                        }else{
                            size_t right_col = col_idx - left.size();
                            result.columns[col].push_back(right[right_col][build_idx]);
                        }
                    }
                }
            }
        }
    }
}

void aggregate_results(std::array<thread_results, THREADS_NUM>& thread_local_results, std::vector<column_t>& final_output){
    //for each output column
    for(size_t col = 0; col < final_output.size(); ++col){
        //append results from each thread
        for(size_t t = 0; t < THREADS_NUM; ++t){
            column_t &src = thread_local_results[t].columns[col];
            for(size_t i = 0; i < src.size(); ++i ){
                final_output[col].push_back(src[i]);
            }
        } 
    }
}

void parallel_probe(const UnchainedHashtable& hash_table,
                    const column_t& probe_key_col,
                    size_t probe_rows,
                    std::vector<column_t>& left,
                    std::vector<column_t>& right,
                    bool build_left,
                    const std::vector<std::tuple<size_t, DataType>>& output_attrs,
                    std::vector<column_t>& results)
{   
    if(probe_rows == 0) return;

    //inittialize thread local result buffers
    std::array<thread_results, THREADS_NUM> thread_res;
    for(auto &tr : thread_res){
        tr.init(output_attrs.size());
    }

    //work stealing counter
    std::atomic<size_t> next_chunk{0};
    size_t total_chunks = (probe_rows + WORK_CHUNK_SIZE - 1) / WORK_CHUNK_SIZE;

    std::thread threads[THREADS_NUM];
    for(size_t i = 0; i < THREADS_NUM; ++i){
        threads[i] = std::thread(probe_worker, i,
            std::cref(hash_table),
            std::cref(probe_key_col),
            probe_rows,
            std::ref(left),
            std::ref(right),
            build_left,
            std::cref(output_attrs),
            std::ref(next_chunk),
            total_chunks,
            std::ref(thread_res[i]));
    }

    //wait for all threads to complete
    for(auto& t : threads){
        t.join();
    }

    aggregate_results(thread_res, results);
}


}