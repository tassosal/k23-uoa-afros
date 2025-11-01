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


/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// Hopscotch Hash Unit-Tests //

TEST_CASE("Basic insertion and lookup", "[hopscotch]") {
    HopscotchHashTable<int> table;
    table.Insert(42, 100);
    table.Insert(13, 200);

    auto* res42 = table.Search(42);
    REQUIRE(res42 != nullptr);
    REQUIRE(res42->size() == 1);
    REQUIRE((*res42)[0] == 100);

    auto* res13 = table.Search(13);
    REQUIRE(res13 != nullptr);
    REQUIRE(res13->size() == 1);
    REQUIRE((*res13)[0] == 200);
}

TEST_CASE("Duplicate key appends new index", "[hopscotch]") {
    HopscotchHashTable<int> table;
    table.Insert(99, 1);
    table.Insert(99, 2);
    table.Insert(99, 3);

    auto* res = table.Search(99);
    REQUIRE(res != nullptr);
    REQUIRE(res->size() == 3);
    REQUIRE((*res)[0] == 1);
    REQUIRE((*res)[1] == 2);
    REQUIRE((*res)[2] == 3);
}

TEST_CASE("Sequential collisions in the same neighborhood", "[hopscotch]") {
    HopscotchHashTable<int> table;
    // Keys that will hash to same bucket modulo capacity (simulate dense region)
    size_t base = 4; // small capacity to force neighborhood clustering
    table.capacity = 32; // reduce to test movement logic easily

    table.Insert(1, 100);
    table.Insert(33, 200);  // 33 % 32 == 1 % 32
    table.Insert(65, 300);  // 65 % 32 == 1 % 32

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

TEST_CASE("Search for missing key returns nullptr", "[hopscotch]") {
    HopscotchHashTable<int> table;
    table.Insert(10, 1);
    table.Insert(20, 2);
    auto* res = table.Search(999);
    REQUIRE(res == nullptr);
}

TEST_CASE("Rehash triggers correctly and preserves data", "[hopscotch]") {
    HopscotchHashTable<int> table;
    table.capacity = 8; // Force smaller to trigger rehash quickly

    for (int i = 0; i < 10; ++i)
        table.Insert(i, i * 10);

    REQUIRE(table.capacity >= 16); // Rehash should have doubled capacity

    for (int i = 0; i < 10; ++i) {
        auto* res = table.Search(i);
        REQUIRE(res != nullptr);
        REQUIRE((*res)[0] == i * 10);
    }
}

TEST_CASE("Insert beyond HOP_RANGE forces rehash", "[hopscotch]") {
    HopscotchHashTable<int> table;
    table.capacity = 32;

    // Fill one neighborhood entirely to force relocation or rehash
    size_t home = 7;
    for (int i = 0; i < HopscotchHashTable<int>::HOP_RANGE + 2; ++i) {
        table.Insert(home * 100 + i, i);
    }

    // We should still find every inserted key
    for (int i = 0; i < HopscotchHashTable<int>::HOP_RANGE + 2; ++i) {
        auto* res = table.Search(home * 100 + i);
        REQUIRE(res != nullptr);
        REQUIRE((*res)[0] == i);
    }
}

TEST_CASE("updateNextMoveOffset and neighborhood bits consistency", "[hopscotch]") {
    HopscotchHashTable<int> table;

    size_t i = 0;
    table.setNeighborhoodBit(i, 2, true);
    table.setNeighborhoodBit(i, 5, true);
    REQUIRE(table.buckets[i].next_move_offset == 2);

    table.setNeighborhoodBit(i, 2, false);
    REQUIRE(table.buckets[i].next_move_offset == 5);

    table.setNeighborhoodBit(i, 5, false);
    REQUIRE(table.buckets[i].next_move_offset == -1);
}

TEST_CASE("Rehash reinserts keys with multiple indices", "[hopscotch]") {
    HopscotchHashTable<int> table;
    table.capacity = 8;

    table.Insert(7, 100);
    table.Insert(7, 200); // same key, multiple rows
    REQUIRE(table.Search(7)->size() == 2);

    // Trigger rehash
    table.Rehash(16);

    auto* res = table.Search(7);
    REQUIRE(res != nullptr);
    REQUIRE(res->size() == 2);
    REQUIRE((*res)[0] == 100);
    REQUIRE((*res)[1] == 200);
}

TEST_CASE("idx() wraps correctly with power-of-two capacity", "[hopscotch]") {
    HopscotchHashTable<int> table;
    table.capacity = 8;

    REQUIRE(table.idx(9) == 1);
    REQUIRE(table.idx(15) == 7);
    REQUIRE(table.idx(16) == 0);
}

TEST_CASE("Basic insertion and search", "[cuckoo]") {
    CuckooHashTable<int> table;

    table.Insert(42, 0);
    table.Insert(13, 1);

    REQUIRE(table.Size() == 2);
    REQUIRE(table.Capacity() == 2 * table.capacity);

    const auto* result1 = table.Search(42);
    const auto* result2 = table.Search(13);
    const auto* result3 = table.Search(99);

    REQUIRE(result1 != nullptr);
    REQUIRE(result2 != nullptr);
    REQUIRE(result3 == nullptr);

    REQUIRE((*result1)[0] == 0);
    REQUIRE((*result2)[0] == 1);
}

TEST_CASE("Duplicate key insertions append values", "[cuckoo]") {
    CuckooHashTable<int> table;

    table.Insert(5, 100);
    table.Insert(5, 200);
    table.Insert(5, 300);

    const auto* values = table.Search(5);
    REQUIRE(values != nullptr);
    REQUIRE(values->size() == 3);
    REQUIRE((*values)[0] == 100);
    REQUIRE((*values)[1] == 200);
    REQUIRE((*values)[2] == 300);

    REQUIRE(table.Size() == 1);
}

TEST_CASE("Remove existing and non-existing keys", "[cuckoo]") {
    CuckooHashTable<int> table;

    table.Insert(10, 1);
    table.Insert(20, 2);
    table.Insert(30, 3);

    REQUIRE(table.Size() == 3);

    REQUIRE(table.Remove(20));
    REQUIRE_FALSE(table.Remove(99)); // key not in table

    REQUIRE(table.Size() == 2);
    REQUIRE(table.Search(20) == nullptr);
    REQUIRE(table.Search(10) != nullptr);
    REQUIRE(table.Search(30) != nullptr);
}

TEST_CASE("Search in empty table", "[cuckoo]") {
    CuckooHashTable<int> table;
    REQUIRE(table.Search(42) == nullptr);
    REQUIRE_FALSE(table.Remove(42));
    REQUIRE(table.Size() == 0);
}

TEST_CASE("Collision handling between hash functions", "[cuckoo]") {
    CuckooHashTable<int> table;

    for (int i = 0; i < 100; ++i)
        table.Insert(i * 1024, i);

    for (int i = 0; i < 100; ++i) {
        const auto* result = table.Search(i * 1024);
        REQUIRE(result != nullptr);
        REQUIRE_FALSE(result->empty());
    }

    REQUIRE(table.Size() == 100);
}

TEST_CASE("Load factor and rehash trigger", "[cuckoo]") {
    CuckooHashTable<int> table;

    size_t initial_capacity = table.capacity;
    size_t insert_count = (initial_capacity * 2 * CuckooHashTable<int>::LOAD_FACTOR) + 10;

    for (size_t i = 0; i < insert_count; ++i)
        table.Insert(static_cast<int>(i), i);

    REQUIRE(table.capacity > initial_capacity); // rehash must have occurred
    REQUIRE(table.Size() == insert_count);
}

TEST_CASE("Rehash preserves all existing data", "[cuckoo]") {
    CuckooHashTable<int> table;

    for (int i = 0; i < 1000; ++i)
        table.Insert(i, i + 10);

    size_t before_rehash_capacity = table.capacity;
    table.Rehash(before_rehash_capacity * 2);

    REQUIRE(table.capacity == before_rehash_capacity * 2);
    REQUIRE(table.Size() == 1000);

    for (int i = 0; i < 1000; ++i) {
        const auto* v = table.Search(i);
        REQUIRE(v != nullptr);
        REQUIRE((*v)[0] == i + 10);
    }
}

TEST_CASE("Remove all elements", "[cuckoo]") {
    CuckooHashTable<int> table;

    for (int i = 0; i < 50; ++i)
        table.Insert(i, i);

    REQUIRE(table.Size() == 50);

    for (int i = 0; i < 50; ++i)
        REQUIRE(table.Remove(i));

    REQUIRE(table.Size() == 0);

    for (int i = 0; i < 50; ++i)
        REQUIRE(table.Search(i) == nullptr);
}

TEST_CASE("String keys support", "[cuckoo]") {
    CuckooHashTable<std::string> table;

    table.Insert("apple", 1);
    table.Insert("banana", 2);
    table.Insert("apple", 3);

    const auto* a = table.Search("apple");
    const auto* b = table.Search("banana");
    const auto* c = table.Search("cherry");

    REQUIRE(a != nullptr);
    REQUIRE(b != nullptr);
    REQUIRE(c == nullptr);

    REQUIRE(a->size() == 2);
    REQUIRE((*a)[0] == 1);
    REQUIRE((*a)[1] == 3);
}

TEST_CASE("Stress test with many inserts and random removals", "[cuckoo]") {
    CuckooHashTable<int> table;

    const int N = 5000;
    for (int i = 0; i < N; ++i)
        table.Insert(i, i);

    REQUIRE(table.Size() == N);

    // Remove half
    for (int i = 0; i < N; i += 2)
        REQUIRE(table.Remove(i));

    REQUIRE(table.Size() == N / 2);

    for (int i = 0; i < N; ++i) {
        if (i % 2 == 0)
            REQUIRE(table.Search(i) == nullptr);
        else {
            const auto* v = table.Search(i);
            REQUIRE(v != nullptr);
            REQUIRE((*v)[0] == static_cast<size_t>(i));
        }
    }
}

TEST_CASE("Cuckoo - Insertion cycle detection and recovery", "[cuckoo][cycle]") {
    CuckooHashTable<int> table;

    // artificially lower capacity to force collisions and displacement cycles
    table.capacity = 8;
    table.T1.assign(table.capacity, {});
    table.T2.assign(table.capacity, {});

    for (int i = 0; i < 200; ++i)
        table.Insert(i, i); // should not infinite loop or crash

    REQUIRE(table.Size() == 200);
    for (int i = 0; i < 200; ++i)
        REQUIRE(table.Search(i) != nullptr);
}

TEST_CASE("Cuckoo - No duplicate counting after duplicate inserts", "[cuckoo][duplicates]") {
    CuckooHashTable<int> table;

    table.Insert(1, 10);
    table.Insert(1, 20);
    table.Insert(1, 30);
    table.Insert(1, 40);

    REQUIRE(table.Size() == 1);
    const auto* v = table.Search(1);
    REQUIRE(v != nullptr);
    REQUIRE(v->size() == 4);
}

TEST_CASE("Cuckoo - Rehash preserves every key exactly once", "[cuckoo][rehash-check]") {
    CuckooHashTable<int> table;
    std::set<int> keys;

    for (int i = 0; i < 500; ++i) {
        table.Insert(i, i);
        keys.insert(i);
    }

    REQUIRE(table.Size() == keys.size());

    table.Rehash(table.capacity * 2);

    // after rehash, ensure size is same and no key was lost or duplicated
    REQUIRE(table.Size() == keys.size());

    std::set<int> found;
    for (int k : keys) {
        const auto* v = table.Search(k);
        REQUIRE(v != nullptr);
        REQUIRE((*v)[0] == static_cast<size_t>(k));
        found.insert(k);
    }

    REQUIRE(found == keys);
}

TEST_CASE("Cuckoo - Stress test with repeated rehashing", "[cuckoo][stress]") {
    CuckooHashTable<int> table;

    for (int i = 0; i < 10000; ++i)
        table.Insert(i, i);

    REQUIRE(table.Size() == 10000);

    // trigger rehash manually
    table.Rehash(table.capacity * 2);
    REQUIRE(table.Size() == 10000);

    // all keys must still exist
    for (int i = 0; i < 10000; i += 137) {
        const auto* v = table.Search(i);
        REQUIRE(v != nullptr);
        REQUIRE((*v)[0] == static_cast<size_t>(i));
    }
}

TEST_CASE("Cuckoo - Load factor remains below threshold", "[cuckoo][loadfactor]") {
    CuckooHashTable<int> table;

    for (int i = 0; i < 2000; ++i)
        table.Insert(i, i);

    REQUIRE(table.LoadFactor() <= CuckooHashTable<int>::LOAD_FACTOR * 2.0);
}

TEST_CASE("Cuckoo - Rehash does not create duplicate buckets", "[cuckoo][duplication]") {
    CuckooHashTable<int> table;

    for (int i = 0; i < 300; ++i)
        table.Insert(i, i);

    size_t before = table.Size();
    table.Rehash(table.capacity * 2);
    size_t after = table.Size();

    REQUIRE(before == after);
}

TEST_CASE("Cuckoo - Size consistency check", "[cuckoo][diagnostic]") {
    CuckooHashTable<int> table;

    for (int i = 0; i < 2000; ++i)
        table.Insert(i, i);

    // verify that reported size == number of unique keys
    std::set<int> unique_keys;
    for (int i = 0; i < 2000; ++i)
        unique_keys.insert(i);

    REQUIRE(table.Size() == unique_keys.size()); // <-- this will likely FAIL
}

TEST_CASE("Cuckoo - Size consistency after rehash", "[cuckoo][diagnostic]") {
    CuckooHashTable<int> table;

    for (int i = 0; i < 1000; ++i)
        table.Insert(i, i);

    table.Rehash(table.capacity * 2);
    table.Rehash(table.capacity * 2); // double rehash

    // check consistency again
    std::set<int> unique_keys;
    for (int i = 0; i < 1000; ++i)
        unique_keys.insert(i);

    REQUIRE(table.Size() == unique_keys.size()); // likely FAILS
}

TEST_CASE("Cuckoo - No duplicate key in both tables simultaneously", "[cuckoo][internal]") {
    CuckooHashTable<int> table;

    for (int i = 0; i < 200; ++i)
        table.Insert(i, i);

    // Insert duplicates to force displacements
    for (int i = 0; i < 200; ++i)
        table.Insert(i, i + 1000);

    // Now manually inspect tables for duplicates
    std::unordered_map<int, int> key_counts;
    for (auto& b : table.T1)
        if (b.occupied)
            key_counts[b.key]++;
    for (auto& b : table.T2)
        if (b.occupied)
            key_counts[b.key]++;

    for (auto& [key, count] : key_counts) {
        REQUIRE(count == 1); // no key should appear in both tables
    }
}

TEST_CASE("Cuckoo - All inserted keys must be findable", "[cuckoo][lostkey]") {
    CuckooHashTable<int> table;

    std::vector<int> keys;
    for (int i = 0; i < 100000; ++i) {
        keys.push_back(i);
        table.Insert(i, i);
    }

    // Every key must be findable
    for (int k : keys) {
        const auto* val = table.Search(k);
        INFO("Lost key: " << k);
        REQUIRE(val != nullptr);
        REQUIRE((*val)[0] == (size_t)k);
    }

    // Check internal consistency
    REQUIRE(table.VerifyIntegrity());
}



TEST_CASE("Cuckoo - Stress insertion under collisions", "[cuckoo][stress]") {
    CuckooHashTable<int> table;
    std::vector<int> keys;

    // Construct keys that will collide (simplest: multiples of capacity)
    for (int i = 0; i < 1000; ++i) {
        keys.push_back(i * (int)table.Capacity());
    }

    // Insert all keys
    for (int k : keys) {
        table.Insert(k, k);
    }

    // Every key must be findable
    for (int k : keys) {
        const auto* val = table.Search(k);
        INFO("Lost key: " << k);
        REQUIRE(val != nullptr);
        REQUIRE((*val)[0] == (size_t)k);
    }
}

