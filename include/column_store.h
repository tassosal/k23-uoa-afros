#pragma once
#include <vector>
#include "value_t.h"

namespace Contest {

    // Maximum number of value_t elements per page 
    static constexpr size_t PAGE_CAPACITY = 1024;       // 1024 = PAGE_SIZE / sizeof(value_t)

    #pragma region Column_page_t

    struct column_page_t {
        std::vector<value_t> data;  // Storage for values inside the page
        size_t count = 0;           // Number of inserted values

        column_page_t() {
            data.reserve(PAGE_CAPACITY);  // Pre-allocate memory for performance
            count = 0;
        }

        // Insert a new value into the page
        inline void push_back(const value_t& v) { data.push_back(v); ++count; }

        // Read-only access
        inline const value_t& operator[](size_t idx) const { return data[idx]; }

        // Mutable access
        inline value_t& operator[](size_t idx) { return data[idx]; }
    };

    #pragma endregion

    #pragma region Column_t

    struct column_t {
        // Vector of pages, each page stores contiguous value_t elements
        std::vector<std::unique_ptr<column_page_t>> pages;
        size_t rows = 0; // Total number of rows in the column

        column_t() = default;

        // Return number of stored rows
        inline size_t num_rows() const { return rows; }

        // Append a new value to the column (automatically creates pages)
        void append(const value_t& v) {
            // Create new page if none exists or the last page is full
            if (pages.empty() || pages.back()->count >= PAGE_CAPACITY) {
                pages.emplace_back(std::make_unique<column_page_t>());
            }
            pages.back()->push_back(v);
            ++rows;
        }

        // Return const reference to element at index idx
        const value_t& get(size_t idx) const {
            if (idx >= rows) throw std::runtime_error("column_t::get out of range");
            size_t page_idx = idx / PAGE_CAPACITY;   // Which page
            size_t offset = idx % PAGE_CAPACITY;     // Position inside the page
            return (*pages[page_idx])[offset];
        }

        // Mutable access to element at index idx
        value_t& get_mut(size_t idx) {
            if (idx >= rows) throw std::runtime_error("column_t::get_mut out of range");
            size_t page_idx = idx / PAGE_CAPACITY;
            size_t offset = idx % PAGE_CAPACITY;
            return (*pages[page_idx])[offset];
        }

        // Pre-allocate enough pages for expected number of rows
        void reserve_rows(size_t expected_rows) {
            size_t needed_pages = (expected_rows + PAGE_CAPACITY - 1) / PAGE_CAPACITY;
            pages.reserve(needed_pages);
        }

        // Append a full page directly (useful for bulk loading)
        void append_page(std::unique_ptr<column_page_t> page) {
            rows += page->count;
            pages.push_back(std::move(page));
        }
    };

    #pragma endregion

} // namespace Contest
