#pragma once

#include <concepts>
#include <type_traits>
#include <utility>

namespace cppml {

template <class R, class D>
    requires std::is_object_v<R> && std::destructible<R> && std::is_nothrow_move_constructible_v<R> &&
             std::is_object_v<D> && std::move_constructible<D> &&
             requires(D& deleter, R& resource) { deleter(resource); }
class unique_resource {
public:
    // Bind the arguments without consuming the handle before the deleter is ready.
    template <class Resource, class Deleter>
        requires std::constructible_from<R, Resource> && std::constructible_from<D, Deleter>
    unique_resource(Resource&& resource, Deleter&& deleter) noexcept(
        std::is_nothrow_constructible_v<R, Resource> && std::is_nothrow_constructible_v<D, Deleter>)
        : deleter_(std::forward<Deleter>(deleter)), resource_(std::forward<Resource>(resource)) {}

    unique_resource(const unique_resource&) = delete;
    unique_resource& operator=(const unique_resource&) = delete;

    unique_resource(unique_resource&& other) noexcept(
        std::is_nothrow_move_constructible_v<D> || std::is_nothrow_copy_constructible_v<D>)
        : deleter_(std::move_if_noexcept(other.deleter_)), resource_(std::move(other.resource_)),
          active_(std::exchange(other.active_, false)) {}

    unique_resource& operator=(unique_resource&&) = delete;

    ~unique_resource() noexcept {
        try {
            reset();
        } catch (...) {
            // Destruction must preserve any exception already in flight.
        }
    }

    [[nodiscard]] R& get() noexcept { return resource_; }
    [[nodiscard]] const R& get() const noexcept { return resource_; }

    void reset() {
        if (std::exchange(active_, false)) {
            deleter_(resource_);
        }
    }

private:
    // Member order matters. A failed deleter transfer must leave the source
    // callable. Once it succeeds, moving the handle and disarming cannot throw.
    D deleter_;
    R resource_;
    bool active_ = true;
};

template <class R, class D>
unique_resource(R, D) -> unique_resource<R, D>;

}
