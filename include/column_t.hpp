#pragma once

#include "value_t.hpp"
#include <memory>
#include <cstddef>
#include <vector>


constexpr size_t INTER_PAGE_SIZE = 8192;
constexpr size_t VAL_PER_PAGE = INTER_PAGE_SIZE/sizeof(value_t);

class column_t{
    public:

    //constructor
    column_t(){
        allocate_page();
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

    class iterator{
        const column_t* col;
        size_t idx;


        public:
        //constructor 
        iterator(const column_t* c, size_t i) : col(c), idx(i) {}

        //dereference
        value_t operator*() const{
            return (*col)[idx];
        }

        //pre increment 
        iterator& operator++(){
            ++idx;
            return *this;
        }

        //inequality
        bool operator!=(const iterator& other) const{
            return idx != other.idx;
        }


        
    };
    
    iterator begin() const{return iterator(this, 0);}
    iterator end() const{return iterator(this, size_);}

    private:

        std::vector<std::unique_ptr<value_t[]>> pages;
        size_t curr_page_idx = 0;
        size_t curr_offset =0;
        size_t size_ = 0;


        //function to allocate a new page.
        void allocate_page(){
            auto page = std::make_unique<value_t[]>(VAL_PER_PAGE);
            pages.push_back(std::move(page));
        }


};