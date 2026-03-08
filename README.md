# SIGMOD 2025 Contest Solution - Join Pipeline Optimization

A high-performance hash join implementation for the [SIGMOD 2025 Programming Contest](https://sigmod-contest-2025.github.io). This project implements efficient join algorithms optimized for analytical workloads on columnar data.
Developed as part of the K23a - Software Development for Information Systems course (Winter 2025-2026), Department of Informatics and Telecommunications, National and Kapodistrian University of Athens, split into 3 seperate projects.

## Team

- Nikitas Karachalios
- Aristeidis Skyllas  
- Stylianos Synolakis

---

## Project Structure

Below there are all the new header files listed. They have been implemented in src/ and integrated in execute.cpp.

```
├── include/                   # Header files
│   ├── RobinHoodHash.hpp      # Robin Hood hashing implementation
│   ├── HopscotchHash.hpp      # Hopscotch hashing implementation
│   ├── CuckooHash.hpp         # Cuckoo hashing implementation
│   ├── Unchained.hpp          # Unchained hashtable 
│   ├── column_t.hpp           # Column-store data structure
│   ├── value_t.hpp            # Late materialization value type
│   ├── slab_allocator.hpp     # 3-level memory allocator
│   ├── tuple_collector.hpp    # Parallel tuple collection
│   ├── parallel_probing.hpp   # Parallel probing with work stealing
│   ├── scan_late_mat.hpp      # Late materialization scan
│   ├── column_to_table.hpp    # Column-store to columnar table conversion
│   ├── valuet_to_columnar.hpp # Value_t-store to columnar table conversion
│   ├── ColumnWriter.hpp       # Column page writer
│   ├── PageWriter.hpp         # Page buffer writer
│   └── hash.hpp               # Hash multimap base interface
```

---

## Part 1: Hash Join Algorithm Variants

Implemented three open-addressing hash table variants to replace `std::unordered_map`:

### Robin Hood Hashing
Tracks Probe Sequence Length (PSL) per key. Keys with higher PSL displace keys with lower PSL during insertion, minimizing variance in probe distances for more predictable lookups.

### Hopscotch Hashing  
Uses a fixed neighborhood (H=32) with a bitmap indicating which slots contain elements for each bucket. Lookups check only the neighborhood using efficient bit manipulation, exploiting cache locality.

### Cuckoo Hashing
Maintains two tables with two hash functions. Collisions resolved by displacing elements to their alternate position, providing O(1) worst-case lookup at the cost of potential rehashing on cycles.

**Improvement:** ~3% faster than baseline.

---

## Part 2: Column-Store & Unchained Hashtable

### Late Materialization (`value_t`)
VARCHAR columns store 64-bit references (table, column, page, offset) instead of actual strings. Values are materialized only when producing final output, avoiding unnecessary data copies during joins.

### Column-Store Intermediate Results (`column_t`)
Intermediate results stored in columnar format with 8KB paginated storage. Sequential access patterns improve cache locality compared to row-store layout.

### Unchained Hashtable
Combines chained and open-addressing benefits:
- Tuples sorted by hash prefix in a contiguous adjacency array
- Directory maps prefixes to ranges (no pointer chasing)
- 16-bit Bloom filters embedded in directory entries for early probe rejection

**Improvement:** ~86% reduction vs Part 1.

---

## Part 3: Parallel Execution & Optimizations

### Zero-Copy Indexing
INT32 columns without NULLs use `REFERENCED` mode—pointers to original input pages instead of copying data. This zero-copy approach avoids redundant allocations.

### 3-Level Slab Allocator
Hierarchical allocation eliminates allocator contention:
- Level 1: Pre-allocates large regions per thread
- Level 2: Carves small chunks from large chunks
- Level 3: Allocates tuples per partition

Each thread writes to its own region with no synchronization needed.

### Parallel Tuple Collection
Threads collect build-side tuples in parallel using work stealing—rows divided into chunks acquired via atomic counter. Tuples are partitioned by hash prefix into thread-local slab allocators.

### Parallel Hashtable Build
After collection, partitions are merged and each thread builds a disjoint segment of the hashtable (counting, prefix sum, and tuple placement) without synchronization.

### Parallel Probing 
Probe rows divided into chunks. Threads acquire work via atomic counter (`fetch_add`). Idle threads steal remaining work, balancing load dynamically.

**Improvement:** ~56% reduction vs Part 2.

---

## Performance Summary

| Stage | Total Runtime | Improvement |
|-------|---------------|-------------|
| Baseline (`std::unordered_map`) | ~112s | — |
| Part 1 (Custom Hash Tables) | ~108s | ~3% |
| Part 2 (Column-Store + Unchained) | ~16s | ~86% |
| Part 3 (Parallel Execution) | ~7s | ~56% |

**Final speedup: ~16x faster than baseline**

---

## Future Work

- **Query structure analysis:** Analyze query plans to identify redundant joins and optimize execution order beyond the provided PostgreSQL plan
- **Further parallelization:** Extend parallel execution to additional pipeline stages

---

## Build & Run

### Prerequisites
- CMake
- Clang 18 (recommended)

### Download Dataset
```bash
./download_imdb.sh
```

### Build
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -Wno-dev
cmake --build build -- -j $(nproc)
```

### Prepare Database 
```bash
./build/build_database imdb.db
```

### Run Tests
```bash
./build/run plans.json
```

### Using Cache (faster, no DuckDB dependency)
Build the cache once:
```bash
./build/build_cache plans.json
```

Then run with cached data:
```bash
./build/fast plans.json
```

For subsequent builds, compile only the fast executable:
```bash
cmake --build build -- -j $(nproc) fast
```

---

## Hardware

Benchmarks performed on MacBook Pro with Apple M4 Pro (14 cores, 48GB RAM).
