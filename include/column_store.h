// #pragma once
// #include <vector>
// #include "value_t.h"

// namespace Contest {

//     // Maximum number of value_t elements per page 
//     static constexpr size_t PAGE_CAPACITY = 1024;       // 1024 = PAGE_SIZE / sizeof(value_t)

//     #pragma region Column_page_t

//     struct column_page_t {
//         std::vector<value_t> data;  // Storage for values inside the page
//         size_t count = 0;           // Number of inserted values

//         column_page_t() {
//             data.reserve(PAGE_CAPACITY);  // Pre-allocate memory for performance
//             count = 0;
//         }

//         // Insert a new value into the page
//         inline void push_back(const value_t& v) { data.push_back(v); ++count; }

//         // Read-only access
//         inline const value_t& operator[](size_t idx) const { return data[idx]; }

//         // Mutable access
//         inline value_t& operator[](size_t idx) { return data[idx]; }
//     };

//     #pragma endregion

//     #pragma region Column_t

//     struct column_t {
//         // Vector of pages, each page stores contiguous value_t elements
//         std::vector<std::unique_ptr<column_page_t>> pages;
//         size_t rows = 0; // Total number of rows in the column

//         column_t() = default;

//         // Return number of stored rows
//         inline size_t num_rows() const { return rows; }

//         // Append a new value to the column (automatically creates pages)
//         void append(const value_t& v) {
//             // Create new page if none exists or the last page is full
//             if (pages.empty() || pages.back()->count >= PAGE_CAPACITY) {
//                 pages.emplace_back(std::make_unique<column_page_t>());
//             }
//             pages.back()->push_back(v);
//             ++rows;
//         }

//         // Return const reference to element at index idx
//         const value_t& get(size_t idx) const {
//             if (idx >= rows) throw std::runtime_error("column_t::get out of range");
//             size_t page_idx = idx / PAGE_CAPACITY;   // Which page
//             size_t offset = idx % PAGE_CAPACITY;     // Position inside the page
//             return (*pages[page_idx])[offset];
//         }

//         // Mutable access to element at index idx
//         value_t& get_mut(size_t idx) {
//             if (idx >= rows) throw std::runtime_error("column_t::get_mut out of range");
//             size_t page_idx = idx / PAGE_CAPACITY;
//             size_t offset = idx % PAGE_CAPACITY;
//             return (*pages[page_idx])[offset];
//         }

//         // Pre-allocate enough pages for expected number of rows
//         void reserve_rows(size_t expected_rows) {
//             size_t needed_pages = (expected_rows + PAGE_CAPACITY - 1) / PAGE_CAPACITY;
//             pages.reserve(needed_pages);
//         }

//         // Append a full page directly (useful for bulk loading)
//         void append_page(std::unique_ptr<column_page_t> page) {
//             rows += page->count;
//             pages.push_back(std::move(page));
//         }
//     };

//     #pragma endregion

// } // namespace Contest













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

        // --- View mode for INT32 without NULLs ---
        bool view_int32_no_nulls = false;

        // pointers to raw page memory (PAGE_SIZE bytes each) from input column.pages[*]->data
        std::vector<const uint8_t*> view_pages;
        // prefix: starting global row index for each view page
        std::vector<size_t> view_page_row_base;

        column_t() = default;

        // Return number of stored rows
        inline size_t num_rows() const { return rows; }

        void set_view_int32_no_nulls(std::vector<const uint8_t*> pages_raw,
                             std::vector<size_t> page_row_base,
                             size_t total_rows)
        {
            view_int32_no_nulls = true;
            view_pages = std::move(pages_raw);
            view_page_row_base = std::move(page_row_base);
            rows = total_rows;

            // owned storage not needed in this mode
            pages.clear();
        }

        // Append a new value to the column (automatically creates pages)
        void append(const value_t& v) {
            if (view_int32_no_nulls){
                view_int32_no_nulls = false;
                view_pages.clear();
                view_page_row_base.clear();
                rows = 0;
                
            }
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
            if (view_int32_no_nulls){
                throw std::runtime_error("column_t::get in view mode requires by-value get_val()");
            }
            size_t page_idx = idx / PAGE_CAPACITY;   // Which page
            size_t offset = idx % PAGE_CAPACITY;     // Position inside the page
            return (*pages[page_idx])[offset];
        }

        value_t get_val(size_t idx) const{ 
            if (idx >= rows) throw std::runtime_error("column_t::get_val out of range");
            if (view_int32_no_nulls) {
                // binary search page via view_page_row_base
                // since pages are many, use upper_bound
                auto it = std::upper_bound(view_page_row_base.begin(), view_page_row_base.end(), idx);
                size_t p = (it == view_page_row_base.begin()) ? 0 : size_t(it - view_page_row_base.begin() - 1);

                const uint8_t* page = view_pages[p];
                uint16_t nrows = *reinterpret_cast<const uint16_t*>(page);
                // INT32 page: header 4 bytes then data
                const int32_t* data_begin = reinterpret_cast<const int32_t*>(page + 4);

                size_t local = idx - view_page_row_base[p];
                if (local >= nrows) throw std::runtime_error("view local idx out of page range");

                return make_int32_value(data_begin[local]);
            }

            size_t page_idx = idx / PAGE_CAPACITY;
            size_t offset = idx % PAGE_CAPACITY;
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