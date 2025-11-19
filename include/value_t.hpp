// value_t.hpp

#pragma once

#include <string>
#include <plan.h>

/*
- 64-bit value type for late materialization
- Direct representation of int32_t, reference usage for VARCHAR
-
- Bit layout design:
- Top 2 bits: (62-63): Type tag
- (00): int32
- (01): VARCHAR
- (10): NULL
-
- For int32: bits 0-31 store the integer value
- For VARCHAR:
- (0-19): offset, (20-43): page_id, (44-51): column_id, (52-61): table_id 
*/

class value_t {

    private:
        uint64_t data_bits; // 64-bit data representation

        // Constants for type tags
        static constexpr uint64_t MASK_TAG = 0x3ULL << 62;
        static constexpr uint64_t TAG_INT32 = 0x0ULL << 62;
        static constexpr uint64_t TAG_VARCHAR = 0x1ULL << 62;
        static constexpr uint64_t TAG_NULL = 0x2ULL << 62;

        // For VARCHAR references
        static constexpr int OFFSET_BITS = 20;
        static constexpr int PAGE_BITS = 24;
        static constexpr int COL_BITS = 8;
        static constexpr int TABLE_BITS = 10;

        static constexpr uint64_t OFFSET_MASK = (1ULL << OFFSET_BITS) - 1;
        static constexpr uint64_t PAGE_MASK = (1ULL << PAGE_BITS) - 1;
        static constexpr uint64_t COL_MASK = (1ULL << COL_BITS) - 1;
        static constexpr uint64_t TABLE_MASK = (1ULL << TABLE_BITS) - 1;
       
        // Private constructor
        explicit value_t(uint64_t bits) : data_bits(bits) {}
        
    public:
        
        value_t() : data_bits(TAG_NULL) {} 

        // int32 creation
        static value_t from_int32(int32_t value) {
            uint64_t unsigned_value = static_cast<uint32_t>(value);
            return value_t(TAG_INT32 | unsigned_value);
        }

        // VARCHAR reference creation
        static value_t from_varchar_ref(uint32_t table_id, uint32_t col_id, uint32_t page_id, uint32_t offset) {

            if (table_id > TABLE_MASK) {
                throw std::runtime_error("table_id out of range");
            }
            if (col_id > COL_MASK) {
                throw std::runtime_error("col_id out of range");
            }
            if (page_id > PAGE_MASK) {
                throw std::runtime_error("page_id out of range");
            }
            if (offset > OFFSET_MASK) {
                throw std::runtime_error("offset out of range");
            }            
            
            // Pack the components into a single 64-bit value
            uint64_t packed = 0;
            packed |= (static_cast<uint64_t>(offset) & OFFSET_MASK);
            packed |= (static_cast<uint64_t>(page_id) & PAGE_MASK) << OFFSET_BITS;
            packed |= (static_cast<uint64_t>(col_id) & COL_MASK) << (OFFSET_BITS + PAGE_BITS);
            packed |= (static_cast<uint64_t>(table_id) & TABLE_MASK) << (OFFSET_BITS + PAGE_BITS + COL_BITS);
            
            // Combine with the type tag
            return value_t(TAG_VARCHAR | packed);
        }

        // NULL creation
        static value_t from_null() {
            return value_t(TAG_NULL);
        }

        // Type checks
        bool is_int32() const {
            return (data_bits & MASK_TAG) == TAG_INT32;
        }

        bool is_varchar_ref() const {
            return (data_bits & MASK_TAG) == TAG_VARCHAR;
        }

        bool is_null() const {
            return (data_bits & MASK_TAG) == TAG_NULL;
        }

        // int32 value extraction
        int32_t to_int32() const {
            if (!is_int32()) {throw std::runtime_error("Not an int32 value");}
            return static_cast<int32_t>(data_bits & ~MASK_TAG); // Clear the tag bits
        }

        // VARCHAR ref extraction
        uint32_t get_table_id() const {
            if (!is_varchar_ref()) {throw std::runtime_error("Cannot get table_id from non-VARCHAR value");}
            uint64_t packed = data_bits & ~MASK_TAG;
            return static_cast<uint32_t>((packed >> (OFFSET_BITS + PAGE_BITS + COL_BITS)) & TABLE_MASK);
        }

        uint32_t get_col_id() const {
            if (!is_varchar_ref()) {throw std::runtime_error("Cannot get col_id from non-VARCHAR value");}
            uint64_t packed = data_bits & ~MASK_TAG;
            return static_cast<uint32_t>((packed >> (OFFSET_BITS + PAGE_BITS)) & COL_MASK);
        }

        uint32_t get_page_id() const {
            if (!is_varchar_ref()) {throw std::runtime_error("Cannot get page_id from non-VARCHAR value");}
            uint64_t packed = data_bits & ~MASK_TAG;
            return static_cast<uint32_t>((packed >> OFFSET_BITS) & PAGE_MASK);
        }

        uint32_t get_offset() const {
            if (!is_varchar_ref()) {throw std::runtime_error("Cannot get offset from non-VARCHAR value");}
            uint64_t packed = data_bits & ~MASK_TAG;
            return static_cast<uint32_t>(packed & OFFSET_MASK);
        }

        // Function to materialize VARCHAR value from reference
        std::string materialize(const ColumnarTable& table) const;

        std::vector<std::vector<value_t>> copy_scan(const ColumnarTable &table,
    const std::vector<std::tuple<size_t,DataType>>& output_attrs, size_t table_id) const;

        // Bitmap utility function (from build_table.cpp)
        inline bool get_bitmap(const uint8_t* bitmap, uint16_t idx) const {
            auto byte_idx = idx / 8;
            auto bit      = idx % 8;
            return bitmap[byte_idx] & (1u << bit);
        }

};