#pragma once
#include <vector>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <limits>
#include <optional>
#include <utility>
#include <type_traits>

// Hopscotch Hash Table (header-only minimal implementation).
// API:
//   HopscotchHashTable<KeyT> h(capacity);
//   h.insert(key, row_idx);
//   std::vector<size_t>* v = h.lookup(key); // nullptr if not found
//
// Notes:
// - Neighborhood size H is 32 by default. For small capacities you may want to tune it down.
// - This implementation stores a hop_info bitmask in each bucket: hop_info's bit i
//   indicates that bucket[(home + i) % cap] contains an entry whose home is `home`.
// - On insert we attempt to find a free slot within the neighborhood; otherwise we attempt
//   to "hopscotch" entries closer. If that fails we rehash (grow) and retry.

template <typename KeyT>
class HopscotchHashTable {
    static_assert(!std::is_same_v<KeyT, void>, "KeyT cannot be void");

public:
    struct Bucket {
        KeyT key;
        std::vector<size_t> indices;
        bool occupied = false;
        uint32_t hop_info = 0; // only meaningful for the bucket that is a "home"
    };

    explicit HopscotchHashTable(size_t capacity = 1 << 10)
        : capacity_(std::max<size_t>(capacity, 4)),
          size_(0),
          buckets_(capacity_),
          max_load_factor_(0.75) {}

    // Insert a key with its row index
    void insert(const KeyT& key, size_t row_idx) {
        // simple shrink-guard for degenerate capacity
        if (capacity_ < 4) reserve(4);

        // Ensure load factor; grow if necessary (we count unique keys only)
        if ((double)size_ >= capacity_ * max_load_factor_) {
            rehash_grow();
        }

        // Try to insert, possibly triggering grow-and-retry if insertion fails.
        if (!insert_internal(key, row_idx)) {
            // No space within hop-range after attempts -> grow then reinsert
            rehash_grow();
            if (!insert_internal(key, row_idx)) {
                // This should not happen; throw to indicate internal failure
                throw std::runtime_error("hopscotch: insert failed even after rehash");
            }
        }
    }

    // Lookup a key and return pointer to its indices vector (or nullptr if not found)
    std::vector<size_t>* lookup(const KeyT& key) {
        if (capacity_ == 0) return nullptr;
        size_t home = hasher_(key) % capacity_;
        uint32_t hop = buckets_[home].hop_info;
        while (hop) {
            unsigned offset = ctz(hop); // index of least significant set bit
            size_t idx = (home + offset) % capacity_;
            auto &b = buckets_[idx];
            if (b.occupied && b.key == key) return &b.indices;
            hop &= (hop - 1); // clear least significant bit and continue
        }
        return nullptr;
    }

    // Const overload for lookup
    const std::vector<size_t>* lookup_const(const KeyT& key) const {
        if (capacity_ == 0) return nullptr;
        size_t home = hasher_(key) % capacity_;
        uint32_t hop = buckets_[home].hop_info;
        while (hop) {
            unsigned offset = ctz(hop);
            size_t idx = (home + offset) % capacity_;
            auto &b = buckets_[idx];
            if (b.occupied && b.key == key) return &b.indices;
            hop &= (hop - 1);
        }
        return nullptr;
    }

    // Optional: expose capacity and number of unique keys
    size_t capacity() const { return capacity_; }
    size_t unique_keys() const { return size_; }

    // Force reserve (grow) to at least n buckets
    void reserve(size_t n) {
        if (n <= capacity_) return;
        size_t newcap = 1;
        while (newcap < n) newcap <<= 1;
        rehash_to(newcap);
    }

private:
    static constexpr unsigned H = 32; // neighborhood size (bits)
    static_assert(H <= 32, "H must be <= 32 for 32-bit hop_info");

    size_t capacity_;
    size_t size_; // number of unique keys stored
    std::vector<Bucket> buckets_;
    double max_load_factor_;
    std::hash<KeyT> hasher_;

    // Helper: count trailing zeros of 32-bit value; if val==0 returns 32 (not used on zero)
    static inline unsigned ctz(uint32_t val) {
#if defined(__GNUC__) || defined(__clang__)
        return static_cast<unsigned>(__builtin_ctz(val));
#else
        // fallback (naive): find index of first set bit
        unsigned i = 0;
        while ((val & 1u) == 0u) { val >>= 1; ++i; }
        return i;
#endif
    }

    // Attempt to insert without resizing; returns true on success.
    bool insert_internal(const KeyT& key, size_t row_idx) {
        size_t home = hasher_(key) % capacity_;

        // If key already present in neighborhood, append index to that bucket
        {
            uint32_t hop = buckets_[home].hop_info;
            while (hop) {
                unsigned offset = ctz(hop);
                size_t idx = (home + offset) % capacity_;
                auto &b = buckets_[idx];
                if (b.occupied && b.key == key) {
                    b.indices.push_back(row_idx);
                    return true;
                }
                hop &= (hop - 1);
            }
        }

        // Find free slot starting from home
        size_t free_idx = home;
        size_t scanned = 0;
        while (scanned < capacity_ && buckets_[free_idx].occupied) {
            ++free_idx;
            if (free_idx >= capacity_) free_idx = 0;
            ++scanned;
        }
        if (scanned >= capacity_) {
            // table full (should trigger rehash outside)
            return false;
        }

        // If free slot is within neighborhood, place directly
        size_t dist = (free_idx + capacity_ - home) % capacity_;
        if (dist < H) {
            place_at(home, free_idx, key, row_idx);
            return true;
        }

        // Otherwise try to move elements (hopscotch)
        size_t cur_free = free_idx;
        bool moved_some = true;
        while (dist >= H && moved_some) {
            moved_some = false;
            // search backwards from cur_free - (H-1) to cur_free-1 for a bucket that can move an item closer
            size_t start = (cur_free + capacity_ - (H - 1)) % capacity_;
            // We'll iterate H-1 candidate base positions
            for (unsigned step = 0; step < H - 1; ++step) {
                size_t base = (start + step) % capacity_;
                uint32_t hop = buckets_[base].hop_info;
                if (hop == 0) continue;
                // search for any bit that points to a slot within [base, cur_free)
                // compute candidate offsets set in hop such that (base + offset) wrapped equals some src < cur_free in cyclic sense.
                // We iterate offsets from 0..H-1 and check if corresponding src is less than cur_free in cyclic sense.
                for (unsigned bit = 0; bit < H; ++bit) {
                    if ((hop & (1u << bit)) == 0) continue;
                    size_t src = (base + bit) % capacity_;
                    // compute distance from src to cur_free in forward modular sense
                    size_t forward = (cur_free + capacity_ - src) % capacity_;
                    // We only consider entries where src is closer to cur_free (i.e. forward < capacity_ and forward > 0)
                    // but the canonical hopscotch algorithm only requires that we can move src to cur_free and set base's hop bits appropriately
                    // only if src is before cur_free in the table (in modulo arithmetic)
                    // To keep it simple and safe: we only move if (cur_free + capacity_ - base) % capacity_ < H
                    // which is guaranteed because start was set accordingly. So accept this src.
                    // Perform the move: copy bucket[src] -> bucket[cur_free], and update hop_info
                    // Clear old bit at base, set new bit corresponding to (cur_free - base)
                    // Note: src may equal cur_free (unlikely), skip in that case
                    if (src == cur_free) continue;
                    // Move
                    buckets_[cur_free] = buckets_[src]; // copy whole bucket
                    buckets_[src].occupied = false;
                    buckets_[src].indices.clear();
                    // update base hop_info: clear old bit, set new bit
                    uint32_t oldbit = (1u << bit);
                    buckets_[base].hop_info &= ~oldbit;
                    size_t new_offset = (cur_free + capacity_ - base) % capacity_;
                    if (new_offset >= H) {
                        // Should not happen because of the chosen base range, but guard anyway
                        // Undo copy and continue searching
                        buckets_[src].occupied = buckets_[cur_free].occupied;
                        buckets_[src].indices = buckets_[cur_free].indices;
                        buckets_[cur_free].occupied = false;
                        buckets_[cur_free].indices.clear();
                        continue;
                    }
                    buckets_[base].hop_info |= (1u << new_offset);
                    // Now the slot src becomes free; update cur_free and recompute distance
                    cur_free = src;
                    dist = (cur_free + capacity_ - home) % capacity_;
                    moved_some = true;
                    break; // break the for(bit) loop
                }
                if (moved_some) break; // break the for(step) loop and continue while loop
            }
        }

        // After moves if distance < H, place; else insertion fails (caller should rehash)
        dist = (cur_free + capacity_ - home) % capacity_;
        if (dist < H) {
            place_at(home, cur_free, key, row_idx);
            return true;
        }

        // Failed to place within neighborhood
        return false;
    }

    // Place key at index 'pos' and update home bucket hop_info
    void place_at(size_t home, size_t pos, const KeyT& key, size_t row_idx) {
        buckets_[pos].key = key;
        buckets_[pos].indices.clear();
        buckets_[pos].indices.push_back(row_idx);
        buckets_[pos].occupied = true;
        size_t offset = (pos + capacity_ - home) % capacity_;
        buckets_[home].hop_info |= (1u << offset);
        ++size_;
    }

    // Rehash (grow) to double capacity
    void rehash_grow() {
        rehash_to(capacity_ * 2);
    }

    // Rehash to a specific capacity (power of two recommended)
    void rehash_to(size_t newcap) {
        if (newcap <= capacity_) return;
        std::vector<Bucket> old = std::move(buckets_);
        size_t oldcap = capacity_;
        buckets_.clear();
        buckets_.resize(newcap);
        capacity_ = newcap;
        size_ = 0;
        // reinsert all old entries (preserve indices order)
        for (size_t i = 0; i < oldcap; ++i) {
            if (!old[i].occupied) continue;
            // For each key stored at old[i], reinsert with all indices
            auto &vec = old[i].indices;
            for (size_t r : vec) {
                insert_internal(old[i].key, r);
            }
        }
    }
};
