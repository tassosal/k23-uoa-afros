#pragma once
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <optional>
#include <stdexcept>
#include <bitset>


template <typename KeyT>
class HopscotchHashTable {
public:

    // A single bucket in the hash table
    struct Bucket {
        KeyT key{};
        std::vector<size_t> indices; // rows matching this key
        uint32_t neighborhood_info = 0;       // bitmap of occupied neighborhood slots
        bool occupied = false;
    };

    size_t capacity = 64;    
    std::vector<Bucket> buckets = std::vector<Bucket>(capacity);
    size_t const HOP_RANGE = 32; // neighborhood size
    size_t size = 0;


    int ctz(uint32_t x) {
        if (x == 0){
            return -1;  // no bits set      
        }
        int count = 0;
        while ((x & 1u) == 0) { // shift until we find a 1
            x >>= 1;
            ++count;
        }
        return count;
    }

    // place a key into a specific bucket and update hop_info ===
    // home_bucket: index of "home" bucket (the hashed position)
    // target_bucket: index where we actually placed the key
    // key: the key value
    // row_idx: the associated row index
    void insertInBucket(size_t home_bucket, size_t target_bucket, const KeyT& key, size_t row_idx) {
        // compute distance (offset) from home to target
        size_t offset = (target_bucket + capacity - home_bucket) % capacity;

        if (offset >= HOP_RANGE)
            throw std::runtime_error("Offset beyond neighborhood range");

        // place the key and row index in the target bucket
        buckets[target_bucket].key = key;
        buckets[target_bucket].indices = { row_idx };
        buckets[target_bucket].occupied = true;

        // update home bucket's hop_info bitmask
        buckets[home_bucket].hop_info |= (1u << offset);

        ++size;
    }

private:
    // we’ll add storage & other fields later steps
};