// Andrew Naplavkov

#ifndef BOAT_GEOMETRY_UTILITY_HPP
#define BOAT_GEOMETRY_UTILITY_HPP

#include <boat/detail/numbers.hpp>
#include <boat/geometry/geometries.hpp>
#include <tuple>
#include <utility>

namespace boat::geometry {

/// Applies strategies to a point left to right.
auto pipeline(auto const& head, auto const&... tail)
{
    auto fn = [=](auto const& a, auto& b) {
        return (head.apply(a, b) && ... && tail.apply(std::exchange(b, {}), b));
    };
    struct strategy {
        decltype(fn) apply;
    };
    return strategy{std::move(fn)};
}

/// Degrees per meter of latitude, or longitude at a given latitude.
constexpr auto meter = overloaded{
    [] { return numbers::radian / numbers::earth::mean_radius; },
    [](this auto&& self, double lat) {
        auto den = std::cos(lat * numbers::degree);
        return den ? self() / den : 0.;
    }};

auto visitor(auto... fn)
{
    return overloaded{
        fn...,
        [](this auto&& self, multi auto&& v) -> void {
            std::ranges::for_each(v, self);
        },
        [](this auto&& self, dynamic auto&& v) -> void {
            std::visit(self, v);
        }};
}

/// Wraps at the poles and antimeridian.
inline geographic::point wrap(geographic::point const& p)
{
    auto [y, reflected] = reflect(p.y(), -90., 90.);
    return {boat::wrap(p.x() + 180 * reflected, -180., 180.), y};
}

inline geographic::point
add_meters(geographic::point const& p, double east, double north)
{
    return wrap({p.x() + east * meter(p.y()), p.y() + north * meter()});
}

constexpr auto xywh = [](box auto const& v) {
    auto a = v.min_corner(), b = v.max_corner();
    return std::tuple{a.x(), a.y(), b.x() - a.x(), b.y() - a.y()};
};

}  // namespace boat::geometry

#endif  // BOAT_GEOMETRY_UTILITY_HPP
