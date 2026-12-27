#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <limits>
#include <stdexcept>
#include <type_traits>

#include "core/utility/span_like.hpp"

TEST_CASE("span_like exposes size and element access", "[week01][span]") {
    int values[] = {1, 2, 3};
    cppml::span_like<int> span(values, 3);

    REQUIRE(span.size() == 3);
    REQUIRE(span[0] == 1);
    REQUIRE(span[2] == 3);
}

TEST_CASE("span_like throws on out-of-bounds access", "[week01][span]") {
    int values[] = {1, 2, 3};
    cppml::span_like<int> span(values, 3);

    REQUIRE_THROWS_AS(span[3], std::out_of_range);
}

TEST_CASE("empty span_like rejects every index before dereferencing", "[week01][span]") {
    constexpr cppml::span_like<const int> empty(nullptr, 0);
    static_assert(empty.size() == 0);
    REQUIRE_THROWS_AS(empty[0], std::out_of_range);
    REQUIRE_THROWS_AS(empty[std::numeric_limits<std::size_t>::max()], std::out_of_range);
}

TEST_CASE("copies borrow the same elements and preserve element constness", "[week01][span]") {
    int value = 1;
    cppml::span_like<int> original(&value, 1);
    const auto copy = original;
    const cppml::span_like<const int> read_only(&value, 1);

    static_assert(std::is_same_v<decltype(read_only[0]), const int&>);
    copy[0] = 7;
    REQUIRE(value == 7);
    REQUIRE(original[0] == 7);
    REQUIRE(read_only[0] == 7);
}
