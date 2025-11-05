#pragma once
#include <vector>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <utility>
#include <stdexcept>

using namespace std;

template <typename KeyT>
class CuckooHashTable {
public:
    static constexpr double LOAD_FACTOR = 0.5;

    // Each bucket stores a key and all its row indices
    struct Bucket {
        KeyT key{};
        vector<size_t> indices;
        bool occupied = false;
    };

    size_t capacity = 1 << 16;  // initial power-of-two capacity
    vector<Bucket> Table1;      // first hash table
    vector<Bucket> Table2;      // second hash table
    size_t size = 0;            // total number of occupied buckets

    // Default constructor initializes both tables
    CuckooHashTable() : Table1(capacity), Table2(capacity) {}

    // Primary hash
    inline size_t h1(const KeyT& key) const {
        return hash<KeyT>{}(key) & (capacity - 1);
    }

    // Secondary hash (uses different mixing)
    inline size_t h2(const KeyT& key) const {
        size_t h = hash<KeyT>{}(key);
        h ^= (h >> 17);
        h *= 0xed5ad4bbU;
        h ^= (h >> 11);
        h *= 0xac4c1b51U;
        h ^= (h >> 15);
        return h & (capacity - 1);
    }

    // Check if load factor exceeds limit
    inline bool loadFactorExceeded() const {
        return double(size) / double(2 * capacity) > LOAD_FACTOR;
    }

    // Rebuilds the table with larger capacity
    void Rehash(size_t new_capacity) {
        vector<Bucket> old_Table1 = move(Table1);
        vector<Bucket> old_Table2 = move(Table2);

        capacity = new_capacity;
        Table1 = vector<Bucket>(capacity);
        Table2 = vector<Bucket>(capacity);
        size = 0;

        // Reinsert all existing elements
        for (auto& b : old_Table1) {
            if (!b.occupied)
                continue;
            for (auto idx : b.indices)
                Insert(b.key, idx);
        }
        for (auto& b : old_Table2) {
            if (!b.occupied) 
                continue;
            for (auto idx : b.indices)
                Insert(b.key, idx);
        }
    }

    // Internal cuckoo placement routine
    bool placeKey(KeyT& key, vector<size_t>& indices, size_t* displacements_counter = nullptr) {
        if (!displacements_counter)
            return false;

        while (*displacements_counter < max(size_t(1), this->size)) {
            size_t pos1 = h1(key);

            // Try to place in Table1
            if (!Table1[pos1].occupied) {
                Table1[pos1].key = key;
                Table1[pos1].indices = indices;
                Table1[pos1].occupied = true;
                size++;
                *displacements_counter = 0;
                return true;
            }

            // Merge if same key already exists
            if (Table1[pos1].key == key) {
                Table1[pos1].indices.insert(
                    Table1[pos1].indices.end(), indices.begin(), indices.end());
                *displacements_counter = 0;
                return true;
            }

            // Evict the current occupant
            Bucket displaced = move(Table1[pos1]);
            Table1[pos1].key = key;
            Table1[pos1].indices = indices;
            Table1[pos1].occupied = true;

            key = displaced.key;
            indices = displaced.indices;
            (*displacements_counter)++;

            // Try Table2 next
            size_t pos2 = h2(key);
            if (!Table2[pos2].occupied) {
                Table2[pos2].key = key;
                Table2[pos2].indices = indices;
                Table2[pos2].occupied = true;
                size++;
                *displacements_counter = 0;
                return true;
            }

            // Merge if already present in Table2
            if (Table2[pos2].key == key) {
                Table2[pos2].indices.insert(Table2[pos2].indices.end(), indices.begin(), indices.end());
                *displacements_counter = 0;
                return true;
            }

            // Evict from Table2 and continue the cycle
            displaced = move(Table2[pos2]);
            Table2[pos2].key = key;
            Table2[pos2].indices = indices;
            Table2[pos2].occupied = true;

            key = displaced.key;
            indices = displaced.indices;
            (*displacements_counter)++;
        }

        *displacements_counter = 0;
        return false;
    }

    // Insert a key–index pair
    void Insert(const KeyT& key, size_t idx) {
        if (auto* existing = Search(key)) {
            existing->push_back(idx);
            return;
        }

        if (loadFactorExceeded())
            Rehash(capacity * 2);

        size_t counter = 0;
        KeyT temp_key = key;
        vector<size_t> temp_indices{idx};

        // Retry until successfully placed (rehash if needed)
        while (!placeKey(temp_key, temp_indices, &counter)) {
            Rehash(capacity * 2);
            counter = 0;
        }
    }

    // Search (mutable)
    vector<size_t>* Search(const KeyT& key) {
        size_t pos1 = h1(key);
        if (Table1[pos1].occupied && Table1[pos1].key == key)
            return &Table1[pos1].indices;

        size_t pos2 = h2(key);
        if (Table2[pos2].occupied && Table2[pos2].key == key)
            return &Table2[pos2].indices;

        return nullptr;
    }

    // Search (const)
    const vector<size_t>* Search(const KeyT& key) const {
        size_t pos1 = h1(key);
        if (Table1[pos1].occupied && Table1[pos1].key == key)
            return &Table1[pos1].indices;

        size_t pos2 = h2(key);
        if (Table2[pos2].occupied && Table2[pos2].key == key)
            return &Table2[pos2].indices;

        return nullptr;
    }

    // Remove a key from either table
    bool Remove(const KeyT& key) {
        size_t pos1 = h1(key);
        if (Table1[pos1].occupied && Table1[pos1].key == key) {
            Table1[pos1].occupied = false;
            Table1[pos1].indices.clear();
            --size;
            return true;
        }

        size_t pos2 = h2(key);
        if (Table2[pos2].occupied && Table2[pos2].key == key) {
            Table2[pos2].occupied = false;
            Table2[pos2].indices.clear();
            --size;
            return true;
        }

        return false;
    }

    // // Info methods
    // double LoadFactor() const { return double(size) / double(2 * capacity); }
    // size_t Size() const { return size; }
    // size_t Capacity() const { return 2 * capacity; }
};
