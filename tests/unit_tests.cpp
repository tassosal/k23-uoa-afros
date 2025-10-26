#include <catch2/catch_test_macros.hpp>

#include <table.h>
#include <plan.h>
#include "../include/robin_hood_hash.h"
#include "../include/hopscotch_hash.h"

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

// Robin Hood Unit-Tests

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

// Comment out to check after implementing rehash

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

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Hopscotch Hash Unit-Tests//
//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

using Bucket = typename HopscotchHashTable<int>::Bucket;

TEST_CASE("ctz() correctly counts trailing zeros", "[hopscotch]") {
    HopscotchHashTable<int> hopscotchTable;
    REQUIRE(hopscotchTable.ctz(0b1) == 0);
    REQUIRE(hopscotchTable.ctz(0b10) == 1);
    REQUIRE(hopscotchTable.ctz(0b1000) == 3);
    REQUIRE(hopscotchTable.ctz(0b10000000) == 7);
    REQUIRE(hopscotchTable.ctz(0) == -1);
}

TEST_CASE("Bucket initializes with default values", "[hopscotch]") {
    Bucket b;
    REQUIRE_FALSE(b.occupied);
    REQUIRE(b.neighborhood_info == 0);
    REQUIRE(b.indices.empty());
}


TEST_CASE("insertInBucket correctly sets bucket and neighborhood_info", "[insertInBucket][hopscotch]") {
    HopscotchHashTable<int> hopscotchTable;

    size_t home = 2;

    SECTION("Single insert updates home neighborhood_info and target bucket correctly") {
        size_t target = 5;
        int key = 100;
        size_t row = 42;

        hopscotchTable.insertInBucket(home, target, key, row);

        // Target bucket
        REQUIRE(hopscotchTable.buckets[target].occupied);
        REQUIRE(hopscotchTable.buckets[target].key == key);
        REQUIRE(hopscotchTable.buckets[target].indices.size() == 1);
        REQUIRE(hopscotchTable.buckets[target].indices[0] == row);

        // Neighborhood info — only one bit set, correct offset
        size_t offset = (target + hopscotchTable.capacity - home) % hopscotchTable.capacity;
        uint32_t expected_map = (1u << offset);
        REQUIRE(hopscotchTable.buckets[home].neighborhood_info == expected_map);

        // Table size incremented
        REQUIRE(hopscotchTable.size == 1);
    }

    SECTION("Multiple inserts from same home set multiple bits correctly") {
        // Insert first key (offset 3)
        hopscotchTable.insertInBucket(home, 5, 200, 10);
        // Insert second key (offset 4)
        hopscotchTable.insertInBucket(home, 6, 300, 11);

        // Expected offsets
        size_t offset1 = (5 + hopscotchTable.capacity - home) % hopscotchTable.capacity;
        size_t offset2 = (6 + hopscotchTable.capacity - home) % hopscotchTable.capacity;

        uint32_t expected_map = (1u << offset1) | (1u << offset2);

        // Both bits should be set
        REQUIRE(hopscotchTable.buckets[home].neighborhood_info == expected_map);

        // Both target buckets should be filled properly
        REQUIRE(hopscotchTable.buckets[5].occupied);
        REQUIRE(hopscotchTable.buckets[6].occupied);
        REQUIRE(hopscotchTable.buckets[5].key == 200);
        REQUIRE(hopscotchTable.buckets[6].key == 300);

        // Ensure no unintended buckets are affected
        for (size_t i = 0; i < hopscotchTable.capacity; ++i) {
            if (i != home && i != 5 && i != 6) {
                REQUIRE_FALSE(hopscotchTable.buckets[i].occupied);
                REQUIRE(hopscotchTable.buckets[i].neighborhood_info == 0);
            }
        }

        // Table size = 2
        REQUIRE(hopscotchTable.size == 2);
    }

    SECTION("Inserting into same target twice should append to indices") {
        size_t target = 4;
        hopscotchTable.insertInBucket(home, target, 150, 1);
        hopscotchTable.insertInBucket(home, target, 150, 2);

        REQUIRE(hopscotchTable.buckets[target].occupied);
        REQUIRE(hopscotchTable.buckets[target].key == 150);
        REQUIRE(hopscotchTable.buckets[target].indices.size() == 2);
        REQUIRE(hopscotchTable.buckets[target].indices[0] == 1);
        REQUIRE(hopscotchTable.buckets[target].indices[1] == 2);

        // neighborhood_info still has only one bit set
        size_t offset = (target + hopscotchTable.capacity - home) % hopscotchTable.capacity;
        uint32_t expected_map = (1u << offset);
        REQUIRE(hopscotchTable.buckets[home].neighborhood_info == expected_map);

        // size should be 2, since we inserted twice
        REQUIRE(hopscotchTable.size == 2);
    }

    SECTION("insertInBucket throws if target offset exceeds HOP_RANGE"){
        size_t target = home + hopscotchTable.HOP_RANGE + 1; // deliberately out of range

        REQUIRE_THROWS(hopscotchTable.insertInBucket(home, target, 500, 60));
    }
}
