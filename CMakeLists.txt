cmake_minimum_required(VERSION 3.16)
project(SigmodContest)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

Include(FetchContent)

# ---------------------------
# Fetch dependencies
# ---------------------------
FetchContent_Declare(
    Catch2
    URL https://github.com/catchorg/Catch2/archive/refs/tags/v3.8.0.tar.gz
)
FetchContent_MakeAvailable(Catch2)

FetchContent_Declare(
    abseil
    URL https://github.com/abseil/abseil-cpp/releases/download/20240722.1/abseil-cpp-20240722.1.tar.gz
)
set(ABSL_PROPAGATE_CXX_STD ON)
set(ABSL_ENABLE_INSTALL ON)
FetchContent_MakeAvailable(abseil)

FetchContent_Declare(
    re2
    URL https://github.com/google/re2/releases/download/2024-07-02/re2-2024-07-02.tar.gz
)
FetchContent_MakeAvailable(re2)

FetchContent_Declare(
    json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
)
FetchContent_MakeAvailable(json)

FetchContent_Declare(
    sql-parser
    URL https://github.com/a858438680/sql-parser/archive/refs/tags/win-port-2.tar.gz
)
set(HSQL_ENABLE_WERROR OFF)
FetchContent_MakeAvailable(sql-parser)

FetchContent_Declare(
    range-v3
    URL https://github.com/ericniebler/range-v3/archive/refs/tags/0.12.0.tar.gz
)
FetchContent_MakeAvailable(range-v3)

FetchContent_Declare(
    fmtlib
    URL https://github.com/fmtlib/fmt/releases/download/11.1.3/fmt-11.1.3.zip
)
FetchContent_MakeAvailable(fmtlib)

FetchContent_Declare(
    duckdb
    URL https://github.com/duckdb/duckdb/archive/refs/tags/v1.2.1.tar.gz
)
set(ENABLE_SANITIZER OFF)
set(ENABLE_UBSAN OFF)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "ppc|powerpc|ppc64|ppc64le")
    message("Disabling jemalloc extension of DuckDB on Power.")
    set(SKIP_EXTENSIONS jemalloc)
endif()
FetchContent_MakeAvailable(duckdb)

# ---------------------------
# Source files
# ---------------------------
file(GLOB SIGMODPC_SRC
    CONFIGURE_DEPENDS
    "src/*.cpp"
)

# ---------------------------
# Compiler options
# ---------------------------
if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "ppc|powerpc|ppc64|ppc64le")
    add_compile_options(-march=native)
endif()

# ---------------------------
# Targets for different hash tables
# ---------------------------
macro(add_hash_target target_name hash_def)
    add_executable(${target_name} ${SIGMODPC_SRC} tests/read_sql.cpp)
    target_compile_definitions(${target_name} PRIVATE ${hash_def})
    target_include_directories(${target_name} PRIVATE include)
    target_link_libraries(${target_name} PRIVATE re2 fmt range-v3 nlohmann_json::nlohmann_json sqlparser duckdb)
    target_compile_definitions(${target_name} PRIVATE TEAMOPT_USE_DUCKDB)
endmacro()

add_hash_target(run_robin HASH_ROBIN)
add_hash_target(run_hopscotch HASH_HOPSCOTCH)
add_hash_target(run_cuckoo HASH_CUCKOO)
add_hash_target(run_unchained HASH_UNCHAINED)

# ---------------------------
# Standard targets
# ---------------------------
add_executable(run ${SIGMODPC_SRC} tests/read_sql.cpp)
add_executable(build_database tests/build_database.cpp)
add_executable(unit_tests ${SIGMODPC_SRC} tests/unit_tests.cpp)


target_include_directories(run PRIVATE include)
target_link_libraries(run PRIVATE re2 fmt range-v3 nlohmann_json::nlohmann_json sqlparser duckdb)
target_compile_definitions(run PRIVATE TEAMOPT_USE_DUCKDB)

target_include_directories(build_database PRIVATE include)
target_link_libraries(build_database PRIVATE fmt duckdb)

target_include_directories(unit_tests PRIVATE include)
target_link_libraries(unit_tests PRIVATE re2 range-v3 fmt Catch2::Catch2WithMain)






# ---------------------------
# Hash implementation for unit_tests
# ---------------------------
if(NOT DEFINED HASH_IMPLEMENTATION)
    set(HASH_IMPLEMENTATION ROBIN)
endif()

if(HASH_IMPLEMENTATION STREQUAL "ROBIN")
    target_compile_definitions(unit_tests PRIVATE HASH_ROBIN)
elseif(HASH_IMPLEMENTATION STREQUAL "HOPSCOTCH")
    target_compile_definitions(unit_tests PRIVATE HASH_HOPSCOTCH)
elseif(HASH_IMPLEMENTATION STREQUAL "CUCKOO")
    target_compile_definitions(unit_tests PRIVATE HASH_CUCKOO)
elseif(HASH_IMPLEMENTATION STREQUAL "UNCHAINED")
    target_compile_definitions(unit_tests PRIVATE HASH_UNCHAINED)    
else()
    message(FATAL_ERROR "Unknown HASH_IMPLEMENTATION: ${HASH_IMPLEMENTATION}")
endif()

# ---------------------------
# Linux-specific targets
# ---------------------------
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Windows")
    add_executable(build_cache ${SIGMODPC_SRC} tests/read_sql.cpp)
    add_executable(fast ${SIGMODPC_SRC} tests/read_sql.cpp)
    add_executable(leaderboard ${SIGMODPC_SRC} tests/read_sql.cpp)

    # Choose hash implementation for fast
    if(NOT DEFINED HASH_IMPLEMENTATION)
        set(HASH_IMPLEMENTATION ROBIN)
    endif()

    if(HASH_IMPLEMENTATION STREQUAL "ROBIN")
        target_compile_definitions(fast PRIVATE HASH_ROBIN)
    elseif(HASH_IMPLEMENTATION STREQUAL "HOPSCOTCH")
        target_compile_definitions(fast PRIVATE HASH_HOPSCOTCH)
    elseif(HASH_IMPLEMENTATION STREQUAL "CUCKOO")
        target_compile_definitions(fast PRIVATE HASH_CUCKOO)
    elseif(HASH_IMPLEMENTATION STREQUAL "UNCHAINED")
        target_compile_definitions(fast PRIVATE HASH_UNCHAINED)
    else()
        message(FATAL_ERROR "Unknown HASH_IMPLEMENTATION: ${HASH_IMPLEMENTATION}")
    endif()



    if(HASH_IMPLEMENTATION STREQUAL "ROBIN")
        target_compile_definitions(leaderboard PRIVATE HASH_ROBIN)
    elseif(HASH_IMPLEMENTATION STREQUAL "HOPSCOTCH")
        target_compile_definitions(leaderboard PRIVATE HASH_HOPSCOTCH)
    elseif(HASH_IMPLEMENTATION STREQUAL "CUCKOO")
        target_compile_definitions(leaderboard PRIVATE HASH_CUCKOO)
    elseif(HASH_IMPLEMENTATION STREQUAL "UNCHAINED")
        target_compile_definitions(leaderboard PRIVATE HASH_UNCHAINED)
    else()
        message(FATAL_ERROR "Unknown HASH_IMPLEMENTATION: ${HASH_IMPLEMENTATION}")
    endif()
    # Common includes and libraries for fast
    target_include_directories(fast PRIVATE include)
    target_link_libraries(fast PRIVATE re2 fmt range-v3 nlohmann_json::nlohmann_json sqlparser)

    target_include_directories(leaderboard PRIVATE include)
    target_link_libraries(leaderboard PRIVATE re2 fmt range-v3 nlohmann_json::nlohmann_json sqlparser)

    # build_cache settings
    target_link_libraries(build_cache PRIVATE re2 fmt range-v3 nlohmann_json::nlohmann_json sqlparser duckdb)
    target_compile_definitions(build_cache PRIVATE TEAMOPT_USE_DUCKDB TEAMOPT_BUILD_CACHE)
    target_include_directories(build_cache PRIVATE include)

    # Alias the "run" target to the memory-safe "fast" executable
    add_custom_target(run_safe ALL
        COMMAND ./fast
        DEPENDS fast
        COMMENT "Running queries with memory-safe fast executable"
    )
endif()

# ---------------------------
# Windows-specific defines
# ---------------------------
if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    target_compile_definitions(run PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_definitions(build_database PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_definitions(unit_tests PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
