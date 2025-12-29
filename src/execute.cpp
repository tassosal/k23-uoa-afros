// #pragma region 2

// // 2 //////////////////////////

// #include <hardware.h>
// #include <plan.h>
// #include <table.h>
// #include <iostream>
// #include <memory>
// #include <unordered_map>
// #include "../include/hash_config.h"
// #include "../include/value_t.h"
// #include "../include/inner_column.h"
// #include "../include/column_store.h"
// #include "../include/robin_hood_hash.h"
// #include "../include/hopscotch_hash.h"
// #include "../include/cuckoo_hash.h"
// #include "../include/unchained_hash.h"

// namespace Contest {

//     using namespace std;
//     using columnar_result_t = vector<column_t>;  // Type alias for a set of columns in columnar format

//     // Recursive executor for a given node index in a columnar query plan
//     columnar_result_t execute_impl_columnar(const Plan& plan, size_t node_idx);

//     #pragma region Helpers

//     // Reads and reconstructs a string from a VARCHAR column page.
//     // Handles:
//     //   - Normal VARCHAR pages
//     //   - Long string head pages (0xFFFF)
//     //   - Continuation pages (0xFFFE)
//     static string read_string_from_column(const Column& column, uint32_t page_idx, uint32_t byte_offset_in_page){
//         const uint8_t* page = reinterpret_cast<const uint8_t*>(column.pages[page_idx]);
//         uint16_t tag = *reinterpret_cast<const uint16_t*>(page);

//         // CASE 1: Long string head page
//         if (tag == 0xFFFF){
//             string out;
//             uint32_t p = page_idx;

//             // Concatenate data from consecutive head/continuation pages
//             while (p < column.pages.size()) {
//                 const uint8_t* cpage = reinterpret_cast<const uint8_t*>(column.pages[p]);
//                 uint16_t ctag = *reinterpret_cast<const uint16_t*>(cpage);

//                 // Stop if the next page is not part of long string
//                 if (ctag != 0xFFFF && ctag != 0xFFFE) break;

//                 uint16_t chars_in_page = *reinterpret_cast<const uint16_t*>(cpage + 2);
//                 out.append(reinterpret_cast<const char*>(cpage + 4), chars_in_page);

//                 ++p;
//             }
//             return out;
//         }

//         // CASE 2: Continuation page should not be directly referenced
//         if (tag == 0xFFFE){
//             throw runtime_error("string_ref references continuation page");
//         }

//         // CASE 3: Normal VARCHAR page
//         uint16_t num_rows = tag;
//         uint16_t num_non_null = *reinterpret_cast<const uint16_t*>(page + 2);
//         const uint16_t* offsets = reinterpret_cast<const uint16_t*>(page + 4);
//         const char* data_begin = reinterpret_cast<const char*>(page + 4 + num_non_null * 2);

//         uint32_t data_base = (uint32_t)(data_begin - reinterpret_cast<const char*>(page));
//         uint32_t prev_off = 0;
//         for (uint32_t i = 0; i < num_non_null; i++) {
//             uint32_t start = data_base + prev_off;
//             uint32_t end   = data_base + offsets[i];

//             if (start == byte_offset_in_page) {
//                 return string(reinterpret_cast<const char*>(page + start), end - start);
//             }

//             prev_off = offsets[i];
//         }

//         throw runtime_error("offset not found in VARCHAR page");
//     }

//     // Converts an internal value_t into a generic Data type
//     static Data materialize_value_t_to_Data(const vector<ColumnarTable>& inputs, value_t v) {
//         if (is_null(v)) {
//             return monostate{};
//         }else if (is_int32(v)) {
//             return get_int32(v);
//         }else if (is_string_ref(v)) {
//             // Extract table, column, page, and byte offset for string reference
//             uint32_t table_id, col_id, byte_offset;
//             uint64_t page_id;
//             decode_string_ref(v, table_id, col_id, page_id, byte_offset);
//             return read_string_from_column(inputs[table_id].columns[col_id], (uint32_t)page_id, byte_offset);
//         } else {
//             throw runtime_error("unknown value_t tag");
//         }
//     }

//     // // Converts a set of columnar results into a row-based Table
//     // static Table columnar_to_table(const columnar_result_t& cols, const vector<DataType>& types, const vector<ColumnarTable>& inputs) {
//     //     size_t num_cols = cols.size();
//     //     size_t num_rows = (num_cols == 0) ? 0 : cols[0].num_rows();

//     //     vector<vector<Data>> rows;
//     //     rows.reserve(num_rows);

//     //     // Construct rows from columns
//     //     for (size_t r = 0; r < num_rows; ++r) {
//     //         vector<Data> row;
//     //         row.reserve(num_cols);

//     //         for (size_t c = 0; c < num_cols; ++c) {
//     //             const value_t& v = cols[c].get(r);
//     //             row.push_back(materialize_value_t_to_Data(inputs, v));
//     //         }
//     //         rows.push_back(move(row));
//     //     }
//     //     return Table{move(rows), types};
//     // }

//     // Converts a set of columnar results into a row-based Table
//     static Table columnar_to_table(const columnar_result_t& cols, const vector<DataType>& types, const vector<ColumnarTable>& inputs)
//     {
//         size_t num_cols = cols.size();
//         size_t num_rows = (num_cols == 0) ? 0 : cols[0].num_rows();

//         vector<vector<Data>> rows(num_rows);
//         for (size_t r = 0; r < num_rows; ++r)
//             rows[r].reserve(num_cols);

//         for (size_t c = 0; c < num_cols; ++c) {
//             const auto dt = types[c];

//             if (dt == DataType::INT32) {
//                 for (size_t r = 0; r < num_rows; ++r) {
//                     value_t v = cols[c].get(r);
//                     if (is_null(v)) rows[r].push_back(std::monostate{});
//                     else rows[r].push_back(get_int32(v));   // ΔΕΝ κάνουμε is_int32(v)
//                 }
//             }
//             else if (dt == DataType::VARCHAR) {
//                 for (size_t r = 0; r < num_rows; ++r) {
//                     value_t v = cols[c].get(r);
//                     if (is_null(v)) {
//                         rows[r].push_back(std::monostate{});
//                     } else {
//                         uint32_t table_id, col_id, byte_offset;
//                         uint64_t page_id;
//                         decode_string_ref(v, table_id, col_id, page_id, byte_offset);
//                         rows[r].push_back(
//                             read_string_from_column(inputs[table_id].columns[col_id],
//                                                     (uint32_t)page_id,
//                                                     byte_offset)
//                         );
//                     }
//                 }
//             }
//             else {
//                 throw runtime_error("unsupported output type");
//             }
//         }

//         return Table{std::move(rows), types};
//     }

//     #pragma endregion

//     #pragma region HashMap_wrapper

//     template <typename KeyT, typename ValueT>
//     class HashMap {
//     public:
//         using BucketValue = ValueT;
//         using table_type = HashTable<KeyT>;  // expose type for is_same

//         // Insert key-value pairs before finalize
//         void insert(const KeyT& key, const ValueT& value) {
//             for (auto v : value) {
//                 table.Insert(key, v);  // safe: only pushes into temp_buckets
//             }
//         }

//         // Find existing mapping
//         std::vector<size_t>* find(const KeyT& key) {
//             return table.Search(key);
//         }

//         // Finalize the table (only once, used for unchained)
//         void finalize() {
//             table.Finalize();
//             table_finalized = true;
//         }

//     private:
//         HashTable<KeyT> table;         // uses implementation selected in hash_config.h
//         bool table_finalized = false;
//     };

//     #pragma endregion

//     #pragma region New_copy_scan_columnar

//     // Reads a single bit from a null bitmap (true = value exists, false = NULL)
//     bool new_get_bitmap(const uint8_t* bitmap, uint16_t idx) {
//         auto byte_idx = idx / 8;
//         auto bit      = idx % 8;
//         return bitmap[byte_idx] & (1u << bit);
//     }

//     // Reads a ColumnarTable into internal column_t structures
//     // Handles INT32, VARCHAR, long strings, nulls, and page layouts
//     columnar_result_t new_copy_scan_columnar(const ColumnarTable& table, const vector<tuple<size_t, DataType>>& output_attrs, uint32_t table_id){
//         namespace views = ranges::views;

//         size_t num_cols = output_attrs.size();
//         size_t num_rows = table.num_rows;
//         columnar_result_t results(num_cols);

//         // Reserve space to prevent repeated reallocations
//         for (size_t c = 0; c < num_cols; ++c){
//             results[c].reserve_rows(num_rows);
//         }

//         // Scan each output column
//         for (size_t out_col = 0; out_col < num_cols; ++out_col) {
//             size_t col_id = get<0>(output_attrs[out_col]);
//             const auto& column = table.columns[col_id];

//             // Compute cumulative row indices per page
//             vector<size_t> page_row_base;
//             page_row_base.reserve(column.pages.size());
//             size_t acc = 0;

//             for (auto* p : column.pages) {
//                 const uint8_t* pg = reinterpret_cast<const uint8_t*>(p->data);
//                 uint16_t nr = *reinterpret_cast<const uint16_t*>(pg);
//                 page_row_base.push_back(acc);
//                 if (nr == 0xFFFF) acc += 1;   // long string head page
//                 else if (nr == 0xFFFE) acc += 0; // continuation page
//                 else acc += nr;                // normal page
//             }

//             uint64_t page_index = 0;

//             // Iterate pages and decode based on data type
//             for (auto* page_ptr : column.pages | views::transform([](auto* p){ return p->data; })){
//                 const uint8_t* page = reinterpret_cast<const uint8_t*>(page_ptr);
//                 uint16_t num_rows_in_page = *reinterpret_cast<const uint16_t*>(page);

//                 switch (column.type) {
//                 case DataType::INT32: {
//                     if (num_rows_in_page == 0xFFFF || num_rows_in_page == 0xFFFE) { page_index++; break; }
//                     const int32_t* data_begin = reinterpret_cast<const int32_t*>(page + 4);
//                     const uint8_t* bitmap = page + PAGE_SIZE - ((num_rows_in_page + 7) / 8);
//                     uint16_t data_idx = 0;
//                     for (uint16_t r = 0; r < num_rows_in_page; r++) {
//                         size_t row_id = page_row_base[page_index] + r;
//                         if (row_id >= num_rows) throw runtime_error("row_idx");
//                         if (new_get_bitmap(bitmap, r)) results[out_col].append(make_int32_value(data_begin[data_idx++]));
//                         else results[out_col].append(make_null_value());
//                     }
//                     break;
//                 }
//                 case DataType::INT64:
//                 case DataType::FP64:
//                     throw runtime_error("value_t currently supports only INT32 + STRING");
//                 case DataType::VARCHAR: {
//                     if (num_rows_in_page == 0xFFFF) {
//                         size_t row_id = page_row_base[page_index];
//                         if (row_id >= num_rows) throw runtime_error("row_idx");
//                         results[out_col].append(make_string_ref(table_id, static_cast<uint32_t>(col_id), page_index, 4u));
//                         page_index++;
//                         continue;
//                     }
//                     if (num_rows_in_page == 0xFFFE) { 
//                         page_index++; 
//                         continue; 
//                     }

//                     uint16_t num_non_null = *reinterpret_cast<const uint16_t*>(page + 2);
//                     const uint16_t* offset_begin = reinterpret_cast<const uint16_t*>(page + 4);
//                     const char* data_begin = reinterpret_cast<const char*>(page + 4 + num_non_null * 2);
//                     const uint8_t* bitmap = page + PAGE_SIZE - ((num_rows_in_page + 7) / 8);

//                     uint16_t data_idx = 0;
//                     uint32_t local_accum = 0;

//                     for (uint16_t r = 0; r < num_rows_in_page; r++) {
//                         size_t row_id = page_row_base[page_index] + r;
//                         if (row_id >= num_rows) {
//                             throw runtime_error("row_idx");
//                         }

//                         if (new_get_bitmap(bitmap, r)) {
//                             uint16_t next_off = offset_begin[data_idx++];
//                             uint32_t byte_offset_in_page = static_cast<uint32_t>((data_begin - reinterpret_cast<const char*>(page)) + local_accum);
//                             results[out_col].append(make_string_ref(table_id, static_cast<uint32_t>(col_id), page_index, byte_offset_in_page));
//                             local_accum = next_off;
//                         } else {
//                             results[out_col].append(make_null_value());
//                         }
//                     }
//                     break;
//                 }
//                 }

//                 page_index++;
//             }
//         }

//         return results;
//     }

//     #pragma endregion

//     #pragma region Hash_join_columnar

//     // Implements a columnar hash join using value_t and column_t.
//     columnar_result_t execute_hash_join_columnar_store(const Plan& plan, const JoinNode& join, const vector<tuple<size_t, DataType>>& output_attrs){
//         // Execute left and right child nodes
//         columnar_result_t left = execute_impl_columnar(plan, join.left);
//         columnar_result_t right = execute_impl_columnar(plan, join.right);

//         size_t out_cols = output_attrs.size();
//         columnar_result_t out(out_cols);

//         // Map output columns to left/right source
//         size_t left_cols = left.empty() ? 0 : left.size();
//         vector<pair<bool,size_t>> map;
//         map.reserve(output_attrs.size());
//         for (auto [attr_idx, _] : output_attrs) {
//             if (attr_idx < left_cols) map.emplace_back(true, attr_idx);
//             else map.emplace_back(false, attr_idx - left_cols);
//         }

//         // Build/probe side selection
//         if (join.build_left) {
//             // Use any Hashing implementation selected by the hahs_config.h
//             HashMap<int32_t, vector<size_t>> ht;
//             size_t left_rows = left.empty() ? 0 : left[0].num_rows();
//             for (size_t r = 0; r < left_rows; ++r) {
//                 const value_t& kv = left[join.left_attr].get(r);
//                 if (is_null(kv)) {
//                     continue;
//                 }
//                 int32_t key = get_int32(kv);
//                 ht.insert(key, std::vector<size_t>{r});     // safe, before finalize
//             }

//             // Only finalize if the underlying table is UnchainedHashTable
//             if constexpr (std::is_same_v<decltype(ht)::table_type, UnchainedHashTable<int32_t>>) {
//                 ht.finalize();
//             }

//             // Probe using right side
//             size_t right_rows = right.empty() ? 0 : right[0].num_rows();
//             for (size_t rr = 0; rr < right_rows; ++rr) {
//                 const value_t& kv = right[join.right_attr].get(rr);
//                 if (is_null(kv)) {
//                     continue;
//                 }
//                 int32_t key = get_int32(kv);
//                 auto* vec = ht.find(key);
//                 if (!vec) {
//                     continue;
//                 }
//                 for (size_t lrow : *vec) {
//                     for (size_t oc = 0; oc < out_cols; ++oc) {
//                         auto [from_left, idx] = map[oc];
//                         const value_t& src = from_left ? left[idx].get(lrow) : right[idx].get(rr);
//                         out[oc].append(src);
//                     }
//                 }
//             }
//         } else {
//             // Use any Hashing implementation selected by the hahs_config.h
//             HashMap<int32_t, vector<size_t>> ht;
//             size_t right_rows = right.empty() ? 0 : right[0].num_rows();
//             for (size_t r = 0; r < right_rows; ++r) {
//                 const value_t& kv = right[join.right_attr].get(r);
//                 if (is_null(kv)) {
//                     continue;
//                 }
//                 int32_t key = get_int32(kv);
//                 ht.insert(key, std::vector<size_t>{r});     // safe, before finalize
//             }

//             // Only finalize if the underlying table is UnchainedHashTable
//             if constexpr (std::is_same_v<decltype(ht)::table_type, UnchainedHashTable<int32_t>>) {
//                 ht.finalize();
//             }

//             // Probe using left side
//             size_t left_rows = left.empty() ? 0 : left[0].num_rows();
//             for (size_t lr = 0; lr < left_rows; ++lr) {
//                 const value_t& kv = left[join.left_attr].get(lr);
//                 if (is_null(kv)) {
//                     continue;
//                 }
//                 int32_t key = get_int32(kv);
//                 auto* vec = ht.find(key);
//                 if (!vec) {
//                     continue;
//                 }
//                 for (size_t rrow : *vec) {
//                     for (size_t oc = 0; oc < out_cols; ++oc) {
//                         auto [from_left, idx] = map[oc];
//                         const value_t& src = from_left ? left[idx].get(lr) : right[idx].get(rrow);
//                         out[oc].append(src);
//                     }
//                 }
//             }
//         }

//         return out;
//     }

//     #pragma endregion

//     #pragma region Execute_scan_columnar

//     // Executes a scan node using the columnar scanning function
//     columnar_result_t execute_scan_columnar(const Plan& plan, const ScanNode& scan, const vector<tuple<size_t, DataType>>& output_attrs) {
//         auto table_id = scan.base_table_id;
//         auto& input = plan.inputs[table_id];
//         return new_copy_scan_columnar(input, output_attrs, static_cast<uint32_t>(table_id));
//     }

//     // Recursively executes a node in columnar mode
//     columnar_result_t execute_impl_columnar(const Plan& plan, size_t node_idx) {
//         auto& node = plan.nodes[node_idx];
//         return visit(
//             [&](const auto& value) -> columnar_result_t {
//                 using T = decay_t<decltype(value)>;
//                 if constexpr (is_same_v<T, JoinNode>) {
//                     return execute_hash_join_columnar_store(plan, value, node.output_attrs);
//                 }else {
//                     return execute_scan_columnar(plan, value, node.output_attrs);
//                 }
//             },
//             node.data
//         );
//     }

//     #pragma endregion

//     #pragma region Execute

//     // Entry point: executes the entire columnar query plan
//     // Converts final results to row format and back to columnar format
//     ColumnarTable execute(const Plan& plan, [[maybe_unused]] void* context) {
//         const auto& root_node = plan.nodes[plan.root];
//         columnar_result_t root_cols;

//         if (holds_alternative<JoinNode>(root_node.data)) {
//             const auto& join = get<JoinNode>(root_node.data);
//             root_cols = execute_hash_join_columnar_store(plan, join, root_node.output_attrs);
//         } else {
//             root_cols = execute_impl_columnar(plan, plan.root);
//         }

//         namespace views = ranges::views;
//         auto ret_types  = plan.nodes[plan.root].output_attrs
//                     | views::transform([](const auto& v) { return get<1>(v); })
//                     | ranges::to<vector<DataType>>();

//         // Convert columnar → row-based → columnar
//         Table table = columnar_to_table(root_cols, ret_types, plan.inputs);
//         return table.to_columnar();
//     }

//     #pragma endregion

//     #pragma region Unused functions

//     // Context creation
//     void* build_context() { return nullptr; }

//     // Context destruction
//     void destroy_context([[maybe_unused]] void* context) {}

//     #pragma endregion

// } // namespace Contest

// #pragma endregion





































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
    static Table columnar_to_table(const columnar_result_t& cols,
                               const vector<DataType>& types,
                               const vector<ColumnarTable>& inputs)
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
                    else rows[r].push_back(get_int32(v));   // ΔΕΝ κάνουμε is_int32(v)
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
    columnar_result_t new_copy_scan_columnar(const ColumnarTable& table,
                                        const vector<tuple<size_t, DataType>>& output_attrs,
                                        uint32_t table_id)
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

        // ------------------------------------------------------------
        // Fast-path: INT32 column with NO NULLs -> create VIEW column_t
        // ------------------------------------------------------------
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

        // ------------------------------------------------------------
        // Normal path (materialize into owned pages):
        // - INT32 with NULLs
        // - VARCHAR (incl. long strings)
        // ------------------------------------------------------------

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

    #pragma region Hash_join_columnar

    // Implements a columnar hash join using value_t and column_t.
    columnar_result_t execute_hash_join_columnar_store(const Plan& plan, const JoinNode& join, const vector<tuple<size_t, DataType>>& output_attrs){
        // Execute left and right child nodes
        columnar_result_t left = execute_impl_columnar(plan, join.left);
        columnar_result_t right = execute_impl_columnar(plan, join.right);

        size_t out_cols = output_attrs.size();
        columnar_result_t out(out_cols);

        // Map output columns to left/right source
        size_t left_cols = left.empty() ? 0 : left.size();
        vector<pair<bool,size_t>> map;
        map.reserve(output_attrs.size());
        for (auto [attr_idx, _] : output_attrs) {
            if (attr_idx < left_cols) map.emplace_back(true, attr_idx);
            else map.emplace_back(false, attr_idx - left_cols);
        }

        // Build/probe side selection
        if (join.build_left) {
            // Use any Hashing implementation selected by the hahs_config.h
            HashMap<int32_t, vector<size_t>> ht;
            size_t left_rows = left.empty() ? 0 : left[0].num_rows();
            for (size_t r = 0; r < left_rows; ++r) {
                value_t kv = left[join.left_attr].get_val(r);
                if (is_null(kv)) {
                    continue;
                }
                int32_t key = get_int32(kv);
                ht.insert(key, std::vector<size_t>{r});     // safe, before finalize
            }

            // Only finalize if the underlying table is UnchainedHashTable
            if constexpr (std::is_same_v<decltype(ht)::table_type, UnchainedHashTable<int32_t>>) {
                ht.finalize();
            }

            // Probe using right side
            size_t right_rows = right.empty() ? 0 : right[0].num_rows();
            for (size_t rr = 0; rr < right_rows; ++rr) {
                value_t kv = right[join.right_attr].get_val(rr);
                if (is_null(kv)) {
                    continue;
                }
                int32_t key = get_int32(kv);
                auto* vec = ht.find(key);
                if (!vec) {
                    continue;
                }
                for (size_t lrow : *vec) {
                    for (size_t oc = 0; oc < out_cols; ++oc) {
                        auto [from_left, idx] = map[oc];
                        value_t src = from_left ? left[idx].get_val(lrow) : right[idx].get_val(rr);
                        out[oc].append(src);
                    }
                }
            }
        } else {
            // Use any Hashing implementation selected by the hahs_config.h
            HashMap<int32_t, vector<size_t>> ht;
            size_t right_rows = right.empty() ? 0 : right[0].num_rows();
            for (size_t r = 0; r < right_rows; ++r) {
                value_t kv = right[join.right_attr].get_val(r);
                if (is_null(kv)) {
                    continue;
                }
                int32_t key = get_int32(kv);
                ht.insert(key, std::vector<size_t>{r});     // safe, before finalize
            }

            // Only finalize if the underlying table is UnchainedHashTable
            if constexpr (std::is_same_v<decltype(ht)::table_type, UnchainedHashTable<int32_t>>) {
                ht.finalize();
            }

            // Probe using left side
            size_t left_rows = left.empty() ? 0 : left[0].num_rows();
            for (size_t lr = 0; lr < left_rows; ++lr) {
                value_t kv = left[join.left_attr].get_val(lr);
                if (is_null(kv)) {
                    continue;
                }
                int32_t key = get_int32(kv);
                auto* vec = ht.find(key);
                if (!vec) {
                    continue;
                }
                for (size_t rrow : *vec) {
                    for (size_t oc = 0; oc < out_cols; ++oc) {
                        auto [from_left, idx] = map[oc];
                        value_t src = from_left ? left[idx].get_val(lr) : right[idx].get_val(rrow);
                        out[oc].append(src);
                    }
                }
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

        // Convert columnar → row-based → columnar
        Table table = columnar_to_table(root_cols, ret_types, plan.inputs);
        return table.to_columnar();
    }

    #pragma endregion

    #pragma region Unused functions

    // Context creation
    void* build_context() { return nullptr; }

    // Context destruction
    void destroy_context([[maybe_unused]] void* context) {}

    #pragma endregion

} // namespace Contest

#pragma endregion