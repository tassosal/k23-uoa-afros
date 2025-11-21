// #pragma once
// #include <vector>
// #include <cstddef>
// #include <cstdint>
// #include <functional>
// #include <utility>
// #include <stdexcept>

// using namespace std;

// template <typename KeyT>
// class CuckooHashTable {
// public:
//     static constexpr double LOAD_FACTOR = 0.5;  // Maximum allowed load factor before rehashing

//     // Each bucket stores a key and all row indices associated with that key
//     struct Bucket {
//         KeyT key{};
//         vector<size_t> indices;  // List of row indices for duplicate keys
//         bool occupied = false;   // Marks whether this bucket is in use
//     };

//     size_t capacity = 1 << 16;   // Initial table size (power of two improves hashing)
//     vector<Bucket> Table1;       // First hash table
//     vector<Bucket> Table2;       // Second hash table
//     size_t size = 0;             // Number of filled buckets across both tables

//     // Constructor: initializes both tables with empty buckets
//     CuckooHashTable() : Table1(capacity), Table2(capacity) {}

//     // Primary hash function (fast bitmask instead of modulo)
//     inline size_t h1(const KeyT& key) const {
//         return hash<KeyT>{}(key) & (capacity - 1);
//     }

//     // Secondary hash function with additional mixing to reduce collisions
//     inline size_t h2(const KeyT& key) const {
//         size_t h = hash<KeyT>{}(key);
//         h ^= (h >> 17);
//         h *= 0xed5ad4bbU;
//         h ^= (h >> 11);
//         h *= 0xac4c1b51U;
//         h ^= (h >> 15);
//         return h & (capacity - 1);
//     }
    
//     // Check whether current load factor exceeds threshold
//     inline bool loadFactorExceeded() const {
//         // Total number of slots is 2 * capacity (Table1 + Table2)
//         return double(size) / double(2 * capacity) > LOAD_FACTOR;
//     }

//     // Doubles the table capacity and reinserts all keys
//     void Rehash(size_t new_capacity) {
//         vector<Bucket> old_Table1 = move(Table1);
//         vector<Bucket> old_Table2 = move(Table2);

//         capacity = new_capacity;
//         Table1 = vector<Bucket>(capacity);
//         Table2 = vector<Bucket>(capacity);
//         size = 0;

//         // Reinsert all buckets found in Table1
//         for (auto& b : old_Table1) {
//             if (!b.occupied)
//                 continue;
//             for (auto idx : b.indices)
//                 Insert(b.key, idx);
//         }
//         // Reinsert all buckets found in Table2
//         for (auto& b : old_Table2) {
//             if (!b.occupied) 
//                 continue;
//             for (auto idx : b.indices)
//                 Insert(b.key, idx);
//         }
//     }

//     // Core cuckoo-placement method. Attempts to place (key, indices)
//     // while evicting existing keys if necessary.
//     bool placeKey(KeyT& key, vector<size_t>& indices, size_t* displacements_counter = nullptr) {
//         if (!displacements_counter)
//             return false;

//         // Limit number of allowed displacements to avoid infinite loops
//         while (*displacements_counter < max(size_t(1), this->size)) {
//             size_t pos1 = h1(key);

//             // Try Table1 first
//             if (!Table1[pos1].occupied) {
//                 Table1[pos1].key = key;
//                 Table1[pos1].indices = indices;
//                 Table1[pos1].occupied = true;
//                 size++;
//                 *displacements_counter = 0;
//                 return true;
//             }

//             // Merge indices if same key already present in Table1
//             if (Table1[pos1].key == key) {
//                 Table1[pos1].indices.insert(Table1[pos1].indices.end(),
//                                             indices.begin(), indices.end());
//                 *displacements_counter = 0;
//                 return true;
//             }

//             // Evict occupant from Table1
//             Bucket displaced = move(Table1[pos1]);
//             Table1[pos1].key = key;
//             Table1[pos1].indices = indices;
//             Table1[pos1].occupied = true;

//             // The displaced key is the new target to reinsert
//             key = displaced.key;
//             indices = displaced.indices;
//             (*displacements_counter)++;

//             // Now try Table2
//             size_t pos2 = h2(key);
//             if (!Table2[pos2].occupied) {
//                 Table2[pos2].key = key;
//                 Table2[pos2].indices = indices;
//                 Table2[pos2].occupied = true;
//                 size++;
//                 *displacements_counter = 0;
//                 return true;
//             }

//             // Merge if key already present in Table2
//             if (Table2[pos2].key == key) {
//                 Table2[pos2].indices.insert(Table2[pos2].indices.end(),
//                                             indices.begin(), indices.end());
//                 *displacements_counter = 0;
//                 return true;
//             }

//             // Evict from Table2 and continue the cuckoo cycle
//             displaced = move(Table2[pos2]);
//             Table2[pos2].key = key;
//             Table2[pos2].indices = indices;
//             Table2[pos2].occupied = true;

//             key = displaced.key;
//             indices = displaced.indices;
//             (*displacements_counter)++;
//         }

//         // Too many displacements indicates a cycle, placement failed
//         *displacements_counter = 0;
//         return false;
//     }

//     // Insert a key-index pair into the cuckoo hash table
//     void Insert(const KeyT& key, size_t idx) {

//         // If key already exists, simply push the new index
//         auto* exists = Search(key);
//         if (exists) {
//             exists->push_back(idx);
//             return;
//         }

//         // Grow table if too full
//         if (loadFactorExceeded()){
//             Rehash(capacity * 2);
//         }

//         size_t counter = 0;
//         KeyT temp_key = key;
//         vector<size_t> temp_indices{idx};

//         // Attempt cuckoo insertion; rehash if a displacement loop is detected
//         while (!placeKey(temp_key, temp_indices, &counter)) {
//             Rehash(capacity * 2);
//             counter = 0;
//         }
//     }

//     // Search for an existing key, returning pointer to its index list
//     vector<size_t>* Search(const KeyT& key) {
//         size_t pos1 = h1(key);
//         if (Table1[pos1].occupied && Table1[pos1].key == key)
//             return &Table1[pos1].indices;

//         size_t pos2 = h2(key);
//         if (Table2[pos2].occupied && Table2[pos2].key == key)
//             return &Table2[pos2].indices;

//         return nullptr;  // not found
//     }

// };
