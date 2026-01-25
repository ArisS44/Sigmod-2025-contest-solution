cmake_minimum_required(VERSION 3.16)

project(SigmodContest)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

Include(FetchContent)

FetchContent_Declare(
    Catch2
    URL https://github.com/catchorg/Catch2/archive/refs/tags/v3.8.0.tar.gz
)

FetchContent_MakeAvailable(Catch2)

FetchContent_Declare(
    abseil
    URL https://github.com/abseil/abseil-cpp/releases/download/20240722.1/abseil-cpp-20240722.1.tar.gz
)

set(ABSL_PROPAGATE_CXX_STD ON)
set(ABSL_ENABLE_INSTALL ON)
FetchContent_MakeAvailable(abseil)

FetchContent_Declare(
    re2
    URL https://github.com/google/re2/releases/download/2024-07-02/re2-2024-07-02.tar.gz
)

FetchContent_MakeAvailable(re2)

FetchContent_Declare(
    json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
)

FetchContent_MakeAvailable(json)

FetchContent_Declare(
    sql-parser
    URL https://github.com/a858438680/sql-parser/archive/refs/tags/win-port-2.tar.gz
)
set(HSQL_ENABLE_WERROR OFF)
FetchContent_MakeAvailable(sql-parser)

FetchContent_Declare(
    range-v3
    URL https://github.com/ericniebler/range-v3/archive/refs/tags/0.12.0.tar.gz
)

FetchContent_MakeAvailable(range-v3)

FetchContent_Declare(
    fmtlib
    URL https://github.com/fmtlib/fmt/releases/download/11.1.3/fmt-11.1.3.zip
)

FetchContent_MakeAvailable(fmtlib)

FetchContent_Declare(
    duckdb
    URL https://github.com/duckdb/duckdb/archive/refs/tags/v1.2.1.tar.gz
)
set(ENABLE_SANITIZER OFF)
set(ENABLE_UBSAN OFF)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "ppc|powerpc|ppc64|ppc64le")
    message("Disabling jemalloc extension of DuckDB on Power.")
    set(SKIP_EXTENSIONS jemalloc)
endif()
FetchContent_MakeAvailable(duckdb)

# =============================================================================
# SOURCE FILES
# =============================================================================

# Include all sources from /src directory
file(GLOB SIGMODPC_SRC CONFIGURE_DEPENDS "src/*.cpp")

# Common source sets for tests
set(COMMON_VALUE_SRC
    src/value_t.cpp
    src/PageWriter.cpp
    src/ColumnWriter.cpp
    src/valuet_to_columnar.cpp
)

# =============================================================================
# COMMON LIBRARY SETS (reduces repetition)
# =============================================================================

set(COMMON_LIBS re2 fmt range-v3)
set(FULL_LIBS ${COMMON_LIBS} nlohmann_json::nlohmann_json sqlparser duckdb)
set(TEST_LIBS Catch2::Catch2WithMain)

# =============================================================================
# COMPILER OPTIONS
# =============================================================================

# Enable server-specific compiler optimizations
# Disable march=native on Power servers (unsupported)
if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "ppc|powerpc|ppc64|ppc64le")
    add_compile_options(-march=native)
endif()

# =============================================================================
# HELPER FUNCTION FOR TEST TARGETS
# =============================================================================

function(add_test_target TARGET_NAME)
    cmake_parse_arguments(ARG "" "" "SOURCES;LIBS;DEFINITIONS" ${ARGN})
    add_executable(${TARGET_NAME} ${ARG_SOURCES})
    target_link_libraries(${TARGET_NAME} PRIVATE ${TEST_LIBS} ${ARG_LIBS})
    target_include_directories(${TARGET_NAME} PRIVATE include)
    if(ARG_DEFINITIONS)
        target_compile_definitions(${TARGET_NAME} PRIVATE ${ARG_DEFINITIONS})
    endif()
endfunction()

# =============================================================================
# MAIN EXECUTABLES
# =============================================================================

# Main executable (default hash table)
add_executable(run ${SIGMODPC_SRC} tests/read_sql.cpp)
target_link_libraries(run PRIVATE ${FULL_LIBS})
target_compile_definitions(run PRIVATE TEAMOPT_USE_DUCKDB)
target_include_directories(run PRIVATE include)

# Hash table variant executables
foreach(VARIANT cuckoo robinhood hopscotch)
    string(TOUPPER ${VARIANT} VARIANT_UPPER)
    add_executable(run_${VARIANT} ${SIGMODPC_SRC} tests/read_sql.cpp)
    target_link_libraries(run_${VARIANT} PRIVATE ${FULL_LIBS})
    target_compile_definitions(run_${VARIANT} PRIVATE TEAMOPT_USE_DUCKDB USE_${VARIANT_UPPER})
    target_include_directories(run_${VARIANT} PRIVATE include)
endforeach()

# Build database utility
add_executable(build_database tests/build_database.cpp)
target_link_libraries(build_database PRIVATE fmt duckdb)
target_include_directories(build_database PRIVATE include)

# Unit tests (main)
add_executable(unit_tests ${SIGMODPC_SRC} tests/unit_tests.cpp)
target_link_libraries(unit_tests PRIVATE ${COMMON_LIBS} ${TEST_LIBS})
target_include_directories(unit_tests PRIVATE include)

# Windows-specific definitions
if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    foreach(TARGET run run_cuckoo run_robinhood run_hopscotch build_database unit_tests)
        target_compile_definitions(${TARGET} PRIVATE _CRT_SECURE_NO_WARNINGS)
    endforeach()
endif()

# =============================================================================
# NON-WINDOWS EXECUTABLES
# =============================================================================

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Windows")
    add_executable(build_cache ${SIGMODPC_SRC} tests/read_sql.cpp)
    target_link_libraries(build_cache PRIVATE ${FULL_LIBS})
    target_compile_definitions(build_cache PRIVATE TEAMOPT_USE_DUCKDB TEAMOPT_BUILD_CACHE)
    target_include_directories(build_cache PRIVATE include)

    add_executable(fast ${SIGMODPC_SRC} tests/read_sql.cpp)
    target_link_libraries(fast PRIVATE ${COMMON_LIBS} nlohmann_json::nlohmann_json sqlparser)
    target_include_directories(fast PRIVATE include)

    # Leaderboard executable (same as fast, uses cache instead of DuckDB)
    add_executable(leaderboard ${SIGMODPC_SRC} tests/read_sql.cpp)
    target_link_libraries(leaderboard PRIVATE ${COMMON_LIBS} nlohmann_json::nlohmann_json sqlparser)
    target_include_directories(leaderboard PRIVATE include)
endif()

# =============================================================================
# HASH TABLE TESTS
# =============================================================================

add_test_target(cuckoo_tests
    SOURCES tests/cuckoo_unit_tests.cpp
)

add_test_target(robin_hood_tests
    SOURCES tests/catch2_RH_test.cpp
    DEFINITIONS RH_TESTING
)

add_test_target(hopscotch_tests
    SOURCES tests/hopscotch_unit_tests.cpp
)

add_test_target(unchained_tests
    SOURCES src/Unchained.cpp src/slab_allocator.cpp tests/unchained_tests.cpp
    LIBS fmt re2
)

# =============================================================================
# ALLOCATOR & PARALLELIZATION TESTS
# =============================================================================

add_test_target(slab_allocator_tests
    SOURCES src/slab_allocator.cpp src/Unchained.cpp tests/slab_allocator_tests.cpp
    LIBS fmt re2
)

add_test_target(tuple_collector_tests
    SOURCES
        src/tuple_collector.cpp
        src/slab_allocator.cpp
        src/Unchained.cpp
        src/value_t.cpp
        tests/tuple_collector_tests.cpp
    LIBS fmt range-v3 re2
)

add_test_target(parallel_build_tests
    SOURCES
        tests/parallel_build_tests.cpp
        src/tuple_collector.cpp
        src/slab_allocator.cpp
        src/Unchained.cpp
        src/value_t.cpp
    LIBS fmt range-v3 re2
)

add_test_target(parallel_probing_tests
    SOURCES
        tests/parallel_probing_tests.cpp
        src/parallel_probing.cpp
        src/Unchained.cpp
        src/slab_allocator.cpp
        src/value_t.cpp
    LIBS pthread fmt range-v3 re2
)

# =============================================================================
# DATA STRUCTURE TESTS
# =============================================================================

add_test_target(late_mat_tests
    SOURCES tests/late_mat_tests.cpp ${COMMON_VALUE_SRC}
    LIBS fmt re2 range-v3
)

add_test_target(column_t_tests
    SOURCES
        tests/column_t_tests.cpp
        src/value_t.cpp
        src/column_to_table.cpp
        src/ColumnWriter.cpp
        src/PageWriter.cpp
    LIBS fmt re2 range-v3
)

add_test_target(ref_int32_tests
    SOURCES tests/ref_int32_tests.cpp src/value_t.cpp src/scan_late_mat.cpp
    LIBS fmt re2 range-v3
)
