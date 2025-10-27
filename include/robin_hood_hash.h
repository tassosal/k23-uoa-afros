#pragma once
#include <vector>
#include <cstddef>
#include <utility>
#include <functional>
#include <stdexcept>
#include <type_traits>

// Robin Hood Hash Table
// Supports multiple values per key (stored in indices vector)
// Performs full rehash when load factor exceeds ~0.55
// Uses bit masking (since capacity is power of two) for faster probing
template <typename KeyT>
class RobinHoodHashTable {
public:
    struct Bucket {
        KeyT key;
        std::vector<size_t> indices;
        uint32_t psl = 0;
        bool occupied = false;
    };

    explicit RobinHoodHashTable(size_t capacity = 1 << 16)
        : capacity_(capacity),
          size_(0),
          buckets_(capacity),
          hasher_() {}

    // Inline insert for speed
    inline void insert(const KeyT& key, size_t row_idx) {
        trigger_rehash();
        insert_into_table(key, row_idx, buckets_, capacity_);
    }

    
    // Inline lookup
    inline std::vector<size_t>* lookup(const KeyT& key) {
        return lookup_in_table(key, buckets_, capacity_);
    }

private:
    // Insert key-index pair into given bucket array
    inline void insert_into_table(const KeyT& key, size_t row_idx,
                                  std::vector<Bucket>& table, size_t cap) {
        size_t mask = cap - 1;
        size_t idx = hasher_(key) & mask;
        uint32_t psl = 0;

        Bucket new_bucket{key, {}, psl, true};
        new_bucket.indices.reserve(4);  // pre-reserve to avoid reallocs
        new_bucket.indices.push_back(row_idx);

        while (true) {
            auto& current = table[idx];
            if (!current.occupied) {
                table[idx] = std::move(new_bucket);
                ++size_;
                return;
            }
            if (current.key == key) {
                current.indices.push_back(row_idx);
                return;
            }
            if (psl > current.psl) {
                std::swap(new_bucket, current);
            }
            ++psl;
            idx = (idx + 1) & mask; // bit mask wrapping (faster than modulo)
            new_bucket.psl = psl;
        }
    }

    // Lookup helper for a given table
    inline std::vector<size_t>* lookup_in_table(const KeyT& key,
                                                std::vector<Bucket>& table,
                                                size_t cap) {
        size_t mask = cap - 1;
        size_t idx = hasher_(key) & mask;
        uint32_t psl = 0;

        while (true) {
            auto& current = table[idx];
            if (!current.occupied) return nullptr;
            if (current.key == key) return &current.indices;
            if (psl > current.psl) return nullptr;
            ++psl;
            idx = (idx + 1) & mask;
        }
    }

    // Trigger rehashing if load factor exceeds 0.55 for faster runtime
    inline void trigger_rehash() {
        if (size_ < capacity_ * 0.55) return;

        size_t new_capacity = capacity_ * 2;
        std::vector<Bucket> new_table(new_capacity);

        for (auto& bucket : buckets_) {
            if (bucket.occupied) {
                for (auto idx : bucket.indices)
                    insert_into_table(bucket.key, idx, new_table, new_capacity);
            }
        }

        buckets_.swap(new_table);
        capacity_ = new_capacity;
    }

private:
    size_t capacity_;
    size_t size_;
    std::vector<Bucket> buckets_;
    std::hash<KeyT> hasher_; // Reuse hasher instead of constructing per call
};

