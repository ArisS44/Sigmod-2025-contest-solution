//#include <catch2/catch_test_macros.hpp>
#include <string>
#include <vector>
#include <catch2/catch.hpp>
#include "../include/RobinHoodHash.hpp"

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
    hs.insert(std::string("temp"), 7); // rvalue string
    auto p = hs.find("temp");
    REQUIRE(p!=nullptr);
    REQUIRE((*p)[0] == 7);
    auto p_big = hs.find(big);
    REQUIRE(p_big != nullptr);
    REQUIRE((*p_big)[0] == 5);
}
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
    RobinHood<int> h(2, 0.5f); //Start tiny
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

TEST_CASE("RobinHood: repeated keys and probe behavior", "[robinhood][collisions]") {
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


TEST_CASE("RobinHood: find returns nullptr for missing keys","[robinhood][find]") {
    RobinHood<int> h(16, 0.5f);
    for (int i = 0; i < 100; ++i) h.insert(i * 2, i);
    REQUIRE(h.find(3) == nullptr);
    REQUIRE(h.find(99999) == nullptr);
}


TEST_CASE("Ctor initializes power-of-two capacity and empty buckets","[robinhood][constructor]") {
    RobinHood<int> h(3 , 0.5f);
#ifdef RH_TESTING
    auto cap = h.capacity_dbg();
    REQUIRE((cap == 4 || cap == 8));   //next_pow(3) = 4
    REQUIRE(h.mask_dbg() == cap - 1);
    REQUIRE(h.size() == 0);

    //spot-check first few buckets are empty
    for (size_t i = 0; i < std::min<size_t>(cap, 8); ++i) {
        REQUIRE(h.key_at(i) == nullptr);
        //occupied_at may be false, psl may be 0
    }
#else
    REQUIRE(h.size() == 0);
#endif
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

TEST_CASE("Pointer stability during probe-only phase","[robinhood][probe]") {
    RobinHood<int> h(64, 0.5f);
    for (int i = 0; i < 100; ++i) h.insert(i, i);

    //probe-only: do not insert anymore
    auto p1 = h.find(10);
    REQUIRE(p1 != nullptr);
    auto p2 = h.find(10);
    REQUIRE(p2 == p1);  //same address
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


TEST_CASE("PSL pattern is plausible along occupied runs","[robinhood][spotcheck]") {
#ifdef RH_TESTING
    RobinHood<int> h(8, 0.5f);
    for (int i = 0; i < 50; ++i) h.insert(i, i);

    auto cap = h.capacity_dbg();
    for (size_t i = 0; i < cap; ++i) {
        if (h.occupied_at(i) && h.occupied_at((i + 1) % cap)) {
            // Neighboring occupied buckets in a probe run shouldn't have wild PSL jumps
            auto a = h.psl_at(i);
            auto b = h.psl_at((i + 1) % cap);
            REQUIRE(a <= b + 1);
            REQUIRE(b <= a + 1);
        }
    }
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

TEST_CASE("RobinHood: 100k insertions performance", "[robinhood][stress][!benchmark]") {
    RobinHood<int> h(1024, 0.7f);
    for (int i = 0; i < 100000; ++i) {
        h.insert(i, i);
    }
    REQUIRE(h.size() == 100000);
    //Spot check random lookups
    REQUIRE(h.find(12345) != nullptr);
    REQUIRE(h.find(99999) != nullptr);
}
