#include <iostream>
#include <string>
#include <vector>
#include "../include/RobinHoodHash.hpp"

static void fail(const char* msg) {
    std::cerr << "FAIL: " << msg << "\n";
}

int main() {
    bool ok = true;

    // Test 1: single inserts and finds (int keys)
    {
        RobinHood<int> h(4, 0.5f);
        h.insert(1, 10);
        auto p = h.find(1);
        if (!(p && p->size() == 1 && (*p)[0] == 10)) { fail("single insert/find (int)"); ok = false; }

        auto none = h.find(2);
        if (none != nullptr) { fail("missing key should return nullptr"); ok = false; }
    }

    // Test 2: duplicate keys collect multiple indices (string keys)
    {
        RobinHood<std::string> h(4, 0.5f);
        h.insert(std::string("a"), 0);
        h.insert(std::string("a"), 1);
        auto p = h.find(std::string("a"));
        if (!(p && p->size() == 2 && (*p)[0] == 0 && (*p)[1] == 1)) {
            fail("duplicate inserts should append indices (string)");
            ok = false;
        }
    }

    // Test 3: rehashing preserves all entries
    {
        RobinHood<int> h(2, 0.5f); // small initial capacity to force rehash
        const int N = 200;
        for (int i = 0; i < N; ++i) {
            h.insert(i, static_cast<size_t>(i * 3 + 1));
        }
        for (int i = 0; i < N; ++i) {
            auto p = h.find(i);
            if (!(p && p->size() == 1 && (*p)[0] == static_cast<size_t>(i * 3 + 1))) {
                fail("rehash should preserve entries");
                ok = false;
                break;
            }
        }
    }

    // Test 4: collisions & probing sanity (insert keys that hash similarly)
    // We can't force std::hash collisions portably, but inserting many keys that
    // will collide logically tests probe behavior indirectly.
    {
        RobinHood<int> h(8, 0.5f);
        // Insert some keys including repeats
        for (int i = 0; i < 50; ++i) h.insert(i % 7, static_cast<size_t>(i));
        // For each key 0..6, ensure the vector size equals count of inserts
        for (int k = 0; k < 7; ++k) {
            auto p = h.find(k);
            // count expected occurrences
            int expected = 0;
            for (int i = 0; i < 50; ++i) if (i % 7 == k) ++expected;
            if (!(p && static_cast<int>(p->size()) == expected)) {
                fail("collision/probing: unexpected count for repeated keys");
                ok = false;
                break;
            }
        }
    }

    if (!ok) {
        std::cerr << "Some tests failed.\n";
        return 1;
    }

    std::cout << "ALL TESTS PASSED\n";
    return 0;
}


