#pragma once
#include <vector>
#include <cstddef>
#include <utility>
#include <functional>
#include <stdexcept>

// Robin Hood Hash Table template class
// Supports multiple values per key (stored in indices vector)
template <typename KeyT>
class RobinHoodHashTable {
public:
    // Bucket structure to store key, indices, probe sequence length (PSL) and occupancy
    struct Bucket {
        KeyT key;                   // Key stored in this bucket
        std::vector<size_t> indices; // All row indices associated with this key
        size_t psl = 0;             // Probe Sequence Length (distance from ideal position)
        bool occupied = false;      // Whether this bucket is occupied
    };

    // Constructor with optional capacity (default 2^16)
    explicit RobinHoodHashTable(size_t capacity = 1 << 16)
        : capacity_(capacity), size_(0), buckets_(capacity) {}

    // Insert a key with its row index
    void insert(const KeyT& key, size_t row_idx) {
        size_t idx = hash(key); // Compute initial bucket index using hash
        size_t psl = 0;         // Track how far we've probed

        // Create a new bucket for insertion
        Bucket new_bucket{key, {row_idx}, psl, true};

        while (true) {
            auto& current = buckets_[idx];

            // If the bucket is empty, place the new key here
            if (!current.occupied) {
                buckets_[idx] = new_bucket;
                ++size_;
                return;
            }

            // If the key already exists, append the row index
            if (current.key == key) {
                current.indices.push_back(row_idx);
                return;
            }

            // Robin Hood condition: if new bucket has higher PSL, swap with current
            if (psl > current.psl) {
                std::swap(new_bucket, current);
            }

            // Move to next bucket (linear probing)
            ++idx;
            ++psl;
            if (idx >= capacity_) idx = 0; // Wrap-around at end of table

            new_bucket.psl = psl; // Update PSL for the next probe
        }
    }

    // Lookup a key and return pointer to its indices vector (or nullptr if not found)
    std::vector<size_t>* lookup(const KeyT& key) {
        size_t idx = hash(key); // Start at hashed index
        size_t psl = 0;         // Track probe sequence length

        while (true) {
            auto& current = buckets_[idx];

            // If we hit an empty bucket, key does not exist
            if (!current.occupied) return nullptr;

            // Key found, return pointer to indices vector
            if (current.key == key) return &current.indices;

            // If PSL exceeds current bucket PSL, key is not in table
            if (psl > current.psl) return nullptr;

            // Move to next bucket (linear probing)
            ++idx;
            ++psl;
            if (idx >= capacity_) idx = 0; // Wrap-around
        }
    }

private:
    // Hash function using std::hash, modulo table capacity
    size_t hash(const KeyT& key) const {
        return std::hash<KeyT>{}(key) % capacity_;
    }

    size_t capacity_;          // Total number of buckets in the table
    size_t size_;              // Current number of occupied buckets
    std::vector<Bucket> buckets_; // Vector storing all buckets
};
