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

// using ExecuteResult = std::vector<std::vector<Data>>;

// ExecuteResult execute_impl(const Plan& plan, size_t node_idx);

// struct JoinAlgorithm {
//     bool                                             build_left;   // Indicates which side to build the hash table on
//     ExecuteResult&                                   left;         // Left input records
//     ExecuteResult&                                   right;        // Right input records
//     ExecuteResult&                                   results;      // Output join results
//     size_t                                           left_col, right_col; // Join key column indices
//     const std::vector<std::tuple<size_t, DataType>>& output_attrs; // Output attribute mapping

//     template <class T>
//     auto run() {
//         namespace views = ranges::views;

//         // Select a hash table implementation
//         // HashTable<T> is determined by hash_config.h
//         HashTable<T> hash_table;

//         if (build_left) {
//             // Build hash table from left side
//             for (auto&& [idx, record]: left | views::enumerate) {
//                 std::visit(
//                     [&hash_table, idx = idx](const auto& key) {
//                         using Tk = std::decay_t<decltype(key)>;
//                         // Insert only if types match
//                         if constexpr (std::is_same_v<Tk, T>) {
//                             hash_table.Insert(key, idx);
//                         } else if constexpr (not std::is_same_v<Tk, std::monostate>) {
//                             // Field type mismatch
//                             throw std::runtime_error("wrong type of field");
//                         }
//                     },
//                     record[left_col]);
//             }

//             // Probe right side against hash table
//             for (auto& right_record: right) {
//                 std::visit(
//                     [&](const auto& key) {
//                         using Tk = std::decay_t<decltype(key)>;
//                         if constexpr (std::is_same_v<Tk, T>) {
//                             auto* matches = hash_table.Search(key);
//                             if (matches) {
//                                 // For each matching left-side record, produce joined output
//                                 for (auto left_idx: *matches) {
//                                     auto&             left_record = left[left_idx];
//                                     std::vector<Data> new_record;
//                                     new_record.reserve(output_attrs.size());
//                                     // Construct the output row according to output_attrs order
//                                     for (auto [col_idx, _]: output_attrs) {
//                                         if (col_idx < left_record.size()) {
//                                             new_record.emplace_back(left_record[col_idx]);
//                                         } else {
//                                             new_record.emplace_back(
//                                                 right_record[col_idx - left_record.size()]);
//                                         }
//                                     }
//                                     results.emplace_back(std::move(new_record));
//                                 }
//                             }
//                         } else if constexpr (not std::is_same_v<Tk, std::monostate>) {
//                             throw std::runtime_error("wrong type of field");
//                         }
//                     },
//                     right_record[right_col]);
//             }

//         } else {
//             // Build hash table from right side
//             for (auto&& [idx, record]: right | views::enumerate) {
//                 std::visit(
//                     [&hash_table, idx = idx](const auto& key) {
//                         using Tk = std::decay_t<decltype(key)>;
//                         if constexpr (std::is_same_v<Tk, T>) {
//                             hash_table.Insert(key, idx);
//                         } else if constexpr (not std::is_same_v<Tk, std::monostate>) {
//                             throw std::runtime_error("wrong type of field");
//                         }
//                     },
//                     record[right_col]);
//             }

//             // Probe left side against hash table
//             for (auto& left_record: left) {
//                 std::visit(
//                     [&](const auto& key) {
//                         using Tk = std::decay_t<decltype(key)>;
//                         if constexpr (std::is_same_v<Tk, T>) {
//                             auto* matches = hash_table.Search(key);
//                             if (matches) {
//                                 // For each matching right-side record, produce joined output
//                                 for (auto right_idx: *matches) {
//                                     auto&             right_record = right[right_idx];
//                                     std::vector<Data> new_record;
//                                     new_record.reserve(output_attrs.size());
//                                     for (auto [col_idx, _]: output_attrs) {
//                                         if (col_idx < left_record.size()) {
//                                             new_record.emplace_back(left_record[col_idx]);
//                                         } else {
//                                             new_record.emplace_back(
//                                                 right_record[col_idx - left_record.size()]);
//                                         }
//                                     }
//                                     results.emplace_back(std::move(new_record));
//                                 }
//                             }
//                         } else if constexpr (not std::is_same_v<Tk, std::monostate>) {
//                             throw std::runtime_error("wrong type of field");
//                         }
//                     },
//                     left_record[left_col]);
//             }
//         }
//     }
// };

// // Execute a hash join between two subplans
// ExecuteResult execute_hash_join(const Plan&          plan,
//     const JoinNode&                                  join,
//     const std::vector<std::tuple<size_t, DataType>>& output_attrs) {
//     auto                           left_idx    = join.left;
//     auto                           right_idx   = join.right;
//     auto&                          left_node   = plan.nodes[left_idx];
//     auto&                          right_node  = plan.nodes[right_idx];
//     auto&                          left_types  = left_node.output_attrs;
//     auto&                          right_types = right_node.output_attrs;

//     // Execute children to obtain input tables
//     auto left  = execute_impl(plan, left_idx);
//     auto right = execute_impl(plan, right_idx);

//     std::vector<std::vector<Data>> results;

//     // Configure the join algorithm
//     JoinAlgorithm join_algorithm{.build_left = join.build_left,
//         .left                                = left,
//         .right                               = right,
//         .results                             = results,
//         .left_col                            = join.left_attr,
//         .right_col                           = join.right_attr,
//         .output_attrs                        = output_attrs};

//     // Dispatch based on type of the join key
//     if (join.build_left) {
//         switch (std::get<1>(left_types[join.left_attr])) {
//         case DataType::INT32:   join_algorithm.run<int32_t>(); break;
//         case DataType::INT64:   join_algorithm.run<int64_t>(); break;
//         case DataType::FP64:    join_algorithm.run<double>(); break;
//         case DataType::VARCHAR: join_algorithm.run<std::string>(); break;
//         }
//     } else {
//         switch (std::get<1>(right_types[join.right_attr])) {
//         case DataType::INT32:   join_algorithm.run<int32_t>(); break;
//         case DataType::INT64:   join_algorithm.run<int64_t>(); break;
//         case DataType::FP64:    join_algorithm.run<double>(); break;
//         case DataType::VARCHAR: join_algorithm.run<std::string>(); break;
//         }
//     }

//     return results;
// }

// // Execute a table scan
// ExecuteResult execute_scan(const Plan&               plan,
//     const ScanNode&                                  scan,
//     const std::vector<std::tuple<size_t, DataType>>& output_attrs) {
//     auto  table_id = scan.base_table_id;
//     auto& input    = plan.inputs[table_id];
//     return Table::copy_scan(input, output_attrs);
// }

// // Recursively execute a plan node
// ExecuteResult execute_impl(const Plan& plan, size_t node_idx) {
//     auto& node = plan.nodes[node_idx];
//     return std::visit(
//         [&](const auto& value) {
//             using T = std::decay_t<decltype(value)>;
//             if constexpr (std::is_same_v<T, JoinNode>) {
//                 return execute_hash_join(plan, value, node.output_attrs);
//             } else {
//                 return execute_scan(plan, value, node.output_attrs);
//             }
//         },
//         node.data);
// }

// // Entry point for executing the plan and returning a columnar table
// ColumnarTable execute(const Plan& plan, [[maybe_unused]] void* context) {
//     namespace views = ranges::views;
//     auto ret        = execute_impl(plan, plan.root);
//     auto ret_types  = plan.nodes[plan.root].output_attrs
//                    | views::transform([](const auto& v) { return std::get<1>(v); })
//                    | ranges::to<std::vector<DataType>>();
//     Table table{std::move(ret), std::move(ret_types)};
//     return table.to_columnar();
// }

// // Context functions (not used in our implementation)
// void* build_context() {
//     return nullptr;
// }

// void destroy_context([[maybe_unused]] void* context) {}

// } // namespace Contest





































//////////////////// For value_t ////////////////////