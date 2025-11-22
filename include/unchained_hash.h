

// ////////////// 6f takes too long //////////////

// #pragma once
// #include <vector>
// #include <cstdint>
// #include <cstring>
// #include <string>
// #include <type_traits>
// #include <algorithm>
// #include <functional>

// template <typename KeyT>
// class UnchainedHashTable {
// public:
//     struct DirectoryEntry {
//         uint64_t offset : 48; // offset into buffer (0 means empty)
//         uint16_t bloom;       // 16-bit Bloom filter
//         DirectoryEntry() : offset(0), bloom(0) {}
//     };

//     struct Tuple {
//         KeyT key;
//         size_t index;
//     };

//     explicit UnchainedHashTable(size_t dir_size = 1 << 16)
//         : directory_size(dir_size) {
//         directory.resize(directory_size);
//     }

//     // Insert key + row index
//     void Insert(const KeyT& key, size_t idx) {
//         uint16_t prefix = hash_prefix(key);
//         uint16_t bloom  = bloom_bits(key);

//         DirectoryEntry& entry = directory[prefix];
//         if (entry.offset == 0) {
//             entry.offset = buffer.size() + 1;
//         }
//         entry.bloom |= bloom; // full 16-bit bloom

//         buffer.push_back({key, idx});
//     }

//     // Search key: returns pointer to vector of matching row indices
//     std::vector<size_t>* Search(const KeyT& key) const {
//         uint16_t prefix = hash_prefix(key);
//         uint16_t bloom  = bloom_bits(key);

//         const DirectoryEntry& entry = directory[prefix];
//         if (entry.offset == 0 || (entry.bloom & bloom) != bloom)
//             return nullptr;

//         size_t start = entry.offset - 1;
//         std::vector<size_t>* matches = new std::vector<size_t>();

//         // Scan entire buffer for keys with the same prefix
//         for (size_t i = start; i < buffer.size(); ++i) {
//             if (hash_prefix(buffer[i].key) != prefix)
//                 continue;
//             if (buffer[i].key == key)
//                 matches->push_back(buffer[i].index);
//         }

//         if (matches->empty()) {
//             delete matches;
//             return nullptr;
//         }
//         return matches;
//     }

//     size_t BufferSize() const { return buffer.size(); }
//     size_t DirectorySize() const { return directory.size(); }

// private:
//     // ===============================
//     // Hashing helpers
//     // ===============================

//     // Generic hash_key function
//     uint32_t hash_key(const KeyT& key) const {
//         if constexpr (std::is_integral<KeyT>::value) {
//             // Fibonacci hashing for integers
//             return static_cast<uint32_t>(key * 2654435761u);
//         } else if constexpr (std::is_floating_point<KeyT>::value) {
//             // Treat float/double as bits
//             uint64_t bits;
//             std::memcpy(&bits, &key, sizeof(KeyT));
//             return static_cast<uint32_t>(bits * 2654435761u);
//         } else if constexpr (std::is_same<KeyT, std::string>::value) {
//             // Safe string hashing
//             return static_cast<uint32_t>(std::hash<std::string>{}(key));
//         } else if constexpr (std::is_pod<KeyT>::value) {
//             // POD struct -> CRC32
//             return crc32(reinterpret_cast<const uint8_t*>(&key), sizeof(KeyT));
//         } else {
//             static_assert(sizeof(KeyT) == 0, "Unsupported KeyT type for UnchainedHashTable");
//         }
//     }

//     // Top 16 bits -> directory prefix
//     uint16_t hash_prefix(const KeyT& key) const {
//         return hash_key(key) >> 16;
//     }

//     // Low 16 bits -> bloom filter
//     uint16_t bloom_bits(const KeyT& key) const {
//         return hash_key(key) & 0xFFFF;
//     }

//     // CRC32 function
//     static uint32_t crc32(const uint8_t* data, size_t len) {
//         static uint32_t table[256] = {0};
//         static bool initialized = false;
//         if (!initialized) {
//             for (uint32_t i = 0; i < 256; ++i) {
//                 uint32_t c = i;
//                 for (size_t j = 0; j < 8; ++j)
//                     c = (c & 1) ? 0xEDB88320 ^ (c >> 1) : (c >> 1);
//                 table[i] = c;
//             }
//             initialized = true;
//         }
//         uint32_t crc = 0xFFFFFFFF;
//         for (size_t i = 0; i < len; ++i)
//             crc = table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
//         return crc ^ 0xFFFFFFFF;
//     }

// private:
//     std::vector<DirectoryEntry> directory;
//     std::vector<Tuple> buffer;
//     size_t directory_size;
// };









//////////////////// Until 16a all true, then killed ////////////////////


#pragma once
#include <vector>
#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>
#include <algorithm>
#include <functional>

template <typename KeyT>
class UnchainedHashTable {
public:
    struct Tuple {
        KeyT key;
        size_t index;
    };

    struct DirectoryEntry {
        std::vector<Tuple> bucket; // All tuples for this prefix
        uint16_t bloom = 0;        // 16-bit bloom
    };

    explicit UnchainedHashTable(size_t dir_size = 1 << 16)
        : directory_size(dir_size) {
        directory.resize(directory_size);
    }

    // Insert key + row index
    void Insert(const KeyT& key, size_t idx) {
        uint16_t prefix = hash_prefix(key);
        uint16_t bloom_val = bloom_bits(key);

        DirectoryEntry& entry = directory[prefix];
        entry.bloom |= bloom_val;           // update bloom filter
        entry.bucket.push_back({key, idx}); // push tuple directly into bucket
    }

    // Search key: returns pointer to vector of matching row indices
    std::vector<size_t>* Search(const KeyT& key) const {
        uint16_t prefix = hash_prefix(key);
        uint16_t bloom_val = bloom_bits(key);

        const DirectoryEntry& entry = directory[prefix];
        if (entry.bucket.empty() || (entry.bloom & bloom_val) != bloom_val)
            return nullptr; // bloom filter prune

        std::vector<size_t>* matches = new std::vector<size_t>();
        for (const auto& t : entry.bucket) {
            if (t.key == key)
                matches->push_back(t.index);
        }

        if (matches->empty()) {
            delete matches;
            return nullptr;
        }
        return matches;
    }

    size_t DirectorySize() const { return directory_size; }

private:
    // ===============================
    // Hashing helpers
    // ===============================

    uint32_t hash_key(const KeyT& key) const {
        if constexpr (std::is_integral<KeyT>::value) {
            return static_cast<uint32_t>(key * 2654435761u); // Fibonacci hash
        } else if constexpr (std::is_floating_point<KeyT>::value) {
            uint64_t bits;
            std::memcpy(&bits, &key, sizeof(KeyT));
            return static_cast<uint32_t>(bits * 2654435761u);
        } else if constexpr (std::is_same<KeyT, std::string>::value) {
            return static_cast<uint32_t>(std::hash<std::string>{}(key));
        } else if constexpr (std::is_pod<KeyT>::value) {
            return crc32(reinterpret_cast<const uint8_t*>(&key), sizeof(KeyT));
        } else {
            static_assert(sizeof(KeyT) == 0, "Unsupported KeyT type");
        }
    }

    uint16_t hash_prefix(const KeyT& key) const { return hash_key(key) >> 16; }
    uint16_t bloom_bits(const KeyT& key) const { return hash_key(key) & 0xFFFF; }

    static uint32_t crc32(const uint8_t* data, size_t len) {
        static uint32_t table[256] = {0};
        static bool initialized = false;
        if (!initialized) {
            for (uint32_t i = 0; i < 256; ++i) {
                uint32_t c = i;
                for (size_t j = 0; j < 8; ++j)
                    c = (c & 1) ? 0xEDB88320 ^ (c >> 1) : (c >> 1);
                table[i] = c;
            }
            initialized = true;
        }
        uint32_t crc = 0xFFFFFFFF;
        for (size_t i = 0; i < len; ++i)
            crc = table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
        return crc ^ 0xFFFFFFFF;
    }

private:
    size_t directory_size;
    std::vector<DirectoryEntry> directory;
};


