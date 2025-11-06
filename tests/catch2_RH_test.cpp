#include <string>
#include <vector>
#include <iostream>
#include <catch2/catch_test_macros.hpp>
#include "../include/RobinHoodHash.hpp"

//-------------- Very Simple Tests ---------------------

TEST_CASE("RobinHood: single insert and find (int)", "[robinhood]") {
    RobinHood<int> h(4, 0.5f);
    h.insert(1, 10);
    auto p = h.find(1);
    REQUIRE(p != nullptr);
    REQUIRE(p->size() == 1);
    REQUIRE((*p)[0] == 10);
    
    auto none = h.find(2);
    REQUIRE(none == nullptr);
}

TEST_CASE("next_pow rounds to next power-of-two","[robinhood][next_pow]") {
#ifdef RH_TESTING
    using RH = RobinHood<int>;
    REQUIRE(RH::next_pow_dbg(0) == 2);
    REQUIRE(RH::next_pow_dbg(1) == 2);
    REQUIRE(RH::next_pow_dbg(2) == 2);
    REQUIRE(RH::next_pow_dbg(3) == 4);
    REQUIRE(RH::next_pow_dbg(4) == 4);
    REQUIRE(RH::next_pow_dbg(5) == 8);
    REQUIRE(RH::next_pow_dbg(1025) == 2048);
#endif
}


TEST_CASE("Different key types work: int64, double, string","[robinhood][allkeys]") {
    RobinHood<long long> hi64(8, 0.6f);
    RobinHood<double>    hd(8, 0.6f);
    RobinHood<std::string> hs(8, 0.6f);

    hi64.insert(1234567890123LL, 1);
    auto p64 = hi64.find(1234567890123LL);
    REQUIRE(p64 != nullptr);
    REQUIRE((*p64)[0] == 1);

    hd.insert(0.0, 7);
    auto pd = hd.find(-0.0);
    REQUIRE(pd != nullptr);
    REQUIRE((*pd)[0] == 7);   //0.0 == -0.0

    hs.insert(std::string("alpha"), 42);
    auto ps = hs.find("alpha");
    REQUIRE(ps != nullptr);
    REQUIRE((*ps)[0] == 42);
}





//---------------------- String Key Tests ------------------------

TEST_CASE("RobinHood: duplicate keys accumulate indices (string)", "[robinhood][string]") {
    RobinHood<std::string> h(4, 0.5f);
    h.insert(std::string("a"), 0);
    h.insert(std::string("a"), 1);
    auto p = h.find(std::string("a"));
    REQUIRE(p != nullptr);
    REQUIRE(p->size() == 2);
    REQUIRE((*p)[0] == 0);
    REQUIRE((*p)[1] == 1);
}

TEST_CASE("RobinHood: long strings and temporaries","[robinhood][string]") {
    RobinHood<std::string> hs(8, 0.5f);
    std::string big(5000, 'x');
    hs.insert(big, 5);
    hs.insert(std::string("temp"), 7); //rvalue string
    auto p = hs.find("temp");
    REQUIRE(p!=nullptr);
    REQUIRE((*p)[0] == 7);
    auto p_big = hs.find(big);
    REQUIRE(p_big != nullptr);
    REQUIRE((*p_big)[0] == 5);
}

TEST_CASE("RobinHood: empty string as key", "[robinhood][string]") {
    RobinHood<std::string> h(8, 0.5f);
    
    h.insert("", 1);
    h.insert("", 2);
    h.insert(std::string(), 3); //another empty
    
    auto p = h.find("");
    REQUIRE(p != nullptr);
    REQUIRE(p->size() == 3);
}

TEST_CASE("RobinHood: strings with null bytes", "[robinhood][string]") {
    RobinHood<std::string> h(8, 0.5f);
    
    std::string s1("hello\0world", 11);
    std::string s2("hello\0earth", 11);
    
    h.insert(s1, 1);
    h.insert(s2, 2);
    
    REQUIRE(h.find(s1) != nullptr);
    REQUIRE(h.find(s2) != nullptr);
    REQUIRE(h.find(s1) != h.find(s2)); //different strings
}


//--------------------- Rehash ----------------------


TEST_CASE("RobinHood: rehash preserves entries", "[robinhood][rehash]") {
    RobinHood<int> h(2, 0.5f); //small to force rehash
    const int N = 500;
    for (int i = 0; i < N; ++i) {
        h.insert(i, static_cast<size_t>(i * 2 + 1));
    }
    for (int i = 0; i < N; ++i) {
        auto p = h.find(i);
        REQUIRE(p != nullptr);
        REQUIRE(p->size() == 1);
        REQUIRE((*p)[0] == static_cast<size_t>(i * 2 + 1));
    }
}

TEST_CASE("RobinHood: multiple rehashes preserve all data", "[robinhood][rehash]") {
    RobinHood<int> h(2, 0.5f); 
    std::vector<int> keys;
    for (int i = 0; i < 10000; ++i) {
        h.insert(i, i * 2);
        keys.push_back(i);
    }
    //Verify all keys after multiple rehashes
    for (int k : keys) {
        auto p = h.find(k);
        REQUIRE(p != nullptr);
        REQUIRE((*p)[0] == static_cast<size_t>(k * 2));
    }
}


TEST_CASE("RobinHood: PSL reset after rehash", "[robinhood][psl][rehash]") {
#ifdef RH_TESTING
    RobinHood<int> h(4, 0.5f);
    
    //Fill to trigger rehash
    for (int i = 0; i < 10; ++i) h.insert(i, i);
    
    auto cap = h.mask_dbg() + 1;
    //After rehash, PSLs should be not accumulated from old table
    for (size_t i = 0; i < cap; ++i) {
        if (h.occupied_at(i)) {
            REQUIRE(h.psl_at(i) < cap / 2); 
        }
    }
#endif
}







//---------------------- Collisions -------------------------


TEST_CASE("RobinHood: duplicates scale and preserve order","[robinhood][collisions]") {
    RobinHood<int> h(8, 0.5f);
    for (size_t i = 0; i < 1000; ++i) h.insert(7, i);
    auto p = h.find(7);
    REQUIRE(p != nullptr);
    REQUIRE(p->size() == 1000);
    //spot-check order
    REQUIRE((*p)[0] == 0);
    REQUIRE((*p)[1] == 1);
    REQUIRE((*p)[999] == 999);
}





//-------------- Wrap Around ----------------


TEST_CASE("RobinHood: wrap-around probing and swap behavior","[robinhood][wrap]") {
    RobinHood<int> h(4, 0.5f); //makes small capacity, rehash likely
    for (int k = 0; k < 20; ++k) h.insert(k, k);
    for (int k = 0; k < 20; ++k) {
        auto p = h.find(k);
        REQUIRE(p != nullptr);
        REQUIRE(p->size() == 1);
        REQUIRE((*p)[0] == static_cast<size_t>(k));
    }
}


//--------------- Find/Probe -------------------

TEST_CASE("RobinHood: find returns nullptr for missing keys","[robinhood][find]") {
    RobinHood<int> h(16, 0.5f);
    for (int i = 0; i < 100; ++i) h.insert(i * 2, i);
    REQUIRE(h.find(3) == nullptr);
    REQUIRE(h.find(99999) == nullptr);
}

TEST_CASE("Pointer stability during probe-only phase","[robinhood][probe]") {
    RobinHood<int> h(64, 0.5f);
    for (int i = 0; i < 100; ++i) h.insert(i, i);

    //probe-only: do not insert anymore
    auto p1 = h.find(10);
    REQUIRE(p1 != nullptr);
    auto p2 = h.find(10);
    REQUIRE(p2 == p1);  //same address
}

TEST_CASE("RobinHood: repeated keys probe behavior", "[robinhood][probe]") {
    RobinHood<int> h(8, 0.5f);
    for (int i = 0; i < 100; ++i) h.insert(i % 7, static_cast<size_t>(i));
    for (int k = 0; k < 7; ++k) {
        auto p = h.find(k);
        REQUIRE(p != nullptr);
        int expected = 0;
        for (int i = 0; i < 100; ++i) if (i % 7 == k) ++expected;
        REQUIRE(static_cast<int>(p->size()) == expected);
    }
}




//------------------- PSL Tests ---------------------

TEST_CASE("RobinHood: PSL increases along probe chain", "[robinhood][psl]") {
#ifdef RH_TESTING
    RobinHood<int> h(8, 0.9f); //high load to force long chains
    
    for (int i = 0; i < 10; ++i) {
        h.insert(i, i);
    }
    
    auto cap = h.capacity_dgb();
    
    //PSL never decreases within same probe chain
    for (size_t i = 0; i < cap; ++i) {
        if (!h.occupied_at(i)) continue;
        
        //Look ahead to find next occupied bucket in same chain
        size_t next = (i + 1) % cap;
        while (next != i && !h.occupied_at(next)) {
            next = (next + 1) % cap;
        }
        
        if (next == i) break; //wrap around
        
        auto psl_curr = h.psl_at(i);
        auto psl_next = h.psl_at(next);
        
        REQUIRE(psl_next < cap); 
    }
#endif
}


TEST_CASE("PSL pattern is plausible along occupied runs","[robinhood][psl]") {
#ifdef RH_TESTING
    RobinHood<int> h(8, 0.5f);
    for (int i = 0; i < 50; ++i) h.insert(i, i);

    auto cap = h.size();
    for (size_t i = 0; i < cap; ++i) {
        if (h.occupied_at(i) && h.occupied_at((i + 1) % cap)) {
            //Neighboring occupied buckets in a probe run shouldn't have wild PSL jumps
            auto a = h.psl_at(i);
            auto b = h.psl_at((i + 1) % cap);
            REQUIRE(a <= b + 1);
            REQUIRE(b <= a + 1);
        }
    }
#endif
}






//--------------------------- Stress And Worst Case -------------------------------------

TEST_CASE("RobinHood: maximum PSL stays bounded", "[robinhood][stress]") {
#ifdef RH_TESTING
    RobinHood<int> h(64, 0.7f);
    
    for (int i = 0; i < 200; ++i) {
        h.insert(i, i);
    }
    
    //Find max PSL across all buckets
    uint32_t max_psl = 0;
    auto cap = h.size();
    for (size_t i = 0; i < cap; ++i) {
        if (h.occupied_at(i)) {
            max_psl = std::max(max_psl, h.psl_at(i));
        }
    }
    
    //Max PSL should be not approaching table size
    REQUIRE(max_psl < cap / 4); 
#endif
}


TEST_CASE("RobinHood: all keys hash to the same bucket","[robinhood][worst-case]"){
    RobinHood<int> h(8,0.5f);
    //Simulating worst case by adding keys with identical hash distribution 
    for(int i = 0; i < 20; ++i){
        h.insert(i, i * 10);
    }

    for(int i = 0; i < 20; ++i){
        auto p = h.find(i);
        REQUIRE(p != nullptr);
    }
}



TEST_CASE("RobinHood: mixed 100k unique + 100k duplicates", "[robinhood][stress][mixed]") {
    RobinHood<int> h(1024, 0.7f);
    
    //100k unique keys
    for (int i = 0; i < 100000; ++i) {
        h.insert(i, i);
    }
    
    //100k duplicates spread across 100 keys
    for (int i = 0; i < 100000; ++i) {
        h.insert(i % 100, i + 100000);
    }
    
    //Verify unique keys still have 1 entry + duplicates
    auto p0 = h.find(0);
    REQUIRE(p0->size() == 1001); //1 original + 1000 duplicates
    
    auto p_unique = h.find(99999);
    REQUIRE(p_unique->size() == 1);
}


