#pragma once
#include <vector>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <stdexcept>
#include <functional>

template <typename KeyT>
class HopscotchHashTable {
public:
    static constexpr size_t HOP_RANGE = 16;
    static constexpr double LOAD_FACTOR = 0.53;

    struct Bucket {
        KeyT key{};
        size_t hash = 0; // cached hash for faster comparisons
        std::vector<size_t> indices;
        std::bitset<HOP_RANGE> neighborhood_info; // faster & more compact
        bool occupied = false;
        int next_move_offset = -1; // smallest active offset (or -1 if none)
    };

    size_t capacity = 1 << 16; // Start large (65536) to reduce early rehashes
    std::vector<Bucket> buckets = std::vector<Bucket>(capacity);
    size_t size = 0;

    // --- Helpers ----------------------------------------------------

    inline size_t hash_value(const KeyT& key) const {
        return std::hash<KeyT>{}(key);
    }

    // bitmask index (valid because capacity is always power of two)
    inline size_t idx(size_t i) const {
        return i & (capacity - 1);
    }

    // Recompute smallest set offset for bucket[i]
    void updateNextMoveOffset(size_t i) {
        buckets[i].next_move_offset = -1;
        for (size_t j = 0; j < HOP_RANGE; ++j) {
            if (buckets[i].neighborhood_info[j]) {
                buckets[i].next_move_offset = static_cast<int>(j);
                break;
            }
        }
    }

    // Set or clear a bit in neighborhood_info and auto-update offset
    void setNeighborhoodBit(size_t bucket_idx, size_t offset, bool value) {
        if (offset >= HOP_RANGE) return;
        buckets[bucket_idx].neighborhood_info[offset] = value;
        if (value) {
            if (buckets[bucket_idx].next_move_offset == -1 ||
                static_cast<size_t>(buckets[bucket_idx].next_move_offset) > offset) {
                buckets[bucket_idx].next_move_offset = static_cast<int>(offset);
            }
        } else {
            if (buckets[bucket_idx].next_move_offset == static_cast<int>(offset)) {
                updateNextMoveOffset(bucket_idx);
            }
        }
    }

    // --- Core insertion into target bucket --------------------------

    void insertInBucket(size_t home_bucket, size_t target_bucket, const KeyT& key, size_t hash, size_t row_idx) {
        size_t offset = idx(target_bucket + capacity - home_bucket);
        if (offset >= HOP_RANGE)
            throw std::runtime_error("Offset beyond neighborhood range");

        Bucket& tgt = buckets[target_bucket];
        tgt.key = key;
        tgt.hash = hash;
        tgt.indices.push_back(row_idx);
        tgt.occupied = true;

        setNeighborhoodBit(home_bucket, offset, true);
        ++size;
    }

    // --- Rehash logic -----------------------------------------------

    void Rehash(size_t new_capacity) {
        std::vector<Bucket> old_buckets = std::move(buckets);
        capacity = new_capacity;
        buckets = std::vector<Bucket>(capacity);
        size = 0;

        for (const auto& old_bucket : old_buckets) {
            if (!old_bucket.occupied) continue;
            for (size_t idx : old_bucket.indices) {
                Insert(old_bucket.key, idx);
            }
        }
    }

    // --- Main insert ------------------------------------------------

    void Insert(const KeyT& key, size_t row_idx) {
        if (double(size) / double(capacity) > LOAD_FACTOR) {
            Rehash(capacity * 2);
        }

        size_t hash = hash_value(key);
        size_t home_bucket = hash & (capacity - 1);

        // check if key already exists within hop range
        for (size_t i = 0; i < HOP_RANGE; ++i) {
            size_t index = idx(home_bucket + i);
            if (buckets[index].occupied && buckets[index].hash == hash && buckets[index].key == key) {
                buckets[index].indices.push_back(row_idx);
                ++size;
                return;
            }
        }

        // find first free bucket
        size_t free_bucket = home_bucket;
        while (buckets[idx(free_bucket)].occupied) {
            ++free_bucket;
            if (free_bucket - home_bucket >= capacity) {
                Rehash(capacity * 2);
                Insert(key, row_idx);
                return;
            }
        }

        size_t free_distance = idx(free_bucket + capacity - home_bucket);
        while (free_distance >= HOP_RANGE) {
            bool moved = false;

            for (int i = static_cast<int>(HOP_RANGE) - 1; i > 0; --i) {
                size_t candidate = idx(free_bucket + capacity - i);
                int bit = buckets[candidate].next_move_offset;

                if (bit == -1 || bit >= i)
                    continue;

                size_t move_from = idx(candidate + bit);
                size_t move_to = idx(free_bucket);

                buckets[move_to] = std::move(buckets[move_from]);

                setNeighborhoodBit(candidate, bit, false);
                setNeighborhoodBit(candidate, i, true);

                buckets[move_to].neighborhood_info.reset();
                buckets[move_to].next_move_offset = -1;

                buckets[move_from].occupied = false;
                buckets[move_from].indices.clear();

                free_bucket = move_from;
                moved = true;
                break;
            }

            if (!moved) {
                Rehash(capacity * 2);
                Insert(key, row_idx);
                return;
            }

            free_distance = idx(free_bucket + capacity - home_bucket);
        }

        insertInBucket(home_bucket, idx(free_bucket), key, hash, row_idx);
    }

    // --- Search -----------------------------------------------------

    // std::vector<size_t>* Search(const KeyT& key) {
    //     size_t hash = hash_value(key);
    //     size_t home_bucket = hash & (capacity - 1);
    //     for (size_t i = 0; i < HOP_RANGE; ++i) {
    //         size_t index = idx(home_bucket + i);
    //         if (buckets[index].occupied && buckets[index].hash == hash && buckets[index].key == key){
    //             return &(buckets[index].indices);
    //         }
    //     }
    //     return nullptr;
    // }
std::vector<size_t>* Search(const KeyT& key) {
    size_t hash = hash_value(key);
    size_t home_bucket = hash & (capacity - 1);
    Bucket& home = buckets[home_bucket];

    // Quick exit if the home bucket has no nearby entries
    if (home.neighborhood_info.none())
        return nullptr;

    // Convert the bitset to an integer for fast iteration
    unsigned long mask = home.neighborhood_info.to_ulong();

    // Iterate through each set bit in the neighborhood bitmask
    while (mask) {
        int offset = __builtin_ctz(mask);  // index of lowest set bit (0..HOP_RANGE-1)
        size_t index = idx(home_bucket + static_cast<size_t>(offset));

        Bucket& b = buckets[index];

        // Verify the match
        if (b.occupied && b.hash == hash && b.key == key)
            return &(b.indices);

        // Clear that bit and continue
        mask &= (mask - 1);
    }

    return nullptr;
}



};