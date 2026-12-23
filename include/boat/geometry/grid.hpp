// Andrew Naplavkov

#ifndef BOAT_GEOMETRY_GRID_HPP
#define BOAT_GEOMETRY_GRID_HPP

#include <boat/geometry/detail/fibonacci.hpp>
#include <boat/geometry/srs.hpp>

namespace boat::geometry {

/// Samples a fixed grid.
geographic::grid geographic_interpolate(
    raster::point ext,
    matrix const& mat,
    srs_spec auto const& crs,
    double meters)
{
    auto px_to_ll = transform(forward(mat), backward(transformation(crs)));
    auto x = ext.x() * .5, y = ext.y() * .5;
    auto px = px_to_ll(geographic::segment{{x, y}, {x + 1., y + 1.}});
    if (!px)
        return {};
    auto area = 1LL * ext.x() * ext.y();
    auto n = size_t(area * .5 * std::pow(length(*px) / meters, 2)) + 1;
    auto mbr = geographic::box{{}, geographic{}(ext)};
    auto points = px_to_ll(
        transform_policy::skip,
        box_interpolate(mbr, size_t(2 * std::sqrt(n)) + 1, n));
    if (!points)
        return {};
    auto ret = geographic::grid{};
    for (auto fib : fibonacci_levels) {
        auto step = fib.step();
        if (step < meters * numbers::inv_sqrt_2)
            break;
        auto pred = [&](auto& ll) { return distance(ll, *points) <= step; };
        auto indices = std::unordered_set<size_t>{};
        for (auto& p : *points)
            for (auto i : fib.nearests(p, pred)) {
                if (!indices.insert(i).second)
                    break;
                ret[step].push_back(fib[i]);
            }
    }
    return ret;
}

namespace detail {

inline std::vector<geographic::box> split_at_antimeridian(
    geographic::box const& box)
{
    auto a = box.min_corner(), b = box.max_corner();
    if (a.x() >= -180. && b.x() <= 180.)
        return {box};
    a.x(std::remainder(a.x(), 360.));
    b.x(std::remainder(b.x(), 360.));
    return {{a, {180., b.y()}}, {{-180., a.y()}, b}};
}

}  // namespace detail

/// Boxes use crs coordinates; footprint keys are spacings in metres.
/// Splits at the antimeridian and skips boxes touching the poles.
std::vector<cartesian::box> make_boxes(
    geographic::grid const& footprint,
    srs_spec auto const& crs)
{
    auto ret = std::vector<cartesian::box>{};
    auto fwd = transform(forward(transformation(crs)));
    auto add = [&](geographic::box const& ll) {
        auto a = ll.min_corner(), b = ll.max_corner();
        if (a.y() <= -90. || b.y() >= 90.)
            return;
        for (auto& v : detail::split_at_antimeridian(ll))
            if (auto xy = fwd(transform_policy::skip, box_interpolate(v, 2, 0)))
                ret.push_back(cartesian_envelope(*xy));
    };
    for (auto& lvl : footprint | std::views::reverse) {
        auto d = lvl.first * numbers::inv_sqrt_2;
        if (d >= numbers::earth::sqrt_area / 4)
            continue;
        for (auto& p : lvl.second) {
            auto x = p.x(), y = p.y();
            auto dx = d * meter(y), dy = d * meter();
            add({{x - dx, y - dy}, {x + dx, y + dy}});
        }
    }
    return ret;
}

}  // namespace boat::geometry

#endif  // BOAT_GEOMETRY_GRID_HPP
