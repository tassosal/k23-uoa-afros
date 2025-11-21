<<<<<<< HEAD
=======

>>>>>>> 8f48a5f0802e7c40d11282479bf63b9deeccdf35
#pragma once
#include <cstdint>
#include <limits>
#include <stdexcept>

// Keep the same alias as your project expected
using value_t = uint64_t;

enum class ValueTag : uint8_t {
    Null = 0b00,
    Int32 = 0b01,
    StringRef = 0b10
};

// Bit layout constants
static constexpr int TAG_BITS = 2;
static constexpr int TOTAL_BITS = 64;
static constexpr uint64_t TAG_SHIFT = TOTAL_BITS - TAG_BITS; // 62

// PAYLOAD is the lower 62 bits
static constexpr uint64_t TAG_MASK = ((uint64_t)0b11) << TAG_SHIFT;
static constexpr uint64_t PAYLOAD_MASK = ((uint64_t(1) << TAG_SHIFT) - 1ULL);

// For string-ref allocation within the payload (62 bits)
static constexpr int STR_BITS = 62;
// Choose a sensible split that sums to 62:
static constexpr int TABLE_BITS = 10; // up to 1024 tables
static constexpr int COL_BITS   = 6;  // up to 64 columns
static constexpr int PAGE_BITS  = 30; // up to ~1B pages
static constexpr int OFF_BITS   = STR_BITS - (TABLE_BITS + COL_BITS + PAGE_BITS);
// sanity check
static_assert(TABLE_BITS + COL_BITS + PAGE_BITS + OFF_BITS == STR_BITS, "bits must sum to 62");

// shifts for subfields within payload (from LSB upward)
static constexpr int OFF_SHIFT = 0;
static constexpr int PAGE_SHIFT = OFF_SHIFT + OFF_BITS;
static constexpr int COL_SHIFT = PAGE_SHIFT + PAGE_BITS;
static constexpr int TABLE_SHIFT = COL_SHIFT + COL_BITS;

// sub-masks
static constexpr uint64_t OFF_MASK = (( (1ULL<<OFF_BITS) - 1ULL) << OFF_SHIFT);
static constexpr uint64_t PAGE_MASK = (( (1ULL<<PAGE_BITS) - 1ULL) << PAGE_SHIFT);
static constexpr uint64_t COL_MASK = (( (1ULL<<COL_BITS) - 1ULL) << COL_SHIFT);
static constexpr uint64_t TABLE_MASK = (( (1ULL<<TABLE_BITS) - 1ULL) << TABLE_SHIFT);

// constructors / accessors
inline value_t make_null_value() {
    return ((uint64_t)ValueTag::Null << TAG_SHIFT);
}

inline value_t make_int32_value(int32_t v) {
    // place int32 in low 32 bits of payload, ensure upper payload bits are zeroed
    uint64_t payload = static_cast<uint32_t>(v) & PAYLOAD_MASK;
    return ( (uint64_t)ValueTag::Int32 << TAG_SHIFT ) | payload;
}

inline bool is_null(value_t v) { return (((v & TAG_MASK) >> TAG_SHIFT) == (uint64_t)ValueTag::Null); }
inline bool is_int32(value_t v) { return (((v & TAG_MASK) >> TAG_SHIFT) == (uint64_t)ValueTag::Int32); }
inline bool is_string_ref(value_t v) { return (((v & TAG_MASK) >> TAG_SHIFT) == (uint64_t)ValueTag::StringRef); }

inline int32_t get_int32(value_t v) {
    if(!is_int32(v)) throw std::runtime_error("not int32 value");
    uint32_t lo = static_cast<uint32_t>(v & 0xFFFFFFFFULL);
    return static_cast<int32_t>(lo);
}

// Create a string ref packed into payload. Validates ranges.
inline value_t make_string_ref(uint32_t table_id, uint32_t col_id, uint64_t page_id, uint32_t byte_offset) {
    if(table_id >= (1u<<TABLE_BITS) || col_id >= (1u<<COL_BITS) || page_id >= (1ull<<PAGE_BITS) || byte_offset >= (1u<<OFF_BITS))
        throw std::out_of_range("string ref field overflow");
    uint64_t payload = ((uint64_t)table_id << TABLE_SHIFT) | ((uint64_t)col_id << COL_SHIFT) | ((uint64_t)page_id << PAGE_SHIFT) | ((uint64_t)byte_offset << OFF_SHIFT);
    // ensure top bits do not collide with tag bits (PAYLOAD_MASK already excludes those bits)
    payload &= PAYLOAD_MASK;
    return ( (uint64_t)ValueTag::StringRef << TAG_SHIFT ) | payload;
}

inline void decode_string_ref(value_t v, uint32_t &table_id, uint32_t &col_id, uint64_t &page_id, uint32_t &byte_offset) {
    if(!is_string_ref(v)) throw std::runtime_error("not string ref");
    uint64_t payload = v & PAYLOAD_MASK;
    byte_offset = static_cast<uint32_t>((payload & OFF_MASK) >> OFF_SHIFT);
    page_id = static_cast<uint64_t>((payload & PAGE_MASK) >> PAGE_SHIFT);
    col_id = static_cast<uint32_t>((payload & COL_MASK) >> COL_SHIFT);
    table_id = static_cast<uint32_t>((payload & TABLE_MASK) >> TABLE_SHIFT);
}