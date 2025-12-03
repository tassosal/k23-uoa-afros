#pragma once
#include <vector>
#include "value_t.h"

namespace Contest {

    static constexpr size_t PAGE_CAPACITY = 1024;   // τροποποίηση ανάλογα με PAGE_SIZE/sizeof(value_t)

    #pragma region Column_page_t

    struct column_page_t {
        std::vector<value_t> data;
        size_t count = 0;
        column_page_t() { data.reserve(PAGE_CAPACITY); count = 0; }
        inline void push_back(const value_t& v) { data.push_back(v); ++count; }
        inline const value_t& operator[](size_t idx) const { return data[idx]; }
        inline value_t& operator[](size_t idx) { return data[idx]; }
    };

    #pragma endregion

    #pragma region Column_t

    struct column_t {
        // Σελίδες με contiguous value_t
        std::vector<std::unique_ptr<column_page_t>> pages;
        size_t rows = 0;

        column_t() = default;

        inline size_t num_rows() const { return rows; }

        void append(const value_t& v) {
            if (pages.empty() || pages.back()->count >= PAGE_CAPACITY) {
                pages.emplace_back(std::make_unique<column_page_t>());
            }
            pages.back()->push_back(v);
            ++rows;
        }

        // Επιστρέφει const reference σε value_t
        const value_t& get(size_t idx) const {
            if (idx >= rows) throw std::runtime_error("column_t::get out of range");
            size_t page_idx = idx / PAGE_CAPACITY;
            size_t offset = idx % PAGE_CAPACITY;
            return (*pages[page_idx])[offset];
        }

        // mutable access
        value_t& get_mut(size_t idx) {
            if (idx >= rows) throw std::runtime_error("column_t::get_mut out of range");
            size_t page_idx = idx / PAGE_CAPACITY;
            size_t offset = idx % PAGE_CAPACITY;
            return (*pages[page_idx])[offset];
        }

        void reserve_rows(size_t expected_rows) {
            size_t needed_pages = (expected_rows + PAGE_CAPACITY - 1) / PAGE_CAPACITY;
            pages.reserve(needed_pages);
        }

        void append_page(std::unique_ptr<column_page_t> page) {
            rows += page->count;
            pages.push_back(std::move(page));
        }
    };

    #pragma endregion

} // namespace Contest