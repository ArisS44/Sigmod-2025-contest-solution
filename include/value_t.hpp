// value_t.hpp

#pragma once

#include <string>
#include <plan.h>

// Constants used for bit manipulation of value_t

// Constants for type tags
static constexpr uint64_t MASK_TAG = 0x3ULL << 62;
static constexpr uint64_t TAG_INT32 = 0x0ULL << 62;
static constexpr uint64_t TAG_VARCHAR = 0x1ULL << 62;
static constexpr uint64_t TAG_NULL = 0x2ULL << 62;

// For VARCHAR reference fields
static constexpr int OFFSET_BITS = 20;
static constexpr int PAGE_BITS = 24;
static constexpr int COL_BITS = 8;
static constexpr int TABLE_BITS = 10;

static constexpr uint64_t OFFSET_MASK = (1ULL << OFFSET_BITS) - 1;
static constexpr uint64_t PAGE_MASK = (1ULL << PAGE_BITS) - 1;
static constexpr uint64_t COL_MASK = (1ULL << COL_BITS) - 1;
static constexpr uint64_t TABLE_MASK = (1ULL << TABLE_BITS) - 1;


class value_t {

    private:

        // 64-bit value type for late materialization that can represent NULL, int32, VARCHAR
        // Top 2 bits(62-63) are a type tag. (00) : int32 , (01) : VARCHAR, (10) : NULL
        // int32_t -> (0-31) : int32 value, (32-61) : unused, (62-63) : type tag(00)
        // VARCHAR -> (0-19) : offset , (20-43) : page_id, (44-51) : column_id, (52-61) : table_id, (62-63) : type tag(01)
        // NULL    -> (0-61) : unused, (62-63) : type tag(10)
        uint64_t data_bits; 

        
    public:
        
        /// Constructors ///

        value_t();                                                                      // NULL
        value_t(int32_t value);                                                         // int32_t
        value_t(uint32_t table_id, uint32_t col_id, uint32_t page_id, uint32_t offset); // VARCHAR

        /// Type checks ///
        
        bool is_int32() const;
        bool is_varchar_ref() const;
        bool is_null() const;

        /// Getters ///

        // int32 value extraction
        int32_t get_int32() const;

        // VARCHAR reference extraction
        uint32_t get_table_id() const;
        uint32_t get_col_id() const;
        uint32_t get_page_id() const;
        uint32_t get_offset() const;

        // Materialization from value_t to string
        std::string materialize(const ColumnarTable& table) const;

};