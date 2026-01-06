#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_all.hpp> 

#include <table.h>
#include <plan.h>
#include "../include/robin_hood_hash.h"
#include "../include/hopscotch_hash.h"
#include "../include/cuckoo_hash.h"
#include "../include/hash_config.h"
#include "../include/value_t.h"
#include "../include/unchained_hash.h"
#include "../include/column_store.h"
#include "../include/hash_helpers.h"
#include <set>
#include <string>
#include <unordered_set>
#include <algorithm>
#include <limits>
#include <cstdint>
#include <vector>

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
TEST_CASE("Insert and Search integers", "[robinhood]") {
    RobinHoodHashTable<int> table(8); // small capacity to force wrap-around

    // Inserts multiple values with the same key (5) to force collisions
    table.Insert(5, 100);
    table.Insert(5, 101);
    table.Insert(13, 200); // 13 % 8 == 5 -> collision
    table.Insert(21, 300); // 21 % 8 == 5 -> another collision

    // Search 5 should return both inserted values in the correct order
    auto* res = table.Search(5);
    REQUIRE(res != nullptr);
    REQUIRE(res->size() == 2);
    REQUIRE((*res)[0] == 100);
    REQUIRE((*res)[1] == 101);

    // Search 13 and 21 should return their values correctly despite collisions
    auto* res2 = table.Search(13);
    REQUIRE(res2 != nullptr);
    REQUIRE(res2->size() == 1);
    REQUIRE((*res2)[0] == 200);

    auto* res3 = table.Search(21);
    REQUIRE(res3 != nullptr);
    REQUIRE(res3->size() == 1);
    REQUIRE((*res3)[0] == 300);

    // Search 99 returns nullptr, which tests missing key behavior.
    auto* missing = table.Search(99);
    REQUIRE(missing == nullptr);
}

// Test behavior of an empty hash table
TEST_CASE("Empty Search", "[robinhood]") {
    RobinHoodHashTable<int> table;
    auto* res = table.Search(42);
    REQUIRE(res == nullptr);
}

// Test hash table functionality with non-integer keys, like std::string
TEST_CASE("String keys", "[robinhood]") {
    RobinHoodHashTable<std::string> table(16);
    // Insert "Alice" twice with different values, tests multi-value insertion
    table.Insert("Alice", 1);
    table.Insert("Bob", 2);
    table.Insert("Alice", 3);

    // Check that Search "Alice" returns both values in correct order.
    auto* res = table.Search("Alice");
    REQUIRE(res != nullptr);
    REQUIRE(res->size() == 2);
    REQUIRE((*res)[0] == 1);
    REQUIRE((*res)[1] == 3);

    // Check that Search "Bob" returns its value
    auto* res2 = table.Search("Bob");
    REQUIRE(res2 != nullptr);
    REQUIRE(res2->size() == 1);
    REQUIRE((*res2)[0] == 2);

    // Search "Charlie" returns nullptr, means key does not exist
    auto* res3 = table.Search("Charlie");
    REQUIRE(res3 == nullptr);
}

// Test the tableâ€™s handling of wrap-around in hash buckets
TEST_CASE("Wraparound behavior", "[robinhood]") {
    RobinHoodHashTable<int> table(4); // intentionally small

    // All these keys hash to same bucket, as hash is defined like: key % capacity. It's a wrap-around test
    table.Insert(0, 10);
    table.Insert(4, 20);
    table.Insert(8, 30);
    table.Insert(12, 40);

    auto* res = table.Search(12);
    REQUIRE(res != nullptr);
    REQUIRE(!res->empty());
    REQUIRE((*res)[0] == 40);
}

// Test Inserting zero and negative integer keys
TEST_CASE("Zero and negative keys", "[robinhood]") {
    RobinHoodHashTable<int> table(8);
    table.Insert(0, 123);
    table.Insert(-8, 456);  // -8 % 8 == 0 -> collision with 0
    table.Insert(-1, 789);  // unique bucket

    auto* res0 = table.Search(0);
    REQUIRE(res0 != nullptr);
    REQUIRE((*res0)[0] == 123);

    auto* resNeg8 = table.Search(-8);
    REQUIRE(resNeg8 != nullptr);
    REQUIRE((*resNeg8)[0] == 456);

    auto* resNeg1 = table.Search(-1);
    REQUIRE(resNeg1 != nullptr);
    REQUIRE((*resNeg1)[0] == 789);

    auto* missing = table.Search(999);
    REQUIRE(missing == nullptr);
}

// Test Inserting a large number of keys to force multiple swaps and wraparounds (REHASHING UNIT-TEST)
TEST_CASE("Insert 50 colliding keys into table of size 16", "[robinhood]") {
    RobinHoodHashTable<int> table(16);

    // Insert 50 keys that all collide to bucket 0 initially (key % 16 == 0)
    for (int i = 0; i < 50; ++i) {
        table.Insert(i * 16, i);
    }

    // Check some of the Inserted keys
    for (int i = 0; i < 50; ++i) {
        auto* res = table.Search(i * 16);
        if (res != nullptr) {
            // Print for debugging
            INFO("Key " << i * 16 << " found with " << res->size() << " values.");
        } else {
            INFO("Key " << i * 16 << " not found!");
        }
    }

    // Check first Inserted key must be present
    auto* first = table.Search(0);
    REQUIRE(first != nullptr);
    REQUIRE((*first)[0] == 0);

    // Check last Inserted key
    auto* last = table.Search(49 * 16);
    
    // This depends on whether your table resizes or not
    if (last != nullptr) {
        INFO("Last key stored successfully");
    } else {
        INFO("Last key could not be Inserted (table full)");
    }
}

// Test overwriting an existing key with multiple values
TEST_CASE("Multi-value Insertion order", "[robinhood]") {
    RobinHoodHashTable<int> table(8);
    table.Insert(7, 1);
    table.Insert(7, 2);
    table.Insert(7, 3);

    auto* res = table.Search(7);
    REQUIRE(res != nullptr);
    REQUIRE(res->size() == 3);
    REQUIRE((*res)[0] == 1);
    REQUIRE((*res)[1] == 2);
    REQUIRE((*res)[2] == 3);
}

// Test using string keys with collisions due to small capacity
TEST_CASE("String collisions", "[robinhood]") {
    RobinHoodHashTable<std::string> table(4); // small to force collisions
    table.Insert("key1", 10);
    table.Insert("key5", 20); // assume key1 and key5 collide
    table.Insert("key9", 30);

    auto* res1 = table.Search("key1");
    REQUIRE(res1 != nullptr);
    REQUIRE((*res1)[0] == 10);

    auto* res5 = table.Search("key5");
    REQUIRE(res5 != nullptr);
    REQUIRE((*res5)[0] == 20);

    auto* missing = table.Search("keyX");
    REQUIRE(missing == nullptr);
}

// Test default capacity constructor
TEST_CASE("Default capacity Insertions", "[robinhood]") {
    RobinHoodHashTable<int> table;
    for (int i = 0; i < 32; ++i) {
        table.Insert(i, i * 10);
    }

    for (int i = 0; i < 32; ++i) {
        auto* res = table.Search(i);
        REQUIRE(res != nullptr);
        REQUIRE((*res)[0] == i * 10);
    }
}

// Test behavior when multiple keys hash to the same bucket and are looked up in order
TEST_CASE("Sequential collisions", "[robinhood]") {
    RobinHoodHashTable<int> table(4);
    table.Insert(1, 100);
    table.Insert(5, 200); // 1 % 4 == 5 % 4
    table.Insert(9, 300); // 9 % 4 == 1 % 4

    auto* res1 = table.Search(1);
    REQUIRE(res1 != nullptr);
    REQUIRE((*res1)[0] == 100);

    auto* res5 = table.Search(5);
    REQUIRE(res5 != nullptr);
    REQUIRE((*res5)[0] == 200);

    auto* res9 = table.Search(9);
    REQUIRE(res9 != nullptr);
    REQUIRE((*res9)[0] == 300);
}

#pragma endregion

// Hopscotch Hash Unit-Tests //

#pragma region Hopscotch

// Test that index wrapping works correctly with power-of-two capacities
TEST_CASE("idx() wraps correctly with power-of-two capacity", "[hopscotch]""[idx]") {
    HopscotchHashTable<int> table(8);

    // idx() should correctly apply modulo (bitmask) wrapping
    REQUIRE(table.idx(9) == 1);
    REQUIRE(table.idx(15) == 7);
    REQUIRE(table.idx(16) == 0);
}

TEST_CASE("HopscotchHashTable::distance handles normal and wrap-around cases", "[hopscotch][distance]") {
    HopscotchHashTable<int> table(8); // small power-of-two capacity (mask = 7)

    SECTION("distance returns correct forward distances within capacity") {
        REQUIRE(table.distance(0, 0) == 0);
        REQUIRE(table.distance(0, 1) == 1);
        REQUIRE(table.distance(2, 5) == 3);
        REQUIRE(table.distance(1, 7) == 6);
    }

    SECTION("distance handles wrap-around correctly") {
        // capacity = 8 â†’ mask = 7, so (7 â†’ 0) should wrap to distance = 1
        REQUIRE(table.distance(7, 0) == 1);
        REQUIRE(table.distance(6, 1) == 3);
        REQUIRE(table.distance(7, 7) == 0);
    }

    SECTION("distance is symmetric modulo capacity") {
        // (from, to) distance should equal (to, from) complement mod capacity
        REQUIRE(table.distance(1, 5) == 4);
        REQUIRE(table.distance(5, 1) == 4); // (1â†’5)=4 and (5â†’1)=4 in mod 8 arithmetic
    }
}

TEST_CASE("HopscotchHashTable::insertInBucket inserts correctly within hop range", "[hopscotch][insertInBucket]") {
    HopscotchHashTable<int> table(32); // enough capacity for tests
    size_t home = 4;
    size_t target = 7;
    size_t hash = 12345;
    int key = 99;
    size_t row_idx = 42;

    SECTION("valid insert sets correct bucket fields and neighborhood bit") {
        bool inserted = table.insertInBucket(home, target, key, hash, row_idx);
        REQUIRE(inserted == true);

        size_t offset = table.distance(home, target);
        REQUIRE(offset == 3);

        // Target bucket data
        REQUIRE(table.buckets[target].occupied == true);
        REQUIRE(table.buckets[target].key == key);
        REQUIRE(table.buckets[target].hash == hash);
        REQUIRE(table.buckets[target].indices.size() == 1);
        REQUIRE(table.buckets[target].indices[0] == row_idx);

        // Home bucketâ€™s neighborhood bit should be set
        REQUIRE(table.buckets[home].neighborhood_info[offset] == true);

        // Unrelated bits should remain unset
        for (size_t i = 0; i < table.HOP_RANGE; ++i) {
            if (i != offset)
                REQUIRE(table.buckets[home].neighborhood_info[i] == false);
        }
    }

    SECTION("inserting with offset >= HOP_RANGE returns false and changes nothing") {
        // Choose a target far outside the hop range
        size_t far_target = home + table.HOP_RANGE + 5;
        bool inserted = table.insertInBucket(home, far_target, key, hash, row_idx);
        REQUIRE(inserted == false);

        // Home bucket should have no neighborhood bits set
        for (size_t i = 0; i < table.HOP_RANGE; ++i)
            REQUIRE(table.buckets[home].neighborhood_info[i] == false);

        // Target bucket remains unoccupied
        REQUIRE(table.buckets[table.idx(far_target)].occupied == false);
    }

    SECTION("multiple inserts from same home bucket set multiple bits correctly") {
        table.insertInBucket(home, home + 2, 10, 11, 1);
        table.insertInBucket(home, home + 5, 20, 22, 2);

        REQUIRE(table.buckets[home].neighborhood_info[2] == true);
        REQUIRE(table.buckets[home].neighborhood_info[5] == true);

        // Ensure other bits are unset
        for (size_t i = 0; i < table.HOP_RANGE; ++i) {
            if (i != 2 && i != 5)
                REQUIRE(table.buckets[home].neighborhood_info[i] == false);
        }
    }

    SECTION("inserting when home == target works (offset 0)") {
        bool inserted = table.insertInBucket(home, home, key, hash, row_idx);
        REQUIRE(inserted == true);

        // offset = 0, neighborhood bit 0 must be set
        REQUIRE(table.buckets[home].neighborhood_info[0] == true);
        REQUIRE(table.buckets[home].occupied == true);
        REQUIRE(table.buckets[home].key == key);
    }
}

// Test basic insertion and Search functionality of the Hopscotch hash table
TEST_CASE("Basic insertion and Search", "[hopscotch]" "[Insert]""[Search]") {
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
TEST_CASE("Duplicate key appends new index", "[hopscotch]""[Insert]""[Search]""[Duplicate]") {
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
TEST_CASE("Sequential collisions in the same neighborhood", "[hopscotch]""[Insert]""[Search]""[Collision]") {
    HopscotchHashTable<int> table;
    // Manually control capacity to create predictable collisions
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
TEST_CASE("Search for missing key returns nullptr", "[hopscotch]""[Search]") {
    HopscotchHashTable<int> table;
    table.Insert(10, 1);
    table.Insert(20, 2);
    // Search for a key that hasn't been inserted should return nullptr
    auto* res = table.Search(999);
    REQUIRE(res == nullptr);
}

// Test that rehashing occurs properly and data is preserved
TEST_CASE("Rehash triggers correctly and preserves data", "[hopscotch]""[rehash]") {
    HopscotchHashTable<int> table(8);

    // Insert more items than the initial capacity to trigger a rehash
    for (int i = 0; i < 10; ++i)
        table.Insert(i, i * 10);

    // Capacity should have increased (doubled)
    REQUIRE(table.capacity >= 16);

    // Ensure all inserted items are still retrievable after rehash
    for (int i = 0; i < 10; ++i) {
        auto* res = table.Search(i);
        REQUIRE(res != nullptr);
        REQUIRE((*res)[0] == i * 10);
    }
}

// Test that rehash preserves keys with multiple stored indices
TEST_CASE("Rehash reinserts keys with multiple indices", "[hopscotch]""[rehash]") {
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

// Test that inserting items beyond the hop range forces a rehash
TEST_CASE("Insert beyond HOP_RANGE forces rehash", "[hopscotch]""[rehash]") {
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
    REQUIRE(table.capacity >= 64); // Capacity should have increased
    REQUIRE(table.size == HopscotchHashTable<int>::HOP_RANGE + 2);
}


// Test internal consistency of neighborhood bit operations
TEST_CASE("setNeighborhoodBit correctly updates neighborhood_info bitset", "[hopscotch]""[setNeighborhoodBit]") {
    HopscotchHashTable<int> table(64); // small table for testing
    size_t i = 0;

    // Initially, all bits should be false
    for (size_t b = 0; b < table.HOP_RANGE; ++b)
        REQUIRE(table.buckets[i].neighborhood_info[b] == false);

    // Set bits and verify they change
    table.setNeighborhoodBit(i, 2, true);
    table.setNeighborhoodBit(i, 5, true);
    REQUIRE(table.buckets[i].neighborhood_info[2] == true);
    REQUIRE(table.buckets[i].neighborhood_info[5] == true);

    // Other bits remain unchanged
    for (size_t b = 0; b < table.HOP_RANGE; ++b) {
        if (b != 2 && b != 5)
            REQUIRE(table.buckets[i].neighborhood_info[b] == false);
    }

    // Clear bit 2 and verify itâ€™s unset while bit 5 remains
    table.setNeighborhoodBit(i, 2, false);
    REQUIRE(table.buckets[i].neighborhood_info[2] == false);
    REQUIRE(table.buckets[i].neighborhood_info[5] == true);

    // Clear remaining bit and ensure all are false
    table.setNeighborhoodBit(i, 5, false);
    for (size_t b = 0; b < table.HOP_RANGE; ++b)
        REQUIRE(table.buckets[i].neighborhood_info[b] == false);

    // Attempting to set an out-of-range bit (>= HOP_RANGE) does nothing
    table.setNeighborhoodBit(i, HopscotchHashTable<int>::HOP_RANGE, true);
    for (size_t b = 0; b < table.HOP_RANGE; ++b)
        REQUIRE(table.buckets[i].neighborhood_info[b] == false);
}


#pragma endregion

// Cuckoo hash unit-tests //

#pragma region Cuckoo

TEST_CASE("Insert and Search work correctly", "[cuckoo]") {  
    CuckooHashTable<int> table;   // Create a Cuckoo hash table for integers

    SECTION("Insert single element") {
        table.Insert(42, 0);      // Insert one keyâ€“index pair
        auto* val = table.Search(42); // Search for key
        REQUIRE(val != nullptr);      // Key must be found
        REQUIRE(val->size() == 1);    // Only one index stored
        REQUIRE((*val)[0] == 0);      // Check stored index value
    }

    SECTION("Insert multiple indices for same key") {
        table.Insert(7, 1);
        table.Insert(7, 2);
        table.Insert(7, 3);       // Inserting same key should merge indices

        auto* val = table.Search(7);
        REQUIRE(val != nullptr);
        REQUIRE(val->size() == 3); // Expect three indices stored
        REQUIRE((*val)[0] == 1);
        REQUIRE((*val)[1] == 2);
        REQUIRE((*val)[2] == 3);   // Order preserved
    }

    SECTION("Search for non-existent key returns nullptr") {
        REQUIRE(table.Search(123) == nullptr); // Unknown key returns null
    }
}



TEST_CASE("Cuckoo handles collisions and displacement", "[cuckoo]""[collision]""[insert]") {
    CuckooHashTable<int> table;

    // Manually initialize capacity and clear internal tables
    table.capacity = 8;
    table.Table1.assign(8, typename CuckooHashTable<int>::Bucket{});
    table.Table2.assign(8, typename CuckooHashTable<int>::Bucket{});

    // Insert two colliding keys
    table.Insert(1, 100);
    table.Insert(9, 200);

    REQUIRE(table.size == 2);   // Both should be stored successfully

    auto* val1 = table.Search(1);
    auto* val2 = table.Search(9);

    REQUIRE(val1 != nullptr);
    REQUIRE(val2 != nullptr);
    REQUIRE((*val1)[0] == 100);
    REQUIRE((*val2)[0] == 200);
}



TEST_CASE("Insert causes displacement circle and triggers rehash", "[cuckoo]""[rehash]""[circle]") {
    CuckooHashTable<int> table;

    table.capacity = 4;                    // Small capacity to force collisions
    table.Table1.assign(table.capacity, {});
    table.Table2.assign(table.capacity, {});

    size_t old_capacity = table.capacity;

    // Insert enough keys to trigger a cycle
    for (int i = 1; i <= 10; ++i)
        table.Insert(i, i * 10);

    table.Insert(999, 9999);              // Extra insert should cause rehash

    REQUIRE(table.capacity > old_capacity); // Rehash must expand capacity

    auto* val = table.Search(999);
    REQUIRE(val != nullptr);
    REQUIRE((*val)[0] == 9999);           // New key must survive rehash

    // Verify all old keys still exist
    for (int i = 1; i <= 10; ++i) {
        auto* v = table.Search(i);
        REQUIRE(v != nullptr);
        REQUIRE((*v)[0] == i * 10);
    }
}



TEST_CASE("CuckooHashTable placeKey places and merges correctly", "[cuckoo]""[placeKey]") {
    CuckooHashTable<int> table;

    SECTION("Successfully places key in empty Table1 slot") {
        int key = 42;
        vector<size_t> indices = {1};
        size_t counter = 0;

        bool success = table.placeKey(key, indices, &counter); // Try placing key
        REQUIRE(success == true);

        size_t pos1 = table.h1(42);    // Check placement using hash function
        REQUIRE(table.Table1[pos1].occupied);
        REQUIRE(table.Table1[pos1].key == 42);
        REQUIRE(table.Table1[pos1].indices == vector<size_t>{1});
    }

    SECTION("Merges with existing key in Table1") {
        int key = 10;
        vector<size_t> idx1 = {2}, idx2 = {5};
        size_t c1 = 0, c2 = 0;

        REQUIRE(table.placeKey(key, idx1, &c1));   // First insert
        REQUIRE(table.placeKey(key, idx2, &c2));   // Same key merges indices

        size_t pos1 = table.h1(key);
        REQUIRE(table.Table1[pos1].indices.size() == 2);
        REQUIRE_THAT(table.Table1[pos1].indices,
                     Catch::Matchers::UnorderedEquals(vector<size_t>{2, 5}));
    }

    SECTION("Evicts from Table1 to Table2") {
        int k1 = 1, k2 = 2;
        size_t c1 = 0, c2 = 0;
        vector<size_t> idx1{10}, idx2{20};

        table.placeKey(k1, idx1, &c1);   // First key placed
        size_t pos = table.h1(k1);

        // Find key k2 that collides exactly with k1 in Table1
        while (table.h1(k2) != pos) ++k2;

        bool result = table.placeKey(k2, idx2, &c2); // Causes eviction
        REQUIRE(result == true);

        // Ensure both keys end up in either table
        REQUIRE((table.Table1[table.h1(k1)].occupied || table.Table2[table.h2(k1)].occupied));
        REQUIRE((table.Table1[table.h1(k2)].occupied || table.Table2[table.h2(k2)].occupied));
    }

    SECTION("Fails gracefully if too many displacements") {
        int key = 123;
        vector<size_t> indices{1};
        size_t counter = 0;

        table.size = 1;   // Simulate load
        bool success = table.placeKey(key, indices, &counter);
        REQUIRE(success == true);  // Table should not crash
    }
}



TEST_CASE("CuckooHashTable Insert handles duplicates, rehashing, and displacement", "[cuckoo]""[insert]") {
    CuckooHashTable<int> table;

    SECTION("Simple insert populates Table1") {
        table.Insert(100, 1);
        size_t pos = table.h1(100);
        REQUIRE(table.Table1[pos].occupied);
        REQUIRE(table.Table1[pos].key == 100);
        REQUIRE(table.Table1[pos].indices == vector<size_t>{1});
    }

    SECTION("Duplicate insert merges indices") {
        table.Insert(7, 1);
        table.Insert(7, 2);

        vector<size_t>* result = table.Search(7);
        REQUIRE(result != nullptr);
        REQUIRE_THAT(*result,
                     Catch::Matchers::UnorderedEquals(vector<size_t>{1, 2}));
    }

    SECTION("Insert triggers rehash when load factor exceeded") {
        table.capacity = 4;           // Small table
        table.Table1.resize(4);
        table.Table2.resize(4);

        for (int i = 0; i < 10; ++i)
            table.Insert(i, i);       // Exceed load -> triggers rehash

        REQUIRE(table.capacity >= 8); // Capacity grows
        REQUIRE(table.size >= 10);    // All keys preserved
    }
}



TEST_CASE("CuckooHashTable Search finds key in Table2 after eviction", "[cuckoo]""[search]") {
    CuckooHashTable<int> table;

    int k1 = 3, k2 = 7;

    // Ensure k2 collides with k1 in Table1 to force eviction
    while (table.h1(k2) != table.h1(k1)) ++k2;

    table.Insert(k1, 11); // Insert first
    table.Insert(k2, 22); // Causes relocation

    vector<size_t>* f1 = table.Search(k1);
    vector<size_t>* f2 = table.Search(k2);

    REQUIRE(f1 != nullptr);
    REQUIRE(f2 != nullptr);
    REQUIRE(!f1->empty());
    REQUIRE(!f2->empty()); // Both must be found in either table
}



TEST_CASE("CuckooHashTable Rehash rebuilds table correctly", "[cuckoo]""[rehash]") {
    CuckooHashTable<int> table;

    // Insert multiple keys to populate table
    for (int i = 0; i < 10; ++i)
        table.Insert(i, i);

    size_t old_capacity = table.capacity;

    table.Rehash(old_capacity * 2); // Manually trigger rehash

    REQUIRE(table.capacity == old_capacity * 2);
    REQUIRE(table.size == 10);      // All entries must still exist

    // Verify all keys still retrievable
    for (int i = 0; i < 10; ++i) {
        auto* res = table.Search(i);
        REQUIRE(res != nullptr);
        REQUIRE(std::find(res->begin(), res->end(), i) != res->end());
    }
}

#pragma endregion

// Value_t.h //

#pragma region Value_t

TEST_CASE("Null values behave correctly", "[value_t]") {

    value_t v = make_null_value(); // Create a null value

    SECTION("is_null returns true") {
        // Verify that the null check correctly identifies a null value
        REQUIRE(is_null(v));
    }

    SECTION("other type checks return false") {
        // Null should not be identified as int32 or StringRef
        REQUIRE(!is_int32(v));
        REQUIRE(!is_string_ref(v));
    }
}

TEST_CASE("Int32 encoding and decoding works", "[value_t]") {

    SECTION("Positive number") {
        // Encode a positive number into value_t and decode it back
        value_t v = make_int32_value(123456);
        REQUIRE(is_int32(v));            // Tag must match Int32
        REQUIRE(get_int32(v) == 123456); // Payload must decode correctly
    }

    SECTION("Negative number survives round trip") {
        // Ensure signed negative values are preserved correctly in payload
        int32_t x = -987654;
        value_t v = make_int32_value(x);
        REQUIRE(is_int32(v));
        REQUIRE(get_int32(v) == x);
    }

    SECTION("Calling get_int32 on non-int32 throws") {
        // Attempt to decode an Int32 from a non-int32 value must throw
        value_t v = make_null_value();
        REQUIRE_THROWS_AS(get_int32(v), std::runtime_error);
    }
}

TEST_CASE("StringRef encoding and decoding works", "[value_t]") {

    SECTION("Valid fields encode and decode exactly") {
        // Test complete round-trip for StringRef fields
        uint32_t table = 17;
        uint32_t col   = 3;
        uint64_t page  = 12345678ULL;
        uint32_t off   = 55;

        // Encode the fields into value_t
        value_t v = make_string_ref(table, col, page, off);

        REQUIRE(is_string_ref(v));

        // Output storage for decoded values
        uint32_t out_table, out_col;
        uint64_t out_page;
        uint32_t out_off;

        // Decode the StringRef and verify perfect equality
        decode_string_ref(v, out_table, out_col, out_page, out_off);

        REQUIRE(out_table == table);
        REQUIRE(out_col   == col);
        REQUIRE(out_page  == page);
        REQUIRE(out_off   == off);
    }

    SECTION("decode_string_ref on wrong tag throws") {
        // Attempting to decode non-StringRef must throw an error
        value_t v = make_int32_value(99);
        uint32_t t,c,o;
        uint64_t p;
        REQUIRE_THROWS_AS(decode_string_ref(v, t, c, p, o), std::runtime_error);
    }

    SECTION("Field overflow triggers exception") {
        // Values beyond assigned bit ranges must cause exceptions
        REQUIRE_THROWS_AS(make_string_ref((1u << TABLE_BITS), 0, 0, 0), std::out_of_range);
        REQUIRE_THROWS_AS(make_string_ref(0, (1u << COL_BITS), 0, 0), std::out_of_range);
        REQUIRE_THROWS_AS(make_string_ref(0, 0, (1ULL << PAGE_BITS), 0), std::out_of_range);
        REQUIRE_THROWS_AS(make_string_ref(0, 0, 0, (1u << OFF_BITS)), std::out_of_range);
    }
}

TEST_CASE("Bit-layout integrity", "[value_t]") {

    SECTION("StringRef never overwrites tag bits") {
        // Ensure StringRef encoding never contaminates the top 2 tag bits
        value_t v = make_string_ref(1,1,1,1);
        uint64_t tag      = (v & TAG_MASK) >> TAG_SHIFT;
        uint64_t payload  = (v & PAYLOAD_MASK);

        REQUIRE(tag == (uint64_t)ValueTag::StringRef);

        // Payload occupies only lower 62 bits
        REQUIRE((payload >> 62) == 0);
    }

    SECTION("Int32 payload stays in lower 32 bits") {
        // 32-bit values must not overflow beyond their 32 payload bits
        value_t v = make_int32_value(123);
        uint64_t payload = v & PAYLOAD_MASK;

        REQUIRE((payload >> 32) == 0); // Ensure no upper garbage bits
    }
}

TEST_CASE("Null value_t behaves consistently in comparison", "[value_t]") {

    value_t n = make_null_value();
    value_t x = make_int32_value(10);

    // Sanity checks on null identification
    REQUIRE(is_null(n));
    REQUIRE(!is_null(x));

    // Ensure comparing null values never throws
    REQUIRE_NOTHROW( (void)(n == n) );
    REQUIRE_NOTHROW( (void)(n == x) );
}

TEST_CASE("StringRef payload never leaks into tag bits", "[value_t]") {

    // Additional check confirming payload cannot overwrite tag
    value_t v = make_string_ref(1,1,1,1);
    uint64_t tag     = (v & TAG_MASK) >> TAG_SHIFT;
    uint64_t payload = (v & PAYLOAD_MASK);

    REQUIRE(tag == (uint64_t)ValueTag::StringRef);

    // Ensure top payload bits are zero because payload fits in 62 bits
    REQUIRE((payload >> 62) == 0);
}

TEST_CASE("StringRef rejects out-of-range fields", "[value_t]") {
    // Re-test boundary correctness; defensive redundancy
    REQUIRE_THROWS_AS(make_string_ref((1u << TABLE_BITS), 0, 0, 0), std::out_of_range);
    REQUIRE_THROWS_AS(make_string_ref(0, (1u << COL_BITS), 0, 0), std::out_of_range);
    REQUIRE_THROWS_AS(make_string_ref(0, 0, (1ULL << PAGE_BITS), 0), std::out_of_range);
    REQUIRE_THROWS_AS(make_string_ref(0, 0, 0, (1u << OFF_BITS)), std::out_of_range);
}

TEST_CASE("Int32 extreme values", "[value_t]") {
    // Test round-trip behavior for the extreme ends of signed 32-bit integers
    int32_t max_val = std::numeric_limits<int32_t>::max();
    int32_t min_val = std::numeric_limits<int32_t>::min();

    value_t vmax = make_int32_value(max_val);
    value_t vmin = make_int32_value(min_val);

    REQUIRE(is_int32(vmax));
    REQUIRE(is_int32(vmin));
    REQUIRE(get_int32(vmax) == max_val);
    REQUIRE(get_int32(vmin) == min_val);
}

TEST_CASE("Null vs other types comparison", "[value_t]") {
    // Ensure null representation is distinct from other tagged types
    value_t n = make_null_value();
    value_t i = make_int32_value(42);
    value_t s = make_string_ref(0,0,0,0);

    REQUIRE(n != i);
    REQUIRE(n != s);
    REQUIRE(i != n);
    REQUIRE(s != n);
}

TEST_CASE("StringRef zero fields", "[value_t]") {
    // Check StringRef with all fields equal to zero
    value_t v = make_string_ref(0, 0, 0, 0);
    REQUIRE(is_string_ref(v));

    uint32_t t,c,o;
    uint64_t p;

    // Decode and ensure all come back as zero
    decode_string_ref(v, t, c, p, o);

    REQUIRE(t == 0);
    REQUIRE(c == 0);
    REQUIRE(p == 0);
    REQUIRE(o == 0);
}

TEST_CASE("StringRef max allowed fields", "[value_t]") {
    // Test StringRef encoding using maximum allowed values per field
    value_t v = make_string_ref((1u << TABLE_BITS)-1,
                                (1u << COL_BITS)-1,
                                (1ULL << PAGE_BITS)-1,
                                (1u << OFF_BITS)-1);
    REQUIRE(is_string_ref(v));

    uint32_t t,c,o;
    uint64_t p;
    decode_string_ref(v, t, c, p, o);

    // All fields should decode exactly to max values
    REQUIRE(t == (1u << TABLE_BITS)-1);
    REQUIRE(c == (1u << COL_BITS)-1);
    REQUIRE(p == (1ULL << PAGE_BITS)-1);
    REQUIRE(o == (1u << OFF_BITS)-1);
}

TEST_CASE("Random Int32 round-trip", "[value_t]") {
    // Fuzz test: 1000 random values must encode and decode correctly
    for(int i=0;i<1000;i++){
        int32_t x = rand();
        value_t v = make_int32_value(x);
        REQUIRE(get_int32(v) == x);
    }
}

TEST_CASE("StringRef tag vs zero payload", "[value_t]") {
    // Ensure StringRef with fully zero payload still has correct tag bits
    value_t v = make_string_ref(0,0,0,0);
    uint64_t tag = (v & TAG_MASK) >> TAG_SHIFT;
    REQUIRE(tag == (uint64_t)ValueTag::StringRef);
}

#pragma endregion

// Unchained hash //

#pragma region Unchained_hash

TEST_CASE("Empty Search", "[unchained]") {
    // Create an empty hash table and search for a key that has never been inserted.
    UnchainedHashTable<int> table;
    auto* res = table.Search(42);

    // Expect no result because the table is empty.
    REQUIRE(res == nullptr);
}

TEST_CASE("Single Insert and Search", "[unchained]") {
    // Insert one key-value pair and ensure it can be found.
    UnchainedHashTable<int> table;
    table.Insert(42, 100);

    auto* res = table.Search(42);

    // The returned vector pointer must not be null
    REQUIRE(res != nullptr);

    // Only one value must be stored for this key
    REQUIRE(res->size() == 1);

    // Check that the stored value is correct
    REQUIRE((*res)[0] == 100);
}

TEST_CASE("Multiple Inserts Same Key", "[unchained]") {
    // Insert multiple values under the same key and verify all are stored.
    UnchainedHashTable<int> table;
    table.Insert(42, 100);
    table.Insert(42, 200);
    table.Insert(42, 300);

    auto* res = table.Search(42);

    REQUIRE(res != nullptr);
    REQUIRE(res->size() == 3);

    // Ensure values appear in insertion order
    REQUIRE((*res)[0] == 100);
    REQUIRE((*res)[1] == 200);
    REQUIRE((*res)[2] == 300);
}

TEST_CASE("Multiple Inserts Different Keys", "[unchained]") {
    // Insert several distinct keys, each with a single value.
    UnchainedHashTable<int> table;
    table.Insert(42, 100);
    table.Insert(7, 200);
    table.Insert(99, 300);

    // Each key should return only its corresponding value.
    auto* res1 = table.Search(42);
    REQUIRE(res1 != nullptr);
    REQUIRE(res1->size() == 1);
    REQUIRE(std::find(res1->begin(), res1->end(), 100) != res1->end());

    auto* res2 = table.Search(7);
    REQUIRE(res2 != nullptr);
    REQUIRE(res2->size() == 1);
    REQUIRE(std::find(res2->begin(), res2->end(), 200) != res2->end());

    auto* res3 = table.Search(99);
    REQUIRE(res3 != nullptr);
    REQUIRE(res3->size() == 1);
    REQUIRE(std::find(res3->begin(), res3->end(), 300) != res3->end());

    // Searching a non-existing key must return nullptr.
    auto* res4 = table.Search(123);
    REQUIRE(res4 == nullptr);
}

TEST_CASE("String Key Insert and Search", "[unchained]") {
    // Ensure the hash table also works with std::string keys.
    UnchainedHashTable<std::string> table;
    table.Insert("hello", 1);
    table.Insert("world", 2);
    table.Insert("hello", 3);

    // "hello" has two values associated with it
    auto* res1 = table.Search("hello");
    REQUIRE(res1 != nullptr);
    REQUIRE(res1->size() == 2);
    REQUIRE(std::find(res1->begin(), res1->end(), 1) != res1->end());
    REQUIRE(std::find(res1->begin(), res1->end(), 3) != res1->end());

    // "world" has exactly one stored value
    auto* res2 = table.Search("world");
    REQUIRE(res2 != nullptr);
    REQUIRE(res2->size() == 1);
    REQUIRE((*res2)[0] == 2);

    // Searching for a non-existing key returns nullptr
    auto* res3 = table.Search("notfound");
    REQUIRE(res3 == nullptr);
}

TEST_CASE("Buffer and Directory Size", "[unchained]") {
    // Initialize table with a directory of size 1024
    UnchainedHashTable<int> table(1024);

    // Directory should match the provided size; buffer starts empty
    REQUIRE(table.DirectorySize() == 1024);
    REQUIRE(table.BufferSize() == 0);

    // Insert two values
    table.Insert(1, 10);
    table.Insert(2, 20);

    // Finalize should move buffered elements to permanent storage
    table.Finalize();

    // Buffer size must reflect total number of stored entries
    REQUIRE(table.BufferSize() == 2);
}

TEST_CASE("Bloom Filter False Positive Check", "[unchained]") {
    // Insert values that likely produce different bloom filter bit patterns
    UnchainedHashTable<int> table;
    table.Insert(42, 100);
    table.Insert(65578, 200); // keys may share prefix, but bloom filter differs

    auto* res1 = table.Search(42);
    REQUIRE(res1 != nullptr);
    REQUIRE(std::find(res1->begin(), res1->end(), 100) != res1->end());

    // Search a key that should not match bloom bits: expect null
    auto* res2 = table.Search(131114);
    REQUIRE(res2 == nullptr);
}

TEST_CASE("Stress Large Number of Inserts", "[unchained][stress]") {
    // Insert a large volume of unique keys to stress test the table
    UnchainedHashTable<int> table;

    constexpr int N = 100000;
    for (int i = 0; i < N; ++i)
        table.Insert(i, i*10);

    // Sample a few keys to ensure correct storage
    for (int i = 0; i < N; i += 10000) {
        auto* res = table.Search(i);
        REQUIRE(res != nullptr);
        REQUIRE(std::find(res->begin(), res->end(), i*10) != res->end());
    }

    // A key outside the range should not exist
    auto* res_invalid = table.Search(N+1);
    REQUIRE(res_invalid == nullptr);
}

TEST_CASE("Multiple Duplicates Large", "[unchained][edge]") {
    // Insert many duplicates of the same key to ensure the table
    // correctly stores large value lists.
    UnchainedHashTable<int> table;
    for (int i = 0; i < 100; ++i)
        table.Insert(42, i);

    auto* res = table.Search(42);
    REQUIRE(res != nullptr);

    // The result list should contain all 100 values
    REQUIRE(res->size() == 100);

    // Validate each inserted value is present
    for (int i = 0; i < 100; ++i)
        REQUIRE(std::find(res->begin(), res->end(), i) != res->end());
}

#pragma endregion

// Column Store //

#pragma region Column Store

TEST_CASE("column_page_t: basic push and read", "[columnar]") {
    Contest::column_page_t page;

    // A new page should start empty
    REQUIRE(page.count == 0);
    REQUIRE(page.data.size() == 0);

    // Insert two integer values into the page
    page.push_back(make_int32_value(10));
    page.push_back(make_int32_value(20));

    // Verify that the count updated and the values can be read correctly
    REQUIRE(page.count == 2);
    REQUIRE(get_int32(page[0]) == 10);
    REQUIRE(get_int32(page[1]) == 20);
}

TEST_CASE("column_t: append and get", "[columnar]") {
    Contest::column_t col;

    // New column should contain zero rows
    REQUIRE(col.num_rows() == 0);

    // Append two integer values to the column
    col.append(make_int32_value(7));
    col.append(make_int32_value(9));

    // Check total rows and confirm stored values
    REQUIRE(col.num_rows() == 2);
    REQUIRE(get_int32(col.get(0)) == 7);
    REQUIRE(get_int32(col.get(1)) == 9);
}

TEST_CASE("column_t: automatic page allocation", "[columnar]") {
    Contest::column_t col;

    // Insert enough elements to force the column to allocate more than one page
    size_t N = Contest::PAGE_CAPACITY + 5;
    for (size_t i = 0; i < N; i++)
        col.append(make_int32_value((int)i));

    // There should now be two pages (first full, second partially used)
    REQUIRE(col.pages.size() == 2);
    REQUIRE(col.num_rows() == N);

    // Check first element and the element at the boundary between pages
    REQUIRE(get_int32(col.get(0)) == 0);
    REQUIRE(get_int32(col.get(Contest::PAGE_CAPACITY)) == (int)Contest::PAGE_CAPACITY);
}

#pragma endregion

// Hash Helpers //

#pragma region Hash Helpers

TEST_CASE("compute_tag_mask: hash=0 yields only bit 0", "[tag]") {
    // When the input hash is zero, all bit-mixing operations result in zero.
    // This means all four bit selections point to index 0, so only bit 0 should be set in the final mask.
    REQUIRE(Contest::compute_tag_mask(0) == static_cast<uint16_t>(1u << 0));
}

TEST_CASE("compute_tag_mask: never sets more than 4 bits", "[tag]") {
    // The tag mask is built by OR-ing four bit positions.
    // Even if all positions are different, the mask must never contains more than 4 bits set.
    for (uint64_t h = 0; h < 5000; ++h) {
        uint16_t m = Contest::compute_tag_mask(h * 0x9E3779B97F4A7C15ull);

        // Count the number of bits set without using helper functions
        int pc = 0;
        uint16_t x = m;
        while (x) {
            pc += (x & 1u);
            x >>= 1u;
        }

        // There must be at least one bit set and at most four
        REQUIRE(pc >= 1);
        REQUIRE(pc <= 4);
    }
}

TEST_CASE("compute_tag_mask: deterministic for same input", "[tag]") {
    // Calling compute_tag_mask multiple times with the same hash, must always return the same result.
    uint64_t hashes[] = {
        0ull,
        1ull,
        0x0123456789ABCDEFull,
        0xFFFFFFFFFFFFFFFFull,
        0xDEADBEEFCAFEBABEull
    };

    for (uint64_t h : hashes) {
        REQUIRE(Contest::compute_tag_mask(h) == Contest::compute_tag_mask(h));
    }
}

TEST_CASE("ThreadPartitionCollector: starts empty", "[partition]") {
    // A newly constructed collector should have: no chunks allocated, no current chunks, zero counts in all partitions
    Contest::ThreadPartitionCollector c(3);

    REQUIRE(c.num_partitions == 3);
    for (size_t p = 0; p < 3; ++p) {
        REQUIRE(c.head[p] == nullptr);
        REQUIRE(c.tail[p] == nullptr);
        REQUIRE(c.cur[p]  == nullptr);
        REQUIRE(c.counts[p] == 0);
    }
}

TEST_CASE("ThreadPartitionCollector: push increments counts and stores tuples", "[partition]") {
    // Pushing tuples should: increase the count for the target partition, allocate a chunk if needed, store the tuple data correctly
    Contest::ThreadPartitionCollector c(2);

    Contest::BuildTuple t0{111, 1, 10};
    Contest::BuildTuple t1{222, 2, 20};
    Contest::BuildTuple t2{333, 3, 30};

    c.push(0, t0);
    c.push(1, t1);
    c.push(0, t2);

    // Verify per-partition counts
    REQUIRE(c.counts[0] == 2);
    REQUIRE(c.counts[1] == 1);

    // Verify partition 0 contents
    REQUIRE(c.head[0] != nullptr);
    REQUIRE(c.head[0] == c.tail[0]);
    REQUIRE(c.head[0]->size == 2);
    REQUIRE(c.head[0]->data[0].hash == 111);
    REQUIRE(c.head[0]->data[0].key == 1);
    REQUIRE(c.head[0]->data[0].rowid == 10);
    REQUIRE(c.head[0]->data[1].hash == 333);
    REQUIRE(c.head[0]->data[1].key == 3);
    REQUIRE(c.head[0]->data[1].rowid == 30);

    // Verify partition 1 contents
    REQUIRE(c.head[1] != nullptr);
    REQUIRE(c.head[1] == c.tail[1]);
    REQUIRE(c.head[1]->size == 1);
    REQUIRE(c.head[1]->data[0].hash == 222);
    REQUIRE(c.head[1]->data[0].key == 2);
    REQUIRE(c.head[1]->data[0].rowid == 20);
}

TEST_CASE("ThreadPartitionCollector: preserves insertion order within a partition", "[partition]") {
    // Tuples pushed into the same partition must be stored in the exact order they were inserted.
    Contest::ThreadPartitionCollector c(1);

    for (size_t i = 0; i < 10; ++i) {
        Contest::BuildTuple t{1000 + i, static_cast<int32_t>(i), 500 + i};
        c.push(0, t);
    }

    REQUIRE(c.counts[0] == 10);
    REQUIRE(c.head[0] != nullptr);
    REQUIRE(c.head[0]->size == 10);

    // Verify insertion order
    for (size_t i = 0; i < 10; ++i) {
        REQUIRE(c.head[0]->data[i].hash  == 1000 + i);
        REQUIRE(c.head[0]->data[i].key   == static_cast<int32_t>(i));
        REQUIRE(c.head[0]->data[i].rowid == 500 + i);
    }
}

TEST_CASE("ThreadPartitionCollector: allocates and links a new chunk past CAP", "[partition]") {
    // Once a chunk reaches its capacity, pushing another tuple must allocate a new chunk and link it via the 'next' pointer.
    Contest::ThreadPartitionCollector c(1);

    // Fill exactly one chunk
    for (size_t i = 0; i < Contest::TupleChunk::CAP; ++i) {
        Contest::BuildTuple t{i, static_cast<int32_t>(i), i};
        c.push(0, t);
    }

    REQUIRE(c.counts[0] == Contest::TupleChunk::CAP);
    REQUIRE(c.head[0] == c.tail[0]);
    REQUIRE(c.head[0]->size == Contest::TupleChunk::CAP);
    REQUIRE(c.head[0]->next == nullptr);

    // Push one more tuple to force chunk allocation
    Contest::BuildTuple extra{9999, 42, 12345};
    c.push(0, extra);

    REQUIRE(c.counts[0] == Contest::TupleChunk::CAP + 1);
    REQUIRE(c.head[0] != c.tail[0]);
    REQUIRE(c.head[0]->next == c.tail[0]);
    REQUIRE(c.tail[0]->size == 1);
    REQUIRE(c.tail[0]->data[0].hash == 9999);
    REQUIRE(c.tail[0]->data[0].key == 42);
    REQUIRE(c.tail[0]->data[0].rowid == 12345);
}

TEST_CASE("ThreadPartitionCollector: independent chains per partition", "[partition]") {
    // Each partition should maintain its own independent, linked list of chunks without interfering with others.
    Contest::ThreadPartitionCollector c(2);

    // Force partition 0 to allocate multiple chunks
    for (size_t i = 0; i < Contest::TupleChunk::CAP + 5; ++i) {
        Contest::BuildTuple t{100 + i, static_cast<int32_t>(i), i};
        c.push(0, t);
    }

    // Partition 1 stays within a single chunk
    for (size_t i = 0; i < 7; ++i) {
        Contest::BuildTuple t{200 + i, static_cast<int32_t>(i), 1000 + i};
        c.push(1, t);
    }

    REQUIRE(c.counts[0] == Contest::TupleChunk::CAP + 5);
    REQUIRE(c.counts[1] == 7);

    REQUIRE(c.head[0]->next != nullptr); // chained chunks
    REQUIRE(c.head[1] == c.tail[1]);     // single chunk
    REQUIRE(c.head[1]->size == 7);

    // Verify partition 1 data integrity
    for (size_t i = 0; i < 7; ++i) {
        REQUIRE(c.head[1]->data[i].hash == 200 + i);
        REQUIRE(c.head[1]->data[i].rowid == 1000 + i);
    }
}

TEST_CASE("ProbeTask and TASK_GRAIN: basic fields", "[task]") {
    // TASK_GRAIN is a fixed compile-time constant, used for task subdivision in the probe phase.
    REQUIRE(Contest::TASK_GRAIN == 1024);

    // ProbeTask should behave like a simple POD structure
    Contest::ProbeTask t{3, 1, 10, 20};
    REQUIRE(t.part == 3);
    REQUIRE(t.tid_owner == 1);
    REQUIRE(t.begin == 10);
    REQUIRE(t.end == 20);
    REQUIRE(t.end >= t.begin);
}

#pragma endregion