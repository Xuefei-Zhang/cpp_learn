#include <catch2/catch_test_macros.hpp>

#include <stdexcept>
#include <type_traits>
#include <utility>

#include "core/memory/scope_guard.hpp"

TEST_CASE("scope_guard runs cleanup on scope exit", "[week02][scope_guard]") {
    bool cleaned = false;

    {
        cppml::scope_guard guard([&] { cleaned = true; });
        REQUIRE_FALSE(cleaned);
    }

    REQUIRE(cleaned);
}

TEST_CASE("moved-from scope_guard does not clean up twice", "[week02][scope_guard]") {
    int cleanups = 0;

    {
        auto first = cppml::scope_guard([&] { ++cleanups; });
        auto second = std::move(first);

        REQUIRE(cleanups == 0);
    }

    REQUIRE(cleanups == 1);
}

TEST_CASE("scope_guard cleans up when scope exits via exception", "[week02][scope_guard]") {
    bool cleaned = false;

    try {
        cppml::scope_guard guard([&] { cleaned = true; });
        throw std::runtime_error("boom");
    } catch (const std::runtime_error&) {
    }

    REQUIRE(cleaned);
}

TEST_CASE("scope_guard release prevents cleanup", "[week02][scope_guard]") {
    bool cleaned = false;

    {
        cppml::scope_guard guard([&] { cleaned = true; });
        guard.release();
    }

    REQUIRE_FALSE(cleaned);
}

namespace {

struct move_only_action {
    int& calls;
    bool& fail;

    move_only_action(int& calls, bool& fail) : calls(calls), fail(fail) {}
    move_only_action(move_only_action&& other) : calls(other.calls), fail(other.fail) {
        if (fail) {
            throw std::runtime_error("transfer failed");
        }
    }
    void operator()() const { ++calls; }
};

template <class F>
concept can_guard = requires { typename cppml::scope_guard<F>; };

static_assert(!can_guard<int>);
static_assert(!can_guard<void (*)(int)>);
using guard_type = cppml::scope_guard<move_only_action>;
static_assert(!std::is_copy_constructible_v<guard_type>);
static_assert(!std::is_copy_assignable_v<guard_type>);
static_assert(!std::is_move_assignable_v<guard_type>);
static_assert(std::is_move_constructible_v<guard_type>);
static_assert(!std::is_nothrow_move_constructible_v<guard_type>);
static_assert(std::is_nothrow_destructible_v<guard_type>);

}  // namespace

TEST_CASE("failed transfer leaves move-only scope action armed", "[week02][scope_guard]") {
    int calls = 0;
    bool fail = false;
    {
        cppml::scope_guard guard(move_only_action(calls, fail));
        fail = true;
        REQUIRE_THROWS_AS(guard_type(std::move(guard)), std::runtime_error);
        REQUIRE(calls == 0);
    }
    REQUIRE(calls == 1);
}

TEST_CASE("moving a released guard does not rearm it", "[week02][scope_guard]") {
    int calls = 0;
    {
        cppml::scope_guard guard([&] { ++calls; });
        guard.release();
        guard.release();
        auto next = std::move(guard);
    }
    REQUIRE(calls == 0);
}

TEST_CASE("throwing scope action preserves the exception being unwound", "[week02][scope_guard]") {
    int calls = 0;
    auto run = [&] {
        cppml::scope_guard guard([&] {
            ++calls;
            throw std::runtime_error("cleanup failed");
        });
        static_assert(std::is_nothrow_move_constructible_v<decltype(guard)>);
        throw std::logic_error("original");
    };

    REQUIRE_THROWS_AS(run(), std::logic_error);
    REQUIRE(calls == 1);
}

TEST_CASE("scope_guard copies when moving the action could throw", "[week02][scope_guard]") {
    struct action {
        int& calls;
        explicit action(int& calls) : calls(calls) {}
        action(const action&) = default;
        action(action&& other) : calls(other.calls) { throw std::runtime_error("unsafe move"); }
        void operator()() const { ++calls; }
    };

    int calls = 0;
    {
        action fn(calls);
        cppml::scope_guard guard(fn);
        static_assert(std::is_nothrow_move_constructible_v<decltype(guard)>);
        auto next = std::move(guard);
    }
    REQUIRE(calls == 1);
}
