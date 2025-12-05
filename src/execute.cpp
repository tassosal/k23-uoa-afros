
#pragma region 1.1

// 1.1 //////////////////////////

#include <hardware.h>
#include <plan.h>
#include <table.h>
#include <iostream>
#include "../include/robin_hood_hash.h"
#include "../include/hopscotch_hash.h"
#include "../include/cuckoo_hash.h"
#include "../include/hash_config.h"
#include "../include/value_t.h"
#include "../include/inner_column.h"
#include "../include/unchained_hash.h"

namespace Contest {

    using ExecuteResult = std::vector<std::vector<value_t>>;

    // Recursive execution helper
    ExecuteResult execute_impl(const Plan& plan, size_t node_idx);

    #pragma region Helpers

    // Read a VARCHAR string from a column given a page index and byte offset.
    // Handles three cases:
    //   * 0xFFFF: long-string head page (may span multiple pages)
    //   * 0xFFFE: continuation page (invalid to reference directly)
    //   * normal VARCHAR page: strings stored with offsets
    static std::string read_string_from_column(
        const Column& column,
        uint32_t page_idx,
        uint32_t byte_offset_in_page)
    {
        const uint8_t* page =
            reinterpret_cast<const uint8_t*>(column.pages[page_idx]);

        uint16_t tag = *reinterpret_cast<const uint16_t*>(page);

        // CASE 1 — long string: gather segments from consecutive pages
        if (tag == 0xFFFF)
        {
            std::string out;
            uint32_t p = page_idx;

            // Iterate through head + continuation pages
            while (p < column.pages.size()) {
                const uint8_t* cpage =
                    reinterpret_cast<const uint8_t*>(column.pages[p]);
                uint16_t ctag = *reinterpret_cast<const uint16_t*>(cpage);
                if (ctag != 0xFFFF && ctag != 0xFFFE) break;

                uint16_t chars_in_page = *reinterpret_cast<const uint16_t*>(cpage + 2);
                out.append(reinterpret_cast<const char*>(cpage + 4),
                        chars_in_page);

                ++p;
            }
            return out;
        }

        // CASE 2 continuation page directly referenced (invalid)
        if (tag == 0xFFFE)
            throw std::runtime_error("string_ref references continuation page");

        // CASE 3 normal VARCHAR page using per-row offsets
        uint16_t num_rows = tag;
        uint16_t num_non_null =
            *reinterpret_cast<const uint16_t*>(page + 2);

        const uint16_t* offsets =
            reinterpret_cast<const uint16_t*>(page + 4);

        const char* data_begin =
            reinterpret_cast<const char*>(page + 4 + num_non_null * 2);

        // Find which string begins at this byte offset
        uint32_t data_base = (uint32_t)(data_begin - reinterpret_cast<const char*>(page));

        uint32_t prev_off = 0;
        for (uint32_t i = 0; i < num_non_null; i++) {
            uint32_t start = data_base + prev_off;
            uint32_t end   = data_base + offsets[i];

            if (start == byte_offset_in_page) {
                return std::string(reinterpret_cast<const char*>(page + start),
                                end - start);
            }

            prev_off = offsets[i];
        }

        throw std::runtime_error("offset not found in VARCHAR page");
    }

    // Convert internal value_t to high-level Data object
    static Data materialize_value_t_to_Data(const std::vector<ColumnarTable>& inputs, value_t v) {
        if (is_null(v)) return std::monostate{};
        else if (is_int32(v)) return get_int32(v);
        else if (is_string_ref(v)) {
            uint32_t table_id, col_id, byte_offset;
            uint64_t page_id;
            decode_string_ref(v, table_id, col_id, page_id, byte_offset);
            return read_string_from_column(inputs[table_id].columns[col_id], page_id, byte_offset);
        } else throw std::runtime_error("unknown value_t tag");
    }

    // Convert a 2D array of value_t rows → Data rows (strings, ints, nulls)
    static std::vector<std::vector<Data>> convert_value_rows_to_Data_rows(
        const ExecuteResult& vr,
        const std::vector<ColumnarTable>& inputs)
    {
        std::vector<std::vector<Data>> out;
        out.reserve(vr.size());
        for (const auto& row : vr) {
            std::vector<Data> dro(row.size());
            for (size_t c = 0; c < row.size(); ++c)
                dro[c] = materialize_value_t_to_Data(inputs, row[c]);
            out.emplace_back(std::move(dro));
        }
        return out;
    }

    #pragma endregion

    #pragma region New copy_scan

    // Read a single bit from a bitmap (NULL/not-NULL)
    bool new_get_bitmap(const uint8_t* bitmap, uint16_t idx) {
        auto byte_idx = idx / 8;
        auto bit      = idx % 8;
        return bitmap[byte_idx] & (1u << bit);
    }

    // Scan the given table and produce a row-major vector of value_t
    std::vector<std::vector<value_t>> new_copy_scan(
        const ColumnarTable& table,
        const std::vector<std::tuple<size_t, DataType>>& output_attrs,
        uint32_t table_id)
    {
        namespace views = ranges::views;

        size_t num_cols = output_attrs.size();
        size_t num_rows = table.num_rows;

        // Initialize all results as NULLs
        std::vector<std::vector<value_t>> results(
            num_rows,
            std::vector<value_t>(num_cols, make_null_value())
        );

        // Work chunk assigned to one thread
        auto task = [&](size_t begin, size_t end) {

            for (size_t out_col = begin; out_col < end; ++out_col) {
                size_t col_id = std::get<0>(output_attrs[out_col]);
                const auto& column = table.columns[col_id];

                // Build mapping from page index → starting logical row
                std::vector<size_t> page_row_base;
                page_row_base.reserve(column.pages.size());
                size_t acc = 0;
                for (auto* p : column.pages) {
                    const uint8_t* pg = reinterpret_cast<const uint8_t*>(p->data);
                    uint16_t nr = *reinterpret_cast<const uint16_t*>(pg);
                    // long string pages count as 1 row, continuation as 0, normal adds nr rows
                    page_row_base.push_back(acc);
                    if (nr == 0xFFFF) acc += 1;
                    else if (nr == 0xFFFE) acc += 0;
                    else acc += nr;
                }

                uint64_t page_index = 0;

                // Thread-local result buffer to avoid races
                std::vector<value_t> local_col_results(num_rows, make_null_value());

                // Iterate over all pages of this column
                for (auto* page_ptr : column.pages | views::transform([](auto* p){ return p->data; }))
                {
                    const uint8_t* page = reinterpret_cast<const uint8_t*>(page_ptr);
                    uint16_t num_rows_in_page = *reinterpret_cast<const uint16_t*>(page);

                    switch (column.type) {

                    case DataType::INT32: {
                        // Skip string special pages
                        if (num_rows_in_page == 0xFFFF || num_rows_in_page == 0xFFFE) {
                            page_index++;
                            break;
                        }

                        // INT32 page: values + bitmap
                        const int32_t* data_begin = reinterpret_cast<const int32_t*>(page + 4);
                        const uint8_t* bitmap = page + PAGE_SIZE - ((num_rows_in_page + 7) / 8);
                        uint16_t data_idx = 0;

                        // Read each row and check bitmap for NULL or VALUE
                        for (uint16_t r = 0; r < num_rows_in_page; r++) {
                            size_t row_id = page_row_base[page_index] + r;
                            if (row_id >= num_rows) throw std::runtime_error("row_idx");

                            if (new_get_bitmap(bitmap, r)) {
                                local_col_results[row_id] = make_int32_value(data_begin[data_idx++]);
                            }
                        }

                        break;
                    }

                    case DataType::INT64:
                    case DataType::FP64:
                        // Not supported by value_t
                        throw std::runtime_error("value_t currently supports only INT32 + STRING");

                    case DataType::VARCHAR: {

                        // long string begin page → exactly one logical row
                        if (num_rows_in_page == 0xFFFF) {
                            size_t row_id = page_row_base[page_index];
                            if (row_id >= num_rows) throw std::runtime_error("row_idx");
                            // Store a reference to the string
                            local_col_results[row_id] = make_string_ref(table_id, static_cast<uint32_t>(col_id), page_index, 4u);
                            page_index++;
                            continue;
                        }

                        // continuation page → contributes zero logical rows
                        if (num_rows_in_page == 0xFFFE) {
                            page_index++;
                            continue;
                        }

                        // normal varchar page
                        uint16_t num_non_null = *reinterpret_cast<const uint16_t*>(page + 2);
                        const uint16_t* offset_begin = reinterpret_cast<const uint16_t*>(page + 4);
                        const char* data_begin = reinterpret_cast<const char*>(page + 4 + num_non_null * 2);
                        const uint8_t* bitmap = page + PAGE_SIZE - ((num_rows_in_page + 7) / 8);

                        uint16_t data_idx = 0;
                        uint32_t local_accum = 0;

                        // Iterate through rows in this page
                        for (uint16_t r = 0; r < num_rows_in_page; r++) {
                            size_t row_id = page_row_base[page_index] + r;
                            if (row_id >= num_rows) throw std::runtime_error("row_idx");

                            if (new_get_bitmap(bitmap, r)) {
                                // Compute offset of string inside this page
                                uint16_t next_off = offset_begin[data_idx++];
                                uint32_t byte_offset_in_page = static_cast<uint32_t>((data_begin - reinterpret_cast<const char*>(page)) + local_accum);
                                // Create string reference
                                local_col_results[row_id] = make_string_ref(table_id, static_cast<uint32_t>(col_id), page_index, byte_offset_in_page);
                                local_accum = next_off;
                            }
                        }

                        break;
                    }
                    } // switch column type

                    page_index++;
                }

                // Write local results into the shared final matrix
                for (size_t r = 0; r < num_rows; ++r)
                    results[r][out_col] = local_col_results[r];
            }
        };

        // Parallel execution of column tasks
        filter_tp.run(task, num_cols);
        return results;
    }

    #pragma endregion

    #pragma region JoinAlgorithm

    // Implements hash join logic using different hash table backends (robin hood, hopscotch, cuckoo, etc.)
    struct JoinAlgorithm {
        bool build_left;
        ExecuteResult& left;
        ExecuteResult& right;
        ExecuteResult& results;
        size_t left_col, right_col;
        const std::vector<std::tuple<size_t, DataType>>& output_attrs;

        // Build mapping for output columns: where each result column comes from (left/right)
        std::vector<std::pair<bool, size_t>> prepare_mapping() {
            size_t left_cols  = left.empty()  ? 0 : left[0].size();
            size_t right_cols = right.empty() ? 0 : right[0].size();

            std::vector<std::pair<bool, size_t>> map;
            map.reserve(output_attrs.size());

            for (auto [attr_idx, _] : output_attrs) {
                if (attr_idx < left_cols) map.emplace_back(true, attr_idx);  // from left table
                else                      map.emplace_back(false, attr_idx - left_cols); // from right
            }
            return map;
        }

        // Generic run() for any key type T supported by the hash table implementation
        template <class T>
        void run() {
            HashTable<T> hash_table;

            // Extract key from value_t
            auto get_key = [](value_t v) -> T {
                if (is_null(v)) throw std::runtime_error("null key");
                if constexpr (std::is_same_v<T,int32_t>) {
                    if (!is_int32(v)) throw std::runtime_error("wrong type");
                    return get_int32(v);
                } else throw std::runtime_error("unsupported key type");
            };

            auto map = prepare_mapping();

            if (build_left) {
                // Build phase: insert left rows into hash table
                for (size_t i = 0; i < left.size(); ++i)
                    if (!is_null(left[i][left_col])) hash_table.Insert(get_key(left[i][left_col]), i);

                // Probe phase: check matching keys from right rows
                for (size_t i = 0; i < right.size(); ++i) {
                    if (is_null(right[i][right_col])) continue;
                    auto* matches = hash_table.Search(get_key(right[i][right_col]));
                    if (!matches) continue;

                    // For each match, build output row from both tables
                    for (auto li : *matches) {
                        std::vector<value_t> out_row;
                        out_row.reserve(map.size());
                        for (auto& m : map)
                            out_row.push_back(m.first ? left[li][m.second] : right[i][m.second]);
                        results.push_back(std::move(out_row));
                    }
                }
            } else {
                // Build phase on right side
                for (size_t i = 0; i < right.size(); ++i)
                    if (!is_null(right[i][right_col])) hash_table.Insert(get_key(right[i][right_col]), i);

                // Probe with left rows
                for (size_t i = 0; i < left.size(); ++i) {
                    if (is_null(left[i][left_col])) continue;
                    auto* matches = hash_table.Search(get_key(left[i][left_col]));
                    if (!matches) continue;

                    // Construct output rows
                    for (auto ri : *matches) {
                        std::vector<value_t> out_row;
                        out_row.reserve(map.size());
                        for (auto& m : map)
                            out_row.push_back(m.first ? left[i][m.second] : right[ri][m.second]);
                        results.push_back(std::move(out_row));
                    }
                }
            }
        }
    };

    #pragma endregion

    #pragma region Execute_hash_join

    // Execute a hash join between two child nodes in the plan
    ExecuteResult execute_hash_join(
        const Plan& plan,
        const JoinNode& join,
        const std::vector<std::tuple<size_t, DataType>>& output_attrs) {

        auto left_idx  = join.left;
        auto right_idx = join.right;

        // Recursively execute both children
        auto left_v  = execute_impl(plan, left_idx);
        auto right_v = execute_impl(plan, right_idx);

        ExecuteResult results;
        results.reserve(256);

        // Configure a join algorithm instance
        JoinAlgorithm join_algorithm{
            .build_left   = join.build_left,
            .left         = left_v,
            .right        = right_v,
            .results      = results,
            .left_col     = join.left_attr,
            .right_col    = join.right_attr,
            .output_attrs = output_attrs
        };

        // Dispatch based on the type of join key
        if (join.build_left) {
            auto key_type = std::get<1>(plan.nodes[left_idx].output_attrs[join.left_attr]);
            switch (key_type) {
                case DataType::INT32:   join_algorithm.run<int32_t>(); break;
                case DataType::INT64:   throw std::runtime_error("INT64 join keys not supported");
                case DataType::FP64:    throw std::runtime_error("FP64 join keys not supported");
                case DataType::VARCHAR: throw std::runtime_error("VARCHAR join keys not supported");
            }
        } else {
            auto key_type = std::get<1>(plan.nodes[right_idx].output_attrs[join.right_attr]);
            switch (key_type) {
                case DataType::INT32:   join_algorithm.run<int32_t>(); break;
                case DataType::INT64:   throw std::runtime_error("INT64 join keys not supported");
                case DataType::FP64:    throw std::runtime_error("FP64 join keys not supported");
                case DataType::VARCHAR: throw std::runtime_error("VARCHAR join keys not supported");
            }
        }

        return results;
    }

    #pragma endregion

    // Execute a table scan node
    ExecuteResult execute_scan(const Plan&               plan,
        const ScanNode&                                  scan,
        const std::vector<std::tuple<size_t, DataType>>& output_attrs) {
        auto  table_id = scan.base_table_id;
        auto& input    = plan.inputs[table_id];
        return new_copy_scan(input, output_attrs, static_cast<uint32_t>(table_id));
    }

    // Recursively execute a node of the plan tree
    ExecuteResult execute_impl(const Plan& plan, size_t node_idx) {
        auto& node = plan.nodes[node_idx];
        return std::visit(
            [&](const auto& value) -> ExecuteResult {
                using T = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<T, JoinNode>) {
                    // Join node → execute hash join
                    return execute_hash_join(plan, value, node.output_attrs);
                } else {
                    // Scan node → execute table scan
                    return execute_scan(plan, value, node.output_attrs);
                }
            },
            node.data);
    }

    // Entry point: executes query plan → returns columnar table as result
    ColumnarTable execute(const Plan& plan, [[maybe_unused]] void* context) {
        namespace views = ranges::views;

        // Run full plan (value_t rows)
        auto ret_v = execute_impl(plan, plan.root);

        // Convert internal value_t rows to user-facing Data rows
        auto ret_data_rows = convert_value_rows_to_Data_rows(ret_v, plan.inputs);

        // Extract final output column types
        auto ret_types  = plan.nodes[plan.root].output_attrs
                    | views::transform([](const auto& v) { return std::get<1>(v); })
                    | ranges::to<std::vector<DataType>>();

        // Package into a row-major Table, then convert to columnar format
        Table table{std::move(ret_data_rows), std::move(ret_types)};
        return table.to_columnar();
    }

    #pragma region Unused functions

    // Context object creation
    void* build_context() {
        return nullptr;
    }

    // Context destruction
    void destroy_context([[maybe_unused]] void* context) {}

    #pragma endregion

} // namespace Contest

#pragma endregion
