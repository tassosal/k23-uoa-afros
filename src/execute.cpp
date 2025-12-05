#pragma region 2

// 2 //////////////////////////

#include <hardware.h>
#include <plan.h>
#include <table.h>
#include <iostream>
#include <memory>
#include <unordered_map>
#include "../include/hash_config.h"
#include "../include/value_t.h"
#include "../include/inner_column.h"
#include "../include/column_store.h"

namespace Contest {

    using namespace std;
    using columnar_result_t = vector<column_t>;

    // Recursive executor for columnar query plans
    columnar_result_t execute_impl_columnar(const Plan& plan, size_t node_idx);

    #pragma region Helpers

    // Reads and reconstructs a string from a VARCHAR column page.
    // Handles normal VARCHAR pages, long-string head pages (0xFFFF), and continuation pages (0xFFFE).
    static string read_string_from_column(const Column& column, uint32_t page_idx, uint32_t byte_offset_in_page){
        const uint8_t* page = reinterpret_cast<const uint8_t*>(column.pages[page_idx]);

        uint16_t tag = *reinterpret_cast<const uint16_t*>(page);

        // CASE 1: long string head page (special tag 0xFFFF)
        // This means a string spans multiple pages. We must concatenate data from all
        // consecutive 0xFFFF (head) or 0xFFFE (continuation) pages.
        if (tag == 0xFFFF){
            string out;
            uint32_t p = page_idx;

            while (p < column.pages.size()) {
                const uint8_t* cpage = reinterpret_cast<const uint8_t*>(column.pages[p]);
                uint16_t ctag = *reinterpret_cast<const uint16_t*>(cpage);

                // If the next page is not part of the long-string chain, stop.
                if (ctag != 0xFFFF && ctag != 0xFFFE) {
                    break;
                }

                // chars_in_page is how many bytes of string content this page contains
                uint16_t chars_in_page = *reinterpret_cast<const uint16_t*>(cpage + 2);
                out.append(reinterpret_cast<const char*>(cpage + 4), chars_in_page);

                ++p;
            }
            return out;
        }

        // CASE 2: continuation page alone should not be referenced
        if (tag == 0xFFFE){
            throw runtime_error("string_ref references continuation page");
        }

        // CASE 3: normal VARCHAR page
        uint16_t num_rows = tag;
        uint16_t num_non_null = *reinterpret_cast<const uint16_t*>(page + 2);

        // Offset array storing end offsets of each non-null string
        const uint16_t* offsets = reinterpret_cast<const uint16_t*>(page + 4);

        // Start of actual string data in the page
        const char* data_begin = reinterpret_cast<const char*>(page + 4 + num_non_null * 2);

        // Locate the string whose starting offset matches byte_offset_in_page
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

    // Convert internal compact value_t to the external Data type.
    static Data materialize_value_t_to_Data(const vector<ColumnarTable>& inputs, value_t v) {
        if (is_null(v)) {
            return monostate{};
        }else if (is_int32(v)) {
            return get_int32(v);
        }else if (is_string_ref(v)) {
            // Extract string reference fields
            uint32_t table_id, col_id, byte_offset;
            uint64_t page_id;

            decode_string_ref(v, table_id, col_id, page_id, byte_offset);

            // Use helper to fetch actual string
            return read_string_from_column(inputs[table_id].columns[col_id], (uint32_t)page_id, byte_offset);
        } else {
            throw runtime_error("unknown value_t tag");
        }
    }

    // Convert a set of column_t (columnar format) into a row-based Table.
    static Table columnar_to_table(const columnar_result_t& cols, const vector<DataType>& types, const vector<ColumnarTable>& inputs) {
        size_t num_cols = cols.size();
        size_t num_rows = (num_cols == 0) ? 0 : cols[0].num_rows();

        vector<vector<Data>> rows;
        rows.reserve(num_rows);

        // Reconstruct rows by reading columnar data row-by-row
        for (size_t r = 0; r < num_rows; ++r) {
            vector<Data> row;
            row.reserve(num_cols);

            for (size_t c = 0; c < num_cols; ++c) {
                const value_t& v = cols[c].get(r);
                row.push_back(materialize_value_t_to_Data(inputs, v));
            }
            rows.push_back(move(row));
        }
        return Table{move(rows), types};
    }

    #pragma endregion

    #pragma region New_copy_scan_columnar

    // Check if a row is NULL or not via null-bitmap.
    bool new_get_bitmap(const uint8_t* bitmap, uint16_t idx) {
        auto byte_idx = idx / 8;
        auto bit      = idx % 8;
        return bitmap[byte_idx] & (1u << bit);
    }

    // Main "scan" function for reading a ColumnarTable into internal column_t structures.
    // Handles INT32, VARCHAR, long strings, nulls, and page-based layout.
    columnar_result_t new_copy_scan_columnar(const ColumnarTable& table, const vector<tuple<size_t, DataType>>& output_attrs, uint32_t table_id){
        namespace views = ranges::views;

        size_t num_cols = output_attrs.size();
        size_t num_rows = table.num_rows;

        columnar_result_t results;
        results.resize(num_cols);

        // Reserve capacity in advance to avoid reallocations
        for (size_t c = 0; c < num_cols; ++c){
            results[c].reserve_rows(num_rows);
        }

        // For each output column required
        for (size_t out_col = 0; out_col < num_cols; ++out_col) {
            size_t col_id = get<0>(output_attrs[out_col]);
            const auto& column = table.columns[col_id];

            // Build a cumulative row count per page
            vector<size_t> page_row_base;
            page_row_base.reserve(column.pages.size());

            size_t acc = 0;
            for (auto* p : column.pages) {
                const uint8_t* pg = reinterpret_cast<const uint8_t*>(p->data);
                uint16_t nr = *reinterpret_cast<const uint16_t*>(pg);

                page_row_base.push_back(acc);

                // Long-string and continuation pages represent virtual row counts
                if (nr == 0xFFFF){
                    acc += 1;
                }else if (nr == 0xFFFE) {
                    acc += 0;
                }else {
                    acc += nr;
                }
            }

            uint64_t page_index = 0;

            // Iterate through actual pages
            for (auto* page_ptr : column.pages | views::transform([](auto* p){ return p->data; })){

                const uint8_t* page = reinterpret_cast<const uint8_t*>(page_ptr);
                uint16_t num_rows_in_page = *reinterpret_cast<const uint16_t*>(page);

                switch (column.type) {

                // INT32 column decoding
                case DataType::INT32: {
                    // Skip special string pages; INT column won't have them normally,
                    // but guard is here for robustness.
                    if (num_rows_in_page == 0xFFFF || num_rows_in_page == 0xFFFE) {
                        page_index++;
                        break;
                    }

                    // INT32 values start at byte 4
                    const int32_t* data_begin = reinterpret_cast<const int32_t*>(page + 4);

                    // Null bitmap stored at end of page
                    const uint8_t* bitmap = page + PAGE_SIZE - ((num_rows_in_page + 7) / 8);
                    uint16_t data_idx = 0;

                    for (uint16_t r = 0; r < num_rows_in_page; r++) {
                        size_t row_id = page_row_base[page_index] + r;

                        if (row_id >= num_rows) {
                            throw runtime_error("row_idx");
                        }

                        // Check null bitmap
                        if (new_get_bitmap(bitmap, r)) {
                            results[out_col].append(make_int32_value(data_begin[data_idx++]));
                        } else {
                            results[out_col].append(make_null_value());
                        }
                    }

                    break;
                }

                // Unsupported numeric types for this project
                case DataType::INT64:
                case DataType::FP64:
                    throw runtime_error("value_t currently supports only INT32 + STRING");

                // VARCHAR column decoding
                case DataType::VARCHAR: {

                    // Long-string head page
                    if (num_rows_in_page == 0xFFFF) {
                        size_t row_id = page_row_base[page_index];
                        if (row_id >= num_rows) {
                            throw runtime_error("row_idx");
                        }

                        // Store a reference to string head
                        results[out_col].append(make_string_ref(table_id, static_cast<uint32_t>(col_id), page_index, 4u));
                        page_index++;
                        continue;
                    }

                    // Continuation pages belong to a long string; no row emitted
                    if (num_rows_in_page == 0xFFFE) {
                        page_index++;
                        continue;
                    }

                    // Normal VARCHAR page
                    uint16_t num_non_null = *reinterpret_cast<const uint16_t*>(page + 2);
                    const uint16_t* offset_begin = reinterpret_cast<const uint16_t*>(page + 4);
                    const char* data_begin = reinterpret_cast<const char*>(page + 4 + num_non_null * 2);
                    const uint8_t* bitmap = page + PAGE_SIZE - ((num_rows_in_page + 7) / 8);

                    uint16_t data_idx = 0;
                    uint32_t local_accum = 0;

                    for (uint16_t r = 0; r < num_rows_in_page; r++) {
                        size_t row_id = page_row_base[page_index] + r;
                        if (row_id >= num_rows) {
                            throw runtime_error("row_idx");
                        }

                        if (new_get_bitmap(bitmap, r)) {
                            // Ending offset for this string
                            uint16_t next_off = offset_begin[data_idx++];

                            // Compute the byte offset inside the page
                            uint32_t byte_offset_in_page =
                                static_cast<uint32_t>((data_begin -
                                reinterpret_cast<const char*>(page)) + local_accum);

                            // Store compact reference to string location
                            results[out_col].append(make_string_ref(
                                table_id,
                                static_cast<uint32_t>(col_id),
                                page_index,
                                byte_offset_in_page
                            ));

                            local_accum = next_off;
                        } else {
                            results[out_col].append(make_null_value());
                        }
                    }

                    break;
                }
                }

                page_index++;
            } // pages
        } // columns

        return results;
    }

    #pragma endregion

    #pragma region Hash_join_columnar

    // Columnar hash join executor using value_t and column_t.
    columnar_result_t execute_hash_join_columnar_store(const Plan& plan, const JoinNode& join, const vector<tuple<size_t, DataType>>& output_attrs){
        // Execute left and right child nodes
        columnar_result_t left = execute_impl_columnar(plan, join.left);
        columnar_result_t right = execute_impl_columnar(plan, join.right);

        size_t out_cols = output_attrs.size();
        columnar_result_t out;
        out.resize(out_cols);

        // Build mapping: which output col comes from left/right
        size_t left_cols = left.empty() ? 0 : left.size();
        vector<pair<bool,size_t>> map;
        map.reserve(output_attrs.size());

        for (auto [attr_idx, _] : output_attrs) {
            if (attr_idx < left_cols){
                map.emplace_back(true, attr_idx);        // from left
            }else{
                map.emplace_back(false, attr_idx - left_cols); // from right
            }
        }

        // Choose build/probe side
        if (join.build_left) {
            // Build hash table from LEFT side rows
            unordered_map<int32_t, vector<size_t>> ht;
            size_t left_rows = left.empty() ? 0 : left[0].num_rows();

            for (size_t r = 0; r < left_rows; ++r) {
                const value_t& kv = left[join.left_attr].get(r);
                if (is_null(kv)) {
                    continue;
                }

                int32_t key = get_int32(kv);
                ht[key].push_back(r);
            }

            // Probe using RIGHT side
            size_t right_rows = right.empty() ? 0 : right[0].num_rows();
            for (size_t rr = 0; rr < right_rows; ++rr) {
                const value_t& kv = right[join.right_attr].get(rr);
                if (is_null(kv)){
                    continue;
                }

                int32_t key = get_int32(kv);
                auto it = ht.find(key);
                if (it == ht.end()) {
                    continue;
                }

                // For every matching left row, append joined row
                for (size_t lrow : it->second) {
                    for (size_t oc = 0; oc < out_cols; ++oc) {
                        auto [from_left, idx] = map[oc];
                        const value_t& src = from_left ? left[idx].get(lrow)
                                                       : right[idx].get(rr);
                        out[oc].append(src);
                    }
                }
            }
        } else {
            // Build hash table from RIGHT side
            unordered_map<int32_t, vector<size_t>> ht;
            size_t right_rows = right.empty() ? 0 : right[0].num_rows();

            for (size_t r = 0; r < right_rows; ++r) {
                const value_t& kv = right[join.right_attr].get(r);
                if (is_null(kv)) continue;

                int32_t key = get_int32(kv);
                ht[key].push_back(r);
            }

            // Probe using LEFT side
            size_t left_rows = left.empty() ? 0 : left[0].num_rows();
            for (size_t lr = 0; lr < left_rows; ++lr) {
                const value_t& kv = left[join.left_attr].get(lr);
                if (is_null(kv)) continue;

                int32_t key = get_int32(kv);
                auto it = ht.find(key);
                if (it == ht.end()) continue;

                for (size_t rrow : it->second) {
                    for (size_t oc = 0; oc < out_cols; ++oc) {
                        auto [from_left, idx] = map[oc];
                        const value_t& src = from_left ? left[idx].get(lr)
                                                       : right[idx].get(rrow);
                        out[oc].append(src);
                    }
                }
            }
        }

        return out;
    }

    #pragma endregion

    #pragma region Execute_scan_columnar

    // Execute ScanNode using columnar scanning
    columnar_result_t execute_scan_columnar(const Plan& plan, const ScanNode& scan, const vector<tuple<size_t, DataType>>& output_attrs) {
        auto  table_id = scan.base_table_id;
        auto& input    = plan.inputs[table_id];
        return new_copy_scan_columnar(input, output_attrs, static_cast<uint32_t>(table_id));
    }

    // Recursive execution function for columnar mode
    columnar_result_t execute_impl_columnar(const Plan& plan, size_t node_idx) {
        auto& node = plan.nodes[node_idx];

        return visit(
            [&](const auto& value) -> columnar_result_t {
                using T = decay_t<decltype(value)>;

                if constexpr (is_same_v<T, JoinNode>) {
                    return execute_hash_join_columnar_store(plan, value, node.output_attrs);
                } else {
                    return execute_scan_columnar(plan, value, node.output_attrs);
                }
            },
            node.data);
    }

    #pragma endregion

    #pragma region Execute

    // Entry point: executes the full columnar execution plan.
    // Converts final results to row format, then back to columnar to match expected output.
    ColumnarTable execute(const Plan& plan, [[maybe_unused]] void* context) {
        const auto& root_node = plan.nodes[plan.root];
        columnar_result_t root_cols;

        // Select between join or scan execution at root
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

        // Convert columnar to row-based Table, then re-columnarize
        Table table = columnar_to_table(root_cols, ret_types, plan.inputs);
        return table.to_columnar();
    }

    #pragma endregion

    #pragma region Unused functions

    // Context constructor (unused)
    void* build_context() {
        return nullptr;
    }

    // Context destructor (unused)
    void destroy_context([[maybe_unused]] void* context) {}

    #pragma endregion

} // namespace Contest

#pragma endregion