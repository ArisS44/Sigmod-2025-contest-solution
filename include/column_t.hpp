#pragma once

#include "value_t.hpp"
#include <memory>
#include <cstddef>
#include <vector>


constexpr size_t INTER_PAGE_SIZE = 8192;
constexpr size_t VAL_PER_PAGE = INTER_PAGE_SIZE/sizeof(value_t);

class column_t{
    public:

    //for owned or referenced data
    enum class Mode{OWNED, REFERENCED};

    //constructor
    column_t(){
        mode = Mode::OWNED;
        allocate_page();
    }

    //constructor for zero copy/Non NULL INT32 columns
    column_t(const Column& input_col, size_t rows){
        //set the mode to referenced
        mode = Mode::REFERENCED;
        size_ = rows;

        for(auto *ptr : input_col.pages){
            const uint8_t* page = reinterpret_cast<const uint8_t*>(ptr->data);
            uint16_t num_rows = *reinterpret_cast<const uint16_t*>(page);
            const int32_t *data = reinterpret_cast<const int32_t*>(page + 4);

            ref_pages.push_back(data);
            ref_size.push_back(num_rows);
        }
    }

    //destructor
    ~column_t() =default;

    //move semantics
    column_t(column_t&&) noexcept =default;
    column_t& operator=(column_t&&) noexcept =default;

    //delete copy opeerations
    column_t(const column_t&) = delete;
    column_t& operator=(const column_t&) = delete;

    //add value to column
    void push_back(value_t val){
        if(curr_offset >= VAL_PER_PAGE){
            allocate_page();
            curr_page_idx++;
            curr_offset = 0;
        }
        pages[curr_page_idx][curr_offset++] = val;
        size_++;
    }

    //access by indexing
    value_t operator[](size_t idx) const{
        //for Non NULL INT32 pages
        if(mode == Mode::REFERENCED){
            //find page and offset
            size_t remaining = idx;
            for(size_t i = 0; i < ref_pages.size(); ++i){
                if(remaining < ref_size[i]){
                    return value_t(ref_pages[i][remaining]);
                }
                remaining -= ref_size[i];
            }
        }

        //OWNED MODE
        size_t page_idx = idx/VAL_PER_PAGE;
        size_t offset = idx % VAL_PER_PAGE;
        return pages[page_idx][offset];

    }

    void reserve(size_t cap){
        size_t needed_pages = (cap + VAL_PER_PAGE - 1) / VAL_PER_PAGE;
        while(pages.size() < needed_pages){
            allocate_page();
        }
    } 

    size_t size() const {return size_;}
    bool empty() const {return size_ == 0;}

    private:
        Mode mode;

        //"owned" pages/VARCHAR pages or INT32 pages with NULLs
        std::vector<std::unique_ptr<value_t[]>> pages;
        size_t curr_page_idx = 0;
        size_t curr_offset =0;
        size_t size_ = 0;

        //referenced pages/Non NULL INT32 pages
        std::vector<const int32_t*> ref_pages;
        std::vector<size_t> ref_size;


        //function to allocate a new page.
        void allocate_page(){
            auto page = std::make_unique<value_t[]>(VAL_PER_PAGE);
            pages.push_back(std::move(page));
        }


};