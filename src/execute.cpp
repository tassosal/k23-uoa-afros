#include <hardware.h>
#include <plan.h>
#include <table.h>
#include "../include/robin_hood_hash.h"
#include "../include/hopscotch_hash.h"
#include "../include/cuckoo_hash.h"
#include "../include/hash_config.h"
#include "../include/value_t.h"
<<<<<<< HEAD
=======

#include <vector>
#include <stdexcept>
#include <variant>
#include <type_traits>
>>>>>>> 8f48a5f0802e7c40d11282479bf63b9deeccdf35

namespace Contest {

// ExecuteResult must stay compatible with Table
using ExecuteResult = std::vector<std::vector<Data>>;

ExecuteResult execute_impl(const Plan& plan, size_t node_idx);

// -------------------
// Note: We do not convert strings into placeholder string_refs inside the join.
// Keys are extracted directly from Data variants to avoid tag collisions.
// -------------------

// -------------------
// Join algorithm using Data directly for keys
struct JoinAlgorithm {
    bool                                             build_left;
    ExecuteResult&                                   left;
    ExecuteResult&                                   right;
    ExecuteResult&                                   results;
    size_t                                           left_col, right_col;
    const std::vector<std::tuple<size_t, DataType>>& output_attrs;

    template <class T>
    void run() {
        HashTable<T> hash_table;

        // extractor from Data -> key T (handles INT32 keys and NULLs)
        auto extract_key_from_data = [](const Data &d) -> T {
            return std::visit([](auto&& arg) -> T {
                using U = std::decay_t<decltype(arg)>;
                if constexpr (std::is_same_v<U, int32_t>) {
                    return static_cast<T>(arg);
                } else if constexpr (std::is_same_v<U, int64_t>) {
                    return static_cast<T>(static_cast<int32_t>(arg));
                } else if constexpr (std::is_same_v<U, std::monostate>) {
                    // caller should treat nulls specially; we won't call this for NULL
                    throw std::runtime_error("NULL key in join");
                } else {
                    throw std::runtime_error("not int or null");
                }
            }, d);
        };

        auto& build_side = build_left ? left : right;
        size_t build_idx = build_left ? left_col : right_col;

        // Build hash table
        for (size_t idx = 0; idx < build_side.size(); ++idx) {
            const auto& record = build_side[idx];
            if (build_idx >= record.size()) continue;
            const Data &d = record[build_idx];
            if (std::holds_alternative<std::monostate>(d)) continue;

            T key;
            try {
                key = extract_key_from_data(d);
            } catch (...) {
                continue;
            }
            hash_table.Insert(key, idx);
        }

        // Probe
        auto& probe_side = build_left ? right : left;
        auto& other_side = build_left ? left : right;
        size_t probe_idx = build_left ? right_col : left_col;

        for (const auto& record : probe_side) {
            if (probe_idx >= record.size()) continue;
            const Data &d = record[probe_idx];
            if (std::holds_alternative<std::monostate>(d)) continue;

            T key;
            try {
                key = extract_key_from_data(d);
            } catch (...) {
                continue;
            }

            auto* matches = hash_table.Search(key);
            if (!matches) continue;

            for (auto idx : *matches) {
                const auto& matched_record = other_side[idx];

                // Compute sizes once
                size_t left_rec_size  = left.empty()  ? 0 : left[0].size();
                size_t right_rec_size = right.empty() ? 0 : right[0].size();
                bool other_side_is_left = (&other_side == &left);

                std::vector<Data> new_record;
                new_record.reserve(output_attrs.size());

                for (const auto& [col_idx, _] : output_attrs) {
                    // Column belongs to the left input
                    if (col_idx < left_rec_size) {
                        if (other_side_is_left) {
                            // matched_record is from left
                            new_record.push_back(matched_record[col_idx]);
                        } else {
                            // probe record is from left
                            new_record.push_back(record[col_idx]);
                        }
                    }
                    else {
                        // Column belongs to right input
                        size_t right_index = col_idx - left_rec_size;
                        if (!other_side_is_left) {
                            // matched_record is from right
                            new_record.push_back(matched_record[right_index]);
                        } else {
                            // probe record is from right
                            new_record.push_back(record[right_index]);
                        }
                    }
                }

                results.emplace_back(std::move(new_record));
            }

        }
    }
};

// -------------------
// Execute a hash join
ExecuteResult execute_hash_join(const Plan& plan,
                                const JoinNode& join,
                                const std::vector<std::tuple<size_t, DataType>>& output_attrs) {
    auto left  = execute_impl(plan, join.left);
    auto right = execute_impl(plan, join.right);

    ExecuteResult results;
    JoinAlgorithm ja{
        .build_left = join.build_left,
        .left = left,
        .right = right,
        .results = results,
        .left_col = join.left_attr,
        .right_col = join.right_attr,
        .output_attrs = output_attrs
    };

    DataType key_type = join.build_left
                        ? std::get<1>(plan.nodes[join.left].output_attrs[join.left_attr])
                        : std::get<1>(plan.nodes[join.right].output_attrs[join.right_attr]);

    switch (key_type) {
        case DataType::INT32: ja.run<int32_t>(); break;
        default: throw std::runtime_error("unsupported join key type");
    }

    return results;
}

// -------------------
// Table scan
ExecuteResult execute_scan(const Plan& plan,
                           const ScanNode& scan,
                           const std::vector<std::tuple<size_t, DataType>>& output_attrs) {
    auto& input = plan.inputs[scan.base_table_id];
    return Table::copy_scan(input, output_attrs);
}

// -------------------
// Recursively execute a plan node
ExecuteResult execute_impl(const Plan& plan, size_t node_idx) {
    auto& node = plan.nodes[node_idx];
    if (std::holds_alternative<JoinNode>(node.data))
        return execute_hash_join(plan, std::get<JoinNode>(node.data), node.output_attrs);
    else
        return execute_scan(plan, std::get<ScanNode>(node.data), node.output_attrs);
}

// -------------------
// Execute plan and return ColumnarTable
ColumnarTable execute(const Plan& plan, [[maybe_unused]] void* context) {
    auto ret = execute_impl(plan, plan.root);

    std::vector<DataType> ret_types;
    ret_types.reserve(plan.nodes[plan.root].output_attrs.size());
    for (const auto &p : plan.nodes[plan.root].output_attrs)
        ret_types.push_back(std::get<1>(p));

    Table table{std::move(ret), std::move(ret_types)};
    return table.to_columnar();
}

// -------------------
// Context functions
void* build_context() { return nullptr; }
void destroy_context([[maybe_unused]] void* context) {}

} // namespace Contest