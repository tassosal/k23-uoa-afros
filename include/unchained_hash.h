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
    // Bucketed directory entry
    struct DirectoryEntry {
        std::vector<size_t> indices; // store all buffer indices with this prefix
        uint16_t bloom = 0;          // 16-bit Bloom filter
    };

    struct Tuple {
        KeyT key;
        size_t index;
    };

    explicit UnchainedHashTable(size_t dir_size = 1 << 16)
        : directory_size(dir_size) {
        directory.resize(directory_size);
    }

    // Insert key + row index
    void Insert(const KeyT& key, size_t idx) {
        uint16_t prefix = hash_prefix(key);
        uint16_t bloom  = bloom_bits(key);

        DirectoryEntry& entry = directory[prefix];
        entry.indices.push_back(buffer.size());
        entry.bloom |= bloom;

        buffer.push_back({key, idx});
    }

    // Search key: return vector of row indices
    // Returns a reference to matching row indices, or nullptr if no match
    const std::vector<size_t>* Search(const KeyT& key) const {
        uint16_t prefix = hash_prefix(key);
        uint16_t bloom  = bloom_bits(key);

        const DirectoryEntry& entry = directory[prefix];
        if (entry.indices.empty() || (entry.bloom & bloom) != bloom)
            return nullptr;

        static thread_local std::vector<size_t> temp_matches;
        temp_matches.clear();

        for (auto i : entry.indices) {
            if (buffer[i].key == key)
                temp_matches.push_back(buffer[i].index);
        }

        if (temp_matches.empty())
            return nullptr;

        return &temp_matches;
    }

    size_t BufferSize() const { return buffer.size(); }
    size_t DirectorySize() const { return directory.size(); }

private:
    // Hashing helpers
    uint32_t hash_key(const KeyT& key) const {
        if constexpr (std::is_integral<KeyT>::value) {
            return static_cast<uint32_t>(key * 2654435761u);
        } else if constexpr (std::is_floating_point<KeyT>::value) {
            uint64_t bits;
            std::memcpy(&bits, &key, sizeof(KeyT));
            return static_cast<uint32_t>(bits * 2654435761u);
        } else if constexpr (std::is_same<KeyT, std::string>::value) {
            return static_cast<uint32_t>(std::hash<std::string>{}(key));
        } else if constexpr (std::is_pod<KeyT>::value) {
            return crc32(reinterpret_cast<const uint8_t*>(&key), sizeof(KeyT));
        } else {
            static_assert(sizeof(KeyT) == 0, "Unsupported KeyT type for UnchainedHashTable");
        }
    }

    uint16_t hash_prefix(const KeyT& key) const {
        return hash_key(key) >> 16;
    }

    uint16_t bloom_bits(const KeyT& key) const {
        return hash_key(key) & 0xFFFF;
    }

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
    std::vector<DirectoryEntry> directory;
    std::vector<Tuple> buffer;
    size_t directory_size;
};




















