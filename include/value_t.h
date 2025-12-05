#pragma once
#include <cstdint>
#include <stdexcept>
#include <limits>

// Base value type (64-bit container for tagged values)
using value_t = uint64_t;

// 2-bit tag specifying the type of value stored
enum class ValueTag : uint8_t {
    Null       = 0b00,  // Represents a null value
    Int32      = 0b01,  // 32-bit signed integer stored inline
    StringRef  = 0b10   // Encoded reference to string storage
};

// Number of bits used for tagging (top 2 bits of the 64-bit value)
static constexpr int TAG_BITS   = 2;
static constexpr int TOTAL_BITS = 64;

// Position where the tag starts (bit 62)
static constexpr uint64_t TAG_SHIFT = TOTAL_BITS - TAG_BITS;   // 62

// Mask for reading the tag from a value_t
static constexpr uint64_t TAG_MASK     = (0b11ULL << TAG_SHIFT);

// Mask for everything except the top TAG_BITS
static constexpr uint64_t PAYLOAD_MASK = ((1ULL << TAG_SHIFT) - 1ULL);

// Bit allocation for StringRef payload:
// [ TABLE | COL | PAGE | OFFSET ]  (total = 62 bits)
static constexpr int TABLE_BITS = 12;  // table identifier
static constexpr int COL_BITS   = 8;   // column identifier
static constexpr int PAGE_BITS  = 24;  // page identifier
static constexpr int OFF_BITS   = 62 - TABLE_BITS - COL_BITS - PAGE_BITS;

// Ensure the bit layout sums correctly
static_assert(TABLE_BITS + COL_BITS + PAGE_BITS + OFF_BITS == 62);

// Bit positions of each field inside the payload
static constexpr int OFF_SHIFT   = 0;
static constexpr int PAGE_SHIFT  = OFF_SHIFT + OFF_BITS;
static constexpr int COL_SHIFT   = PAGE_SHIFT + PAGE_BITS;
static constexpr int TABLE_SHIFT = COL_SHIFT + COL_BITS;

// Masks for each encoded field
static constexpr uint64_t OFF_MASK   = ((1ULL << OFF_BITS)  - 1ULL) << OFF_SHIFT;
static constexpr uint64_t PAGE_MASK  = ((1ULL << PAGE_BITS) - 1ULL) << PAGE_SHIFT;
static constexpr uint64_t COL_MASK   = ((1ULL << COL_BITS)  - 1ULL) << COL_SHIFT;
static constexpr uint64_t TABLE_MASK = ((1ULL << TABLE_BITS) - 1ULL) << TABLE_SHIFT;

// NULL VALUE

// Construct a null tagged value
inline value_t make_null_value() {
    return static_cast<uint64_t>(ValueTag::Null) << TAG_SHIFT;
}

// Check whether the tag indicates null
inline bool is_null(value_t v) {
    return ((v & TAG_MASK) >> TAG_SHIFT) == (uint64_t)ValueTag::Null;
}

// INT32 VALUE 

// Encode a signed 32-bit integer in the lower 32 bits
inline value_t make_int32_value(int32_t v) {
    uint64_t payload = static_cast<uint32_t>(v);
    return ((uint64_t)ValueTag::Int32 << TAG_SHIFT) | payload;
}

// Check if a value_t holds an Int32
inline bool is_int32(value_t v) {
    return ((v & TAG_MASK) >> TAG_SHIFT) == (uint64_t)ValueTag::Int32;
}

// Retrieve the encoded 32-bit integer (throws if not Int32)
inline int32_t get_int32(value_t v) {
    if (!is_int32(v)) throw std::runtime_error("not int32");
    return static_cast<int32_t>(v & 0xFFFFFFFFULL);
}

//  STRING REF VALUE 

// Check if a value_t contains a string reference
inline bool is_string_ref(value_t v) {
    return ((v & TAG_MASK) >> TAG_SHIFT) == (uint64_t)ValueTag::StringRef;
}

// Encode a string reference using table/column/page/offset
inline value_t make_string_ref(uint32_t table_id,
                               uint32_t col_id,
                               uint64_t page_id,
                               uint32_t byte_offset)
{
    // Validate fields do not exceed allocated bit ranges
    if (table_id >= (1u << TABLE_BITS)) throw std::out_of_range("table_id");
    if (col_id   >= (1u << COL_BITS))   throw std::out_of_range("col_id");
    if (page_id  >= (1ULL << PAGE_BITS)) throw std::out_of_range("page_id");
    if (byte_offset >= (1u << OFF_BITS)) throw std::out_of_range("offset");

    // Construct the 62-bit payload
    uint64_t payload =
        (uint64_t(table_id)   << TABLE_SHIFT) |
        (uint64_t(col_id)     << COL_SHIFT)   |
        (uint64_t(page_id)    << PAGE_SHIFT)  |
        (uint64_t(byte_offset) << OFF_SHIFT);

    // Ensure tag bits remain untouched
    payload &= PAYLOAD_MASK;

    // Combine tag + payload
    return ((uint64_t)ValueTag::StringRef << TAG_SHIFT) | payload;
}

// Decode the string reference fields from a value_t
inline void decode_string_ref(value_t v,
                              uint32_t &table_id,
                              uint32_t &col_id,
                              uint64_t &page_id,
                              uint32_t &byte_offset)
{
    if (!is_string_ref(v)) throw std::runtime_error("not string-ref");

    // Extract only the payload (lower 62 bits)
    uint64_t p = v & PAYLOAD_MASK;

    // Decode each field using masks and shifts
    table_id    = static_cast<uint32_t>((p & TABLE_MASK) >> TABLE_SHIFT);
    col_id      = static_cast<uint32_t>((p & COL_MASK)   >> COL_SHIFT);
    page_id     = static_cast<uint64_t>((p & PAGE_MASK)  >> PAGE_SHIFT);
    byte_offset = static_cast<uint32_t>((p & OFF_MASK)   >> OFF_SHIFT);
}
