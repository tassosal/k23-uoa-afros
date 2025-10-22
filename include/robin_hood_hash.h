#pragma once
#include <vector>
#include <cstddef>
#include <utility>
#include <functional>
#include <stdexcept>

// Robin Hood Hash Table template class
// Supports multiple values per key (stored in indices vector)
// Uses incremental rehashing when load factor exceeds ~0.75
template <typename KeyT>
class RobinHoodHashTable {
public:
    struct Bucket {
        KeyT key;
        std::vector<size_t> indices;
        size_t psl = 0;
        bool occupied = false;
    };

    explicit RobinHoodHashTable(size_t capacity = 1 << 16)
        : capacity_(capacity), size_(0), buckets_(capacity),
          rehash_in_progress_(false), rehash_pos_(0) {}

    // Insert a key with its row index
    void insert(const KeyT& key, size_t row_idx) {
        trigger_rehash();
        incremental_rehash_step(); // do a bit of rehashing each insert

        insert_into_table(key, row_idx, buckets_, capacity_);

        // If rehashing is ongoing, also move a few buckets from the old table
        incremental_rehash_step();
    }

    // Lookup a key and return pointer to its indices vector (or nullptr if not found)
    std::vector<size_t>* lookup(const KeyT& key) {
        // Search in both old and new tables if rehashing
        auto* res = lookup_in_table(key, buckets_, capacity_);
        if (res) return res;

        if (rehash_in_progress_) {
            return lookup_in_table(key, old_buckets_, old_capacity_);
        }

        return nullptr;
    }

private:
    // Perform insertion into a given bucket array
    void insert_into_table(const KeyT& key, size_t row_idx,
                           std::vector<Bucket>& table, size_t cap) {
        size_t idx = std::hash<KeyT>{}(key) % cap;
        size_t psl = 0;
        Bucket new_bucket{key, {row_idx}, psl, true};

        while (true) {
            auto& current = table[idx];
            if (!current.occupied) {
                table[idx] = new_bucket;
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
            ++idx;
            ++psl;
            if (idx >= cap) idx = 0;
            new_bucket.psl = psl;
        }
    }

    // Lookup helper for a given table
    std::vector<size_t>* lookup_in_table(const KeyT& key,
                                         std::vector<Bucket>& table,
                                         size_t cap) {
        size_t idx = std::hash<KeyT>{}(key) % cap;
        size_t psl = 0;

        while (true) {
            auto& current = table[idx];
            if (!current.occupied) return nullptr;
            if (current.key == key) return &current.indices;
            if (psl > current.psl) return nullptr;
            ++idx;
            ++psl;
            if (idx >= cap) idx = 0;
        }
    }

    // Trigger rehashing if load factor exceeds 0.75
    void trigger_rehash() {
        if (!rehash_in_progress_ && size_ >= capacity_ * 0.75) {
            rehash_in_progress_ = true;
            old_buckets_ = std::move(buckets_);
            old_capacity_ = capacity_;
            capacity_ *= 2;
            buckets_ = std::vector<Bucket>(capacity_);
            rehash_pos_ = 0;
        }
    }

    // Move a few buckets per insert to gradually complete rehashing
    void incremental_rehash_step(size_t step_size = 8) {
        if (!rehash_in_progress_) return;

        size_t moved = 0;
        while (moved < step_size && rehash_pos_ < old_capacity_) {
            auto& bucket = old_buckets_[rehash_pos_];
            if (bucket.occupied) {
                for (auto idx : bucket.indices)
                    insert_into_table(bucket.key, idx, buckets_, capacity_);
                bucket.occupied = false;
            }
            ++rehash_pos_;
            ++moved;
        }

        // Finish rehash
        if (rehash_pos_ >= old_capacity_) {
            old_buckets_.clear();
            old_buckets_.shrink_to_fit();
            rehash_in_progress_ = false;
        }
    }

private:
    size_t capacity_;
    size_t size_;
    std::vector<Bucket> buckets_;

    // incremental rehashing state
    bool rehash_in_progress_;
    size_t rehash_pos_;
    std::vector<Bucket> old_buckets_;
    size_t old_capacity_;
};


