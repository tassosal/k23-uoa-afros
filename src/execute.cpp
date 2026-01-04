#include <hardware.h>
#include <plan.h>
#include <table.h>
#include <iostream>
#include <memory>   
#include <unordered_map>
#include <thread>
#include <atomic>
#include <algorithm>
#include <cstdint>
#include "../include/hash_config.h"
#include "../include/value_t.h"
#include "../include/inner_column.h"
#include "../include/column_store.h"
#include "../include/robin_hood_hash.h"
#include "../include/hopscotch_hash.h"
#include "../include/cuckoo_hash.h"
#include "../include/unchained_hash.h"

namespace Contest {

    using namespace std;
    using columnar_result_t = vector<column_t>;  // Type alias for a set of columns in columnar format

    // Recursive executor for a given node index in a columnar query plan
    columnar_result_t execute_impl_columnar(const Plan& plan, size_t node_idx);

    #pragma region Helpers

    // Reads and reconstructs a string from a VARCHAR column page.
    // Handles:
    //   - Normal VARCHAR pages
    //   - Long string head pages (0xFFFF)
    //   - Continuation pages (0xFFFE)
    static string read_string_from_column(const Column& column, uint32_t page_idx, uint32_t byte_offset_in_page){
        const uint8_t* page = reinterpret_cast<const uint8_t*>(column.pages[page_idx]);
        uint16_t tag = *reinterpret_cast<const uint16_t*>(page);

        // CASE 1: Long string head page
        if (tag == 0xFFFF){
            string out;
            uint32_t p = page_idx;

            // Concatenate data from consecutive head/continuation pages
            while (p < column.pages.size()) {
                const uint8_t* cpage = reinterpret_cast<const uint8_t*>(column.pages[p]);
                uint16_t ctag = *reinterpret_cast<const uint16_t*>(cpage);

                // Stop if the next page is not part of long string
                if (ctag != 0xFFFF && ctag != 0xFFFE) break;

                uint16_t chars_in_page = *reinterpret_cast<const uint16_t*>(cpage + 2);
                out.append(reinterpret_cast<const char*>(cpage + 4), chars_in_page);

                ++p;
            }
            return out;
        }

        // CASE 2: Continuation page should not be directly referenced
        if (tag == 0xFFFE){
            throw runtime_error("string_ref references continuation page");
        }

        // CASE 3: Normal VARCHAR page
        uint16_t num_rows = tag;
        uint16_t num_non_null = *reinterpret_cast<const uint16_t*>(page + 2);
        const uint16_t* offsets = reinterpret_cast<const uint16_t*>(page + 4);
        const char* data_begin = reinterpret_cast<const char*>(page + 4 + num_non_null * 2);

        uint32_t data_base = (uint32_t)(data_begin - reinterpret_cast<const char*>(page));
        uint32_t prev_off = 0;
        for (uint32_t i = 0; i < num_non_null; i++) {
            uint32_t start = data_base + prev_off;
            uint32_t end   = data_base + offsets[i];

            if (start == byte_offset_in_page) {
                return string(reinterpret_cast<const char*>(page + start), end - start);
            }

            prev_off = offsets[i];
        }

        throw runtime_error("offset not found in VARCHAR page");
    }

    // Converts an internal value_t into a generic Data type
    static Data materialize_value_t_to_Data(const vector<ColumnarTable>& inputs, value_t v) {
        if (is_null(v)) {
            return monostate{};
        }else if (is_int32(v)) {
            return get_int32(v);
        }else if (is_string_ref(v)) {
            // Extract table, column, page, and byte offset for string reference
            uint32_t table_id, col_id, byte_offset;
            uint64_t page_id;
            decode_string_ref(v, table_id, col_id, page_id, byte_offset);
            return read_string_from_column(inputs[table_id].columns[col_id], (uint32_t)page_id, byte_offset);
        } else {
            throw runtime_error("unknown value_t tag");
        }
    }

    // Converts a set of columnar results into a row-based Table
    static Table columnar_to_table(const columnar_result_t& cols, const vector<DataType>& types, const vector<ColumnarTable>& inputs)
    {
            size_t num_cols = cols.size();
            size_t num_rows = (num_cols == 0) ? 0 : cols[0].num_rows();

            vector<vector<Data>> rows(num_rows);
            for (size_t r = 0; r < num_rows; ++r)
                rows[r].reserve(num_cols);

            for (size_t c = 0; c < num_cols; ++c) {
                const auto dt = types[c];

                if (dt == DataType::INT32) {
                    for (size_t r = 0; r < num_rows; ++r) {
                        value_t v = cols[c].get_val(r);
                        if (is_null(v)) rows[r].push_back(std::monostate{});
                        else rows[r].push_back(get_int32(v));   // Ξ”Ξ•Ξ ΞΊΞ¬Ξ½ΞΏΟ…ΞΌΞµ is_int32(v)
                    }
                }
                else if (dt == DataType::VARCHAR) {
                    for (size_t r = 0; r < num_rows; ++r) {
                        value_t v = cols[c].get_val(r);
                        if (is_null(v)) {
                            rows[r].push_back(std::monostate{});
                        } else {
                            uint32_t table_id, col_id, byte_offset;
                            uint64_t page_id;
                            decode_string_ref(v, table_id, col_id, page_id, byte_offset);
                            rows[r].push_back(
                                read_string_from_column(inputs[table_id].columns[col_id],
                                                        (uint32_t)page_id,
                                                        byte_offset)
                            );
                        }
                    }
                }
                else {
                    throw runtime_error("unsupported output type");
                }
            }

            return Table{std::move(rows), types};
    }

    #pragma endregion

    #pragma region HashMap_wrapper

    template <typename KeyT, typename ValueT>
    class HashMap {
    public:
        using BucketValue = ValueT;
        using table_type = HashTable<KeyT>;  // expose type for is_same

        // Insert key-value pairs before finalize
        void insert(const KeyT& key, const ValueT& value) {
            for (auto v : value) {
                table.Insert(key, v);  // safe: only pushes into temp_buckets
            }
        }

        // Find existing mapping
        std::vector<size_t>* find(const KeyT& key) {
            return table.Search(key);
        }

        // Finalize the table (only once, used for unchained)
        void finalize() {
            table.Finalize();
            table_finalized = true;
        }

    private:
        HashTable<KeyT> table;         // uses implementation selected in hash_config.h
        bool table_finalized = false;
    };

    #pragma endregion

    #pragma region New_copy_scan_columnar

    // Reads a single bit from a null bitmap (true = value exists, false = NULL)
    bool new_get_bitmap(const uint8_t* bitmap, uint16_t idx) {
        auto byte_idx = idx / 8;
        auto bit      = idx % 8;
        return bitmap[byte_idx] & (1u << bit);
    }

    // Reads a ColumnarTable into internal column_t structures
    // Handles INT32, VARCHAR, long strings, nulls, and page layouts
    columnar_result_t new_copy_scan_columnar(const ColumnarTable& table, const vector<tuple<size_t, DataType>>& output_attrs, uint32_t table_id)
    {
        namespace views = ranges::views;

        size_t num_cols = output_attrs.size();
        size_t num_rows = table.num_rows;
        columnar_result_t results(num_cols);

        // Reserve space (owned-mode); view-mode will ignore it
        for (size_t c = 0; c < num_cols; ++c) {
            results[c].reserve_rows(num_rows);
        }

        // Scan each output column
        for (size_t out_col = 0; out_col < num_cols; ++out_col) {
            size_t col_id = get<0>(output_attrs[out_col]);
            const auto& column = table.columns[col_id];

            // Fast-path: INT32 column with NO NULLs -> create VIEW column_t
            if (column.type == DataType::INT32) {
                bool has_any_null = false;

                std::vector<const uint8_t*> view_pages;
                std::vector<size_t> view_page_row_base;
                view_pages.reserve(column.pages.size());
                view_page_row_base.reserve(column.pages.size());

                size_t acc = 0;

                for (auto* p : column.pages) {
                    const uint8_t* pg = reinterpret_cast<const uint8_t*>(p->data);

                    uint16_t nr = *reinterpret_cast<const uint16_t*>(pg);
                    if (nr == 0xFFFF || nr == 0xFFFE) continue; // shouldn't happen for INT32, but safe

                    // header hint: num_non_null in header at +2
                    uint16_t nn = *reinterpret_cast<const uint16_t*>(pg + 2);

                    if (nn != nr) {
                        has_any_null = true;
                        break;
                    }

                    view_page_row_base.push_back(acc);
                    view_pages.push_back(pg);
                    acc += nr;
                }

                if (!has_any_null) {
                    // IMPORTANT: requires your modified column_t to support view mode
                    results[out_col].set_view_int32_no_nulls(std::move(view_pages),
                                                            std::move(view_page_row_base),
                                                            acc /* total rows */);
                    continue; // next output column
                }
                // else: fall through to the normal (materializing) scan below
            }

            // Normal path (materialize into owned pages):
            // - INT32 with NULLs
            // - VARCHAR (incl. long strings)

            // Compute cumulative row indices per page (used for row_id mapping)
            vector<size_t> page_row_base;
            page_row_base.reserve(column.pages.size());
            size_t acc = 0;

            for (auto* p : column.pages) {
                const uint8_t* pg = reinterpret_cast<const uint8_t*>(p->data);
                uint16_t nr = *reinterpret_cast<const uint16_t*>(pg);
                page_row_base.push_back(acc);

                if (nr == 0xFFFF) acc += 1;       // long string head page
                else if (nr == 0xFFFE) acc += 0;  // continuation page
                else acc += nr;                   // normal page
            }

            uint64_t page_index = 0;

            for (auto* page_ptr : column.pages | views::transform([](auto* p){ return p->data; })) {
                const uint8_t* page = reinterpret_cast<const uint8_t*>(page_ptr);
                uint16_t num_rows_in_page = *reinterpret_cast<const uint16_t*>(page);

                switch (column.type) {

                case DataType::INT32: {
                    if (num_rows_in_page == 0xFFFF || num_rows_in_page == 0xFFFE) {
                        page_index++;
                        break;
                    }

                    const int32_t* data_begin = reinterpret_cast<const int32_t*>(page + 4);
                    const uint8_t* bitmap = page + PAGE_SIZE - ((num_rows_in_page + 7) / 8);

                    uint16_t data_idx = 0;
                    for (uint16_t r = 0; r < num_rows_in_page; r++) {
                        size_t row_id = page_row_base[page_index] + r;
                        if (row_id >= num_rows) throw runtime_error("row_idx");

                        if (new_get_bitmap(bitmap, r)) {
                            results[out_col].append(make_int32_value(data_begin[data_idx++]));
                        } else {
                            results[out_col].append(make_null_value());
                        }
                    }
                    break;
                }

                case DataType::INT64:
                case DataType::FP64:
                    throw runtime_error("value_t currently supports only INT32 + STRING");

                case DataType::VARCHAR: {
                    // Long string head page: store a ref to the head (offset 4)
                    if (num_rows_in_page == 0xFFFF) {
                        size_t row_id = page_row_base[page_index];
                        if (row_id >= num_rows) throw runtime_error("row_idx");

                        results[out_col].append(
                            make_string_ref(table_id,
                                            static_cast<uint32_t>(col_id),
                                            page_index,
                                            4u)
                        );
                        page_index++;
                        continue;
                    }

                    // Continuation page: skip
                    if (num_rows_in_page == 0xFFFE) {
                        page_index++;
                        continue;
                    }

                    uint16_t num_non_null = *reinterpret_cast<const uint16_t*>(page + 2);
                    const uint16_t* offset_begin = reinterpret_cast<const uint16_t*>(page + 4);
                    const char* data_begin = reinterpret_cast<const char*>(page + 4 + num_non_null * 2);
                    const uint8_t* bitmap = page + PAGE_SIZE - ((num_rows_in_page + 7) / 8);

                    uint16_t data_idx = 0;
                    uint32_t local_accum = 0;

                    for (uint16_t r = 0; r < num_rows_in_page; r++) {
                        size_t row_id = page_row_base[page_index] + r;
                        if (row_id >= num_rows) throw runtime_error("row_idx");

                        if (new_get_bitmap(bitmap, r)) {
                            uint16_t next_off = offset_begin[data_idx++];
                            uint32_t byte_offset_in_page =
                                static_cast<uint32_t>((data_begin - reinterpret_cast<const char*>(page)) + local_accum);

                            results[out_col].append(
                                make_string_ref(table_id,
                                                static_cast<uint32_t>(col_id),
                                                page_index,
                                                byte_offset_in_page)
                            );
                            local_accum = next_off;
                        } else {
                            results[out_col].append(make_null_value());
                        }
                    }
                    break;
                }

                } // switch

                page_index++;
            }
        }

        return results;
    }

    #pragma endregion

    #pragma region Hash Join Helpers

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

    #pragma endregion

    #pragma region Hash_join_columnar

    // Implements a partitioned, parallel hash join with paper-style build: per-thread slab-ish allocator (thread -> partition -> tuple)
    // exchange partitions by merging chunk lists
    // build directory + contiguous adjacency array via count + prefix sum + copy
    // parallel probe
    // single-thread aggregation
    columnar_result_t execute_hash_join_columnar_store(const Plan& plan, const JoinNode& join, const vector<tuple<size_t, DataType>>& output_attrs) {
        // Execute left and right child nodes
        columnar_result_t left  = execute_impl_columnar(plan, join.left);
        columnar_result_t right = execute_impl_columnar(plan, join.right);

        const size_t out_cols = output_attrs.size();
        columnar_result_t out(out_cols);

        // Map output columns to left/right source
        const size_t left_cols = left.empty() ? 0 : left.size();
        vector<pair<bool,size_t>> map;
        map.reserve(output_attrs.size());
        for (auto [attr_idx, _] : output_attrs) {
            if (attr_idx < left_cols) map.emplace_back(true, attr_idx);
            else map.emplace_back(false, attr_idx - left_cols);
        }

        // Select build/probe sides
        auto& build_cols = join.build_left ? left  : right;
        auto& probe_cols = join.build_left ? right : left;

        const size_t build_key_attr = join.build_left ? join.left_attr  : join.right_attr;
        const size_t probe_key_attr = join.build_left ? join.right_attr : join.left_attr;

        const size_t build_rows = build_cols.empty() ? 0 : build_cols[0].num_rows();
        const size_t probe_rows = probe_cols.empty() ? 0 : probe_cols[0].num_rows();

        if (build_rows == 0 || probe_rows == 0) return out;

        // threads/partitions (threads == partitions)
        size_t num_threads = std::thread::hardware_concurrency();
        if (num_threads == 0) num_threads = 4;
        // Use a power-of-two number of partitions to preserve the paper's hash-prefix range property
        // (required for the directory-range formulas to match the partitioning).
        size_t num_partitions = 1;
        while ((num_partitions << 1) <= num_threads) num_partitions <<= 1;
        num_threads = num_partitions;

        // splitmix64-style hash
        auto mix64 = [](uint64_t x) -> uint64_t {
            x += 0x9e3779b97f4a7c15ULL;
            x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
            x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
            return x ^ (x >> 31);
        };

        // partition based on the top log2(P) bits of the hash (paper)
        auto part_of_hash = [&](uint64_t h) -> size_t {
            const unsigned pbits = static_cast<unsigned>(__builtin_ctzll(num_partitions));
            return static_cast<size_t>(h >> (64u - pbits));
        };

        // Directory settings (2^(64-shift) entries). 2^16 = 65536 entries.
        const unsigned shift = 48;
        const uint64_t DIR_SIZE = 1ULL << (64u - shift);

        // Phase 1: Threaded collection & partitioning into slab-ish chunks
        std::vector<ThreadPartitionCollector> collectors;
        collectors.reserve(num_threads);
        for (size_t t = 0; t < num_threads; ++t) collectors.emplace_back(num_partitions);

        auto collect_build_worker = [&](size_t tid) {
            size_t start = (build_rows * tid) / num_threads;
            size_t end   = (build_rows * (tid + 1)) / num_threads;
            auto& col = collectors[tid];

            for (size_t r = start; r < end; ++r) {
                value_t kv = build_cols[build_key_attr].get_val(r);
                if (is_null(kv)) continue;

                int32_t key = get_int32(kv);
                uint64_t h  = mix64(static_cast<uint32_t>(key));
                size_t part = part_of_hash(h);

                col.push(part, BuildTuple{h, key, r});
            }
        };

        {
            vector<std::thread> ts;
            ts.reserve(num_threads);
            for (size_t t = 0; t < num_threads; ++t) ts.emplace_back(collect_build_worker, t);
            for (auto& th : ts) th.join();
        }

        // Phase 2: Exchange partitions by merging chunk lists (one thread per partition)
        std::vector<TupleChunk*> part_head(num_partitions, nullptr);
        std::vector<TupleChunk*> part_tail(num_partitions, nullptr);
        std::vector<size_t>      part_count(num_partitions, 0);

        auto merge_partition_owner = [&](size_t p) {
            TupleChunk* H = nullptr;
            TupleChunk* T = nullptr;
            size_t total = 0;

            for (size_t tid = 0; tid < num_threads; ++tid) {
                TupleChunk* h = collectors[tid].head[p];
                TupleChunk* t = collectors[tid].tail[p];
                if (!h) continue;

                if (!H) { H = h; T = t; }
                else { T->next = h; T = t; }

                total += collectors[tid].counts[p];
            }

            part_head[p]  = H;
            part_tail[p]  = T;
            part_count[p] = total;
        };

        {
            vector<std::thread> ts;
            ts.reserve(num_partitions);
            for (size_t p = 0; p < num_partitions; ++p) ts.emplace_back(merge_partition_owner, p);
            for (auto& th : ts) th.join();
        }

        // Phase 2b: Directory + contiguous adjacency array build (count + prefix sum + copy)
        std::vector<size_t> part_base(num_partitions, 0);
        {
            size_t acc = 0;
            for (size_t p = 0; p < num_partitions; ++p) {
                part_base[p] = acc;
                acc += part_count[p];
            }
        }
        const size_t total_build_tuples = part_base.back() + part_count.back();

        std::vector<BuildTuple> tupleStorage(total_build_tuples);

        // Figure-2 packed directory:
        // directory[slot] stores:
        //   high bits (>>16): cursor (counting phase) OR pointer/index (post-process + copy phase)
        //   low 16 bits: tag/bloom
        // Also implement the directory[-1] trick by shifting the pointer by one entry.
        std::vector<uint64_t> dirPacked(DIR_SIZE + 1, 0);
        uint64_t* directory = dirPacked.data() + 1; // directory[-1] is dirPacked[0]
        directory[-1] = 0; // points to start of tupleStorage

        auto dir_count_inc = [](uint64_t& entry) {
            entry += (1ULL << 16); // add one tuple to count (in units of tuples)
        };
        auto dir_get_val = [](uint64_t entry) -> uint64_t {
            return entry >> 16;
        };
        auto dir_get_tag = [](uint64_t entry) -> uint16_t {
            return static_cast<uint16_t>(entry & 0xFFFFu);
        };
        auto dir_set_ptr_keep_tag = [](uint64_t& entry, uint64_t ptr) {
            uint64_t tag = entry & 0xFFFFu;
            entry = (ptr << 16) | tag;
        };

        auto post_process_build_partition = [&](size_t p) {
            // directory-entry range owned by this partition (paper)
            const uint64_t k = 64u - shift;
            const uint64_t start = (static_cast<uint64_t>(p) << k) / num_partitions;
            const uint64_t end   = (static_cast<uint64_t>(p + 1) << k) / num_partitions;

            // 1) Count tuples per directory entry (Figure 2, lines 4-8)
            for (TupleChunk* c = part_head[p]; c; c = c->next) {
                for (size_t i = 0; i < c->size; ++i) {
                    uint64_t slot = c->data[i].hash >> shift;
                    if (slot >= start && slot < end) {
                        // directory[slot] += sizeof(T)<<16   (we use "1 tuple" as unit)
                        dir_count_inc(directory[static_cast<ptrdiff_t>(slot)]);
                        // directory[slot] |= computeTag(hash)
                        directory[static_cast<ptrdiff_t>(slot)] |= static_cast<uint64_t>(compute_tag_mask(c->data[i].hash));
                    }
                }
            }

            // 2) Exclusive prefix sum and set pointers (Figure 2, lines 10-18)
            // prevCount is total tuple count of previous partitions -> part_base[p]
            uint64_t cur = static_cast<uint64_t>(part_base[p]);
            for (uint64_t i = start; i < end; ++i) {
                uint64_t val = dir_get_val(directory[static_cast<ptrdiff_t>(i)]); // count in tuples
                dir_set_ptr_keep_tag(directory[static_cast<ptrdiff_t>(i)], cur);
                cur += val;
            }

            // 3) Copy tuples to final storage (Figure 2, lines 19-24)
            for (TupleChunk* c = part_head[p]; c; c = c->next) {
                for (size_t i = 0; i < c->size; ++i) {
                    const BuildTuple& t = c->data[i];
                    uint64_t slot = t.hash >> shift;
                    if (slot < start || slot >= end) continue;

                    uint64_t target = dir_get_val(directory[static_cast<ptrdiff_t>(slot)]);
                    tupleStorage[static_cast<size_t>(target)] = t;
                    dir_count_inc(directory[static_cast<ptrdiff_t>(slot)]); // advance pointer by 1 tuple
                }
            }
        };

        {
            vector<std::thread> ts;
            ts.reserve(num_partitions);
            for (size_t p = 0; p < num_partitions; ++p) ts.emplace_back(post_process_build_partition, p);
            for (auto& th : ts) th.join();
        }

        // Safety: ensure the final directory entry ends at total_build_tuples
        // (should hold if start/end ranges cover all slots).
        directory[static_cast<ptrdiff_t>(DIR_SIZE) - 1] =
            (static_cast<uint64_t>(total_build_tuples) << 16) | (directory[static_cast<ptrdiff_t>(DIR_SIZE) - 1] & 0xFFFFu);

        // Phase 3: Threaded partitioning (probe side) by hash partition
        vector<vector<vector<size_t>>> locals_probe(num_threads, vector<vector<size_t>>(num_partitions));

        auto partition_probe_worker = [&](size_t tid) {
            size_t start = (probe_rows * tid) / num_threads;
            size_t end   = (probe_rows * (tid + 1)) / num_threads;

            for (size_t r = start; r < end; ++r) {
                value_t kv = probe_cols[probe_key_attr].get_val(r);
                if (is_null(kv)) continue;
                int32_t key = get_int32(kv);
                uint64_t h  = mix64(static_cast<uint32_t>(key));
                size_t p = part_of_hash(h);
                locals_probe[tid][p].push_back(r);
            }
        };

        {
            vector<std::thread> ts;
            ts.reserve(num_threads);
            for (size_t t = 0; t < num_threads; ++t) ts.emplace_back(partition_probe_worker, t);
            for (auto& th : ts) th.join();
        }

        // Phase 4: Threaded probing with WORK STEALING (dynamic scheduling)

        // Task representation: a chunk of (owner tid, partition p) probe row-ids
        struct ProbeTask {
            size_t part;
            size_t tid_owner;
            size_t begin;
            size_t end;
        };

        static constexpr size_t TASK_GRAIN = 1024; // tune if you want: 256/512/1024
        std::vector<ProbeTask> tasks;
        tasks.reserve(probe_rows / TASK_GRAIN + 1);

        for (size_t owner = 0; owner < num_threads; ++owner) {
            for (size_t p = 0; p < num_partitions; ++p) {
                auto& v = locals_probe[owner][p];
                for (size_t i = 0; i < v.size(); i += TASK_GRAIN) {
                    tasks.push_back(ProbeTask{p, owner, i, std::min(i + TASK_GRAIN, v.size())});
                }
            }
        }

        std::atomic<size_t> next_task{0};

        // thread-local outputs
        vector<columnar_result_t> thread_out;
        thread_out.reserve(num_threads);
        for (size_t t = 0; t < num_threads; ++t) thread_out.emplace_back(out_cols);

        auto probe_worker = [&](size_t tid) {
            auto& tout = thread_out[tid];

            while (true) {
                size_t task_i = next_task.fetch_add(1, std::memory_order_relaxed);
                if (task_i >= tasks.size()) break;

                const ProbeTask& task = tasks[task_i];
                auto& vec = locals_probe[task.tid_owner][task.part];

                for (size_t k = task.begin; k < task.end; ++k) {
                    size_t pr = vec[k];

                    value_t kv = probe_cols[probe_key_attr].get_val(pr);
                    if (is_null(kv)) continue;

                    int32_t key = get_int32(kv);
                    uint64_t h  = mix64(static_cast<uint32_t>(key));
                    uint64_t slot = h >> shift;

                    if (slot >= DIR_SIZE) continue;

                    // Bloom/tag check (paper): quickly skip slots that cannot contain this key
                    const uint16_t tagMask = compute_tag_mask(h);
                    const uint16_t slotTag = dir_get_tag(directory[static_cast<ptrdiff_t>(slot)]);
                    if ((slotTag & tagMask) != tagMask) continue;

                    // Figure-2 directory[-1] trick: begin = directory[slot-1]>>16, end = directory[slot]>>16
                    uint64_t end_off   = dir_get_val(directory[static_cast<ptrdiff_t>(slot)]);
                    uint64_t begin_off = dir_get_val(directory[static_cast<ptrdiff_t>(slot) - 1]);

                    size_t begin = static_cast<size_t>(begin_off);
                    size_t end   = static_cast<size_t>(end_off);

                    for (size_t ti = begin; ti < end; ++ti) {
                        const BuildTuple& bt = tupleStorage[ti];
                        if (bt.key != key) continue;

                        const size_t build_r = bt.rowid;

                        for (size_t oc = 0; oc < out_cols; ++oc) {
                            auto [from_left, idx] = map[oc];
                            value_t src;

                            if (join.build_left) {
                                // build=left, probe=right
                                src = from_left ? left[idx].get_val(build_r) : right[idx].get_val(pr);
                            } else {
                                // build=right, probe=left
                                src = from_left ? left[idx].get_val(pr) : right[idx].get_val(build_r);
                            }
                            tout[oc].append(src);
                        }
                    }
                }
            }
        };

        {
            vector<std::thread> ts;
            ts.reserve(num_threads);
            for (size_t t = 0; t < num_threads; ++t) ts.emplace_back(probe_worker, t);
            for (auto& th : ts) th.join();
        }

        // Phase 5: Single-threaded aggregation of results
        for (size_t t = 0; t < num_threads; ++t) {
            for (size_t oc = 0; oc < out_cols; ++oc) {
                auto& src_col = thread_out[t][oc];
                const size_t n = src_col.num_rows();
                for (size_t r = 0; r < n; ++r) out[oc].append(src_col.get_val(r));
            }
        }

        return out;
    }

    #pragma endregion

    #pragma region Execute_scan_columnar

    // Executes a scan node using the columnar scanning function
    columnar_result_t execute_scan_columnar(const Plan& plan, const ScanNode& scan, const vector<tuple<size_t, DataType>>& output_attrs) {
        auto table_id = scan.base_table_id;
        auto& input = plan.inputs[table_id];
        return new_copy_scan_columnar(input, output_attrs, static_cast<uint32_t>(table_id));
    }

    // Recursively executes a node in columnar mode
    columnar_result_t execute_impl_columnar(const Plan& plan, size_t node_idx) {
        auto& node = plan.nodes[node_idx];
        return visit(
            [&](const auto& value) -> columnar_result_t {
                using T = decay_t<decltype(value)>;
                if constexpr (is_same_v<T, JoinNode>) {
                    return execute_hash_join_columnar_store(plan, value, node.output_attrs);
                }else {
                    return execute_scan_columnar(plan, value, node.output_attrs);
                }
            },
            node.data
        );
    }

    #pragma endregion

    #pragma region Execute

    // Entry point: executes the entire columnar query plan
    // Converts final results to row format and back to columnar format
    ColumnarTable execute(const Plan& plan, [[maybe_unused]] void* context) {
        const auto& root_node = plan.nodes[plan.root];
        columnar_result_t root_cols;

        if (holds_alternative<JoinNode>(root_node.data)) {
            const auto& join = get<JoinNode>(root_node.data);
            root_cols = execute_hash_join_columnar_store(plan, join, root_node.output_attrs);
        } else {
            root_cols = execute_impl_columnar(plan, plan.root);
        }

        namespace views = ranges::views;
        auto ret_types  = plan.nodes[plan.root].output_attrs
                    | views::transform([](const auto& v) { return get<1>(v); })
                    | ranges::to<vector<DataType>>();

        // Convert columnar β†’ row-based β†’ columnar
        Table table = columnar_to_table(root_cols, ret_types, plan.inputs);
        return table.to_columnar();
    }

    #pragma endregion

    #pragma region Unused functions

    // Context creation
    void* build_context() { return nullptr; }

    // Context destruction
    void destroy_context(void* context) {}

    #pragma endregion

} // namespace Contest
