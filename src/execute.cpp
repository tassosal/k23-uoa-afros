
// Execute 1ου παραδοτέου

#include <hardware.h>
#include <plan.h>
#include <table.h>
#include "../include/robin_hood_hash.h"
#include "../include/hopscotch_hash.h"
#include "../include/cuckoo_hash.h"
#include "../include/hash_config.h"
#include "../include/value_t.h"
#include "../include/unchained_hash.h"

namespace Contest {

using ExecuteResult = std::vector<std::vector<Data>>;

ExecuteResult execute_impl(const Plan& plan, size_t node_idx);

struct JoinAlgorithm {
    bool                                             build_left;   // Indicates which side to build the hash table on
    ExecuteResult&                                   left;         // Left input records
    ExecuteResult&                                   right;        // Right input records
    ExecuteResult&                                   results;      // Output join results
    size_t                                           left_col, right_col; // Join key column indices
    const std::vector<std::tuple<size_t, DataType>>& output_attrs; // Output attribute mapping

    template <class T>
    auto run() {
        namespace views = ranges::views;

        // Select a hash table implementation
        // HashTable<T> is determined by hash_config.h
        HashTable<T> hash_table;

        if (build_left) {
            // Build hash table from left side
            for (auto&& [idx, record]: left | views::enumerate) {
                std::visit(
                    [&hash_table, idx = idx](const auto& key) {
                        using Tk = std::decay_t<decltype(key)>;
                        // Insert only if types match
                        if constexpr (std::is_same_v<Tk, T>) {
                            hash_table.Insert(key, idx);
                        } else if constexpr (not std::is_same_v<Tk, std::monostate>) {
                            // Field type mismatch
                            throw std::runtime_error("wrong type of field");
                        }
                    },
                    record[left_col]);
            }

            // Probe right side against hash table
            for (auto& right_record: right) {
                std::visit(
                    [&](const auto& key) {
                        using Tk = std::decay_t<decltype(key)>;
                        if constexpr (std::is_same_v<Tk, T>) {
                            auto* matches = hash_table.Search(key);
                            if (matches) {
                                // For each matching left-side record, produce joined output
                                for (auto left_idx: *matches) {
                                    auto&             left_record = left[left_idx];
                                    std::vector<Data> new_record;
                                    new_record.reserve(output_attrs.size());
                                    // Construct the output row according to output_attrs order
                                    for (auto [col_idx, _]: output_attrs) {
                                        if (col_idx < left_record.size()) {
                                            new_record.emplace_back(left_record[col_idx]);
                                        } else {
                                            new_record.emplace_back(
                                                right_record[col_idx - left_record.size()]);
                                        }
                                    }
                                    results.emplace_back(std::move(new_record));
                                }
                            }
                        } else if constexpr (not std::is_same_v<Tk, std::monostate>) {
                            throw std::runtime_error("wrong type of field");
                        }
                    },
                    right_record[right_col]);
            }

        } else {
            // Build hash table from right side
            for (auto&& [idx, record]: right | views::enumerate) {
                std::visit(
                    [&hash_table, idx = idx](const auto& key) {
                        using Tk = std::decay_t<decltype(key)>;
                        if constexpr (std::is_same_v<Tk, T>) {
                            hash_table.Insert(key, idx);
                        } else if constexpr (not std::is_same_v<Tk, std::monostate>) {
                            throw std::runtime_error("wrong type of field");
                        }
                    },
                    record[right_col]);
            }

            // Probe left side against hash table
            for (auto& left_record: left) {
                std::visit(
                    [&](const auto& key) {
                        using Tk = std::decay_t<decltype(key)>;
                        if constexpr (std::is_same_v<Tk, T>) {
                            auto* matches = hash_table.Search(key);
                            if (matches) {
                                // For each matching right-side record, produce joined output
                                for (auto right_idx: *matches) {
                                    auto&             right_record = right[right_idx];
                                    std::vector<Data> new_record;
                                    new_record.reserve(output_attrs.size());
                                    for (auto [col_idx, _]: output_attrs) {
                                        if (col_idx < left_record.size()) {
                                            new_record.emplace_back(left_record[col_idx]);
                                        } else {
                                            new_record.emplace_back(
                                                right_record[col_idx - left_record.size()]);
                                        }
                                    }
                                    results.emplace_back(std::move(new_record));
                                }
                            }
                        } else if constexpr (not std::is_same_v<Tk, std::monostate>) {
                            throw std::runtime_error("wrong type of field");
                        }
                    },
                    left_record[left_col]);
            }
        }
    }
};

// Execute a hash join between two subplans
ExecuteResult execute_hash_join(const Plan&          plan,
    const JoinNode&                                  join,
    const std::vector<std::tuple<size_t, DataType>>& output_attrs) {
    auto                           left_idx    = join.left;
    auto                           right_idx   = join.right;
    auto&                          left_node   = plan.nodes[left_idx];
    auto&                          right_node  = plan.nodes[right_idx];
    auto&                          left_types  = left_node.output_attrs;
    auto&                          right_types = right_node.output_attrs;

    // Execute children to obtain input tables
    auto left  = execute_impl(plan, left_idx);
    auto right = execute_impl(plan, right_idx);

    std::vector<std::vector<Data>> results;

    // Configure the join algorithm
    JoinAlgorithm join_algorithm{.build_left = join.build_left,
        .left                                = left,
        .right                               = right,
        .results                             = results,
        .left_col                            = join.left_attr,
        .right_col                           = join.right_attr,
        .output_attrs                        = output_attrs};

    // Dispatch based on type of the join key
    if (join.build_left) {
        switch (std::get<1>(left_types[join.left_attr])) {
        case DataType::INT32:   join_algorithm.run<int32_t>(); break;
        case DataType::INT64:   join_algorithm.run<int64_t>(); break;
        case DataType::FP64:    join_algorithm.run<double>(); break;
        case DataType::VARCHAR: join_algorithm.run<std::string>(); break;
        }
    } else {
        switch (std::get<1>(right_types[join.right_attr])) {
        case DataType::INT32:   join_algorithm.run<int32_t>(); break;
        case DataType::INT64:   join_algorithm.run<int64_t>(); break;
        case DataType::FP64:    join_algorithm.run<double>(); break;
        case DataType::VARCHAR: join_algorithm.run<std::string>(); break;
        }
    }

    return results;
}

// Execute a table scan
ExecuteResult execute_scan(const Plan&               plan,
    const ScanNode&                                  scan,
    const std::vector<std::tuple<size_t, DataType>>& output_attrs) {
    auto  table_id = scan.base_table_id;
    auto& input    = plan.inputs[table_id];
    return Table::copy_scan(input, output_attrs);
}

// Recursively execute a plan node
ExecuteResult execute_impl(const Plan& plan, size_t node_idx) {
    auto& node = plan.nodes[node_idx];
    return std::visit(
        [&](const auto& value) {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<T, JoinNode>) {
                return execute_hash_join(plan, value, node.output_attrs);
            } else {
                return execute_scan(plan, value, node.output_attrs);
            }
        },
        node.data);
}

// Entry point for executing the plan and returning a columnar table
ColumnarTable execute(const Plan& plan, [[maybe_unused]] void* context) {
    namespace views = ranges::views;
    auto ret        = execute_impl(plan, plan.root);
    auto ret_types  = plan.nodes[plan.root].output_attrs
                   | views::transform([](const auto& v) { return std::get<1>(v); })
                   | ranges::to<std::vector<DataType>>();
    Table table{std::move(ret), std::move(ret_types)};
    return table.to_columnar();
}

// Context functions (not used in our implementation)
void* build_context() {
    return nullptr;
}

void destroy_context([[maybe_unused]] void* context) {}

} // namespace Contest












    




///////////////////////////// Value_t Implementation /////////////////////////////



// #include <hardware.h>
// #include <plan.h>
// #include <table.h>
// #include "../include/robin_hood_hash.h"
// #include "../include/hopscotch_hash.h"
// #include "../include/cuckoo_hash.h"
// #include "../include/hash_config.h"
// #include "../include/value_t.h"
// #include "../include/unchained_hash.h"

// namespace Contest {

// using ExecuteResult = std::vector<std::vector<value_t>>;

// ExecuteResult execute_impl(const Plan& plan, size_t node_idx);

// // -------------------- Hash Join --------------------
// struct JoinAlgorithm {
//     bool build_left;
//     ExecuteResult& left;
//     ExecuteResult& right;
//     ExecuteResult& results;
//     size_t left_col, right_col;
//     const std::vector<std::tuple<size_t, DataType>>& output_attrs;

//     template <class T>
//     void run() {
//         HashTable<T> hash_table;

//         auto extract = [&](const value_t& v) -> std::optional<T> {
//             if constexpr (std::is_same_v<T,int32_t>) {
//                 if (is_int32(v)) return get_int32(v);
//             } else {
//                 static_assert(sizeof(T) == 0, "Unsupported type for hash join");
//             }
//             return std::nullopt;
//         };

//         auto build_side = [&](auto& rows, size_t col) {
//             for (size_t idx = 0; idx < rows.size(); ++idx) {
//                 auto& record = rows[idx];
//                 if (auto maybe = extract(record[col]))
//                     hash_table.Insert(*maybe, idx);
//             }
//         };

//         auto probe_side = [&](auto& probe_rows, auto& build_rows, size_t probe_col) {
//             for (auto& probe_rec : probe_rows) {
//                 if (auto maybe_key = extract(probe_rec[probe_col])) {
//                     if (auto* matches = hash_table.Search(*maybe_key)) {
//                         for (auto build_idx : *matches) {
//                             auto& build_rec = build_rows[build_idx];
//                             std::vector<value_t> new_row;
//                             new_row.reserve(output_attrs.size());
//                             for (auto [col_idx, _] : output_attrs) {
//                                 if (col_idx < build_rec.size())
//                                     new_row.push_back(build_rec[col_idx]);
//                                 else
//                                     new_row.push_back(probe_rec[col_idx - build_rec.size()]);
//                             }
//                             results.emplace_back(std::move(new_row));
//                         }
//                     }
//                 }
//             }
//         };

//         if (build_left) {
//             build_side(left, left_col);
//             probe_side(right, left, right_col);
//         } else {
//             build_side(right, right_col);
//             probe_side(left, right, left_col);
//         }
//     }
// };

// // -------------------- Hash Join Execution --------------------
// ExecuteResult execute_hash_join(const Plan& plan,
//                                 const JoinNode& join,
//                                 const std::vector<std::tuple<size_t, DataType>>& output_attrs)
// {
//     auto left_idx = join.left;
//     auto right_idx = join.right;
//     auto& left_node = plan.nodes[left_idx];
//     auto& right_node = plan.nodes[right_idx];

//     auto left  = execute_impl(plan, left_idx);
//     auto right = execute_impl(plan, right_idx);

//     ExecuteResult results;

//     JoinAlgorithm join_algorithm{
//         .build_left = join.build_left,
//         .left       = left,
//         .right      = right,
//         .results    = results,
//         .left_col   = join.left_attr,
//         .right_col  = join.right_attr,
//         .output_attrs = output_attrs
//     };

//     auto dtype = join.build_left ? std::get<1>(left_node.output_attrs[join.left_attr])
//                              : std::get<1>(right_node.output_attrs[join.right_attr]);

//     switch (dtype) {
//         case DataType::INT32:   join_algorithm.run<int32_t>(); break;
//         default: throw std::runtime_error("Unsupported join key type for hash join");
//     }

//     return results;
// }

// // -------------------- Bitmap Helper --------------------
// bool get_bitmap(const uint8_t* bitmap, uint16_t idx) {
//     return bitmap[idx / 8] & (1u << (idx % 8));
// }

// // -------------------- Table Scan --------------------
// ExecuteResult execute_scan(const Plan& plan,
//                            const ScanNode& scan,
//                            const std::vector<std::tuple<size_t, DataType>>& output_attrs)
// {
//     auto table_id = scan.base_table_id;
//     auto& table   = plan.inputs[table_id];

//     ExecuteResult results(table.num_rows,
//                           std::vector<value_t>(output_attrs.size(), make_null_value()));

//     for (size_t out_col = 0; out_col < output_attrs.size(); ++out_col) {
//         size_t in_col = std::get<0>(output_attrs[out_col]);
//         auto& column  = table.columns[in_col];

//         size_t row_idx = 0;
//         uint32_t col_id = in_col;
//         uint32_t tbl_id = table_id;
//         uint64_t page_id = 0;

//         for (auto* raw_page : column.pages | ranges::views::transform([](auto* p){ return p->data; })) {
//             auto page = raw_page;
//             switch (column.type) {
//                 case DataType::INT32: {
//                     uint16_t num_rows = *reinterpret_cast<uint16_t*>(page);
//                     int32_t* data_begin = reinterpret_cast<int32_t*>(page + 4);
//                     uint8_t* bitmap = reinterpret_cast<uint8_t*>(page + PAGE_SIZE - (num_rows + 7) / 8);
//                     uint16_t data_idx = 0;
//                     for (uint16_t i = 0; i < num_rows; ++i) {
//                         if (get_bitmap(bitmap, i))
//                             results[row_idx++][out_col] = make_int32_value(data_begin[data_idx++]);
//                         else
//                             results[row_idx++][out_col] = make_null_value();
//                     }
//                     break;
//                 }
//                 case DataType::VARCHAR: {
//                     uint16_t num_rows = *reinterpret_cast<uint16_t*>(page);
//                     if (num_rows == 0xffff || num_rows == 0xfffe) {
//                         // Entire page is a "null string" marker
//                         results[row_idx++][out_col] = make_null_value();
//                     } else {
//                         uint16_t* offsets = reinterpret_cast<uint16_t*>(page + 4);
//                         uint8_t* bitmap = reinterpret_cast<uint8_t*>(page + PAGE_SIZE - (num_rows + 7) / 8);
//                         uint16_t data_idx = 0;
//                         for (uint16_t i = 0; i < num_rows; ++i) {
//                             if (get_bitmap(bitmap, i)) {
//                                 // valid string
//                                 results[row_idx++][out_col] = make_string_ref(tbl_id, col_id, page_id, offsets[data_idx++]);
//                             } else {
//                                 // null row
//                                 results[row_idx++][out_col] = make_null_value();
//                             }
//                         }
//                     }
//                     page_id++;
//                     break;
//                 }

//                 default:
//                     throw std::runtime_error("Unsupported column type in scan");
//             }
//         }
//     }

//     return results;
// }

// // -------------------- Plan Execution --------------------
// ExecuteResult execute_impl(const Plan& plan, size_t node_idx) {
//     auto& node = plan.nodes[node_idx];
//     return std::visit([&](auto&& value) -> ExecuteResult {
//         using T = std::decay_t<decltype(value)>;
//         if constexpr (std::is_same_v<T, JoinNode>)
//             return execute_hash_join(plan, value, node.output_attrs);
//         else
//             return execute_scan(plan, value, node.output_attrs);
//     }, node.data);
// }

// // -------------------- Top-level execution --------------------
// ColumnarTable execute(const Plan& plan, [[maybe_unused]] void* context) {
//     auto ret = execute_impl(plan, plan.root);

//     using TableData = std::variant<int, long, double, std::string, std::monostate>;

//     // Lambda to convert a value_t into TableData safely
// auto to_table_data = [&](value_t v) -> TableData {
//     if (is_null(v)) {
//         return std::monostate{};
//     }

//     if (is_int32(v)) {
//         return static_cast<int>(get_int32(v));
//     }

//     if (is_string_ref(v)) {
//         uint32_t tbl_id, col_id;
//         uint64_t page_id;
//         uint32_t byte_offset;
//         decode_string_ref(v, tbl_id, col_id, page_id, byte_offset);

//         if (tbl_id >= plan.inputs.size())
//             return std::monostate{};
//         auto& table = plan.inputs[tbl_id];

//         if (col_id >= table.columns.size())
//             return std::monostate{};
//         auto& column = table.columns[col_id];

//         if (column.type != DataType::VARCHAR)
//             return std::monostate{};
//         if (page_id >= column.pages.size())
//             return std::monostate{};

//         auto* page = column.pages[page_id]->data;
//         uint16_t num_rows = *reinterpret_cast<uint16_t*>(page);
//         if (num_rows == 0xffff || num_rows == 0xfffe || num_rows == 0)
//             return std::monostate{};  // null marker

//         if (byte_offset >= num_rows)
//             return std::monostate{}; // safety check

//         uint16_t* offsets = reinterpret_cast<uint16_t*>(page + 4);
//         char* str_data = reinterpret_cast<char*>(page + 4 + num_rows * sizeof(uint16_t));

//         uint16_t str_start = offsets[byte_offset];
//         uint16_t str_end = (byte_offset + 1 < num_rows) ? offsets[byte_offset + 1] : PAGE_SIZE;

//         if (str_start >= str_end || str_end > PAGE_SIZE)
//             return std::monostate{}; // safety check

//         size_t str_len = str_end - str_start;
//         return std::string(str_data + str_start, str_len);
//     }

//     return std::monostate{}; // fallback
// };



//     std::vector<std::vector<TableData>> converted;
//     converted.reserve(ret.size());

//     for (auto& row : ret) {
//         std::vector<TableData> new_row;
//         new_row.reserve(row.size());
//         for (auto& v : row) {
//             new_row.push_back(to_table_data(v));
//         }
//         converted.push_back(std::move(new_row));
//     }

//     std::vector<DataType> ret_types;
//     for (auto& v : plan.nodes[plan.root].output_attrs)
//         ret_types.push_back(std::get<1>(v));

//     Table table(std::move(converted), std::move(ret_types));
//     return table.to_columnar();
// }

// // -------------------- Context stubs --------------------
// void* build_context() { return nullptr; }
// void destroy_context([[maybe_unused]] void* context) {}

// } // namespace Contest
