#pragma once
#include <cstdint>
#include <vector>
#include <memory>
#include <cstdint>
#include <cstddef>

namespace Contest {

    // Tag/Bloom helper as in the paper's directory "tag" field
    static inline uint16_t compute_tag_mask(uint64_t hash) {
        // Mix bits so the tag is not correlated with directory slot bits
        uint64_t x = hash ^ (hash >> 33) ^ (hash >> 17) ^ (hash >> 9);

        uint16_t m = 0;
        m |= static_cast<uint16_t>(1u << ((x >>  0) & 15u));
        m |= static_cast<uint16_t>(1u << ((x >>  4) & 15u));
        m |= static_cast<uint16_t>(1u << ((x >>  8) & 15u));
        m |= static_cast<uint16_t>(1u << ((x >> 12) & 15u));
        return m;
    }

    struct BuildTuple {
        uint64_t hash;
        int32_t  key;
        size_t   rowid;
    };

    struct TupleChunk {
        static constexpr size_t CAP = 1024;
        BuildTuple data[CAP];
        size_t size = 0;
        TupleChunk* next = nullptr;
    };

    struct ThreadPartitionCollector {
        size_t num_partitions;

        std::vector<TupleChunk*> head;
        std::vector<TupleChunk*> tail;
        std::vector<TupleChunk*> cur;
        std::vector<size_t> counts;

        std::vector<std::unique_ptr<TupleChunk[]>> chunk_blocks;
        size_t block_used = 0;
        static constexpr size_t CHUNKS_PER_BLOCK = 256;

        explicit ThreadPartitionCollector(size_t P)
            : num_partitions(P),
            head(P, nullptr),
            tail(P, nullptr),
            cur(P, nullptr),
            counts(P, 0) {}

        TupleChunk* alloc_chunk() {
            if (chunk_blocks.empty() || block_used == CHUNKS_PER_BLOCK) {
                chunk_blocks.emplace_back(std::make_unique<TupleChunk[]>(CHUNKS_PER_BLOCK));
                block_used = 0;
            }
            return &chunk_blocks.back()[block_used++];
        }

        inline void push(size_t part, const BuildTuple& t) {
            TupleChunk* c = cur[part];
            if (!c || c->size == TupleChunk::CAP) {
                TupleChunk* n = alloc_chunk();
                if (!head[part]) head[part] = n;
                else tail[part]->next = n;
                tail[part] = n;
                cur[part] = n;
                c = n;
            }
            c->data[c->size++] = t;
            counts[part]++;
        }
    };

    // Phase 4: Used only inside hash_join_columnar_store()

    static constexpr size_t TASK_GRAIN = 1024;

    // Task representation: a chunk of (owner tid, partition p) probe row-ids
    struct ProbeTask {
        size_t part;
        size_t tid_owner;
        size_t begin;
        size_t end;
    };

} //namespace Contest