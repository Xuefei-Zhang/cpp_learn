#pragma once

#include <concepts>
#include <type_traits>
#include <utility>

namespace cppml {

template <class F>
    requires std::is_object_v<F> && std::move_constructible<F> && std::invocable<F&>
class scope_guard {
    static constexpr bool nothrow_transfer =
        std::is_nothrow_move_constructible_v<F> || std::is_nothrow_copy_constructible_v<F>;

public:
    explicit scope_guard(F fn) noexcept(nothrow_transfer)
        : fn_(std::move_if_noexcept(fn)) {}

    scope_guard(const scope_guard&) = delete;
    scope_guard& operator=(const scope_guard&) = delete;

    // A move-only action that throws on transfer must leave the source callable.
    scope_guard(scope_guard&& other) noexcept(nothrow_transfer)
        : fn_(std::move_if_noexcept(other.fn_)), active_(std::exchange(other.active_, false)) {}

    scope_guard& operator=(scope_guard&&) = delete;

    ~scope_guard() noexcept {
        if (!active_) {
            return;
        }

        try {
            fn_();
        } catch (...) {
            // Destruction must preserve any exception already in flight.
        }
    }

    void release() noexcept { active_ = false; }

private:
    F fn_;
    bool active_ = true;
};

template <class F>
scope_guard(F) -> scope_guard<F>;

}
