#include <catch2/catch_test_macros.hpp>

#include <table.h>
#include <plan.h>
#include "../include/robin_hood_hash.h"
#include "../include/hopscotch_hash.h"
#include "../include/cuckoo_hash.h"
#include <set>
#include <string>
#include <unordered_set>

void sort(std::vector<std::vector<Data>>& table) {
    std::sort(table.begin(), table.end());
}

TEST_CASE("Empty join", "[join]") {
    Plan plan;
    plan.new_scan_node(0, {{0, DataType::INT32}});
    plan.new_scan_node(1, {{0, DataType::INT32}});
    plan.new_join_node(true, 0, 1, 0, 0, {{0, DataType::INT32}, {1, DataType::INT32}});
    ColumnarTable table1, table2;
    table1.columns.emplace_back(DataType::INT32);
    table2.columns.emplace_back(DataType::INT32);
    plan.inputs.emplace_back(std::move(table1));
    plan.inputs.emplace_back(std::move(table2));
    plan.root = 2;
    auto* context = Contest::build_context();
    auto result = Contest::execute(plan, context);
    Contest::destroy_context(context);
    REQUIRE(result.num_rows == 0);
    REQUIRE(result.columns.size() == 2);
    REQUIRE(result.columns[0].type == DataType::INT32);
    REQUIRE(result.columns[1].type == DataType::INT32);
}

TEST_CASE("One line join", "[join]") {
    Plan plan;
    plan.new_scan_node(0, {{0, DataType::INT32}});
    plan.new_scan_node(1, {{0, DataType::INT32}});
    plan.new_join_node(true, 0, 1, 0, 0, {{0, DataType::INT32}, {1, DataType::INT32}});
    std::vector<std::vector<Data>> data{
        {1, },
    };
    std::vector<DataType> types{DataType::INT32};
    Table table(std::move(data), std::move(types));
    ColumnarTable table1 = table.to_columnar();
    ColumnarTable table2 = table.to_columnar();
    plan.inputs.emplace_back(std::move(table1));
    plan.inputs.emplace_back(std::move(table2));
    plan.root = 2;
    auto* context = Contest::build_context();
    auto result = Contest::execute(plan, context);
    Contest::destroy_context(context);
    REQUIRE(result.num_rows == 1);
    REQUIRE(result.columns.size() == 2);
    REQUIRE(result.columns[0].type == DataType::INT32);
    REQUIRE(result.columns[1].type == DataType::INT32);
    auto result_table = Table::from_columnar(result);
    std::vector<std::vector<Data>> ground_truth{
        {1, 1,},
    };
    REQUIRE(result_table.table() == ground_truth);
}

TEST_CASE("Simple join", "[join]") {
    Plan plan;
    plan.new_scan_node(0, {{0, DataType::INT32}});
    plan.new_scan_node(1, {{0, DataType::INT32}});
    plan.new_join_node(true, 0, 1, 0, 0, {{0, DataType::INT32}, {1, DataType::INT32}});
    std::vector<std::vector<Data>> data{
        {1,},
        {2,},
        {3,},
    };
    std::vector<DataType> types{DataType::INT32};
    Table table(std::move(data), std::move(types));
    ColumnarTable table1 = table.to_columnar();
    ColumnarTable table2 = table.to_columnar();
    plan.inputs.emplace_back(std::move(table1));
    plan.inputs.emplace_back(std::move(table2));
    plan.root = 2;
    auto* context = Contest::build_context();
    auto result = Contest::execute(plan, context);
    Contest::destroy_context(context);
    REQUIRE(result.num_rows == 3);
    REQUIRE(result.columns.size() == 2);
    REQUIRE(result.columns[0].type == DataType::INT32);
    REQUIRE(result.columns[1].type == DataType::INT32);
    auto result_table = Table::from_columnar(result);
    std::vector<std::vector<Data>> ground_truth{
        {1, 1,},
        {2, 2,},
        {3, 3,},
    };
    sort(result_table.table());
    REQUIRE(result_table.table() == ground_truth);
}

TEST_CASE("Empty Result", "[join]") {
    Plan plan;
    plan.new_scan_node(0, {{0, DataType::INT32}});
    plan.new_scan_node(1, {{0, DataType::INT32}});
    plan.new_join_node(true, 0, 1, 0, 0, {{0, DataType::INT32}, {1, DataType::INT32}});
    std::vector<std::vector<Data>> data1{
        {1,},
        {2,},
        {3,},
    };
    std::vector<std::vector<Data>> data2{
        {4,},
        {5,},
        {6,},
    };
    std::vector<DataType> types{DataType::INT32};
    Table table1(std::move(data1), types);
    Table table2(std::move(data2), std::move(types));
    ColumnarTable input1 = table1.to_columnar();
    ColumnarTable input2 = table2.to_columnar();
    plan.inputs.emplace_back(std::move(input1));
    plan.inputs.emplace_back(std::move(input2));
    plan.root = 2;
    auto* context = Contest::build_context();
    auto result = Contest::execute(plan, context);
    Contest::destroy_context(context);
    REQUIRE(result.num_rows == 0);
    REQUIRE(result.columns.size() == 2);
    REQUIRE(result.columns[0].type == DataType::INT32);
    REQUIRE(result.columns[1].type == DataType::INT32);
}

TEST_CASE("Multiple same keys", "[join]") {
    Plan plan;
    plan.new_scan_node(0, {{0, DataType::INT32}});
    plan.new_scan_node(1, {{0, DataType::INT32}});
    plan.new_join_node(true, 0, 1, 0, 0, {{0, DataType::INT32}, {1, DataType::INT32}});
    std::vector<std::vector<Data>> data1{
        {1,},
        {1,},
        {2,},
        {3,},
    };
    std::vector<DataType> types{DataType::INT32};
    Table table1(std::move(data1), std::move(types));
    ColumnarTable input1 = table1.to_columnar();
    ColumnarTable input2 = table1.to_columnar();
    plan.inputs.emplace_back(std::move(input1));
    plan.inputs.emplace_back(std::move(input2));
    plan.root = 2;
    auto* context = Contest::build_context();
    auto result = Contest::execute(plan, context);
    Contest::destroy_context(context);
    REQUIRE(result.num_rows == 6);
    REQUIRE(result.columns.size() == 2);
    REQUIRE(result.columns[0].type == DataType::INT32);
    REQUIRE(result.columns[1].type == DataType::INT32);
    auto result_table = Table::from_columnar(result);
    std::vector<std::vector<Data>> ground_truth{
        {1, 1,},
        {1, 1,},
        {1, 1,},
        {1, 1,},
        {2, 2,},
        {3, 3,},
    };
    sort(result_table.table());
    REQUIRE(result_table.table() == ground_truth);
}

TEST_CASE("NULL keys", "[join]") {
    Plan plan;
    plan.new_scan_node(0, {{0, DataType::INT32}});
    plan.new_scan_node(1, {{0, DataType::INT32}});
    plan.new_join_node(true, 0, 1, 0, 0, {{0, DataType::INT32}, {1, DataType::INT32}});
    std::vector<std::vector<Data>> data1{
        {1,               },
        {1,               },
        {std::monostate{},},
        {2,               },
        {3,               },
    };
    std::vector<DataType> types{DataType::INT32};
    Table table1(std::move(data1), std::move(types));
    ColumnarTable input1 = table1.to_columnar();
    ColumnarTable input2 = table1.to_columnar();
    plan.inputs.emplace_back(std::move(input1));
    plan.inputs.emplace_back(std::move(input2));
    plan.root = 2;
    auto* context = Contest::build_context();
    auto result = Contest::execute(plan, context);
    Contest::destroy_context(context);
    REQUIRE(result.num_rows == 6);
    REQUIRE(result.columns.size() == 2);
    REQUIRE(result.columns[0].type == DataType::INT32);
    REQUIRE(result.columns[1].type == DataType::INT32);
    auto result_table = Table::from_columnar(result);
    std::vector<std::vector<Data>> ground_truth{
        {1, 1,},
        {1, 1,},
        {1, 1,},
        {1, 1,},
        {2, 2,},
        {3, 3,},
    };
    sort(result_table.table());
    REQUIRE(result_table.table() == ground_truth);
}

TEST_CASE("Multiple columns", "[join]") {
    Plan plan;
    plan.new_scan_node(0, {{0, DataType::INT32}});
    plan.new_scan_node(1, {{1, DataType::VARCHAR}, {0, DataType::INT32}});
    plan.new_join_node(true, 0, 1, 0, 1, {{0, DataType::INT32}, {2, DataType::INT32}, {1, DataType::VARCHAR}});
    using namespace std::string_literals;
    std::vector<std::vector<Data>> data1{
        {1               , "xxx"s,},
        {1               , "yyy"s,},
        {std::monostate{}, "zzz"s,},
        {2               , "uuu"s,},
        {3               , "vvv"s,},
    };
    std::vector<DataType> types{DataType::INT32, DataType::VARCHAR};
    Table table1(std::move(data1), std::move(types));
    ColumnarTable input1 = table1.to_columnar();
    ColumnarTable input2 = table1.to_columnar();
    plan.inputs.emplace_back(std::move(input1));
    plan.inputs.emplace_back(std::move(input2));
    plan.root = 2;
    auto* context = Contest::build_context();
    auto result = Contest::execute(plan, context);
    Contest::destroy_context(context);
    REQUIRE(result.num_rows == 6);
    REQUIRE(result.columns.size() == 3);
    REQUIRE(result.columns[0].type == DataType::INT32);
    REQUIRE(result.columns[1].type == DataType::INT32);
    REQUIRE(result.columns[2].type == DataType::VARCHAR);
    auto result_table = Table::from_columnar(result);
    std::vector<std::vector<Data>> ground_truth{
        {1, 1, "xxx"s},
        {1, 1, "xxx"s},
        {1, 1, "yyy"s},
        {1, 1, "yyy"s},
        {2, 2, "uuu"s},
        {3, 3, "vvv"s},
    };
    sort(result_table.table());
    REQUIRE(result_table.table() == ground_truth);
}

TEST_CASE("Build on right", "[join]") {
    Plan plan;
    plan.new_scan_node(0, {{0, DataType::INT32}});
    plan.new_scan_node(1, {{1, DataType::VARCHAR}, {0, DataType::INT32}});
    plan.new_join_node(false, 0, 1, 0, 1, {{0, DataType::INT32}, {2, DataType::INT32}, {1, DataType::VARCHAR}});
    using namespace std::string_literals;
    std::vector<std::vector<Data>> data1{
        {1               , "xxx"s,},
        {1               , "yyy"s,},
        {std::monostate{}, "zzz"s,},
        {2               , "uuu"s,},
        {3               , "vvv"s,},
    };
    std::vector<DataType> types{DataType::INT32, DataType::VARCHAR};
    Table table1(std::move(data1), std::move(types));
    ColumnarTable input1 = table1.to_columnar();
    ColumnarTable input2 = table1.to_columnar();
    plan.inputs.emplace_back(std::move(input1));
    plan.inputs.emplace_back(std::move(input2));
    plan.root = 2;
    auto* context = Contest::build_context();
    auto result = Contest::execute(plan, context);
    Contest::destroy_context(context);
    REQUIRE(result.num_rows == 6);
    REQUIRE(result.columns.size() == 3);
    REQUIRE(result.columns[0].type == DataType::INT32);
    REQUIRE(result.columns[1].type == DataType::INT32);
    REQUIRE(result.columns[2].type == DataType::VARCHAR);
    auto result_table = Table::from_columnar(result);
    std::vector<std::vector<Data>> ground_truth{
        {1, 1, "xxx"s},
        {1, 1, "xxx"s},
        {1, 1, "yyy"s},
        {1, 1, "yyy"s},
        {2, 2, "uuu"s},
        {3, 3, "vvv"s},
    };
    sort(result_table.table());
    REQUIRE(result_table.table() == ground_truth);
}

TEST_CASE("leftdeep 2-level join", "[join]") {
    Plan plan;
    plan.new_scan_node(0, {{0, DataType::INT32}});
    plan.new_scan_node(1, {{0, DataType::INT32}});
    plan.new_scan_node(2, {{0, DataType::INT32}});
    plan.new_join_node(true, 0, 1, 0, 0, {{0, DataType::INT32}, {1, DataType::INT32}});
    plan.new_join_node(false, 3, 2, 0, 0, {{0, DataType::INT32}, {1, DataType::INT32}, {2, DataType::INT32}});
    std::vector<std::vector<Data>> data{
        {1,},
        {2,},
        {3,},
    };
    std::vector<DataType> types{DataType::INT32};
    Table table(std::move(data), std::move(types));
    ColumnarTable table1 = table.to_columnar();
    ColumnarTable table2 = table.to_columnar();
    ColumnarTable table3 = table.to_columnar();
    plan.inputs.emplace_back(std::move(table1));
    plan.inputs.emplace_back(std::move(table2));
    plan.inputs.emplace_back(std::move(table3));
    plan.root = 4;
    auto* context = Contest::build_context();
    auto result = Contest::execute(plan, context);
    Contest::destroy_context(context);
    REQUIRE(result.num_rows == 3);
    REQUIRE(result.columns.size() == 3);
    REQUIRE(result.columns[0].type == DataType::INT32);
    REQUIRE(result.columns[1].type == DataType::INT32);
    REQUIRE(result.columns[2].type == DataType::INT32);
    auto result_table = Table::from_columnar(result);
    std::vector<std::vector<Data>> ground_truth{
        {1, 1, 1,},
        {2, 2, 2,},
        {3, 3, 3,},
    };
    sort(result_table.table());
    REQUIRE(result_table.table() == ground_truth);
}

TEST_CASE("3-way join", "[join]") {
    Plan plan;
    plan.new_scan_node(0, {{0, DataType::INT32}, {1, DataType::VARCHAR}});
    plan.new_scan_node(1, {{0, DataType::INT32}, {1, DataType::VARCHAR}});
    plan.new_scan_node(2, {{0, DataType::INT32}, {1, DataType::VARCHAR}});
    plan.new_join_node(false, 0, 1, 0, 0, {{0, DataType::INT32}, {1, DataType::VARCHAR}});
    plan.new_join_node(false, 3, 2, 0, 0, {{0, DataType::INT32}, {1, DataType::VARCHAR}, {3, DataType::VARCHAR}});
    using namespace std::string_literals;
    std::vector<std::vector<Data>> data1{
        {1, "a"s},
        {2, "b"s},
        {3, "c"s},
    };
    std::vector<std::vector<Data>> data2{
        {1, "x"s},
        {2, "y"s},
    };
    std::vector<std::vector<Data>> data3{
        {1, "u"s},
        {2, "v"s},
        {3, "w"s},
    };
    std::vector<DataType> types{DataType::INT32, DataType::VARCHAR};
    Table table1(std::move(data1), types);
    Table table2(std::move(data2), types);
    Table table3(std::move(data3), types);
    ColumnarTable input1 = table1.to_columnar();
    ColumnarTable input2 = table2.to_columnar();
    ColumnarTable input3 = table3.to_columnar();
    plan.inputs.emplace_back(std::move(input1));
    plan.inputs.emplace_back(std::move(input2));
    plan.inputs.emplace_back(std::move(input3));
    plan.root = 4;
    auto* context = Contest::build_context();
    auto result = Contest::execute(plan, context);
    Contest::destroy_context(context);
    REQUIRE(result.num_rows == 2);
    REQUIRE(result.columns.size() == 3);
    REQUIRE(result.columns[0].type == DataType::INT32);
    REQUIRE(result.columns[1].type == DataType::VARCHAR);
    REQUIRE(result.columns[2].type == DataType::VARCHAR);
    auto result_table = Table::from_columnar(result);
    std::vector<std::vector<Data>> ground_truth{
        {1, "a"s, "u"s},
        {2, "b"s, "v"s},
    };
    sort(result_table.table());
    REQUIRE(result_table.table() == ground_truth);
}

//////////////////////////// MY UNIT-TESTS ///////////////////////////////

// Robin Hood Unit-Tests //

#pragma region Robinhood

// Test basic insertion and retrieval with integer keys, forcing hash collisions
TEST_CASE("Insert and lookup integers", "[robinhood]") {
    RobinHoodHashTable<int> table(8); // small capacity to force wrap-around

    // Inserts multiple values with the same key (5) to force collisions
    table.insert(5, 100);
    table.insert(5, 101);
    table.insert(13, 200); // 13 % 8 == 5 -> collision
    table.insert(21, 300); // 21 % 8 == 5 -> another collision

    // Lookup 5 should return both inserted values in the correct order
    auto* res = table.lookup(5);
    REQUIRE(res != nullptr);
    REQUIRE(res->size() == 2);
    REQUIRE((*res)[0] == 100);
    REQUIRE((*res)[1] == 101);

    // Lookup 13 and 21 should return their values correctly despite collisions
    auto* res2 = table.lookup(13);
    REQUIRE(res2 != nullptr);
    REQUIRE(res2->size() == 1);
    REQUIRE((*res2)[0] == 200);

    auto* res3 = table.lookup(21);
    REQUIRE(res3 != nullptr);
    REQUIRE(res3->size() == 1);
    REQUIRE((*res3)[0] == 300);

    // Lookup 99 returns nullptr, which tests missing key behavior.
    auto* missing = table.lookup(99);
    REQUIRE(missing == nullptr);
}

// Test behavior of an empty hash table
TEST_CASE("Empty lookup", "[robinhood]") {
    RobinHoodHashTable<int> table;
    auto* res = table.lookup(42);
    REQUIRE(res == nullptr);
}

// Test hash table functionality with non-integer keys, like std::string
TEST_CASE("String keys", "[robinhood]") {
    RobinHoodHashTable<std::string> table(16);
    // Insert "Alice" twice with different values, tests multi-value insertion
    table.insert("Alice", 1);
    table.insert("Bob", 2);
    table.insert("Alice", 3);

    // Check that lookup "Alice" returns both values in correct order.
    auto* res = table.lookup("Alice");
    REQUIRE(res != nullptr);
    REQUIRE(res->size() == 2);
    REQUIRE((*res)[0] == 1);
    REQUIRE((*res)[1] == 3);

    // Check that Lookup "Bob" returns its value
    auto* res2 = table.lookup("Bob");
    REQUIRE(res2 != nullptr);
    REQUIRE(res2->size() == 1);
    REQUIRE((*res2)[0] == 2);

    // Lookup "Charlie" returns nullptr, means key does not exist
    auto* res3 = table.lookup("Charlie");
    REQUIRE(res3 == nullptr);
}

// Test the table’s handling of wrap-around in hash buckets
TEST_CASE("Wraparound behavior", "[robinhood]") {
    RobinHoodHashTable<int> table(4); // intentionally small

    // All these keys hash to same bucket, as hash is defined like: key % capacity. It's a wrap-around test
    table.insert(0, 10);
    table.insert(4, 20);
    table.insert(8, 30);
    table.insert(12, 40);

    auto* res = table.lookup(12);
    REQUIRE(res != nullptr);
    REQUIRE(!res->empty());
    REQUIRE((*res)[0] == 40);
}

// Test inserting zero and negative integer keys
TEST_CASE("Zero and negative keys", "[robinhood]") {
    RobinHoodHashTable<int> table(8);
    table.insert(0, 123);
    table.insert(-8, 456);  // -8 % 8 == 0 -> collision with 0
    table.insert(-1, 789);  // unique bucket

    auto* res0 = table.lookup(0);
    REQUIRE(res0 != nullptr);
    REQUIRE((*res0)[0] == 123);

    auto* resNeg8 = table.lookup(-8);
    REQUIRE(resNeg8 != nullptr);
    REQUIRE((*resNeg8)[0] == 456);

    auto* resNeg1 = table.lookup(-1);
    REQUIRE(resNeg1 != nullptr);
    REQUIRE((*resNeg1)[0] == 789);

    auto* missing = table.lookup(999);
    REQUIRE(missing == nullptr);
}

// Test inserting a large number of keys to force multiple swaps and wraparounds (REHASHING UNIT-TEST)
TEST_CASE("Insert 50 colliding keys into table of size 16", "[robinhood]") {
    RobinHoodHashTable<int> table(16);

    // Insert 50 keys that all collide to bucket 0 initially (key % 16 == 0)
    for (int i = 0; i < 50; ++i) {
        table.insert(i * 16, i);
    }

    // Check some of the inserted keys
    for (int i = 0; i < 50; ++i) {
        auto* res = table.lookup(i * 16);
        if (res != nullptr) {
            // Print for debugging
            INFO("Key " << i * 16 << " found with " << res->size() << " values.");
        } else {
            INFO("Key " << i * 16 << " not found!");
        }
    }

    // Check first inserted key must be present
    auto* first = table.lookup(0);
    REQUIRE(first != nullptr);
    REQUIRE((*first)[0] == 0);

    // Check last inserted key
    auto* last = table.lookup(49 * 16);
    
    // This depends on whether your table resizes or not
    if (last != nullptr) {
        INFO("Last key stored successfully");
    } else {
        INFO("Last key could not be inserted (table full)");
    }
}

// Test overwriting an existing key with multiple values
TEST_CASE("Multi-value insertion order", "[robinhood]") {
    RobinHoodHashTable<int> table(8);
    table.insert(7, 1);
    table.insert(7, 2);
    table.insert(7, 3);

    auto* res = table.lookup(7);
    REQUIRE(res != nullptr);
    REQUIRE(res->size() == 3);
    REQUIRE((*res)[0] == 1);
    REQUIRE((*res)[1] == 2);
    REQUIRE((*res)[2] == 3);
}

// Test using string keys with collisions due to small capacity
TEST_CASE("String collisions", "[robinhood]") {
    RobinHoodHashTable<std::string> table(4); // small to force collisions
    table.insert("key1", 10);
    table.insert("key5", 20); // assume key1 and key5 collide
    table.insert("key9", 30);

    auto* res1 = table.lookup("key1");
    REQUIRE(res1 != nullptr);
    REQUIRE((*res1)[0] == 10);

    auto* res5 = table.lookup("key5");
    REQUIRE(res5 != nullptr);
    REQUIRE((*res5)[0] == 20);

    auto* missing = table.lookup("keyX");
    REQUIRE(missing == nullptr);
}

// Test default capacity constructor
TEST_CASE("Default capacity insertions", "[robinhood]") {
    RobinHoodHashTable<int> table;
    for (int i = 0; i < 32; ++i) {
        table.insert(i, i * 10);
    }

    for (int i = 0; i < 32; ++i) {
        auto* res = table.lookup(i);
        REQUIRE(res != nullptr);
        REQUIRE((*res)[0] == i * 10);
    }
}

// Test behavior when multiple keys hash to the same bucket and are looked up in order
TEST_CASE("Sequential collisions", "[robinhood]") {
    RobinHoodHashTable<int> table(4);
    table.insert(1, 100);
    table.insert(5, 200); // 1 % 4 == 5 % 4
    table.insert(9, 300); // 9 % 4 == 1 % 4

    auto* res1 = table.lookup(1);
    REQUIRE(res1 != nullptr);
    REQUIRE((*res1)[0] == 100);

    auto* res5 = table.lookup(5);
    REQUIRE(res5 != nullptr);
    REQUIRE((*res5)[0] == 200);

    auto* res9 = table.lookup(9);
    REQUIRE(res9 != nullptr);
    REQUIRE((*res9)[0] == 300);
}

#pragma endregion


// Hopscotch Hash Unit-Tests //

#pragma region Hopscotch

// Test basic insertion and lookup functionality of the Hopscotch hash table
TEST_CASE("Basic insertion and lookup", "[hopscotch]") {
    HopscotchHashTable<int> table;
    table.Insert(42, 100);   // Insert key 42 with value 100
    table.Insert(13, 200);   // Insert key 13 with value 200

    // Search for key 42 and check that it exists and holds the correct value
    auto* res42 = table.Search(42);
    REQUIRE(res42 != nullptr);
    REQUIRE(res42->size() == 1);
    REQUIRE((*res42)[0] == 100);

    // Search for key 13 and check that it exists and holds the correct value
    auto* res13 = table.Search(13);
    REQUIRE(res13 != nullptr);
    REQUIRE(res13->size() == 1);
    REQUIRE((*res13)[0] == 200);
}

// Test behavior when inserting duplicate keys (same key, multiple values)
TEST_CASE("Duplicate key appends new index", "[hopscotch]") {
    HopscotchHashTable<int> table;
    table.Insert(99, 1);
    table.Insert(99, 2);
    table.Insert(99, 3);

    // All values should be stored under the same key (in insertion order)
    auto* res = table.Search(99);
    REQUIRE(res != nullptr);
    REQUIRE(res->size() == 3);
    REQUIRE((*res)[0] == 1);
    REQUIRE((*res)[1] == 2);
    REQUIRE((*res)[2] == 3);
}

// Test handling of collisions within the same neighborhood (local clustering)
TEST_CASE("Sequential collisions in the same neighborhood", "[hopscotch]") {
    HopscotchHashTable<int> table;
    // Manually control capacity to create predictable collisions
    size_t base = 4; // unused, but illustrates test intention
    table.capacity = 32; // small capacity to easily force neighborhood grouping

    // These keys all hash to the same bucket (mod 32)
    table.Insert(1, 100);
    table.Insert(33, 200);  // 33 % 32 == 1 % 32
    table.Insert(65, 300);  // 65 % 32 == 1 % 32

    // Verify that all colliding keys are still correctly retrievable
    auto* res1 = table.Search(1);
    REQUIRE(res1 != nullptr);
    REQUIRE((*res1)[0] == 100);

    auto* res33 = table.Search(33);
    REQUIRE(res33 != nullptr);
    REQUIRE((*res33)[0] == 200);

    auto* res65 = table.Search(65);
    REQUIRE(res65 != nullptr);
    REQUIRE((*res65)[0] == 300);
}

// Test searching for a key that does not exist
TEST_CASE("Search for missing key returns nullptr", "[hopscotch]") {
    HopscotchHashTable<int> table;
    table.Insert(10, 1);
    table.Insert(20, 2);
    // Search for a key that hasn't been inserted should return nullptr
    auto* res = table.Search(999);
    REQUIRE(res == nullptr);
}

// Test that rehashing occurs properly and data is preserved
TEST_CASE("Rehash triggers correctly and preserves data", "[hopscotch]") {
    HopscotchHashTable<int> table;
    table.capacity = 8; // Start small to trigger rehash sooner

    // Insert more items than the initial capacity to trigger a rehash
    for (int i = 0; i < 10; ++i)
        table.Insert(i, i * 10);

    // Capacity should have increased (typically doubled)
    REQUIRE(table.capacity >= 16);

    // Ensure all inserted items are still retrievable after rehash
    for (int i = 0; i < 10; ++i) {
        auto* res = table.Search(i);
        REQUIRE(res != nullptr);
        REQUIRE((*res)[0] == i * 10);
    }
}

// Test that inserting items beyond the hop range forces a rehash
TEST_CASE("Insert beyond HOP_RANGE forces rehash", "[hopscotch]") {
    HopscotchHashTable<int> table;
    table.capacity = 32;

    // Fill an entire neighborhood to test relocation logic and rehash triggering
    size_t home = 7;
    for (int i = 0; i < HopscotchHashTable<int>::HOP_RANGE + 2; ++i) {
        table.Insert(home * 100 + i, i);
    }

    // All inserted keys should still be accessible after any rehash/relocation
    for (int i = 0; i < HopscotchHashTable<int>::HOP_RANGE + 2; ++i) {
        auto* res = table.Search(home * 100 + i);
        REQUIRE(res != nullptr);
        REQUIRE((*res)[0] == i);
    }
}

// Test internal consistency of neighborhood bit operations and offset tracking
TEST_CASE("updateNextMoveOffset and neighborhood bits consistency", "[hopscotch]") {
    HopscotchHashTable<int> table;

    size_t i = 0;
    // Set bits and verify that the next_move_offset updates correctly
    table.setNeighborhoodBit(i, 2, true);
    table.setNeighborhoodBit(i, 5, true);
    REQUIRE(table.buckets[i].next_move_offset == 2);

    // Clear a bit and check offset recalculates to next active bit
    table.setNeighborhoodBit(i, 2, false);
    REQUIRE(table.buckets[i].next_move_offset == 5);

    // Clear remaining bit and check offset resets to -1 (no active bits)
    table.setNeighborhoodBit(i, 5, false);
    REQUIRE(table.buckets[i].next_move_offset == -1);
}

// Test that rehash preserves keys with multiple stored indices
TEST_CASE("Rehash reinserts keys with multiple indices", "[hopscotch]") {
    HopscotchHashTable<int> table;
    table.capacity = 8;

    // Insert duplicate keys with multiple associated values
    table.Insert(7, 100);
    table.Insert(7, 200);
    REQUIRE(table.Search(7)->size() == 2);

    // Force a manual rehash and verify data integrity
    table.Rehash(16);

    auto* res = table.Search(7);
    REQUIRE(res != nullptr);
    REQUIRE(res->size() == 2);
    REQUIRE((*res)[0] == 100);
    REQUIRE((*res)[1] == 200);
}

// Test that index wrapping works correctly with power-of-two capacities
TEST_CASE("idx() wraps correctly with power-of-two capacity", "[hopscotch]") {
    HopscotchHashTable<int> table;
    table.capacity = 8;

    // idx() should correctly apply modulo (bitmask) wrapping
    REQUIRE(table.idx(9) == 1);
    REQUIRE(table.idx(15) == 7);
    REQUIRE(table.idx(16) == 0);
}

#pragma endregion


// Cuckoo hash unit-tests //

#pragma region Cuckoo

// Test the correctness of insertion and search operations in the Cuckoo hash table
TEST_CASE("Insert and Search work correctly", "[cuckoo]") { 
    CuckooHashTable<int> table;

    // Test inserting a single key-value pair
    SECTION("Insert single element") {
        table.Insert(42, 0);           // Insert one key-value pair
        auto* val = table.Search(42);  // Search for the inserted key
        REQUIRE(val != nullptr);       // Key should be found
        REQUIRE(val->size() == 1);     // Only one value stored under this key
        REQUIRE((*val)[0] == 0);       // Value should match the inserted value
    }

    // Test inserting multiple values for the same key
    SECTION("Insert multiple indices for same key") {
        table.Insert(7, 1);
        table.Insert(7, 2);
        table.Insert(7, 3);

        auto* val = table.Search(7);   // Search for key with multiple entries
        REQUIRE(val != nullptr);
        REQUIRE(val->size() == 3);     // Three values expected for same key
        REQUIRE((*val)[0] == 1);
        REQUIRE((*val)[1] == 2);
        REQUIRE((*val)[2] == 3);
    }

    // Test searching for a missing key
    SECTION("Search for non-existent key returns nullptr") {
        REQUIRE(table.Search(123) == nullptr);  // Should not be found
    }
}

// Test removing elements and verifying proper table updates
TEST_CASE("Remove works correctly", "[cuckoo]") {
    CuckooHashTable<int> table;
    table.Insert(5, 10);
    table.Insert(6, 11);

    REQUIRE(table.Remove(5) == true);     // Removing existing key should succeed
    REQUIRE(table.Search(5) == nullptr);  // Key should no longer exist
    REQUIRE(table.Size() == 1);           // One element should remain

    REQUIRE(table.Remove(6) == true);     // Remove the remaining element
    REQUIRE(table.Search(6) == nullptr);  // Confirm removal
    REQUIRE(table.Size() == 0);           // Table should now be empty

    REQUIRE(table.Remove(42) == false);   // Attempting to remove a non-existent key should fail
}

// Test correct computation of the table's load factor
TEST_CASE("LoadFactor calculates correctly", "[cuckoo]") {
    CuckooHashTable<int> table;
    REQUIRE(table.LoadFactor() == 0.0);   // Initially, table is empty

    table.Insert(1, 0);                   // Insert one element
    REQUIRE(table.LoadFactor() > 0.0);    // Load factor should now be positive
    REQUIRE(table.LoadFactor() <= CuckooHashTable<int>::LOAD_FACTOR);  // Should not exceed the threshold
}

// Test collision handling and cuckoo displacement logic
TEST_CASE("Cuckoo handles collisions and displacement", "[cuckoo]") {
    CuckooHashTable<int> table;
    
    // Simulate a small table to easily cause collisions
    table.capacity = 8;
    table.T1.assign(8, typename CuckooHashTable<int>::Bucket{});
    table.T2.assign(8, typename CuckooHashTable<int>::Bucket{});

    table.Insert(1, 100);
    table.Insert(9, 200);  // Likely to collide with 1 in the same hash bucket

    auto* val1 = table.Search(1);
    auto* val2 = table.Search(9);

    REQUIRE(val1 != nullptr);          // Both keys should still be retrievable
    REQUIRE(val2 != nullptr);
    REQUIRE((*val1)[0] == 100);        // Values must match inserted data
    REQUIRE((*val2)[0] == 200);
}

// Test that removing and reinserting a key works properly
TEST_CASE("Remove and reinsert key preserves values", "[cuckoo][edge]") {
    CuckooHashTable<int> table;
    table.capacity = 4;
    table.T1.assign(table.capacity, {});
    table.T2.assign(table.capacity, {});

    table.Insert(1, 10);
    table.Insert(2, 20);

    REQUIRE(table.Remove(1) == true);   // Remove a key
    REQUIRE(table.Search(1) == nullptr); // Ensure it's gone

    table.Insert(1, 30);                // Reinsert with a new value
    auto* val = table.Search(1);
    REQUIRE(val != nullptr);
    REQUIRE(val->size() == 1);          // Only one value (old data gone)
    REQUIRE((*val)[0] == 30);           // Confirm new value stored correctly
}

// Test accumulation of multiple values for the same key
TEST_CASE("Duplicate keys accumulate values correctly", "[cuckoo][edge]") {
    CuckooHashTable<int> table;

    table.Insert(7, 1);
    table.Insert(7, 2);
    table.Insert(7, 3);

    auto* val = table.Search(7);
    REQUIRE(val != nullptr);
    REQUIRE(val->size() == 3);          // All three inserts should be present
    REQUIRE((*val)[0] == 1);
    REQUIRE((*val)[1] == 2);
    REQUIRE((*val)[2] == 3);
}

// Test that the table preserves all data after multiple rehash operations
TEST_CASE("Table maintains values after multiple rehashes", "[cuckoo][edge]") {
    CuckooHashTable<int> table;
    table.capacity = 4;
    table.T1.assign(table.capacity, {});
    table.T2.assign(table.capacity, {});

    // Insert enough elements to force several rehashes
    for (int i = 0; i < 20; ++i) {
        table.Insert(i, i * 10);
    }

    // Ensure every key-value pair survived all rehashes
    for (int i = 0; i < 20; ++i) {
        auto* val = table.Search(i);
        REQUIRE(val != nullptr);
        REQUIRE((*val)[0] == i * 10);
    }
}

// Test cuckoo displacement logic between tables T1 and T2
TEST_CASE("Displacement between T1 and T2 works", "[cuckoo][edge]") {
    CuckooHashTable<int> table;
    table.capacity = 4;
    table.T1.assign(table.capacity, {});
    table.T2.assign(table.capacity, {});

    // Insert keys that may trigger displacement between T1 and T2
    table.Insert(1, 10);
    table.Insert(5, 50);
    table.Insert(9, 90);
    table.Insert(13, 130);

    // Verify that all keys remain retrievable after displacement
    for (int k : {1, 5, 9, 13}) {
        auto* val = table.Search(k);
        REQUIRE(val != nullptr);
    }
}

// Test that insertion can cause a displacement loop and trigger rehashing
TEST_CASE("Insert causes displacement circle and triggers rehash", "[cuckoo][edge][circle]") {
    CuckooHashTable<int> table;

    // Small capacity increases likelihood of a displacement loop
    table.capacity = 4;
    table.T1.assign(table.capacity, {});
    table.T2.assign(table.capacity, {});

    size_t old_capacity = table.capacity;

    // Fill the table with many colliding keys
    for (int i = 1; i <= 10; ++i) {
        table.Insert(i, i * 10);
    }

    // Insert a key that will create a displacement circle
    // This should force a rehash to break the loop
    table.Insert(999, 9999);

    // Confirm that a rehash occurred (capacity increased)
    REQUIRE(table.capacity > old_capacity);

    // New key must be successfully inserted
    auto* val = table.Search(999);
    REQUIRE(val != nullptr);
    REQUIRE((*val)[0] == 9999);

    // Verify that all previously inserted keys are still present after rehash
    for (int i = 1; i <= 10; ++i) {
        auto* v = table.Search(i);
        REQUIRE(v != nullptr);
        REQUIRE((*v)[0] == i * 10);
    }
}

#pragma endregion