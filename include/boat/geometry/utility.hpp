// Andrew Naplavkov

#ifndef BOAT_GEOMETRY_UTILITY_HPP
#define BOAT_GEOMETRY_UTILITY_HPP

#include <boat/detail/numbers.hpp>
#include <boat/geometry/model.hpp>
#include <tuple>
#include <utility>

namespace boat::geometry {

/// Joins homogeneous parts without checking topological validity.
template <tagged T>
    requires std::same_as<T, typename d2_t<T>::geometry_collection>
d2_t<T>::variant join(T const& geoms)
{
    if (geoms.size() == 1)
        return geoms.front();
    auto geom = typename d2_t<T>::variant{};
    auto collect = [&]<multi U>(U out) {
        using part = typename U::value_type;
        auto is_part = [](auto& v) { return std::holds_alternative<part>(v); };
        if (!std::ranges::all_of(geoms, is_part))
            return false;
        out.reserve(geoms.size());
        for (auto& v : geoms)
            out.push_back(std::get<part>(v));
        geom = std::move(out);
        return true;
    };
    if (!geoms.empty() && (collect(typename d2_t<T>::multi_point{}) ||
                           collect(typename d2_t<T>::multi_linestring{}) ||
                           collect(typename d2_t<T>::multi_polygon{})))
        return geom;
    return geoms;
}

/// Degrees per meter of latitude, or longitude at a given latitude.
constexpr auto meter = overloaded{
    [] { return numbers::radian / numbers::earth::mean_radius; },
    [](this auto&& self, double lat) {
        auto den = std::cos(lat * numbers::degree);
        return den ? self() / den : 0.;
    }};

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

template <ogc T>
d2_t<T>::geometry_collection split(T const& geom)
{
    auto ret = typename d2_t<T>::geometry_collection{};
    visitor([&](single auto const& v) { ret.emplace_back(v); })(geom);
    return ret;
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
