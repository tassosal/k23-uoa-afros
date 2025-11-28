
// Total runtime: 141750 ms

// real    2m44.325s
// user    2m49.700s
// sys     0m23.550s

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

template <typename KeyT>
class UnchainedHashTable {
public:
    struct Tuple {
        KeyT key;
        size_t index;
        uint16_t bloom16; // now a 16-bit mask (one bit set among 16)
    };

    struct DirectoryEntry {
        // start_bloom: upper bits = start index, lower 16 bits = bloom mask
        // use UINT64_MAX to indicate empty entry
        uint64_t start_bloom = UINT64_MAX;
        size_t end = SIZE_MAX;

        size_t Start() const {
            if (start_bloom == UINT64_MAX) return SIZE_MAX;
            return static_cast<size_t>(start_bloom >> 16);
        }
        uint16_t Bloom() const {
            if (start_bloom == UINT64_MAX) return 0;
            return static_cast<uint16_t>(start_bloom & 0xFFFFu);
        }

        void Set(size_t start, uint16_t bloom, size_t e) {
            start_bloom = (static_cast<uint64_t>(start) << 16) | static_cast<uint64_t>(bloom);
            end = e;
        }

        void MarkEmpty() {
            start_bloom = UINT64_MAX;
            end = SIZE_MAX;
        }

        bool Empty() const { return start_bloom == UINT64_MAX; }
    };

    explicit UnchainedHashTable(size_t dir_size = 1 << 16)
        : directory_size(dir_size), temp_buckets(dir_size), finalized(false)
    {
        directory.resize(directory_size);
        // initialize directory entries as empty sentinel
        for (size_t i = 0; i < directory_size; ++i) directory[i].MarkEmpty();
        init_popcount();
    }

    void Insert(const KeyT& key, size_t idx) {
        if(finalized) {
            printf("Warning: Insert called after Finalize().\n");
        }
        size_t prefix = hash_prefix(key);
        uint16_t bloom16 = bloom16_bits(key);
        temp_buckets[prefix].push_back({key, idx, bloom16});
    }

    void Finalize() {
        if(finalized) return;

        buffer.clear();
        buffer.reserve(CountTotalTuples());

        size_t pos = 0;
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
                bloom |= t.bloom16;
                ++pos;
            }

            directory[prefix].Set(start_pos, bloom, pos);
        }

        temp_buckets.clear();
        temp_buckets.shrink_to_fit();
        finalized = true;
    }

    // returns pointer to thread-local vector of indices or nullptr if none
    const std::vector<size_t>* Search(const KeyT& key) const {
        if(!finalized) {
            const_cast<UnchainedHashTable*>(this)->Finalize();
        }

        size_t prefix = hash_prefix(key);
        uint16_t bloom16 = bloom16_bits(key);

        const DirectoryEntry& entry = directory[prefix];
        if(entry.Empty()) return nullptr;

        // quick bloom test: if none of the required bits are present, skip
        if((entry.Bloom() & bloom16) != bloom16) return nullptr;        // if using popcount: if (__builtin_popcount(entry.Bloom() & bloom16) < number_of_required_bits)
        // Ο αριθμός των απαιτούμενων bits = 4, γιατί πάντα  γίνονται 4 bit-positions από hash, άρα, το bloom16 έχει πάντα ακριβώς 4 bits on, με popcount πιο αργό

        size_t start = entry.Start();
        if(start == SIZE_MAX) return nullptr;
        size_t end = entry.end; // stored correctly in Finalize()

        static thread_local std::vector<size_t> temp_matches;
        temp_matches.clear();

        for(size_t i = start; i < end; ++i) {
            const Tuple& t = buffer[i];
            // per-tuple check: match bloom then key
            if((t.bloom16 & bloom16) == bloom16 && t.key == key)
                temp_matches.push_back(t.index);
        }

        return temp_matches.empty() ? nullptr : &temp_matches;
    }

    size_t BufferSize() const { return buffer.size(); }
    size_t DirectorySize() const { return directory.size(); }

private:
    size_t CountTotalTuples() const {
        size_t count = 0;
        for(const auto& b : temp_buckets) count += b.size();
        return count;
    }

    // hash functions
    uint32_t hash_key(const KeyT& key) const {
        if constexpr(std::is_integral<KeyT>::value) {
            return static_cast<uint32_t>(key * 2654435761u);        // == floor( 2^32 / φ ) = 2654435761 Fibonacci
        } else if constexpr(std::is_floating_point<KeyT>::value) {
            uint64_t bits = 0;
            std::memcpy(&bits, &key, sizeof(KeyT));
            return static_cast<uint32_t>(bits * 2654435761u);       // == floor( 2^32 / φ ) = 2654435761 Fibonacci
        } else if constexpr(std::is_same<KeyT,std::string>::value) {
            return static_cast<uint32_t>(std::hash<std::string>{}(key));
        } else if constexpr(std::is_pod<KeyT>::value) {
            return crc32(reinterpret_cast<const uint8_t*>(&key), sizeof(KeyT));
        } else {
            static_assert(sizeof(KeyT) == 0, "Unsupported KeyT type");
        }
    }

    size_t hash_prefix(const KeyT& key) const {
        return static_cast<size_t>(hash_key(key)) % directory_size;
    }

    // produce a 16-bit mask, 4 bits per tuple
    uint16_t bloom16_bits(const KeyT& key) const {
        uint32_t h = hash_key(key);
        uint16_t mask = 0;
        mask |= 1u << (h & 0xF);
        mask |= 1u << ((h >> 4) & 0xF);
        mask |= 1u << ((h >> 8) & 0xF);
        mask |= 1u << ((h >> 12) & 0xF);
        return mask;
    }

    // same as before, kept for popcount table (if later needed)
    static uint32_t crc32(const uint8_t* data, size_t len) {
        static uint32_t table[256] = {0};
        static bool initialized = false;
        if(!initialized) {
            for(uint32_t i = 0; i < 256; ++i) {
                uint32_t c = i;
                for(size_t j = 0; j < 8; ++j)
                    c = (c & 1) ? 0xEDB88320 ^ (c >> 1) : (c >> 1);
                table[i] = c;
            }
            initialized = true;
        }
        uint32_t crc = 0xFFFFFFFF;
        for(size_t i = 0; i < len; ++i)
            crc = table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
        return crc ^ 0xFFFFFFFF;
    }

    void init_popcount() {
        for(int i = 0; i < 65536; ++i)
            popcount_table[i] = static_cast<uint8_t>(__builtin_popcount(i));
    }

private:
    std::vector<Tuple> buffer;
    std::vector<DirectoryEntry> directory;
    std::vector<std::vector<Tuple>> temp_buckets;
    size_t directory_size;
    uint8_t popcount_table[65536]{0};
    bool finalized;
};
