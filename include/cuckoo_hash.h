#pragma once
#include <vector>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <utility>

template <typename KeyT>
class CuckooHashTable {
public:
    using ValueT = std::vector<size_t>;

    static constexpr double LOAD_FACTOR = 0.5;
<<<<<<< HEAD
=======
    // static constexpr size_t MAX_DISPLACEMENTS = 500;
    // size_t displacements_counter = 0;
>>>>>>> 78c54531bd80c387147236092baeeef5d7720fc1

    struct Bucket {
        KeyT key{};
        ValueT value{};
        bool occupied = false;
    };

    size_t capacity = 1 << 16; 
    std::vector<Bucket> T1;
    std::vector<Bucket> T2;
    size_t size = 0;

    // ---- Constructor 
    CuckooHashTable() : T1(capacity), T2(capacity) {}



<<<<<<< HEAD
    // ---- Hash functions 
=======
    // ---- Hash functions ---------------------------------
>>>>>>> 78c54531bd80c387147236092baeeef5d7720fc1
    inline size_t h1(const KeyT& key) const {
        return std::hash<KeyT>{}(key) & (capacity - 1);
    }

    inline size_t h2(const KeyT& key) const {
        size_t h = std::hash<KeyT>{}(key);
        h ^= (h >> 17);
        h *= 0xed5ad4bbU;
        h ^= (h >> 11);
        h *= 0xac4c1b51U;
        h ^= (h >> 15);
        return h & (capacity - 1);
    }

    // ---- Helpers 
    inline bool loadFactorExceeded() const {
        return double(size) / double(2 * capacity) > LOAD_FACTOR;
    }

    // ---- Rehash 
    void Rehash(size_t new_capacity) {
        std::vector<Bucket> old_T1 = std::move(T1);
        std::vector<Bucket> old_T2 = std::move(T2);

        capacity = new_capacity;
        // T1.assign(capacity, Bucket{});
        // T2.assign(capacity, Bucket{});
        T1 = std::vector<Bucket>(capacity);
        T2 = std::vector<Bucket>(capacity);
        size = 0;

        for (auto& b : old_T1) {
            if (b.occupied) {
                for (auto idx : b.value)
                    Insert(b.key, idx);
            }
        }

        for (auto& b : old_T2) {
            if (b.occupied) {
                for (auto idx : b.value)
                    Insert(b.key, idx);
            }
        }
    }

<<<<<<< HEAD
    // ---- Core insertion 
    bool placeKey( KeyT& key, ValueT& value, size_t* displacements_counter = 0) {

        while(*displacements_counter < std::max(size_t(1), this->size)){
            size_t pos1 = h1(key);
            if (!T1[pos1].occupied) {
                T1[pos1].key = key;
                T1[pos1].value = value;
                T1[pos1].occupied = true;
                size++;
                *displacements_counter = 0;
                return true;
            }

            if (T1[pos1].key == key) {
                // append to existing
                T1[pos1].value.insert(T1[pos1].value.end(), value.begin(), value.end());
                *displacements_counter = 0;
                return true;
            }

            // displace occupant
            Bucket displaced = std::move(T1[pos1]);
            size--;
            (*displacements_counter) ++ ;
=======
   

    // ---- Core insertion (recursive cuckooing) -----------
    bool placeKey( KeyT& key, ValueT& value, size_t* displacements_counter = 0) {
        // printf("depth=%zu\n", depth);
        // printf("size=%zu\n", size);

        
        // if (depth >= std::max(size_t(1), this->size))
        //     return false; // cycle detected

        // if (*displacements_counter >= std::max(size_t(1), this->size)){
        //     *displacements_counter = 0;
        //     return false; // too many displacements, likely cycle
        // }

while(*displacements_counter < std::max(size_t(1), this->size)){
        size_t pos1 = h1(key);
        if (!T1[pos1].occupied) {
>>>>>>> 78c54531bd80c387147236092baeeef5d7720fc1
            T1[pos1].key = key;
            T1[pos1].value = value;
            T1[pos1].occupied = true;
            size++;
<<<<<<< HEAD

            size_t pos2 = h2(displaced.key);
            if (!T2[pos2].occupied) {
                T2[pos2] = displaced;
                size++;
                *displacements_counter = 0;
                return true;
            }

            if (T2[pos2].key == displaced.key) {
                T2[pos2].value.insert(T2[pos2].value.end(), displaced.value.begin(), displaced.value.end());
                *displacements_counter = 0;
                return true;
            }
=======
            *displacements_counter = 0;
            return true;
        }

        if (T1[pos1].key == key) {
            // append to existing
            T1[pos1].value.insert(T1[pos1].value.end(), value.begin(), value.end());
            *displacements_counter = 0;
            return true;
        }

        // displace occupant
        Bucket displaced = std::move(T1[pos1]);
        size--;
        (*displacements_counter) ++ ;
        T1[pos1].key = key;
        T1[pos1].value = value;
        T1[pos1].occupied = true;
        size++;
>>>>>>> 78c54531bd80c387147236092baeeef5d7720fc1

            Bucket displaced2 = std::move(T2[pos2]);
            size--;
            (*displacements_counter) ++ ;
            T2[pos2] = displaced;
<<<<<<< HEAD
            size--;

            key = displaced2.key;
            value = displaced2.value;
=======
            size++;
            *displacements_counter = 0;
            return true;
>>>>>>> 78c54531bd80c387147236092baeeef5d7720fc1
        }
            
            *displacements_counter = 0;
            return false;
    }    

<<<<<<< HEAD
    // ---- Public Insert 
=======
        if (T2[pos2].key == displaced.key) {
            T2[pos2].value.insert(T2[pos2].value.end(), displaced.value.begin(), displaced.value.end());
            *displacements_counter = 0;
            return true;
        }

        Bucket displaced2 = std::move(T2[pos2]);
        size--;
        (*displacements_counter) ++ ;
        T2[pos2] = displaced;
        size--;

        key = displaced2.key;
        value = displaced2.value;
}
        
        *displacements_counter = 0;
        return false;
        // return placeKey(displaced2.key, displaced2.value, displacements_counter);
    }

    // ---- Public Insert ----------------------------------
>>>>>>> 78c54531bd80c387147236092baeeef5d7720fc1
    void Insert(const KeyT& key, size_t idx) {
        ValueT val{idx};

        if (auto* existing = Search(key)) {
            // append new index
            const_cast<ValueT*>(existing)->push_back(idx);
            return;
        }

        if (loadFactorExceeded())
            Rehash(capacity * 2);

<<<<<<< HEAD
=======
        // if (!placeKey(key, val)) {
        //     printf("Rehashing...\n");
        //     Rehash(capacity * 2);
        //     Insert(key, idx);
        // }


>>>>>>> 78c54531bd80c387147236092baeeef5d7720fc1
        // Keep trying until it succeeds
        size_t counter = 0;
        KeyT tmp_key = key;
        ValueT tmp_val = val;
        while (!placeKey(tmp_key, tmp_val, &counter)) {
<<<<<<< HEAD
            // printf("Rehashing...\n");
=======
            printf("Rehashing...\n");
>>>>>>> 78c54531bd80c387147236092baeeef5d7720fc1
            Rehash(capacity * 2);
            counter = 0;
        }

    }

    // ---- Search
    const ValueT* Search(const KeyT& key) const {
        size_t pos1 = h1(key);
        if (T1[pos1].occupied && T1[pos1].key == key)
            return &T1[pos1].value;

        size_t pos2 = h2(key);
        if (T2[pos2].occupied && T2[pos2].key == key)
            return &T2[pos2].value;

        return nullptr;
    }

    // ---- Remove 
    bool Remove(const KeyT& key) {
        size_t pos1 = h1(key);
        if (T1[pos1].occupied && T1[pos1].key == key) {
            T1[pos1].occupied = false;
            --size;
            return true;
        }

        size_t pos2 = h2(key);
        if (T2[pos2].occupied && T2[pos2].key == key) {
            T2[pos2].occupied = false;
            --size;
            return true;
        }

        return false;
    }

    // ---- Info
    double LoadFactor() const { return double(size) / double(2 * capacity); }
    size_t Size() const { return size; }
    size_t Capacity() const { return 2 * capacity; }

<<<<<<< HEAD
};


=======

};
>>>>>>> 78c54531bd80c387147236092baeeef5d7720fc1
