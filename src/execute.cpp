
#pragma region 1.1

// // 1.1 //////////////////////////

// #include <hardware.h>
// #include <plan.h>
// #include <table.h>
// #include <iostream>
// #include "../include/robin_hood_hash.h"
// #include "../include/hopscotch_hash.h"
// #include "../include/cuckoo_hash.h"
// #include "../include/hash_config.h"
// #include "../include/value_t.h"
// #include "../include/inner_column.h"
// #include "../include/unchained_hash.h"

// namespace Contest {

//     using ExecuteResult = std::vector<std::vector<value_t>>;

//     ExecuteResult execute_impl(const Plan& plan, size_t node_idx);

//     #pragma region Helpers

//     static std::string read_string_from_column(
//         const Column& column,
//         uint32_t page_idx,
//         uint32_t byte_offset_in_page)
//     {
//         const uint8_t* page =
//             reinterpret_cast<const uint8_t*>(column.pages[page_idx]);

//         uint16_t tag = *reinterpret_cast<const uint16_t*>(page);

//         // CASE 1: long string head page (0xFFFF)
//         if (tag == 0xFFFF)
//         {
//             std::string out;
//             uint32_t p = page_idx;

//             while (p < column.pages.size()) {
//                 const uint8_t* cpage =
//                     reinterpret_cast<const uint8_t*>(column.pages[p]);
//                 uint16_t ctag = *reinterpret_cast<const uint16_t*>(cpage);
//                 if (ctag != 0xFFFF && ctag != 0xFFFE) break;

//                 uint16_t chars_in_page = *reinterpret_cast<const uint16_t*>(cpage + 2);
//                 out.append(reinterpret_cast<const char*>(cpage + 4),
//                         chars_in_page);

//                 ++p;
//             }
//             return out;
//         }

//         // CASE 2: continuation page (0xFFFE) → invalid to have direct ref
//         if (tag == 0xFFFE)
//             throw std::runtime_error("string_ref references continuation page");

//         // CASE 3: normal VARCHAR page
//         uint16_t num_rows = tag;
//         uint16_t num_non_null =
//             *reinterpret_cast<const uint16_t*>(page + 2);

//         const uint16_t* offsets =
//             reinterpret_cast<const uint16_t*>(page + 4);

//         const char* data_begin =
//             reinterpret_cast<const char*>(page + 4 + num_non_null * 2);

//         // Find the string that starts exactly at byte_offset_in_page
//         // We simply check each string’s start offset
//         uint32_t data_base = (uint32_t)(data_begin - reinterpret_cast<const char*>(page));

//         uint32_t prev_off = 0;
//         for (uint32_t i = 0; i < num_non_null; i++) {
//             uint32_t start = data_base + prev_off;
//             uint32_t end   = data_base + offsets[i];

//             if (start == byte_offset_in_page) {
//                 return std::string(reinterpret_cast<const char*>(page + start),
//                                 end - start);
//             }

//             prev_off = offsets[i];
//         }

//         throw std::runtime_error("offset not found in VARCHAR page");
//     }

//     static Data materialize_value_t_to_Data(const std::vector<ColumnarTable>& inputs, value_t v) {
//         if (is_null(v)) return std::monostate{};
//         else if (is_int32(v)) return get_int32(v);
//         else if (is_string_ref(v)) {
//             uint32_t table_id, col_id, byte_offset;
//             uint64_t page_id;
//             decode_string_ref(v, table_id, col_id, page_id, byte_offset);
//             return read_string_from_column(inputs[table_id].columns[col_id], page_id, byte_offset);
//         } else throw std::runtime_error("unknown value_t tag");
//     }

//     static std::vector<std::vector<Data>> convert_value_rows_to_Data_rows(
//         const ExecuteResult& vr,
//         const std::vector<ColumnarTable>& inputs)
//     {
//         std::vector<std::vector<Data>> out;
//         out.reserve(vr.size());
//         for (const auto& row : vr) {
//             std::vector<Data> dro(row.size());
//             for (size_t c = 0; c < row.size(); ++c)
//                 dro[c] = materialize_value_t_to_Data(inputs, row[c]);
//             out.emplace_back(std::move(dro));
//         }
//         return out;
//     }

//     #pragma endregion

//     #pragma region New copy_scan

//     bool new_get_bitmap(const uint8_t* bitmap, uint16_t idx) {
//         auto byte_idx = idx / 8;
//         auto bit      = idx % 8;
//         return bitmap[byte_idx] & (1u << bit);
//     }

//     std::vector<std::vector<value_t>> new_copy_scan(
//         const ColumnarTable& table,
//         const std::vector<std::tuple<size_t, DataType>>& output_attrs,
//         uint32_t table_id)
//     {
//         namespace views = ranges::views;

//         size_t num_cols = output_attrs.size();
//         size_t num_rows = table.num_rows;

//         // Initialize results with nulls
//         std::vector<std::vector<value_t>> results(
//             num_rows,
//             std::vector<value_t>(num_cols, make_null_value())
//         );

//         auto task = [&](size_t begin, size_t end) {

//             for (size_t out_col = begin; out_col < end; ++out_col) {
//                 size_t col_id = std::get<0>(output_attrs[out_col]);
//                 const auto& column = table.columns[col_id];

//                 // Compute page -> starting logical row mapping
//                 std::vector<size_t> page_row_base;
//                 page_row_base.reserve(column.pages.size());
//                 size_t acc = 0;
//                 for (auto* p : column.pages) {
//                     const uint8_t* pg = reinterpret_cast<const uint8_t*>(p->data);
//                     uint16_t nr = *reinterpret_cast<const uint16_t*>(pg);
//                     page_row_base.push_back(acc);
//                     if (nr == 0xFFFF) acc += 1;      // long string page counts as 1 logical row
//                     else if (nr == 0xFFFE) acc += 0; // continuation counts as 0
//                     else acc += nr;
//                 }

//                 uint64_t page_index = 0;

//                 // Local column buffer to avoid race conditions
//                 std::vector<value_t> local_col_results(num_rows, make_null_value());

//                 for (auto* page_ptr : column.pages | views::transform([](auto* p){ return p->data; }))
//                 {
//                     const uint8_t* page = reinterpret_cast<const uint8_t*>(page_ptr);
//                     uint16_t num_rows_in_page = *reinterpret_cast<const uint16_t*>(page);

//                     switch (column.type) {

//                     case DataType::INT32: {
//                         if (num_rows_in_page == 0xFFFF || num_rows_in_page == 0xFFFE) {
//                             page_index++;
//                             break;
//                         }

//                         const int32_t* data_begin = reinterpret_cast<const int32_t*>(page + 4);
//                         const uint8_t* bitmap = page + PAGE_SIZE - ((num_rows_in_page + 7) / 8);
//                         uint16_t data_idx = 0;

//                         for (uint16_t r = 0; r < num_rows_in_page; r++) {
//                             size_t row_id = page_row_base[page_index] + r;
//                             if (row_id >= num_rows) throw std::runtime_error("row_idx");

//                             if (new_get_bitmap(bitmap, r)) {
//                                 local_col_results[row_id] = make_int32_value(data_begin[data_idx++]);
//                             }
//                             // else NULL (already set)
//                         }

//                         break;
//                     }

//                     case DataType::INT64:
//                     case DataType::FP64:
//                         throw std::runtime_error("value_t currently supports only INT32 + STRING");

//                     case DataType::VARCHAR: {

//                         if (num_rows_in_page == 0xFFFF) {
//                             // long string begin page -> 1 logical row
//                             size_t row_id = page_row_base[page_index];
//                             if (row_id >= num_rows) throw std::runtime_error("row_idx");
//                             local_col_results[row_id] = make_string_ref(table_id, static_cast<uint32_t>(col_id), page_index, 4u);
//                             page_index++;
//                             continue;
//                         }

//                         if (num_rows_in_page == 0xFFFE) {
//                             // continuation page -> 0 logical rows
//                             page_index++;
//                             continue;
//                         }

//                         // normal varchar page
//                         uint16_t num_non_null = *reinterpret_cast<const uint16_t*>(page + 2);
//                         const uint16_t* offset_begin = reinterpret_cast<const uint16_t*>(page + 4);
//                         const char* data_begin = reinterpret_cast<const char*>(page + 4 + num_non_null * 2);
//                         const uint8_t* bitmap = page + PAGE_SIZE - ((num_rows_in_page + 7) / 8);

//                         uint16_t data_idx = 0;
//                         uint32_t local_accum = 0;

//                         for (uint16_t r = 0; r < num_rows_in_page; r++) {
//                             size_t row_id = page_row_base[page_index] + r;
//                             if (row_id >= num_rows) throw std::runtime_error("row_idx");

//                             if (new_get_bitmap(bitmap, r)) {
//                                 uint16_t next_off = offset_begin[data_idx++];
//                                 uint32_t byte_offset_in_page = static_cast<uint32_t>((data_begin - reinterpret_cast<const char*>(page)) + local_accum);
//                                 local_col_results[row_id] = make_string_ref(table_id, static_cast<uint32_t>(col_id), page_index, byte_offset_in_page);
//                                 local_accum = next_off;
//                             }
//                             // else NULL
//                         }

//                         break;
//                     }
//                     } // switch

//                     page_index++;
//                 }

//                 // Copy local column results to shared results safely
//                 for (size_t r = 0; r < num_rows; ++r)
//                     results[r][out_col] = local_col_results[r];
//             }
//         };

//         filter_tp.run(task, num_cols);
//         return results;
//     }

//     #pragma endregion

//     #pragma region JoinAlgorithm

//     struct JoinAlgorithm {
//         bool build_left;
//         ExecuteResult& left;
//         ExecuteResult& right;
//         ExecuteResult& results;
//         size_t left_col, right_col;
//         const std::vector<std::tuple<size_t, DataType>>& output_attrs;

//         // Build correct mapping from output columns -> left/right table
//         std::vector<std::pair<bool, size_t>> prepare_mapping() {
//             size_t left_cols  = left.empty()  ? 0 : left[0].size();
//             size_t right_cols = right.empty() ? 0 : right[0].size();

//             std::vector<std::pair<bool, size_t>> map;
//             map.reserve(output_attrs.size());

//             for (auto [attr_idx, _] : output_attrs) {
//                 if (attr_idx < left_cols) map.emplace_back(true, attr_idx);  // from left
//                 else                      map.emplace_back(false, attr_idx - left_cols); // from right
//             }
//             return map;
//         }

//         template <class T>
//         void run() {
//             HashTable<T> hash_table;

//             auto get_key = [](value_t v) -> T {
//                 if (is_null(v)) throw std::runtime_error("null key");
//                 if constexpr (std::is_same_v<T,int32_t>) {
//                     if (!is_int32(v)) throw std::runtime_error("wrong type");
//                     return get_int32(v);
//                 } else throw std::runtime_error("unsupported key type");
//             };

//             auto map = prepare_mapping();

//             if (build_left) {
//                 // build hash table from left
//                 for (size_t i = 0; i < left.size(); ++i)
//                     if (!is_null(left[i][left_col])) hash_table.Insert(get_key(left[i][left_col]), i);

//                 // probe with right
//                 for (size_t i = 0; i < right.size(); ++i) {
//                     if (is_null(right[i][right_col])) continue;
//                     auto* matches = hash_table.Search(get_key(right[i][right_col]));
//                     if (!matches) continue;

//                     for (auto li : *matches) {
//                         std::vector<value_t> out_row;
//                         out_row.reserve(map.size());
//                         for (auto& m : map)
//                             out_row.push_back(m.first ? left[li][m.second] : right[i][m.second]);
//                         results.push_back(std::move(out_row));
//                     }
//                 }
//             } else {
//                 // build hash table from right
//                 for (size_t i = 0; i < right.size(); ++i)
//                     if (!is_null(right[i][right_col])) hash_table.Insert(get_key(right[i][right_col]), i);

//                 // probe with left
//                 for (size_t i = 0; i < left.size(); ++i) {
//                     if (is_null(left[i][left_col])) continue;
//                     auto* matches = hash_table.Search(get_key(left[i][left_col]));
//                     if (!matches) continue;

//                     for (auto ri : *matches) {
//                         std::vector<value_t> out_row;
//                         out_row.reserve(map.size());
//                         for (auto& m : map)
//                             out_row.push_back(m.first ? left[i][m.second] : right[ri][m.second]);
//                         results.push_back(std::move(out_row));
//                     }
//                 }
//             }
//         }
//     };

//     #pragma endregion

//     #pragma region Execute_hash_join

//     // Execute a hash join between two subplans
//     ExecuteResult execute_hash_join(
//         const Plan& plan,
//         const JoinNode& join,
//         const std::vector<std::tuple<size_t, DataType>>& output_attrs) {

//         auto left_idx  = join.left;
//         auto right_idx = join.right;

//         // Execute children -> get ExecuteResult (value_t rows)
//         auto left_v  = execute_impl(plan, left_idx);
//         auto right_v = execute_impl(plan, right_idx);

//         // prepare results
//         ExecuteResult results;
//         results.reserve(256);

//         // Configure join algorithm on value_t rows directly
//         JoinAlgorithm join_algorithm{
//             .build_left   = join.build_left,
//             .left         = left_v,
//             .right        = right_v,
//             .results      = results,
//             .left_col     = join.left_attr,
//             .right_col    = join.right_attr,
//             .output_attrs = output_attrs
//         };

//         // Dispatch based on the key type (NOTE: only INT32 handled currently)
//         if (join.build_left) {
//             auto key_type = std::get<1>(plan.nodes[left_idx].output_attrs[join.left_attr]);
//             switch (key_type) {
//                 case DataType::INT32:   join_algorithm.run<int32_t>(); break;
//                 case DataType::INT64:   throw std::runtime_error("INT64 join keys not supported");
//                 case DataType::FP64:    throw std::runtime_error("FP64 join keys not supported");
//                 case DataType::VARCHAR: throw std::runtime_error("VARCHAR join keys not supported");
//             }
//         } else {
//             auto key_type = std::get<1>(plan.nodes[right_idx].output_attrs[join.right_attr]);
//             switch (key_type) {
//                 case DataType::INT32:   join_algorithm.run<int32_t>(); break;
//                 case DataType::INT64:   throw std::runtime_error("INT64 join keys not supported");
//                 case DataType::FP64:    throw std::runtime_error("FP64 join keys not supported");
//                 case DataType::VARCHAR: throw std::runtime_error("VARCHAR join keys not supported");
//             }
//         }

//         return results;
//     }

//     #pragma endregion

//     // Execute a table scan
//     ExecuteResult execute_scan(const Plan&               plan,
//         const ScanNode&                                  scan,
//         const std::vector<std::tuple<size_t, DataType>>& output_attrs) {
//         auto  table_id = scan.base_table_id;
//         auto& input    = plan.inputs[table_id];
//         return new_copy_scan(input, output_attrs, static_cast<uint32_t>(table_id));
//     }

//     // Recursively execute a plan node
//     ExecuteResult execute_impl(const Plan& plan, size_t node_idx) {
//         auto& node = plan.nodes[node_idx];
//         return std::visit(
//             [&](const auto& value) -> ExecuteResult {
//                 using T = std::decay_t<decltype(value)>;
//                 if constexpr (std::is_same_v<T, JoinNode>) {
//                     return execute_hash_join(plan, value, node.output_attrs);
//                 } else {
//                     return execute_scan(plan, value, node.output_attrs);
//                 }
//             },
//             node.data);
//     }

//     // Entry point for executing the plan and returning a columnar table
//     ColumnarTable execute(const Plan& plan, [[maybe_unused]] void* context) {
//         namespace views = ranges::views;
//         // get ExecuteResult (value_t rows)
//         auto ret_v = execute_impl(plan, plan.root);

//         // convert to Data rows only at the end
//         auto ret_data_rows = convert_value_rows_to_Data_rows(ret_v, plan.inputs);

//         auto ret_types  = plan.nodes[plan.root].output_attrs
//                     | views::transform([](const auto& v) { return std::get<1>(v); })
//                     | ranges::to<std::vector<DataType>>();
//         Table table{std::move(ret_data_rows), std::move(ret_types)};
//         return table.to_columnar();
//     }

//     // Context functions (not used in our implementation)
//     void* build_context() {
//         return nullptr;
//     }

//     void destroy_context([[maybe_unused]] void* context) {}

// } // namespace Contest


#pragma endregion
















#pragma region 1.2

// // 1.2 //////////////////////////

// #include <hardware.h>
// #include <plan.h>
// #include <table.h>
// #include <iostream>
// #include "../include/robin_hood_hash.h"
// #include "../include/hopscotch_hash.h"
// #include "../include/cuckoo_hash.h"
// #include "../include/hash_config.h"
// #include "../include/value_t.h"
// #include "../include/inner_column.h"
// #include "../include/unchained_hash.h"

// namespace Contest {

//     using ExecuteResult = std::vector<std::vector<value_t>>;

//     ExecuteResult execute_impl(const Plan& plan, size_t node_idx);

//     #pragma region Helpers

//     static std::string read_string_from_column(
//         const Column& column,
//         uint32_t page_idx,
//         uint32_t byte_offset_in_page)
//     {
//         const uint8_t* page =
//             reinterpret_cast<const uint8_t*>(column.pages[page_idx]);

//         uint16_t tag = *reinterpret_cast<const uint16_t*>(page);

//         // CASE 1: long string head page (0xFFFF)
//         if (tag == 0xFFFF)
//         {
//             std::string out;
//             uint32_t p = page_idx;

//             while (p < column.pages.size()) {
//                 const uint8_t* cpage =
//                     reinterpret_cast<const uint8_t*>(column.pages[p]);
//                 uint16_t ctag = *reinterpret_cast<const uint16_t*>(cpage);
//                 if (ctag != 0xFFFF && ctag != 0xFFFE) break;

//                 uint16_t chars_in_page = *reinterpret_cast<const uint16_t*>(cpage + 2);
//                 out.append(reinterpret_cast<const char*>(cpage + 4),
//                         chars_in_page);

//                 ++p;
//             }
//             return out;
//         }

//         // CASE 2: continuation page (0xFFFE) → invalid to have direct ref
//         if (tag == 0xFFFE)
//             throw std::runtime_error("string_ref references continuation page");

//         // CASE 3: normal VARCHAR page
//         uint16_t num_rows = tag;
//         uint16_t num_non_null =
//             *reinterpret_cast<const uint16_t*>(page + 2);

//         const uint16_t* offsets =
//             reinterpret_cast<const uint16_t*>(page + 4);

//         const char* data_begin =
//             reinterpret_cast<const char*>(page + 4 + num_non_null * 2);

//         // Find the string that starts exactly at byte_offset_in_page
//         // We simply check each string’s start offset
//         uint32_t data_base = (uint32_t)(data_begin - reinterpret_cast<const char*>(page));

//         uint32_t prev_off = 0;
//         for (uint32_t i = 0; i < num_non_null; i++) {
//             uint32_t start = data_base + prev_off;
//             uint32_t end   = data_base + offsets[i];

//             if (start == byte_offset_in_page) {
//                 return std::string(reinterpret_cast<const char*>(page + start),
//                                 end - start);
//             }

//             prev_off = offsets[i];
//         }

//         throw std::runtime_error("offset not found in VARCHAR page");
//     }

//     static Data materialize_value_t_to_Data(const std::vector<ColumnarTable>& inputs, value_t v) {
//         if (is_null(v)) return std::monostate{};
//         else if (is_int32(v)) return get_int32(v);
//         else if (is_string_ref(v)) {
//             uint32_t table_id, col_id, byte_offset;
//             uint64_t page_id;
//             decode_string_ref(v, table_id, col_id, page_id, byte_offset);
//             return read_string_from_column(inputs[table_id].columns[col_id], (uint32_t)page_id, byte_offset);
//         } else throw std::runtime_error("unknown value_t tag");
//     }

//     static std::vector<std::vector<Data>> convert_value_rows_to_Data_rows(
//         const ExecuteResult& vr,
//         const std::vector<ColumnarTable>& inputs)
//     {
//         std::vector<std::vector<Data>> out;
//         out.reserve(vr.size());
//         for (const auto& row : vr) {
//             std::vector<Data> dro(row.size());
//             for (size_t c = 0; c < row.size(); ++c)
//                 dro[c] = materialize_value_t_to_Data(inputs, row[c]);
//             out.emplace_back(std::move(dro));
//         }
//         return out;
//     }

//     #pragma endregion

//     #pragma region New copy_scan

//     bool new_get_bitmap(const uint8_t* bitmap, uint16_t idx) {
//         auto byte_idx = idx / 8;
//         auto bit      = idx % 8;
//         return bitmap[byte_idx] & (1u << bit);
//     }

//     std::vector<std::vector<value_t>> new_copy_scan(
//         const ColumnarTable& table,
//         const std::vector<std::tuple<size_t, DataType>>& output_attrs,
//         uint32_t table_id)
//     {
//         namespace views = ranges::views;

//         size_t num_cols = output_attrs.size();
//         size_t num_rows = table.num_rows;

//         // Initialize results with nulls
//         std::vector<std::vector<value_t>> results(
//             num_rows,
//             std::vector<value_t>(num_cols, make_null_value())
//         );

//         auto task = [&](size_t begin, size_t end) {

//             for (size_t out_col = begin; out_col < end; ++out_col) {
//                 size_t col_id = std::get<0>(output_attrs[out_col]);
//                 const auto& column = table.columns[col_id];

//                 // Compute page -> starting logical row mapping
//                 std::vector<size_t> page_row_base;
//                 page_row_base.reserve(column.pages.size());
//                 size_t acc = 0;
//                 for (auto* p : column.pages) {
//                     const uint8_t* pg = reinterpret_cast<const uint8_t*>(p->data);
//                     uint16_t nr = *reinterpret_cast<const uint16_t*>(pg);
//                     page_row_base.push_back(acc);
//                     if (nr == 0xFFFF) acc += 1;      // long string page counts as 1 logical row
//                     else if (nr == 0xFFFE) acc += 0; // continuation counts as 0
//                     else acc += nr;
//                 }

//                 uint64_t page_index = 0;

//                 // Local column buffer to avoid race conditions
//                 std::vector<value_t> local_col_results(num_rows, make_null_value());

//                 for (auto* page_ptr : column.pages | views::transform([](auto* p){ return p->data; }))
//                 {
//                     const uint8_t* page = reinterpret_cast<const uint8_t*>(page_ptr);
//                     uint16_t num_rows_in_page = *reinterpret_cast<const uint16_t*>(page);

//                     switch (column.type) {

//                     case DataType::INT32: {
//                         if (num_rows_in_page == 0xFFFF || num_rows_in_page == 0xFFFE) {
//                             page_index++;
//                             break;
//                         }

//                         const int32_t* data_begin = reinterpret_cast<const int32_t*>(page + 4);
//                         const uint8_t* bitmap = page + PAGE_SIZE - ((num_rows_in_page + 7) / 8);
//                         uint16_t data_idx = 0;

//                         for (uint16_t r = 0; r < num_rows_in_page; r++) {
//                             size_t row_id = page_row_base[page_index] + r;
//                             if (row_id >= num_rows) throw std::runtime_error("row_idx");

//                             if (new_get_bitmap(bitmap, r)) {
//                                 local_col_results[row_id] = make_int32_value(data_begin[data_idx++]);
//                             }
//                             // else NULL (already set)
//                         }

//                         break;
//                     }

//                     case DataType::INT64:
//                     case DataType::FP64:
//                         throw std::runtime_error("value_t currently supports only INT32 + STRING");

//                     case DataType::VARCHAR: {

//                         if (num_rows_in_page == 0xFFFF) {
//                             // long string begin page -> 1 logical row
//                             size_t row_id = page_row_base[page_index];
//                             if (row_id >= num_rows) throw std::runtime_error("row_idx");
//                             local_col_results[row_id] = make_string_ref(table_id, static_cast<uint32_t>(col_id), page_index, 4u);
//                             page_index++;
//                             continue;
//                         }

//                         if (num_rows_in_page == 0xFFFE) {
//                             // continuation page -> 0 logical rows
//                             page_index++;
//                             continue;
//                         }

//                         // normal varchar page
//                         uint16_t num_non_null = *reinterpret_cast<const uint16_t*>(page + 2);
//                         const uint16_t* offset_begin = reinterpret_cast<const uint16_t*>(page + 4);
//                         const char* data_begin = reinterpret_cast<const char*>(page + 4 + num_non_null * 2);
//                         const uint8_t* bitmap = page + PAGE_SIZE - ((num_rows_in_page + 7) / 8);

//                         uint16_t data_idx = 0;
//                         uint32_t local_accum = 0;

//                         for (uint16_t r = 0; r < num_rows_in_page; r++) {
//                             size_t row_id = page_row_base[page_index] + r;
//                             if (row_id >= num_rows) throw std::runtime_error("row_idx");

//                             if (new_get_bitmap(bitmap, r)) {
//                                 uint16_t next_off = offset_begin[data_idx++];
//                                 uint32_t byte_offset_in_page = static_cast<uint32_t>((data_begin - reinterpret_cast<const char*>(page)) + local_accum);
//                                 local_col_results[row_id] = make_string_ref(table_id, static_cast<uint32_t>(col_id), page_index, byte_offset_in_page);
//                                 local_accum = next_off;
//                             }
//                             // else NULL
//                         }

//                         break;
//                     }
//                     } // switch

//                     page_index++;
//                 }

//                 // Copy local column results to shared results safely
//                 for (size_t r = 0; r < num_rows; ++r)
//                     results[r][out_col] = local_col_results[r];
//             }
//         };

//         filter_tp.run(task, num_cols);
//         return results;
//     }

//     #pragma endregion

//     #pragma region JoinAlgorithm

//     struct JoinAlgorithm {
//         bool build_left;
//         ExecuteResult& left;
//         ExecuteResult& right;
//         ExecuteResult& results;
//         size_t left_col, right_col;
//         const std::vector<std::tuple<size_t, DataType>>& output_attrs;

//         // Build correct mapping from output columns -> left/right table
//         std::vector<std::pair<bool, size_t>> prepare_mapping() {
//             size_t left_cols  = left.empty()  ? 0 : left[0].size();
//             size_t right_cols = right.empty() ? 0 : right[0].size();

//             std::vector<std::pair<bool, size_t>> map;
//             map.reserve(output_attrs.size());

//             for (auto [attr_idx, _] : output_attrs) {
//                 if (attr_idx < left_cols) map.emplace_back(true, attr_idx);  // from left
//                 else                      map.emplace_back(false, attr_idx - left_cols); // from right
//             }
//             return map;
//         }

//         template <class T>
//         void run() {
//             HashTable<T> hash_table;

//             auto get_key = [](value_t v) -> T {
//                 if (is_null(v)) throw std::runtime_error("null key");
//                 if constexpr (std::is_same_v<T,int32_t>) {
//                     if (!is_int32(v)) throw std::runtime_error("wrong type");
//                     return get_int32(v);
//                 } else throw std::runtime_error("unsupported key type");
//             };

//             auto map = prepare_mapping();

//             if (build_left) {
//                 // build hash table from left
//                 for (size_t i = 0; i < left.size(); ++i)
//                     if (!is_null(left[i][left_col])) hash_table.Insert(get_key(left[i][left_col]), i);

//                 // probe with right
//                 for (size_t i = 0; i < right.size(); ++i) {
//                     if (is_null(right[i][right_col])) continue;
//                     auto* matches = hash_table.Search(get_key(right[i][right_col]));
//                     if (!matches) continue;

//                     for (auto li : *matches) {
//                         std::vector<value_t> out_row;
//                         out_row.reserve(map.size());
//                         for (auto& m : map)
//                             out_row.push_back(m.first ? left[li][m.second] : right[i][m.second]);
//                         results.push_back(std::move(out_row));
//                     }
//                 }
//             } else {
//                 // build hash table from right
//                 for (size_t i = 0; i < right.size(); ++i)
//                     if (!is_null(right[i][right_col])) hash_table.Insert(get_key(right[i][right_col]), i);

//                 // probe with left
//                 for (size_t i = 0; i < left.size(); ++i) {
//                     if (is_null(left[i][left_col])) continue;
//                     auto* matches = hash_table.Search(get_key(left[i][left_col]));
//                     if (!matches) continue;

//                     for (auto ri : *matches) {
//                         std::vector<value_t> out_row;
//                         out_row.reserve(map.size());
//                         for (auto& m : map)
//                             out_row.push_back(m.first ? left[i][m.second] : right[ri][m.second]);
//                         results.push_back(std::move(out_row));
//                     }
//                 }
//             }
//         }
//     };

//     #pragma endregion

//     #pragma region ColumnarBuffer

//     // Columnar buffer για να φτιάχνουμε τα αποτελέσματα σε στήλες
//     // MODIFIED: store Data directly and materialize string refs on append
//     struct ColumnarBuffer {
//         std::vector<std::vector<Data>> columns; // store Data (monostate, int32_t, string...)
//         size_t num_rows = 0;

//         ColumnarBuffer(const std::vector<DataType>& types, size_t row_estimate = 256)
//             : columns(types.size())
//         {
//             for (size_t i = 0; i < types.size(); i++)
//                 columns[i].reserve(row_estimate);
//         }

//         // append_row now materializes value_t -> Data using inputs
//         void append_row(const std::vector<value_t>& row, const std::vector<ColumnarTable>& inputs) {
//             if (row.size() != columns.size()) throw std::runtime_error("row size mismatch");

//             // push placeholders for new row
//             for (size_t c = 0; c < columns.size(); ++c) {
//                 columns[c].emplace_back(); // default Data (monostate)
//             }

//             // fill each newly pushed slot
//             for (size_t c = 0; c < row.size(); ++c) {
//                 columns[c][num_rows] = materialize_value_t_to_Data(inputs, row[c]);
//             }
//             num_rows++;
//         }

//         ColumnarTable to_columnar_table(const std::vector<DataType>& types) {
//             // Build rows from columns (convert column-major Data -> row-major)
//             std::vector<std::vector<Data>> rows(num_rows, std::vector<Data>(columns.size()));
//             for (size_t c = 0; c < columns.size(); ++c)
//                 for (size_t r = 0; r < num_rows; ++r)
//                     rows[r][c] = columns[c][r];

//             Table table{std::move(rows), types};
//             return table.to_columnar();
//         }
//     };

//     #pragma endregion

//     #pragma region Execute_hash_join_columnar

//     // Εκτέλεση hash join σε ColumnarBuffer
//     ColumnarTable execute_hash_join_columnar(
//         const Plan& plan,
//         const JoinNode& join,
//         const std::vector<std::tuple<size_t, DataType>>& output_attrs)
//     {
//         // Εκτέλεση παιδιών
//         auto left_table  = execute_impl(plan, join.left);
//         auto right_table = execute_impl(plan, join.right);

//         // Προετοιμασία columnar buffer
//         std::vector<DataType> out_types;
//         for (auto [idx, type] : output_attrs)
//             out_types.push_back(type);

//         ColumnarBuffer buf(out_types);

//         ExecuteResult dummy_results;  // real vector (not used now)
//         JoinAlgorithm join_algorithm{
//             .build_left   = join.build_left,
//             .left         = left_table,
//             .right        = right_table,
//             .results      = dummy_results,
//             .left_col     = join.left_attr,
//             .right_col    = join.right_attr,
//             .output_attrs = output_attrs
//         };

//         // Αντικατάσταση run για columnar append
//         auto map = join_algorithm.prepare_mapping();

//         if (join.build_left) {
//             // Build hash table
//             HashTable<int32_t> hash_table;
//             for (size_t i = 0; i < left_table.size(); i++)
//                 if (!is_null(left_table[i][join.left_attr]))
//                     hash_table.Insert(get_int32(left_table[i][join.left_attr]), i);

//             // Probe right
//             for (size_t i = 0; i < right_table.size(); i++) {
//                 if (is_null(right_table[i][join.right_attr])) continue;
//                 auto* matches = hash_table.Search(get_int32(right_table[i][join.right_attr]));
//                 if (!matches) continue;

//                 for (auto li : *matches) {
//                     std::vector<value_t> out_row;
//                     out_row.reserve(map.size());
//                     for (auto& m : map)
//                         out_row.push_back(m.first ? left_table[li][m.second] : right_table[i][m.second]);
//                     // materialize and append
//                     buf.append_row(out_row, plan.inputs);
//                 }
//             }
//         } else {
//             HashTable<int32_t> hash_table;
//             for (size_t i = 0; i < right_table.size(); i++)
//                 if (!is_null(right_table[i][join.right_attr]))
//                     hash_table.Insert(get_int32(right_table[i][join.right_attr]), i);

//             // Probe left
//             for (size_t i = 0; i < left_table.size(); i++) {
//                 if (is_null(left_table[i][join.left_attr])) continue;
//                 auto* matches = hash_table.Search(get_int32(left_table[i][join.left_attr]));
//                 if (!matches) continue;

//                 for (auto ri : *matches) {
//                     std::vector<value_t> out_row;
//                     out_row.reserve(map.size());
//                     for (auto& m : map)
//                         out_row.push_back(m.first ? left_table[i][m.second] : right_table[ri][m.second]);
//                     buf.append_row(out_row, plan.inputs);
//                 }
//             }
//         }

//         return buf.to_columnar_table(out_types);
//     }

//     #pragma endregion

//     #pragma region Execute_hash_join

//     // Execute a hash join between two subplans
//     ExecuteResult execute_hash_join(
//         const Plan& plan,
//         const JoinNode& join,
//         const std::vector<std::tuple<size_t, DataType>>& output_attrs) {

//         auto left_idx  = join.left;
//         auto right_idx = join.right;

//         // Execute children -> get ExecuteResult (value_t rows)
//         auto left_v  = execute_impl(plan, left_idx);
//         auto right_v = execute_impl(plan, right_idx);

//         // prepare results
//         ExecuteResult results;
//         results.reserve(256);

//         // Configure join algorithm on value_t rows directly
//         JoinAlgorithm join_algorithm{
//             .build_left   = join.build_left,
//             .left         = left_v,
//             .right        = right_v,
//             .results      = results,
//             .left_col     = join.left_attr,
//             .right_col    = join.right_attr,
//             .output_attrs = output_attrs
//         };

//         // Dispatch based on the key type (NOTE: only INT32 handled currently)
//         if (join.build_left) {
//             auto key_type = std::get<1>(plan.nodes[left_idx].output_attrs[join.left_attr]);
//             switch (key_type) {
//                 case DataType::INT32:   join_algorithm.run<int32_t>(); break;
//                 case DataType::INT64:   throw std::runtime_error("INT64 join keys not supported");
//                 case DataType::FP64:    throw std::runtime_error("FP64 join keys not supported");
//                 case DataType::VARCHAR: throw std::runtime_error("VARCHAR join keys not supported");
//             }
//         } else {
//             auto key_type = std::get<1>(plan.nodes[right_idx].output_attrs[join.right_attr]);
//             switch (key_type) {
//                 case DataType::INT32:   join_algorithm.run<int32_t>(); break;
//                 case DataType::INT64:   throw std::runtime_error("INT64 join keys not supported");
//                 case DataType::FP64:    throw std::runtime_error("FP64 join keys not supported");
//                 case DataType::VARCHAR: throw std::runtime_error("VARCHAR join keys not supported");
//             }
//         }

//         return results;
//     }

//     #pragma endregion

//     // Execute a table scan
//     ExecuteResult execute_scan(const Plan&               plan,
//         const ScanNode&                                  scan,
//         const std::vector<std::tuple<size_t, DataType>>& output_attrs) {
//         auto  table_id = scan.base_table_id;
//         auto& input    = plan.inputs[table_id];
//         return new_copy_scan(input, output_attrs, static_cast<uint32_t>(table_id));
//     }

//     // Recursively execute a plan node
//     ExecuteResult execute_impl(const Plan& plan, size_t node_idx) {
//         auto& node = plan.nodes[node_idx];
//         return std::visit(
//             [&](const auto& value) -> ExecuteResult {
//                 using T = std::decay_t<decltype(value)>;
//                 if constexpr (std::is_same_v<T, JoinNode>) {
//                     return execute_hash_join(plan, value, node.output_attrs);
//                 } else {
//                     return execute_scan(plan, value, node.output_attrs);
//                 }
//             },
//             node.data);
//     }

//     ColumnarTable execute(const Plan& plan, [[maybe_unused]] void* context) {
//         // Αν η ρίζα είναι JoinNode → κάνε direct columnar join και επέστρεψε ColumnarTable
//         const auto& root_node = plan.nodes[plan.root];
//         if (std::holds_alternative<JoinNode>(root_node.data)) {
//             const auto& join = std::get<JoinNode>(root_node.data);
//             // output_attrs του root υπάρχουν στο node.output_attrs
//             return execute_hash_join_columnar(plan, join, root_node.output_attrs);
//         }

//         // Αλλιώς, τρέχουσα ροή (scan / non-top join)
//         auto ret_v = execute_impl(plan, plan.root);
//         auto ret_data_rows = convert_value_rows_to_Data_rows(ret_v, plan.inputs);

//         namespace views = ranges::views;
//         auto ret_types  = plan.nodes[plan.root].output_attrs
//                     | views::transform([](const auto& v) { return std::get<1>(v); })
//                     | ranges::to<std::vector<DataType>>();
//         Table table{std::move(ret_data_rows), std::move(ret_types)};
//         return table.to_columnar();
//     }

//     #pragma region Unused functions

//     // Context functions (not used in our implementation)
//     void* build_context() {
//         return nullptr;
//     }

//     void destroy_context([[maybe_unused]] void* context) {}

//     #pragma endregion

// } // namespace Contest

#pragma endregion
















#pragma region 2

#include <hardware.h>
#include <plan.h>
#include <table.h>
#include <iostream>
#include <memory>
#include <unordered_map>
#include "../include/hash_config.h"
#include "../include/value_t.h"
#include "../include/inner_column.h"

namespace Contest {

    static constexpr size_t PAGE_CAPACITY = 1024;   // τροποποίηση ανάλογα με PAGE_SIZE/sizeof(value_t)

    #pragma region Column_page_t

    struct column_page_t {
        std::vector<value_t> data;
        size_t count = 0;
        column_page_t() { data.reserve(PAGE_CAPACITY); count = 0; }
        inline void push_back(const value_t& v) { data.push_back(v); ++count; }
        inline const value_t& operator[](size_t idx) const { return data[idx]; }
        inline value_t& operator[](size_t idx) { return data[idx]; }
    };

    #pragma endregion

    #pragma region Column_t

    struct column_t {
        // Σελίδες με contiguous value_t
        std::vector<std::unique_ptr<column_page_t>> pages;
        size_t rows = 0;

        column_t() = default;

        inline size_t num_rows() const { return rows; }

        void append(const value_t& v) {
            if (pages.empty() || pages.back()->count >= PAGE_CAPACITY) {
                pages.emplace_back(std::make_unique<column_page_t>());
            }
            pages.back()->push_back(v);
            ++rows;
        }

        // Επιστρέφει const reference σε value_t
        const value_t& get(size_t idx) const {
            if (idx >= rows) throw std::runtime_error("column_t::get out of range");
            size_t page_idx = idx / PAGE_CAPACITY;
            size_t offset = idx % PAGE_CAPACITY;
            return (*pages[page_idx])[offset];
        }

        // mutable access
        value_t& get_mut(size_t idx) {
            if (idx >= rows) throw std::runtime_error("column_t::get_mut out of range");
            size_t page_idx = idx / PAGE_CAPACITY;
            size_t offset = idx % PAGE_CAPACITY;
            return (*pages[page_idx])[offset];
        }

        void reserve_rows(size_t expected_rows) {
            size_t needed_pages = (expected_rows + PAGE_CAPACITY - 1) / PAGE_CAPACITY;
            pages.reserve(needed_pages);
        }

        void append_page(std::unique_ptr<column_page_t> page) {
            rows += page->count;
            pages.push_back(std::move(page));
        }
    };

    #pragma endregion

    using columnar_result_t = std::vector<column_t>;

    // Forward declarations
    columnar_result_t execute_impl_columnar(const Plan& plan, size_t node_idx);

    #pragma region Helpers

    static std::string read_string_from_column(
        const Column& column,
        uint32_t page_idx,
        uint32_t byte_offset_in_page)
    {
        const uint8_t* page =
            reinterpret_cast<const uint8_t*>(column.pages[page_idx]);

        uint16_t tag = *reinterpret_cast<const uint16_t*>(page);

        // CASE 1: long string head page (0xFFFF)
        if (tag == 0xFFFF)
        {
            std::string out;
            uint32_t p = page_idx;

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

        // CASE 2: continuation page (0xFFFE) → invalid to have direct ref
        if (tag == 0xFFFE)
            throw std::runtime_error("string_ref references continuation page");

        // CASE 3: normal VARCHAR page
        uint16_t num_rows = tag;
        uint16_t num_non_null =
            *reinterpret_cast<const uint16_t*>(page + 2);

        const uint16_t* offsets =
            reinterpret_cast<const uint16_t*>(page + 4);

        const char* data_begin =
            reinterpret_cast<const char*>(page + 4 + num_non_null * 2);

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

    static Data materialize_value_t_to_Data(const std::vector<ColumnarTable>& inputs, value_t v) {
        if (is_null(v)) return std::monostate{};
        else if (is_int32(v)) return get_int32(v);
        else if (is_string_ref(v)) {
            uint32_t table_id, col_id, byte_offset;
            uint64_t page_id;
            decode_string_ref(v, table_id, col_id, page_id, byte_offset);
            return read_string_from_column(inputs[table_id].columns[col_id], (uint32_t)page_id, byte_offset);
        } else throw std::runtime_error("unknown value_t tag");
    }

    // Convert columnar_result_t -> Table rows (materialize strings)
    static Table columnar_to_table(const columnar_result_t& cols, const std::vector<DataType>& types, const std::vector<ColumnarTable>& inputs) {
        size_t num_cols = cols.size();
        size_t num_rows = (num_cols == 0) ? 0 : cols[0].num_rows();
        std::vector<std::vector<Data>> rows;
        rows.reserve(num_rows);
        for (size_t r = 0; r < num_rows; ++r) {
            std::vector<Data> row;
            row.reserve(num_cols);
            for (size_t c = 0; c < num_cols; ++c) {
                const value_t& v = cols[c].get(r);
                row.push_back(materialize_value_t_to_Data(inputs, v));
            }
            rows.push_back(std::move(row));
        }
        return Table{std::move(rows), types};
    }

    #pragma endregion

    #pragma region New_copy_scan_columnar

    bool new_get_bitmap(const uint8_t* bitmap, uint16_t idx) {
        auto byte_idx = idx / 8;
        auto bit      = idx % 8;
        return bitmap[byte_idx] & (1u << bit);
    }

    columnar_result_t new_copy_scan_columnar(
        const ColumnarTable& table,
        const std::vector<std::tuple<size_t, DataType>>& output_attrs,
        uint32_t table_id)
    {
        namespace views = ranges::views;

        size_t num_cols = output_attrs.size();
        size_t num_rows = table.num_rows;

        columnar_result_t results;
        results.resize(num_cols);
        for (size_t c = 0; c < num_cols; ++c) results[c].reserve_rows(num_rows);

        for (size_t out_col = 0; out_col < num_cols; ++out_col) {
            size_t col_id = std::get<0>(output_attrs[out_col]);
            const auto& column = table.columns[col_id];

            // Compute page -> starting logical row mapping
            std::vector<size_t> page_row_base;
            page_row_base.reserve(column.pages.size());
            size_t acc = 0;
            for (auto* p : column.pages) {
                const uint8_t* pg = reinterpret_cast<const uint8_t*>(p->data);
                uint16_t nr = *reinterpret_cast<const uint16_t*>(pg);
                page_row_base.push_back(acc);
                if (nr == 0xFFFF) acc += 1;      // long string page counts as 1 logical row
                else if (nr == 0xFFFE) acc += 0; // continuation counts as 0
                else acc += nr;
            }

            uint64_t page_index = 0;

            for (auto* page_ptr : column.pages | views::transform([](auto* p){ return p->data; }))
            {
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
                        if (row_id >= num_rows) throw std::runtime_error("row_idx");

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
                    throw std::runtime_error("value_t currently supports only INT32 + STRING");

                case DataType::VARCHAR: {

                    if (num_rows_in_page == 0xFFFF) {
                        // long string begin page -> 1 logical row
                        size_t row_id = page_row_base[page_index];
                        if (row_id >= num_rows) throw std::runtime_error("row_idx");
                        results[out_col].append(make_string_ref(table_id, static_cast<uint32_t>(col_id), page_index, 4u));
                        page_index++;
                        continue;
                    }

                    if (num_rows_in_page == 0xFFFE) {
                        // continuation page -> 0 logical rows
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

                    for (uint16_t r = 0; r < num_rows_in_page; r++) {
                        size_t row_id = page_row_base[page_index] + r;
                        if (row_id >= num_rows) throw std::runtime_error("row_idx");

                        if (new_get_bitmap(bitmap, r)) {
                            uint16_t next_off = offset_begin[data_idx++];
                            uint32_t byte_offset_in_page = static_cast<uint32_t>((data_begin - reinterpret_cast<const char*>(page)) + local_accum);
                            results[out_col].append(make_string_ref(table_id, static_cast<uint32_t>(col_id), page_index, byte_offset_in_page));
                            local_accum = next_off;
                        } else {
                            results[out_col].append(make_null_value());
                        }
                    }

                    break;
                }
                } // switch

                page_index++;
            } // pages
        } // columns

        return results;
    }

    #pragma endregion

    #pragma region Hash_join_columnar

    columnar_result_t execute_hash_join_columnar_store(
        const Plan& plan,
        const JoinNode& join,
        const std::vector<std::tuple<size_t, DataType>>& output_attrs)
    {
        // Εκτέλεση παιδιών σε columnar μορφή
        columnar_result_t left = execute_impl_columnar(plan, join.left);
        columnar_result_t right = execute_impl_columnar(plan, join.right);

        size_t out_cols = output_attrs.size();
        columnar_result_t out;
        out.resize(out_cols);

        // build mapping: για κάθε output attribute, από ποια side και ποιο index
        size_t left_cols = left.empty() ? 0 : left.size();
        std::vector<std::pair<bool,size_t>> map; map.reserve(output_attrs.size());
        for (auto [attr_idx, _] : output_attrs) {
            if (attr_idx < left_cols) map.emplace_back(true, attr_idx);
            else map.emplace_back(false, attr_idx - left_cols);
        }

        // Support only INT32 join keys for now (όπως και πριν)
        if (join.build_left) {
            // build hash table from left: key -> vector of left row indices
            std::unordered_map<int32_t, std::vector<size_t>> ht;
            size_t left_rows = left.empty() ? 0 : left[0].num_rows();
            for (size_t r = 0; r < left_rows; ++r) {
                const value_t& kv = left[join.left_attr].get(r);
                if (is_null(kv)) continue;
                int32_t key = get_int32(kv);
                ht[key].push_back(r);
            }

            size_t right_rows = right.empty() ? 0 : right[0].num_rows();
            for (size_t rr = 0; rr < right_rows; ++rr) {
                const value_t& kv = right[join.right_attr].get(rr);
                if (is_null(kv)) continue;
                int32_t key = get_int32(kv);
                auto it = ht.find(key);
                if (it == ht.end()) continue;
                for (size_t lrow : it->second) {
                    for (size_t oc = 0; oc < out_cols; ++oc) {
                        auto [from_left, idx] = map[oc];
                        const value_t& src = from_left ? left[idx].get(lrow) : right[idx].get(rr);
                        out[oc].append(src);
                    }
                }
            }
        } else {
            // build from right
            std::unordered_map<int32_t, std::vector<size_t>> ht;
            size_t right_rows = right.empty() ? 0 : right[0].num_rows();
            for (size_t r = 0; r < right_rows; ++r) {
                const value_t& kv = right[join.right_attr].get(r);
                if (is_null(kv)) continue;
                int32_t key = get_int32(kv);
                ht[key].push_back(r);
            }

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
                        const value_t& src = from_left ? left[idx].get(lr) : right[idx].get(rrow);
                        out[oc].append(src);
                    }
                }
            }
        }

        return out;
    }

    #pragma endregion

    #pragma region Execute_scan_columnar

    columnar_result_t execute_scan_columnar(const Plan& plan, const ScanNode& scan, const std::vector<std::tuple<size_t, DataType>>& output_attrs) {
        auto  table_id = scan.base_table_id;
        auto& input    = plan.inputs[table_id];
        return new_copy_scan_columnar(input, output_attrs, static_cast<uint32_t>(table_id));
    }

    columnar_result_t execute_impl_columnar(const Plan& plan, size_t node_idx) {
        auto& node = plan.nodes[node_idx];
        return std::visit(
            [&](const auto& value) -> columnar_result_t {
                using T = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<T, JoinNode>) {
                    return execute_hash_join_columnar_store(plan, value, node.output_attrs);
                } else {
                    return execute_scan_columnar(plan, value, node.output_attrs);
                }
            },
            node.data);
    }

    #pragma endregion

    #pragma region Execute

    ColumnarTable execute(const Plan& plan, [[maybe_unused]] void* context) {
        // Η νέα execute δουλεύει πάντα σε column-store.
        const auto& root_node = plan.nodes[plan.root];
        columnar_result_t root_cols;

        if (std::holds_alternative<JoinNode>(root_node.data)) {
            const auto& join = std::get<JoinNode>(root_node.data);
            root_cols = execute_hash_join_columnar_store(plan, join, root_node.output_attrs);
        } else {
            // root is scan (or other non-join)
            root_cols = execute_impl_columnar(plan, plan.root);
        }

        // Χρειαζόμαστε τύπους στηλών για την κατασκευή Table
        namespace views = ranges::views;
        auto ret_types  = plan.nodes[plan.root].output_attrs
                    | views::transform([](const auto& v) { return std::get<1>(v); })
                    | ranges::to<std::vector<DataType>>();

        // materialize columnar_result_t -> Table (Data) και μετά σε ColumnarTable
        Table table = columnar_to_table(root_cols, ret_types, plan.inputs);
        return table.to_columnar();
    }

    #pragma endregion

    #pragma region Unused functions

    // Context functions (not used in our implementation)
    void* build_context() {
        return nullptr;
    }

    void destroy_context([[maybe_unused]] void* context) {}

    #pragma endregion

} // namespace Contest

#pragma endregion