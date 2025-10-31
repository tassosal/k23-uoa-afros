// // #pragma once
// // #include <vector>
// // #include <cstddef>
// // #include <cstdint>
// // #include <utility>
// // #include <optional>
// // #include <stdexcept>
// // #include <bitset>
// // #include <functional>

// // template <typename KeyT>
// // class HopscotchHashTable {
// // public:
// //     struct Bucket {
// //         KeyT key{};
// //         std::vector<size_t> indices;
// //         uint32_t neighborhood_info = 0;
// //         bool occupied = false;
// //     };

// //     size_t capacity = 64;
// //     std::vector<Bucket> buckets = std::vector<Bucket>(capacity);
// //     const size_t HOP_RANGE = 16;
// //     size_t size = 0;
// //     const double LOAD_FACTOR = 0.75;

// //     // Helper: count trailing zeros
// //     int ctz(uint32_t x) const {
// //         if (x == 0) return -1;
// //         int count = 0;
// //         while ((x & 1u) == 0) {
// //             x >>= 1;
// //             ++count;
// //         }
// //         return count;
// //     }

// //     // Hash function
// //     size_t hash_value(const KeyT& key) const {
// //         return std::hash<KeyT>{}(key) % capacity;
// //     }

// //     // Core insert into bucket
// //     void insertInBucket(size_t home_bucket, size_t target_bucket, const KeyT& key, size_t row_idx) {
// //         size_t offset = (target_bucket + capacity - home_bucket) % capacity;
// //         if (offset >= HOP_RANGE)
// //             throw std::runtime_error("Offset beyond neighborhood range");

// //         buckets[target_bucket].key = key;
// //         buckets[target_bucket].indices.push_back(row_idx);
// //         buckets[target_bucket].occupied = true;
// //         buckets[home_bucket].neighborhood_info |= (1u << offset);
// //         ++size;
// //     }

// //     void Rehash(size_t new_capacity) {
// //         // Keep a copy of the current buckets
// //         std::vector<Bucket> old_buckets = std::move(buckets);
// //         size_t old_capacity = capacity;

// //         // Initialize the new, empty table
// //         capacity = new_capacity;
// //         buckets = std::vector<Bucket>(capacity);
// //         size = 0;

// //         // Re-insert all existing elements into the new table
// //         for (const auto& old_bucket : old_buckets) {
// //             if (!old_bucket.occupied)
// //                 continue; // skip empty buckets

// //             // Reinsert each element that was stored in this bucket
// //             for (size_t idx : old_bucket.indices) {
// //                 Insert(old_bucket.key, idx);
// //             }
// //         }
// //     }

// //     // Main Insert (with rehash triggers)
// //     void Insert(const KeyT& key, size_t row_idx) {
// //         // check load factor before inserting
// //         if (double(size) / double(capacity) > LOAD_FACTOR) {
// //             Rehash(capacity * 2);
// //         }

// //         size_t home_bucket = hash_value(key);

// //         // check if key already exists
// //         for (size_t i = 0; i < HOP_RANGE; ++i) {
// //             size_t idx = (home_bucket + i) % capacity;
// //             if (buckets[idx].occupied && buckets[idx].key == key) {
// //                 buckets[idx].indices.push_back(row_idx);
// //                 size++;
// //                 return;
// //             }
// //         }

// //         // find first free bucket
// //         size_t free_bucket = home_bucket;
// //         while (free_bucket < home_bucket + capacity && buckets[free_bucket % capacity].occupied)
// //             ++free_bucket;

// //         // if full
// //         if (free_bucket - home_bucket >= capacity) {
// //             Rehash(capacity * 2);
// //             Insert(key, row_idx);
// //             return;
// //         }

// //         // bring free bucket closer
// //         size_t free_distance = (free_bucket + capacity - home_bucket) % capacity;
// //         while (free_distance >= HOP_RANGE) {
// //             bool moved = false;

// //             for (int i = HOP_RANGE - 1; i > 0; --i) {
// //                 size_t candidate = (free_bucket + capacity - i) % capacity;
// //                 uint32_t info = buckets[candidate].neighborhood_info;
// //                 int bit = ctz(info);

// //                 while (bit != -1 && bit < i) {
// //                     size_t move_from = (candidate + bit) % capacity;
// //                     size_t move_to = free_bucket % capacity;

// //                     buckets[move_to] = std::move(buckets[move_from]);
// //                     buckets[candidate].neighborhood_info &= ~(1u << bit);
// //                     buckets[candidate].neighborhood_info |= (1u << i);

// //                     ///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// //                     buckets[move_to].neighborhood_info = 0; // moved bucket gets fresh hop info
// //                     buckets[move_from].occupied = false;
// //                     buckets[move_from].indices.clear();
// //                     buckets[move_from].neighborhood_info = 0;
// //                     ///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// //                     free_bucket = move_from;
// //                     moved = true;
// //                     break;
// //                 }
// //                 if (moved) break;
// //             }

// //             if (!moved) {
// //                 // cannot relocate -> rehash and retry
// //                 Rehash(capacity * 2);
// //                 Insert(key, row_idx);
// //                 return;
// //             }

// //             free_distance = (free_bucket + capacity - home_bucket) % capacity;
// //         }

// //         insertInBucket(home_bucket, free_bucket % capacity, key, row_idx);
// //     }

// //     std::vector<size_t>* Search(const KeyT& key)  {
// //         size_t home_bucket = hash_value(key);

// //         // Look only within the hop neighborhood
// //         for (size_t i = 0; i < HOP_RANGE; ++i) {
// //             size_t idx = (home_bucket + i) % capacity;
// //             if (buckets[idx].occupied && buckets[idx].key == key) {
// //                 return &(buckets[idx].indices);  // return copy of indices
// //             }
// //         }

// //         // Not found
// //         return NULL;
// //     }



// // };


// #pragma once
// #include <vector>
// #include <cstddef>
// #include <cstdint>
// #include <utility>
// #include <optional>
// #include <stdexcept>
// #include <bitset>
// #include <functional>

// template <typename KeyT>
// class HopscotchHashTable {
// public:
//     struct Bucket {
//         KeyT key{};
//         std::vector<size_t> indices;
//         bool neighborhood_info[32] = {false};  // changed from uint32_t to bool[32]
//         bool occupied = false;
//     };

//     size_t capacity = 64;
//     std::vector<Bucket> buckets = std::vector<Bucket>(capacity);
//     const size_t HOP_RANGE = 16;
//     size_t size = 0;
//     const double LOAD_FACTOR = 0.75;

//     // Helper: count trailing zeros (adapted for bool array)
//     int ctz(const bool info[32]) const {
//         for (int i = 0; i < 32; ++i) {
//             if (info[i]) return i;
//         }
//         return -1;
//     }

//     // Hash function
//     size_t hash_value(const KeyT& key) const {
//         return std::hash<KeyT>{}(key) % capacity;
//     }

//     // Core insert into bucket
//     void insertInBucket(size_t home_bucket, size_t target_bucket, const KeyT& key, size_t row_idx) {
//         size_t offset = (target_bucket + capacity - home_bucket) % capacity;
//         if (offset >= HOP_RANGE)
//             throw std::runtime_error("Offset beyond neighborhood range");

//         buckets[target_bucket].key = key;
//         buckets[target_bucket].indices.push_back(row_idx);
//         buckets[target_bucket].occupied = true;
//         buckets[home_bucket].neighborhood_info[offset] = true;  // set bit equivalent
//         ++size;
//     }

//     void Rehash(size_t new_capacity) {
//         std::vector<Bucket> old_buckets = std::move(buckets);
//         size_t old_capacity = capacity;

//         capacity = new_capacity;
//         buckets = std::vector<Bucket>(capacity);
//         size = 0;

//         for (const auto& old_bucket : old_buckets) {
//             if (!old_bucket.occupied)
//                 continue;
//             for (size_t idx : old_bucket.indices) {
//                 Insert(old_bucket.key, idx);
//             }
//         }
//     }

//     // Main Insert (with rehash triggers)
//     void Insert(const KeyT& key, size_t row_idx) {
//         if (double(size) / double(capacity) > LOAD_FACTOR) {
//             Rehash(capacity * 2);
//         }

//         size_t home_bucket = hash_value(key);

//         // check if key already exists
//         for (size_t i = 0; i < HOP_RANGE; ++i) {
//             size_t idx = (home_bucket + i) % capacity;
//             if (buckets[idx].occupied && buckets[idx].key == key) {
//                 buckets[idx].indices.push_back(row_idx);
//                 size++;
//                 return;
//             }
//         }

//         // find first free bucket
//         size_t free_bucket = home_bucket;
//         while (free_bucket < home_bucket + capacity && buckets[free_bucket % capacity].occupied)
//             ++free_bucket;

//         if (free_bucket - home_bucket >= capacity) {
//             Rehash(capacity * 2);
//             Insert(key, row_idx);
//             return;
//         }

//         size_t free_distance = (free_bucket + capacity - home_bucket) % capacity;
//         while (free_distance >= HOP_RANGE) {
//             bool moved = false;

//             for (int i = HOP_RANGE - 1; i > 0; --i) {
//                 size_t candidate = (free_bucket + capacity - i) % capacity;
//                 int bit = ctz(buckets[candidate].neighborhood_info);

//                 while (bit != -1 && bit < i) {
//                     size_t move_from = (candidate + bit) % capacity;
//                     size_t move_to = free_bucket % capacity;

//                     buckets[move_to] = std::move(buckets[move_from]);
//                     buckets[candidate].neighborhood_info[bit] = false;
//                     buckets[candidate].neighborhood_info[i] = true;

//                     // reset only moved bucket state
//                     for (int j = 0; j < 32; ++j)
//                         buckets[move_to].neighborhood_info[j] = false;

//                     buckets[move_from].occupied = false;
//                     buckets[move_from].indices.clear();
//                     // Do NOT reset move_from.neighborhood_info

//                     free_bucket = move_from;
//                     moved = true;
//                     break;
//                 }
//                 if (moved) break;
//             }

//             if (!moved) {
//                 Rehash(capacity * 2);
//                 Insert(key, row_idx);
//                 return;
//             }

//             free_distance = (free_bucket + capacity - home_bucket) % capacity;
//         }

//         insertInBucket(home_bucket, free_bucket % capacity, key, row_idx);
//     }

//     std::vector<size_t>* Search(const KeyT& key) {
//         size_t home_bucket = hash_value(key);

//         for (size_t i = 0; i < HOP_RANGE; ++i) {
//             size_t idx = (home_bucket + i) % capacity;
//             if (buckets[idx].occupied && buckets[idx].key == key) {
//                 return &(buckets[idx].indices);
//             }
//         }

//         return NULL;
//     }
// };


#pragma once
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <stdexcept>
#include <functional>

template <typename KeyT>
class HopscotchHashTable {
public:
    struct Bucket {
        KeyT key{};
        std::vector<size_t> indices;
        bool neighborhood_info[32] = {false};  // which offsets are occupied
        bool occupied = false;

        int next_move_offset = -1;  // smallest active offset (or -1 if none)
    };

    size_t capacity = 64;
    std::vector<Bucket> buckets = std::vector<Bucket>(capacity);
    const size_t HOP_RANGE = 16;
    size_t size = 0;
    const double LOAD_FACTOR = 0.75;

    // --- Helpers ----------------------------------------------------

    size_t hash_value(const KeyT& key) const {
        return std::hash<KeyT>{}(key) % capacity;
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
        // updateNextMoveOffset(bucket_idx);
        if(value) {
            if(buckets[bucket_idx].next_move_offset == -1 || static_cast<size_t>(buckets[bucket_idx].next_move_offset) > offset) {
                buckets[bucket_idx].next_move_offset = static_cast<int>(offset);
            }
        } else {
            if(buckets[bucket_idx].next_move_offset == static_cast<int>(offset)) {
                updateNextMoveOffset(bucket_idx);
            }
        }
    }

    // --- Core insertion into target bucket --------------------------

    void insertInBucket(size_t home_bucket, size_t target_bucket, const KeyT& key, size_t row_idx) {
        size_t offset = (target_bucket + capacity - home_bucket) % capacity;
        if (offset >= HOP_RANGE)
            throw std::runtime_error("Offset beyond neighborhood range");

        Bucket& tgt = buckets[target_bucket];
        tgt.key = key;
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

        size_t home_bucket = hash_value(key);

        // check if key already exists within hop range
        for (size_t i = 0; i < HOP_RANGE; ++i) {
            size_t idx = (home_bucket + i) % capacity;
            if (buckets[idx].occupied && buckets[idx].key == key) {
                buckets[idx].indices.push_back(row_idx);
                ++size;
                return;
            }
        }

        // find first free bucket
        size_t free_bucket = home_bucket;
        while (free_bucket < home_bucket + capacity && buckets[free_bucket % capacity].occupied)
            ++free_bucket;
        

        if (free_bucket - home_bucket >= capacity) {
            Rehash(capacity * 2);
            Insert(key, row_idx);
            return;
        }

        size_t free_distance = (free_bucket + capacity - home_bucket) % capacity;
        while (free_distance >= HOP_RANGE) {
            bool moved = false;

            for (int i = static_cast<int>(HOP_RANGE) - 1; i > 0; --i) {
                size_t candidate = (free_bucket + capacity - i) % capacity;
                int bit = buckets[candidate].next_move_offset;

                // If no available move candidate in this neighborhood, skip
                if (bit == -1 || bit >= i)
                    continue;

                // Move from candidate+bit -> free_bucket
                size_t move_from = (candidate + bit) % capacity;
                size_t move_to = free_bucket % capacity;

                buckets[move_to] = std::move(buckets[move_from]);

                // Update candidate neighborhood info
                setNeighborhoodBit(candidate, bit, false);
                setNeighborhoodBit(candidate, i, true);

                // Reset moved bucket’s neighborhood info
                for (int j = 0; j < 32; ++j)
                    buckets[move_to].neighborhood_info[j] = false;

                buckets[move_to].next_move_offset = -1;

                // Clear old bucket
                buckets[move_from].occupied = false;
                buckets[move_from].indices.clear();
                // for (int j = 0; j < 32; ++j)
                //     buckets[move_from].neighborhood_info[j] = false;
                // buckets[move_from].next_move_offset = -1;

                free_bucket = move_from;
                moved = true;
                break;
            }

            if (!moved) {
                Rehash(capacity * 2);
                Insert(key, row_idx);
                return;
            }

            free_distance = (free_bucket + capacity - home_bucket) % capacity;
        }

        insertInBucket(home_bucket, free_bucket % capacity, key, row_idx);
    }

    // --- Search -----------------------------------------------------

    std::vector<size_t>* Search(const KeyT& key) {
        size_t home_bucket = hash_value(key);
        for (size_t i = 0; i < HOP_RANGE; ++i) {
            size_t idx = (home_bucket + i) % capacity;
            if (buckets[idx].occupied && buckets[idx].key == key)
                return &(buckets[idx].indices);
        }
        return nullptr;
    }
};
