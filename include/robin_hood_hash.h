#pragma once
#include <vector>
#include <cstddef>
#include <utility>
#include <functional>
#include <stdexcept>
#include <type_traits>

// Robin Hood Hash Table
template <typename KeyT>
class RobinHoodHashTable {
public:
    // Each bucket stores a key, its associated row indices, and metadata
    struct Bucket {
        KeyT key;                     // Stored key
        std::vector<size_t> indices;  // List of row indices sharing this key
        uint32_t psl = 0;             // Probe sequence length (distance from ideal slot)
        bool occupied = false;        // True if this bucket is currently used
    };

    // Constructor initializes the table with given capacity (default = 2^16)
    explicit RobinHoodHashTable(size_t capacity = 1 << 16)
        : capacity(capacity),
          size(0),
          buckets(capacity),
          hasher() {}

    // Insert operation
    // Inserts a key-row index pair into the hash table.
    // If the key already exists, the index is appended to its vector.
    // Otherwise, a new bucket is inserted using the Robin Hood scheme.
    inline void insert(const KeyT& key, size_t row_idx) {
        trigger_rehash(); // Check if rehashing is needed before inserting
        insert_into_table(key, row_idx, buckets, capacity);
    }

    // Lookup operation
    // Returns a pointer to the vector of indices associated with the key or nullptr if the key is not found.
    inline std::vector<size_t>* lookup(const KeyT& key) {
        return lookup_in_table(key, buckets, capacity);
    }

private:
    // Internal insertion helper
    // Inserts a key-index pair into the specified table (used for rehashing).
    // Implements Robin Hood hashing:
    //  Each key keeps track of how far it is from its ideal position (PSL)
    //  When a new key encounters one with a smaller PSL, they swap places
    inline void insert_into_table(const KeyT& key, size_t row_idx,
                                  std::vector<Bucket>& table, size_t cap) {
        size_t mask = cap - 1;                  // Bitmask for wrapping around
        size_t idx = hasher(key) & mask;       // Initial index based on hash
        uint32_t psl = 0;                       // Probe sequence length starts at 0

        // Create a new bucket for this key
        Bucket new_bucket{key, {}, psl, true};
        new_bucket.indices.reserve(4);          // Reserve space for small duplicates
        new_bucket.indices.push_back(row_idx);  // Store the first row index

        // Main Robin Hood insertion loop
        while (true) {
            auto& current = table[idx]; // Reference to current bucket slot

            // Empty slot found → insert new bucket here
            if (!current.occupied) {
                table[idx] = std::move(new_bucket);
                ++size;
                return;
            }

            // If the same key already exists, just append the index
            if (current.key == key) {
                current.indices.push_back(row_idx);
                return;
            }

            // Robin Hood condition: if our PSL > current bucket’s PSL, swap
            if (psl > current.psl) {
                std::swap(new_bucket, current);
            }

            // Continue probing (move to next index)
            ++psl;
            idx = (idx + 1) & mask; // Bitmask wrapping (faster than modulo)
            new_bucket.psl = psl;   // Update probe distance
        }
    }

    // Internal lookup helper
    // Searches for a key in the given table
    // Returns pointer to its indices vector if found, otherwise null
    inline std::vector<size_t>* lookup_in_table(const KeyT& key,
                                                std::vector<Bucket>& table,
                                                size_t cap) {
        size_t mask = cap - 1;
        size_t idx = hasher(key) & mask;
        uint32_t psl = 0;

        // Probe linearly until we either find the key or exceed PSL bounds
        while (true) {
            auto& current = table[idx];

            // Empty bucket → key not found
            if (!current.occupied) 
                return nullptr;

            // Key match → return pointer to stored indices
            if (current.key == key) 
                return &current.indices;

            // Robin Hood termination condition:
            // if our PSL exceeds the current bucket's PSL, key cannot exist
            if (psl > current.psl) 
                return nullptr;

            // Continue probing
            ++psl;
            idx = (idx + 1) & mask;
        }
    }

    // Rehash trigger and process
    // When load factor exceeds 0.5, doubles capacity and reinserts all entries.
    // Ensures good runtime and avoids long probe sequences.
    inline void trigger_rehash() {
        // Check if current load factor exceeds threshold
        if (size < capacity * 0.5) 
            return;

        size_t new_capacity = capacity * 2;
        std::vector<Bucket> new_table(new_capacity);

        // Reinsert all existing buckets into the new larger table
        for (auto& bucket : buckets) {
            if (bucket.occupied) {
                for (auto idx : bucket.indices)
                    insert_into_table(bucket.key, idx, new_table, new_capacity);
            }
        }

        // Replace old table with new one
        buckets.swap(new_table);
        capacity = new_capacity;
    }

private:
    size_t capacity;                // Current table capacity (always power of two)
    size_t size;                    // Number of occupied buckets
    std::vector<Bucket> buckets;    // Main storage array for all buckets
    std::hash<KeyT> hasher;         // Hash function object (cached for reuse)
};
