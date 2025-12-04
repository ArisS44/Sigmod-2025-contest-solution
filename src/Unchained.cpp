// Unchained.cpp

#pragma once

#include "Unchained.hpp"

// Static members
uint16_t UnchainedHashtable::tags[2048];
bool UnchainedHashtable::tags_initialized =false;

UnchainedHashtable::UnchainedHashtable()
    :directory(nullptr),
     directory_size(0),
     tuples(nullptr),
     tuple_count(0),
     shift(0)
{
    if(!tags_initialized) {initialize_tag_table();}
}

UnchainedHashtable::~UnchainedHashtable() {
    delete[] directory; delete[] tuples;
}

void UnchainedHashtable::build(const std::vector<HashTuple>& build_tuples) {
    // Delete previous content
    delete[] directory;
    delete[] tuples;
    directory = nullptr;
    directory_size= 0;
    tuples = nullptr;
    tuple_count = 0;
    shift = 0;

    tuple_count = build_tuples.size();
    if (tuple_count == 0) {
        // edge case: minimal empty table
        directory_size = 1;
        directory = new uint64_t[directory_size];
        directory[0] = 0;
        shift = 63; // random
    }
}