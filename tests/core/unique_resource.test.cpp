#include <catch2/catch_test_macros.hpp>

#include <stdexcept>
#include <type_traits>
#include <utility>

#include "core/memory/unique_resource.hpp"

TEST_CASE("unique_resource releases exactly once", "[week02][unique_resource]") {
    int releases = 0;

    {
        auto deleter = [&](int&) { ++releases; };
        cppml::unique_resource<int, decltype(deleter)> resource(7, deleter);

        REQUIRE(resource.get() == 7);
    }

    REQUIRE(releases == 1);
}

TEST_CASE("unique_resource reset is idempotent", "[week02][unique_resource]") {
    int releases = 0;

    {
        cppml::unique_resource resource(7, [&](int&) { ++releases; });
        resource.reset();
        resource.reset();

        REQUIRE(releases == 1);
    }

    REQUIRE(releases == 1);
}

TEST_CASE("moved-from unique_resource does not release twice", "[week02][unique_resource]") {
    int releases = 0;

    {
        cppml::unique_resource first(7, [&](int&) { ++releases; });
        auto second = std::move(first);

        REQUIRE(second.get() == 7);
    }

    REQUIRE(releases == 1);
}

TEST_CASE("unique_resource does not retry cleanup after throwing reset", "[week02][unique_resource]") {
    int attempts = 0;

    {
        cppml::unique_resource resource(7, [&](int&) {
            ++attempts;
            throw std::runtime_error("boom");
        });

        REQUIRE_THROWS_AS(resource.reset(), std::runtime_error);
        REQUIRE_NOTHROW(resource.reset());
        REQUIRE(attempts == 1);
    }

    REQUIRE(attempts == 1);
}

namespace {

struct handle {
    int value;

    explicit handle(int id) : value(id) {}
    handle(handle&& other) noexcept : value(std::exchange(other.value, -1)) {}
};

struct throwing_move_deleter {
    bool& fail;
    int& released;
    int& attempts;

    throwing_move_deleter(bool& fail, int& released, int& attempts)
        : fail(fail), released(released), attempts(attempts) {}

    throwing_move_deleter(throwing_move_deleter&& other)
        : fail(other.fail), released(other.released), attempts(other.attempts) {
        if (fail) {
            throw std::runtime_error("transfer failed");
        }
    }

    void operator()(handle& resource) const {
        ++attempts;
        released = resource.value;
    }
};

template <class R, class D>
concept can_own = requires { typename cppml::unique_resource<R, D>; };

struct throwing_handle {
    throwing_handle(throwing_handle&&) noexcept(false);
};

using owner = cppml::unique_resource<handle, throwing_move_deleter>;
static_assert(!std::is_copy_constructible_v<owner>);
static_assert(!std::is_copy_assignable_v<owner>);
static_assert(!std::is_move_assignable_v<owner>);
static_assert(std::is_move_constructible_v<owner>);
static_assert(!std::is_nothrow_move_constructible_v<owner>);
static_assert(std::is_nothrow_destructible_v<owner>);
static_assert(!can_own<throwing_handle, void (*)(throwing_handle&)>);
static_assert(!can_own<handle, void (*)(int&)>);

}  // namespace

TEST_CASE("failed deleter transfer leaves the original handle owned", "[week02][unique_resource]") {
    bool fail = false;
    int released = -1;
    int attempts = 0;

    {
        cppml::unique_resource original(handle(42), throwing_move_deleter(fail, released, attempts));
        fail = true;

        REQUIRE_THROWS_AS(decltype(original)(std::move(original)), std::runtime_error);
        CHECK(original.get().value == 42);
        REQUIRE(attempts == 0);
    }

    CHECK(attempts == 1);
    CHECK(released == 42);
}

TEST_CASE("failed construction leaves a named handle with the caller", "[week02][unique_resource]") {
    bool fail = true;
    int released = -1;
    int attempts = 0;
    handle source(42);

    REQUIRE_THROWS_AS(
        cppml::unique_resource(std::move(source), throwing_move_deleter(fail, released, attempts)),
        std::runtime_error);
    CHECK(source.value == 42);
    CHECK(attempts == 0);
}

TEST_CASE("move-only handle and deleter transfer once and stay disarmed after reset",
          "[week02][unique_resource]") {
    bool fail = false;
    int released = -1;
    int attempts = 0;
    {
        cppml::unique_resource original(handle(42), throwing_move_deleter(fail, released, attempts));
        auto next = std::move(original);
        original.reset();
        REQUIRE(attempts == 0);
        CHECK(std::as_const(next).get().value == 42);
        next.reset();
        auto inactive = std::move(next);
        inactive.reset();
    }
    CHECK(attempts == 1);
    CHECK(released == 42);
}

TEST_CASE("throwing deleter preserves the exception being unwound", "[week02][unique_resource]") {
    int attempts = 0;
    auto run = [&] {
        cppml::unique_resource owner(42, [&](int&) {
            ++attempts;
            throw std::runtime_error("cleanup failed");
        });
        static_assert(std::is_nothrow_move_constructible_v<decltype(owner)>);
        throw std::logic_error("original");
    };

    REQUIRE_THROWS_AS(run(), std::logic_error);
    REQUIRE(attempts == 1);
}

TEST_CASE("unique_resource copies when moving the deleter could throw", "[week02][unique_resource]") {
    struct deleter {
        int& released;
        explicit deleter(int& released) : released(released) {}
        deleter(const deleter&) = default;
        deleter(deleter&& other) : released(other.released) { throw std::runtime_error("unsafe move"); }
        void operator()(handle& resource) const { released = resource.value; }
    };

    int released = -1;
    {
        deleter close(released);
        cppml::unique_resource original(handle(42), close);
        static_assert(std::is_nothrow_move_constructible_v<decltype(original)>);
        auto next = std::move(original);
        REQUIRE(next.get().value == 42);
    }
    REQUIRE(released == 42);
}
