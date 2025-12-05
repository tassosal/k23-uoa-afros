
#pragma region 1.2

// 1.2 //////////////////////////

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

    // Forward declaration of the recursive execution engine
    ExecuteResult execute_impl(const Plan& plan, size_t node_idx);

    #pragma region Helpers

    // Read a VARCHAR value from column pages given a (page_idx, byte_offset)
    // Handles all three page cases:
    // 1) long-string head pages (0xFFFF)
    // 2) continuation pages (0xFFFE)
    // 3) normal VARCHAR pages
    static std::string read_string_from_column(
        const Column& column,
        uint32_t page_idx,
        uint32_t byte_offset_in_page)
    {
        // Page is stored as raw bytes
        const uint8_t* page =
            reinterpret_cast<const uint8_t*>(column.pages[page_idx]);

        uint16_t tag = *reinterpret_cast<const uint16_t*>(page);

        // CASE 1: Long string head page (tag = 0xFFFF)
        // Scan consecutive long-string pages and concatenate characters.
        if (tag == 0xFFFF)
        {
            std::string out;
            uint32_t p = page_idx;

            while (p < column.pages.size()) {
                const uint8_t* cpage =
                    reinterpret_cast<const uint8_t*>(column.pages[p]);
                uint16_t ctag = *reinterpret_cast<const uint16_t*>(cpage);

                // Stop when reaching a non-long-string page
                if (ctag != 0xFFFF && ctag != 0xFFFE) break;

                uint16_t chars_in_page = *reinterpret_cast<const uint16_t*>(cpage + 2);

                // Append string bytes from this page
                out.append(reinterpret_cast<const char*>(cpage + 4),
                           chars_in_page);

                ++p;
            }
            return out;
        }

        // CASE 2: Continuation page (tag = 0xFFFE)
        // These pages cannot be referenced directly by a string_ref.
        if (tag == 0xFFFE)
            throw std::runtime_error("string_ref references continuation page");

        // CASE 3: Normal VARCHAR page
        // Page layout:
        //   [0..1]  uint16_t number of rows
        //   [2..3]  uint16_t number of non-null rows
        //   [4....] offset array (uint16_t[num_non_null])
        //   [..]    variable-length string data
        uint16_t num_rows = tag;
        uint16_t num_non_null =
            *reinterpret_cast<const uint16_t*>(page + 2);

        // Offsets to string endings
        const uint16_t* offsets =
            reinterpret_cast<const uint16_t*>(page + 4);

        // Beginning of actual string data
        const char* data_begin =
            reinterpret_cast<const char*>(page + 4 + num_non_null * 2);

        // Try to find which string starts exactly at the given byte offset
        uint32_t data_base =
            (uint32_t)(data_begin - reinterpret_cast<const char*>(page));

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

    // Convert value_t (int/null/string_ref) to Data (variant type)
    static Data materialize_value_t_to_Data(const std::vector<ColumnarTable>& inputs, value_t v) {
        if (is_null(v)) return std::monostate{};
        else if (is_int32(v)) return get_int32(v);

        // Decode string reference:
        // table_id, col_id, page_id, byte_offset
        else if (is_string_ref(v)) {
            uint32_t table_id, col_id, byte_offset;
            uint64_t page_id;
            decode_string_ref(v, table_id, col_id, page_id, byte_offset);
            return read_string_from_column(
                inputs[table_id].columns[col_id],
                (uint32_t)page_id,
                byte_offset
            );
        }
        else throw std::runtime_error("unknown value_t tag");
    }

    // Convert a vector of rows (value_t) into vector of Data rows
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

    // Read a single bit from a bitmap (used for NULL checking)
    bool new_get_bitmap(const uint8_t* bitmap, uint16_t idx) {
        auto byte_idx = idx / 8;
        auto bit      = idx % 8;
        return bitmap[byte_idx] & (1u << bit);
    }

    // Vectorized table scan: reads all requested attributes from a columnar table
    // Produces a row-major vector of value_t rows
    std::vector<std::vector<value_t>> new_copy_scan(
        const ColumnarTable& table,
        const std::vector<std::tuple<size_t, DataType>>& output_attrs,
        uint32_t table_id)
    {
        namespace views = ranges::views;

        size_t num_cols = output_attrs.size();
        size_t num_rows = table.num_rows;

        // Initialize output rows with NULL values
        std::vector<std::vector<value_t>> results(
            num_rows,
            std::vector<value_t>(num_cols, make_null_value())
        );

        // Task executed in parallel over output columns
        auto task = [&](size_t begin, size_t end) {

            for (size_t out_col = begin; out_col < end; ++out_col) {

                size_t col_id = std::get<0>(output_attrs[out_col]);
                const auto& column = table.columns[col_id];

                // Build mapping of page index → logical row index of that page
                // Important: VARCHAR long strings occupy multiple pages but count as 1 row
                std::vector<size_t> page_row_base;
                page_row_base.reserve(column.pages.size());
                size_t acc = 0;

                for (auto* p : column.pages) {
                    const uint8_t* pg =
                        reinterpret_cast<const uint8_t*>(p->data);
                    uint16_t nr =
                        *reinterpret_cast<const uint16_t*>(pg);

                    page_row_base.push_back(acc);

                    if (nr == 0xFFFF) acc += 1;      // long string
                    else if (nr == 0xFFFE) acc += 0; // continuation page
                    else acc += nr;                 // normal case
                }

                uint64_t page_index = 0;

                // Column-local buffer prevents parallel writes
                std::vector<value_t> local_col_results(
                    num_rows, make_null_value()
                );

                // Iterate over actual pages
                for (auto* page_ptr :
                     column.pages | views::transform([](auto* p){ return p->data; }))
                {
                    const uint8_t* page =
                        reinterpret_cast<const uint8_t*>(page_ptr);
                    uint16_t num_rows_in_page =
                        *reinterpret_cast<const uint16_t*>(page);

                    // Switch based on physical data type
                    switch (column.type) {

                    case DataType::INT32: {
                        // Skip VARCHAR long/continuation pages
                        if (num_rows_in_page == 0xFFFF ||
                            num_rows_in_page == 0xFFFE) {
                            page_index++;
                            break;
                        }

                        // INT32 layout:
                        //   [0..1] num_rows
                        //   [2..3] num_non_null (unused here)
                        //   [4..]  contiguous int32 values
                        const int32_t* data_begin =
                            reinterpret_cast<const int32_t*>(page + 4);
                        const uint8_t* bitmap =
                            page + PAGE_SIZE - ((num_rows_in_page + 7) / 8);

                        uint16_t data_idx = 0;

                        // Fill row results
                        for (uint16_t r = 0; r < num_rows_in_page; r++) {

                            size_t row_id =
                                page_row_base[page_index] + r;

                            if (row_id >= num_rows)
                                throw std::runtime_error("row_idx");

                            if (new_get_bitmap(bitmap, r)) {
                                // Non-null → read next integer
                                local_col_results[row_id] =
                                    make_int32_value(data_begin[data_idx++]);
                            }
                        }
                        break;
                    }

                    case DataType::INT64:
                    case DataType::FP64:
                        throw std::runtime_error("value_t currently supports only INT32 + STRING");

                    case DataType::VARCHAR: {

                        // Long-string head page
                        if (num_rows_in_page == 0xFFFF) {
                            size_t row_id = page_row_base[page_index];
                            if (row_id >= num_rows)
                                throw std::runtime_error("row_idx");

                            // Byte offset = 4 (string data after header)
                            local_col_results[row_id] =
                                make_string_ref(table_id,
                                                static_cast<uint32_t>(col_id),
                                                page_index,
                                                4u);

                            page_index++;
                            continue;
                        }

                        // Continuation page → no logical rows
                        if (num_rows_in_page == 0xFFFE) {
                            page_index++;
                            continue;
                        }

                        // Normal VARCHAR page
                        uint16_t num_non_null =
                            *reinterpret_cast<const uint16_t*>(page + 2);

                        const uint16_t* offset_begin =
                            reinterpret_cast<const uint16_t*>(page + 4);

                        const char* data_begin =
                            reinterpret_cast<const char*>(
                                page + 4 + num_non_null * 2);

                        const uint8_t* bitmap =
                            page + PAGE_SIZE - ((num_rows_in_page + 7) / 8);

                        uint16_t data_idx = 0;
                        uint32_t local_accum = 0;

                        for (uint16_t r = 0; r < num_rows_in_page; r++) {

                            size_t row_id =
                                page_row_base[page_index] + r;

                            if (row_id >= num_rows)
                                throw std::runtime_error("row_idx");

                            if (new_get_bitmap(bitmap, r)) {

                                uint16_t next_off =
                                    offset_begin[data_idx++];

                                uint32_t byte_offset_in_page =
                                    static_cast<uint32_t>(
                                        (data_begin - reinterpret_cast<const char*>(page))
                                        + local_accum);

                                local_col_results[row_id] =
                                    make_string_ref(table_id,
                                                    static_cast<uint32_t>(col_id),
                                                    page_index,
                                                    byte_offset_in_page);

                                local_accum = next_off;
                            }
                        }
                        break;
                    }

                    } // switch type

                    page_index++;
                }

                // Copy local buffer into global results
                for (size_t r = 0; r < num_rows; ++r)
                    results[r][out_col] = local_col_results[r];
            }
        };

        // Run parallelized version over output columns
        filter_tp.run(task, num_cols);
        return results;
    }

    #pragma endregion

    #pragma region JoinAlgorithm

    // Hash-join execution structure
    struct JoinAlgorithm {
        bool build_left;    // true if we build hash table from left side
        ExecuteResult& left;
        ExecuteResult& right;
        ExecuteResult& results;
        size_t left_col, right_col;   // join columns
        const std::vector<std::tuple<size_t, DataType>>& output_attrs;

        // Build mapping from output column index → source (left/right, col_id)
        std::vector<std::pair<bool, size_t>> prepare_mapping() {
            size_t left_cols  = left.empty()  ? 0 : left[0].size();
            size_t right_cols = right.empty() ? 0 : right[0].size();

            std::vector<std::pair<bool, size_t>> map;
            map.reserve(output_attrs.size());

            for (auto [attr_idx, _] : output_attrs) {
                if (attr_idx < left_cols)
                    map.emplace_back(true, attr_idx);         // from left table
                else
                    map.emplace_back(false, attr_idx - left_cols); // from right
            }
            return map;
        }

        // Generic hash-join implementation over key type T
        template <class T>
        void run() {
            HashTable<T> hash_table;

            // Convert value_t into key type T
            auto get_key = [](value_t v) -> T {
                if (is_null(v)) throw std::runtime_error("null key");

                if constexpr (std::is_same_v<T,int32_t>) {
                    if (!is_int32(v))
                        throw std::runtime_error("wrong type");
                    return get_int32(v);
                }
                else
                    throw std::runtime_error("unsupported key type");
            };

            auto map = prepare_mapping();

            if (build_left) {
                // Build phase on left table
                for (size_t i = 0; i < left.size(); ++i)
                    if (!is_null(left[i][left_col]))
                        hash_table.Insert(get_key(left[i][left_col]), i);

                // Probe phase with right table
                for (size_t i = 0; i < right.size(); ++i) {
                    if (is_null(right[i][right_col])) continue;

                    auto* matches =
                        hash_table.Search(get_key(right[i][right_col]));
                    if (!matches) continue;

                    for (auto li : *matches) {
                        std::vector<value_t> out_row;
                        out_row.reserve(map.size());

                        for (auto& m : map)
                            out_row.push_back(
                                m.first ? left[li][m.second]
                                        : right[i][m.second]
                            );

                        results.push_back(std::move(out_row));
                    }
                }
            } else {

                // Build phase on right table
                for (size_t i = 0; i < right.size(); ++i)
                    if (!is_null(right[i][right_col]))
                        hash_table.Insert(get_key(right[i][right_col]), i);

                // Probe with left table
                for (size_t i = 0; i < left.size(); ++i) {
                    if (is_null(left[i][left_col])) continue;

                    auto* matches =
                        hash_table.Search(get_key(left[i][left_col]));
                    if (!matches) continue;

                    for (auto ri : *matches) {
                        std::vector<value_t> out_row;
                        out_row.reserve(map.size());

                        for (auto& m : map)
                            out_row.push_back(
                                m.first ? left[i][m.second]
                                        : right[ri][m.second]
                            );

                        results.push_back(std::move(out_row));
                    }
                }
            }
        }
    };

    #pragma endregion

    #pragma region ColumnarBuffer

    // Column-oriented buffer used for building join output column-by-column.
    // Stores Data directly; string refs are materialized during append_row.
    struct ColumnarBuffer {
        std::vector<std::vector<Data>> columns; // one vector per output column
        size_t num_rows = 0;

        ColumnarBuffer(const std::vector<DataType>& types,
                       size_t row_estimate = 256)
            : columns(types.size())
        {
            // Pre-reserve to avoid reallocation
            for (size_t i = 0; i < types.size(); i++)
                columns[i].reserve(row_estimate);
        }

        // Insert one row: input row contains value_t values
        // We convert each value_t -> Data and store column-wise
        void append_row(const std::vector<value_t>& row,
                        const std::vector<ColumnarTable>& inputs)
        {
            if (row.size() != columns.size())
                throw std::runtime_error("row size mismatch");

            // First push new empty entries
            for (size_t c = 0; c < columns.size(); ++c) {
                columns[c].emplace_back(); // default-constructed Data
            }

            // Then fill the newly created row slots
            for (size_t c = 0; c < row.size(); ++c) {
                columns[c][num_rows] =
                    materialize_value_t_to_Data(inputs, row[c]);
            }
            num_rows++;
        }

        // Convert collected columns (Data) into row-major form
        // and then convert into a ColumnarTable object.
        ColumnarTable to_columnar_table(const std::vector<DataType>& types) {

            std::vector<std::vector<Data>> rows(
                num_rows, std::vector<Data>(columns.size())
            );

            for (size_t c = 0; c < columns.size(); ++c)
                for (size_t r = 0; r < num_rows; ++r)
                    rows[r][c] = columns[c][r];

            Table table{std::move(rows), types};
            return table.to_columnar();
        }
    };

    #pragma endregion

    #pragma region Execute_hash_join_columnar

    // Execute hash join directly into a columnar buffer (faster than row-major)
    ColumnarTable execute_hash_join_columnar(
        const Plan& plan,
        const JoinNode& join,
        const std::vector<std::tuple<size_t, DataType>>& output_attrs)
    {
        // Execute left and right child nodes
        auto left_table  = execute_impl(plan, join.left);
        auto right_table = execute_impl(plan, join.right);

        // Prepare output types
        std::vector<DataType> out_types;
        for (auto [idx, type] : output_attrs)
            out_types.push_back(type);

        // Columnar buffer to produce columnar result
        ColumnarBuffer buf(out_types);

        ExecuteResult dummy_results;

        // Lightweight join algorithm struct
        JoinAlgorithm join_algorithm{
            .build_left   = join.build_left,
            .left         = left_table,
            .right        = right_table,
            .results      = dummy_results, // unused
            .left_col     = join.left_attr,
            .right_col    = join.right_attr,
            .output_attrs = output_attrs
        };

        // Precompute output column mapping
        auto map = join_algorithm.prepare_mapping();

        // Hash join using INT32 keys directly
        if (join.build_left) {

            HashTable<int32_t> hash_table;

            // Build phase on left
            for (size_t i = 0; i < left_table.size(); i++)
                if (!is_null(left_table[i][join.left_attr]))
                    hash_table.Insert(
                        get_int32(left_table[i][join.left_attr]),
                        i
                    );

            // Probe right
            for (size_t i = 0; i < right_table.size(); i++) {
                if (is_null(right_table[i][join.right_attr])) continue;

                auto* matches =
                    hash_table.Search(get_int32(right_table[i][join.right_attr]));
                if (!matches) continue;

                for (auto li : *matches) {
                    std::vector<value_t> out_row;
                    out_row.reserve(map.size());

                    for (auto& m : map)
                        out_row.push_back(
                            m.first ? left_table[li][m.second]
                                    : right_table[i][m.second]
                        );

                    buf.append_row(out_row, plan.inputs);
                }
            }

        } else {

            HashTable<int32_t> hash_table;

            // Build phase on right
            for (size_t i = 0; i < right_table.size(); i++)
                if (!is_null(right_table[i][join.right_attr]))
                    hash_table.Insert(
                        get_int32(right_table[i][join.right_attr]),
                        i
                    );

            // Probe left
            for (size_t i = 0; i < left_table.size(); i++) {
                if (is_null(left_table[i][join.left_attr])) continue;

                auto* matches =
                    hash_table.Search(get_int32(left_table[i][join.left_attr]));
                if (!matches) continue;

                for (auto ri : *matches) {
                    std::vector<value_t> out_row;
                    out_row.reserve(map.size());

                    for (auto& m : map)
                        out_row.push_back(
                            m.first ? left_table[i][m.second]
                                    : right_table[ri][m.second]
                        );

                    buf.append_row(out_row, plan.inputs);
                }
            }
        }

        return buf.to_columnar_table(out_types);
    }

    #pragma endregion

    #pragma region Execute_hash_join

    // Execute a hash join in row-major form
    ExecuteResult execute_hash_join(
        const Plan& plan,
        const JoinNode& join,
        const std::vector<std::tuple<size_t, DataType>>& output_attrs)
    {
        auto left_idx  = join.left;
        auto right_idx = join.right;

        // Execute children, producing value_t rows
        auto left_v  = execute_impl(plan, left_idx);
        auto right_v = execute_impl(plan, right_idx);

        ExecuteResult results;
        results.reserve(256);

        // Prepare join algorithm structure
        JoinAlgorithm join_algorithm{
            .build_left   = join.build_left,
            .left         = left_v,
            .right        = right_v,
            .results      = results,
            .left_col     = join.left_attr,
            .right_col    = join.right_attr,
            .output_attrs = output_attrs
        };

        // Dispatch based on join key data type
        if (join.build_left) {
            auto key_type =
                std::get<1>(plan.nodes[left_idx].output_attrs[join.left_attr]);
            switch (key_type) {
                case DataType::INT32:   join_algorithm.run<int32_t>(); break;
                case DataType::INT64:   throw std::runtime_error("INT64 join keys not supported");
                case DataType::FP64:    throw std::runtime_error("FP64 join keys not supported");
                case DataType::VARCHAR: throw std::runtime_error("VARCHAR join keys not supported");
            }
        } else {
            auto key_type =
                std::get<1>(plan.nodes[right_idx].output_attrs[join.right_attr]);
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

    // Execute a table scan using new_copy_scan
    ExecuteResult execute_scan(const Plan&               plan,
                               const ScanNode&           scan,
                               const std::vector<std::tuple<size_t, DataType>>& output_attrs)
    {
        auto  table_id = scan.base_table_id;
        auto& input    = plan.inputs[table_id];

        return new_copy_scan(input, output_attrs, static_cast<uint32_t>(table_id));
    }

    // Recursively execute a plan node (scan or join)
    ExecuteResult execute_impl(const Plan& plan, size_t node_idx) {
        auto& node = plan.nodes[node_idx];

        return std::visit(
            [&](const auto& value) -> ExecuteResult {
                using T = std::decay_t<decltype(value)>;

                if constexpr (std::is_same_v<T, JoinNode>) {
                    return execute_hash_join(plan, value, node.output_attrs);
                } else {
                    return execute_scan(plan, value, node.output_attrs);
                }
            },
            node.data
        );
    }

    // Top-level execution entry point
    ColumnarTable execute(const Plan& plan, [[maybe_unused]] void* context) {

        // If root node is a join → use optimized columnar join
        const auto& root_node = plan.nodes[plan.root];

        if (std::holds_alternative<JoinNode>(root_node.data)) {
            const auto& join = std::get<JoinNode>(root_node.data);
            return execute_hash_join_columnar(plan, join, root_node.output_attrs);
        }

        // Otherwise use scan/row-major pipeline
        auto ret_v = execute_impl(plan, plan.root);
        auto ret_data_rows = convert_value_rows_to_Data_rows(ret_v, plan.inputs);

        namespace views = ranges::views;

        auto ret_types  = plan.nodes[plan.root].output_attrs
                    | views::transform([](const auto& v) {
                        return std::get<1>(v);
                      })
                    | ranges::to<std::vector<DataType>>();

        Table table{std::move(ret_data_rows), std::move(ret_types)};
        return table.to_columnar();
    }

    #pragma region Unused functions

    // Context builder (unused)
    void* build_context() {
        return nullptr;
    }

    // Context destroyer (unused)
    void destroy_context([[maybe_unused]] void* context) {}

    #pragma endregion

} // namespace Contest

#pragma endregion
