#pragma once
#include <vector>
#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>
#include <algorithm>
#include <functional>
#include <cstdio>
#include <limits>
#include <nmmintrin.h>

template <typename KeyT>
class UnchainedHashTable {
public:

    // Each inserted key/index pair stored in the buffer.
    // bloom16: a 16-bit mini-bloom filter
    struct Tuple {
        KeyT key;
        size_t index;
        uint16_t bloom16; // 4-bit bloom per key 
    };

    // Directory entry maps a hash prefix to:
    // a range inside the 'buffer' (start..end)
    // a bloom mask aggregating all tuples in the bucket
    struct DirectoryEntry {
        // start_bloom packs two things:
        // upper 48 bits: start index
        // lower 16 bits: bloom mask
        // UINT64_MAX = sentinel indicating empty bucket
        uint64_t start_bloom = UINT64_MAX;
        size_t end = SIZE_MAX;  // end offset in buffer (exclusive)

        // Extract start index from packed start_bloom
        size_t Start() const {
            if (start_bloom == UINT64_MAX) return SIZE_MAX;
            return static_cast<size_t>(start_bloom >> 16);
        }

        // Extract 16-bit bloom mask
        uint16_t Bloom() const {
            if (start_bloom == UINT64_MAX) return 0;
            return static_cast<uint16_t>(start_bloom & 0xFFFFu);
        }

        // Pack start index and bloom mask into a 64-bit value
        void Set(size_t start, uint16_t bloom, size_t e) {
            start_bloom = (static_cast<uint64_t>(start) << 16) | static_cast<uint64_t>(bloom);
            end = e;
        }

        // Mark directory entry as empty
        void MarkEmpty() {
            start_bloom = UINT64_MAX;
            end = SIZE_MAX;
        }

        // Check if bucket has no entries
        bool Empty() const { return start_bloom == UINT64_MAX; }
    };

    // Constructor: initialize directory and temporary buckets
    explicit UnchainedHashTable(size_t dir_size = 1 << 16)
        : directory_size(dir_size), temp_buckets(dir_size), finalized(false)
    {
        directory.resize(directory_size);

        // Initialize everything to empty sentinel
        for (size_t i = 0; i < directory_size; ++i) directory[i].MarkEmpty();

        // Precompute popcount for all 16-bit integers
        init_popcount();
    }

    // Insert a key/index pair into a temporary bucket
    void Insert(const KeyT& key, size_t idx) {
        if(finalized) {
            printf("Warning: Insert called after Finalize().\n");
        }
        size_t prefix = hash_prefix(key);   // determine bucket
        uint16_t bloom16 = bloom16_bits(key); // 16-bit bloom for key
        temp_buckets[prefix].push_back({key, idx, bloom16});
    }

    // Finalizes hash table:
    // Concatenates all temp buckets into 'buffer'
    // Builds directory entries with (start, bloom, end)
    void Finalize() {
        if(finalized) return;

        buffer.clear();
        buffer.reserve(CountTotalTuples());

        size_t pos = 0;

        // Build final directory and buffer
        for(size_t prefix = 0; prefix < directory_size; ++prefix) {
            auto& bucket = temp_buckets[prefix];

            if(bucket.empty()) {
                directory[prefix].MarkEmpty();
                continue;
            }

            uint16_t bloom = 0;
            size_t start_pos = pos;

            for(const auto& t : bucket) {
                buffer.push_back(t);
                bloom |= t.bloom16; // accumulate bloom bits
                ++pos;
            }

            // Set directory entry for this prefix
            directory[prefix].Set(start_pos, bloom, pos);
        }

        // Release temporary buckets—they are no longer needed
        temp_buckets.clear();
        temp_buckets.shrink_to_fit();
        finalized = true;
    }

    // Search for all indices matching a given key
    // Returns pointer to thread-local vector, or nullptr if no matches
    const std::vector<size_t>* Search(const KeyT& key) const {
        if(!finalized) {
            // auto-finalize for safety
            const_cast<UnchainedHashTable*>(this)->Finalize();
        }

        size_t prefix = hash_prefix(key);
        uint16_t bloom16 = bloom16_bits(key);

        const DirectoryEntry& entry = directory[prefix];
        if(entry.Empty()) return nullptr;

        // Bloom test: ensure all 4 required bits match
        if((entry.Bloom() & bloom16) != bloom16) return nullptr;

        size_t start = entry.Start();
        if(start == SIZE_MAX) return nullptr;

        size_t end = entry.end;

        // Thread-local scratch space for results
        static thread_local std::vector<size_t> temp_matches;
        temp_matches.clear();

        // Scan bucket range for exact matches
        for(size_t i = start; i < end; ++i) {
            const Tuple& t = buffer[i];

            // Check per-tuple bloom AND key equality
            if((t.bloom16 & bloom16) == bloom16 && t.key == key)
                temp_matches.push_back(t.index);
        }

        return temp_matches.empty() ? nullptr : &temp_matches;
    }

    // Non-const version (used for execute.cpp of Task 2)
    std::vector<size_t>* Search(const KeyT& key) {
        // Cast away const to reuse existing logic
        return const_cast<std::vector<size_t>*>(
            static_cast<const UnchainedHashTable*>(this)->Search(key)
        );
    }

    // Basic metadata
    size_t BufferSize() const { return buffer.size(); }
    size_t DirectorySize() const { return directory.size(); }

private:

    // Count total number of tuples across all buckets
    size_t CountTotalTuples() const {
        size_t count = 0;
        for(const auto& b : temp_buckets) count += b.size();
        return count;
    }

    // Universal hash function depending on KeyT type
    uint32_t hash_key(const KeyT& key) const {

        // Integer hashing using multiplicative Fibonacci hashing
        if constexpr(std::is_integral<KeyT>::value) {
            return static_cast<uint32_t>(key * 2654435761u);

        // Floating point hashing: treat binary as uint64
        } else if constexpr(std::is_floating_point<KeyT>::value) {
            uint64_t bits = 0;
            std::memcpy(&bits, &key, sizeof(KeyT));
            return static_cast<uint32_t>(bits * 2654435761u);

        // std::hash for std::string
        } else if constexpr(std::is_same<KeyT,std::string>::value) {
            return static_cast<uint32_t>(std::hash<std::string>{}(key));

        // POD types hashed using custom CRC32
        // } else if constexpr(std::is_pod<KeyT>::value) {
        //     return crc32(reinterpret_cast<const uint8_t*>(&key), sizeof(KeyT));

        //  Using already implemented: Intel crc32 SSE4.2
        } else if constexpr(std::is_pod<KeyT>::value) {
            uint32_t crc = 0xFFFFFFFF;
            const uint8_t* data = reinterpret_cast<const uint8_t*>(&key);

            for (size_t i = 0; i < sizeof(KeyT); ++i)
                crc = _mm_crc32_u8(crc, data[i]);

            return crc ^ 0xFFFFFFFF;

        } else {
            static_assert(sizeof(KeyT) == 0, "Unsupported KeyT type");
        }
    }

    // Map full hash to directory bucket (prefix)
    size_t hash_prefix(const KeyT& key) const {
        return static_cast<size_t>(hash_key(key)) % directory_size;
    }

    // Create a 16-bit bloom mask using 4 hash-derived positions
    uint16_t bloom16_bits(const KeyT& key) const {
        uint32_t h = hash_key(key);
        uint16_t mask = 0;

        // Use 4 nibbles (groups of 4 bits)
        mask |= 1u << (h & 0xF);
        mask |= 1u << ((h >> 4) & 0xF);
        mask |= 1u << ((h >> 8) & 0xF);
        mask |= 1u << ((h >> 12) & 0xF);

        return mask;
    }

    // // CRC32 hashing fallback for POD types
    // static uint32_t crc32(const uint8_t* data, size_t len) {
    //     static uint32_t table[256] = {0};
    //     static bool initialized = false;

    //     // Initialize CRC table once
    //     if(!initialized) {
    //         for(uint32_t i = 0; i < 256; ++i) {
    //             uint32_t c = i;
    //             for(size_t j = 0; j < 8; ++j)
    //                 c = (c & 1) ? 0xEDB88320 ^ (c >> 1) : (c >> 1);
    //             table[i] = c;
    //         }
    //         initialized = true;
    //     }

    //     uint32_t crc = 0xFFFFFFFF;

    //     // Compute CRC32 over the byte sequence
    //     for(size_t i = 0; i < len; ++i)
    //         crc = table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);

    //     return crc ^ 0xFFFFFFFF;
    // }

    // Precompute popcount for all 16-bit integers
    void init_popcount() {
        for(int i = 0; i < 65536; ++i)
            popcount_table[i] = static_cast<uint8_t>(__builtin_popcount(i));
    }

private:
    // Final contiguous list of all tuples after Finalize()
    std::vector<Tuple> buffer;

    // Directory mapping hash prefixes to ranges in 'buffer'
    std::vector<DirectoryEntry> directory;

    // Temporary buckets before Finalize()
    std::vector<std::vector<Tuple>> temp_buckets;

    size_t directory_size;

    // Precomputed popcount lookup table for 16-bit values
    uint8_t popcount_table[65536]{0};

    // Whether Finalize() has been run
    bool finalized;
};
