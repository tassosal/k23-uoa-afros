#pragma once
#include <vector>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <functional>

using namespace std;

template <typename KeyT>
class HopscotchHashTable {
public:
    static constexpr size_t HOP_RANGE = 16;      // Max neighborhood distance
    static constexpr double LOAD_FACTOR = 0.5;   // Rehash threshold (50%)

    struct Bucket {
        KeyT key;
        size_t hash = 0;                        
        vector<size_t> indices;             // multiple rows can share a key
        bitset<HOP_RANGE> neighborhood_info; // bitmask of occupied positions within hop_range (0..15)
        bool occupied = false;
    };

    size_t capacity;// = 1 << 16;                   // always a power of two (65,536)
    size_t mask = capacity - 1;                  // used for bitwise index wrapping
    vector<Bucket> buckets = vector<Bucket>(capacity);
    size_t size = 0;

    HopscotchHashTable(size_t cap = 1 << 16)
        : capacity(cap) {}

    // Hash function for the key
    inline size_t hash_value(const KeyT& key) const  {
        return hash<KeyT>{}(key);
    }

    // Compute index modulo capacity using bitwise AND
    inline size_t idx(size_t i) const  {
        return i & mask;
    }

    // Compute circular distance (mod capacity)
    inline size_t distance(size_t from, size_t to) const  {
        return (to - from) & mask;
    }

    // Set or clear a bit in the neighborhood mask
    inline void setNeighborhoodBit(size_t bucket_idx, size_t offset, bool value)  {
        if (offset >= HOP_RANGE) 
            return;

        buckets[bucket_idx].neighborhood_info[offset] = value;
    }


    // Expand the table and reinsert all existing elements
    void Rehash(size_t new_capacity) {
        vector<Bucket> old_buckets = move(buckets);
        capacity = new_capacity;
        mask = capacity - 1;              
        buckets = vector<Bucket>(capacity);
        size = 0;

        // Reinsert every existing element
        for (const auto& old_bucket : old_buckets) {
            if (!old_bucket.occupied)
                continue;
            for (size_t idx : old_bucket.indices) {
                Insert(old_bucket.key, idx);
            }
        }
    }

    // Place a key/value pair into a specific target bucket
    inline bool insertInBucket(size_t home_bucket, size_t target_bucket, const KeyT& key, size_t hash, size_t row_idx) {
        size_t offset = distance(home_bucket, target_bucket);

        // If offset exceeds neighborhood range, return false
        if (offset >= HOP_RANGE){
            return false;
        }

        Bucket& tgt = buckets[target_bucket];
        tgt.key = key;
        tgt.hash = hash;
        tgt.indices.push_back(row_idx);
        tgt.occupied = true;

        // Mark the bit representing this offset in the home bucket
        setNeighborhoodBit(home_bucket, offset, true);
        size++;
        return true;
    }

    // Main insertion routine
    void Insert(const KeyT& key, size_t row_idx) {
        // Rehash if load factor exceeded
        if (double(size) / double(capacity) > LOAD_FACTOR) {
            Rehash(capacity * 2);
        }

        size_t hash = hash_value(key);
        size_t home_bucket = hash & mask; 

        // Check if key already exists within hop range
        for (size_t i = 0; i < HOP_RANGE; ++i) {
            size_t index = idx(home_bucket + i); 
            Bucket& cur_bucket = buckets[index];

            if (cur_bucket.occupied && cur_bucket.hash == hash && cur_bucket.key == key) {
                cur_bucket.indices.push_back(row_idx);
                size++;
                return;
            }
        }

        // Find first empty slot
        size_t free_bucket = home_bucket;
        while (buckets[idx(free_bucket)].occupied) {

            free_bucket++;
            
            if (distance(home_bucket, free_bucket) >= HOP_RANGE * HOP_RANGE) { // Cannot find a free bucket within reasonable distance (impossible to find a movable entry further away than HOP_RANGE * HOP_RANGE)
                Rehash(capacity * 2);
                Insert(key, row_idx);
                return;
            }
        }

        // Try to bring free bucket into hop range
        bool moved = false;
        while (distance(home_bucket, free_bucket) >= HOP_RANGE) {
            moved = false; 

            // Try to move an entry within the HOP_RANGE closer to free space
            for (int i = static_cast<int>(HOP_RANGE) - 1; i > 0; --i) {
                size_t candidate = idx(free_bucket - i); // Candidate bucket to check (backward from free_bucket)
                
                // Find the nearest set bit (smallest offset) in this candidate’s neighborhood
                int bit = -1;
                for (size_t j = 0; j < HOP_RANGE; ++j) {
                    if (buckets[candidate].neighborhood_info[j]) {
                        bit = static_cast<int>(j);
                        break;  // nearest entry found
                    }
                }

                // Skip this candidate if it has no entries (bit == -1)
                // or its nearest entry is too far to move safely (bit >= i) (entry would be moved forward beyond its allqowed neighborhood)
                if (bit == -1 || bit >= i)
                    continue;

                size_t move_from = idx(candidate + bit);
                size_t move_to = idx(free_bucket);

                // Move the bucket entry
                buckets[move_to] = move(buckets[move_from]);

                // Update bitmasks for neighborhood tracking
                setNeighborhoodBit(candidate, bit, false);
                setNeighborhoodBit(candidate, i, true);

                // Reset moved-to bucket's neighborhood info
                buckets[move_to].neighborhood_info.reset();

                // Clear moved-from bucket's state
                buckets[move_from].occupied = false;
                buckets[move_from].indices.clear();
                buckets[move_from].neighborhood_info.reset();

                // New free position becomes the old one
                free_bucket = move_from;
                moved = true;
                break;
            }

            if (!moved) {
                // Couldn't find a movable candidate → rehash and retry
                Rehash(capacity * 2);
                Insert(key, row_idx);
                return;
            }
        }

        // Insert into the free bucket now within hop range
        bool inserted = insertInBucket(home_bucket, idx(free_bucket), key, hash, row_idx);
        if (!inserted) {
            printf("Failed to insert into bucket within hop range");
        }
    }

    // Lookup operation
    vector<size_t>* Search(const KeyT& key) {
        size_t hash = hash_value(key);
        size_t home_bucket = hash & mask;
        for (size_t i = 0; i < HOP_RANGE; ++i) {
            size_t index = idx(home_bucket + i);
            Bucket& b = buckets[index];
            if (b.occupied && b.hash == hash && b.key == key)
                return &(b.indices);
        }
        return nullptr;
    }
};
