#include <catch2/catch_test_macros.hpp>

TEST_CASE("Simple test that always passes", "[simple]") {
    REQUIRE(6 + 7 == 13);
}