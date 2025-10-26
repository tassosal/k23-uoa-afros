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

    // place a key into a specific bucket and update neighborhood_info ===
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
            buckets[target_bucket].indices.push_back(row_idx);
            buckets[target_bucket].occupied = true;

            // update home bucket's neighborhood_info bitmask
            buckets[home_bucket].neighborhood_info |= (1u << offset);

            ++size;
        }

        void Insert(const KeyT& key, size_t row_idx) {
            void Insert(const KeyT& key, size_t row_idx) {
        size_t home_bucket = hash_value(key);

        // Αν υπάρχει ήδη το key — απλώς προσθέτουμε το row_idx
        size_t base = home_bucket;
        for (size_t i = 0; i < HOP_RANGE; ++i) {
            size_t idx = (base + i) % capacity;
            if (buckets[idx].occupied && buckets[idx].key == key) {
                buckets[idx].indices.push_back(row_idx);
                return;
            }
        }

        // Βήμα 2: Βρίσκουμε την πρώτη κενή θέση
        size_t free_bucket = home_bucket;
        while (free_bucket < home_bucket + capacity && buckets[free_bucket % capacity].occupied)
            ++free_bucket;

        if (free_bucket - home_bucket >= capacity) {
            throw std::runtime_error("Hash table full – rehash needed");
        }

        // Αν η κενή θέση είναι πολύ μακριά
        size_t free_distance = (free_bucket + capacity - home_bucket) % capacity;
        while (free_distance >= HOP_RANGE) {
            bool moved = false;

            // Αναζητούμε κάποιον κάδο μέσα στο HOP_RANGE του free_bucket που μπορούμε να μετακινήσουμε
            for (int i = HOP_RANGE - 1; i > 0; --i) {
                size_t candidate = (free_bucket + capacity - i) % capacity;
                uint32_t info = buckets[candidate].neighborhood_info;

                // Ελέγχουμε αν υπάρχει κάποιο στοιχείο που μπορούμε να μετακινήσουμε
                int bit = ctz(info);
                while (bit != -1 && bit < i) {
                    size_t move_from = (candidate + bit) % capacity;
                    size_t move_to = free_bucket % capacity;

                    // Μετακινούμε το στοιχείο
                    buckets[move_to] = std::move(buckets[move_from]);

                    // Ενημερώνουμε τα neighborhood bitmasks
                    buckets[candidate].neighborhood_info &= ~(1u << bit); // κατεβάζουμε το παλιό bit
                    buckets[candidate].neighborhood_info |= (1u << i);    // ανεβάζουμε το νέο bit

                    free_bucket = move_from;
                    moved = true;
                    break;
                }

                if (moved)
                    break;
            }

            if (!moved) {
                throw std::runtime_error("Unable to relocate any bucket – rehash needed");
            }

            free_distance = (free_bucket + capacity - home_bucket) % capacity;
        }

        // Βήμα 4: Τοποθέτηση του στοιχείου
        insertInBucket(home_bucket, free_bucket % capacity, key, row_idx);
    }

    }

    void hash_value(const KeyT& key) {
        return std::hash<KeyT>{}(key) % capacity;
    }

private:
    // we’ll add storage & other fields later steps
};