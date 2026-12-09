// Andrew Naplavkov

#ifndef BOAT_GEOMETRY_ALGORITHM_HPP
#define BOAT_GEOMETRY_ALGORITHM_HPP

#include <boat/geometry/utility.hpp>
#include <boost/geometry.hpp>
#include <optional>

namespace boat::geometry {

template <box T>
multi_point auto
box_interpolate(T const& mbr, size_t edge_points, size_t area_points)
{
    auto ret = typename d2_t<T>::multi_point{};
    for (auto edge : boost::geometry::box_view{mbr} | std::views::pairwise) {
        auto a = std::get<0>(edge), b = std::get<1>(edge);
        for (auto i : std::views::iota(0uz, edge_points)) {
            auto t = double(i) / edge_points;
            ret.emplace_back(
                std::lerp(a.x(), b.x(), t), std::lerp(a.y(), b.y(), t));
        }
    }
    auto a = mbr.min_corner(), b = mbr.max_corner();
    for (auto i : std::views::iota(0uz, area_points))
        ret.emplace_back(
            std::lerp(a.x(), b.x(), frac(i * numbers::inv_phi)),
            std::lerp(a.y(), b.y(), (i + .5) / area_points));
    return ret;
}

constexpr auto cartesian_envelope = [](tagged auto const& geom) {
    return boost::geometry::return_envelope<cartesian::box>(
        geom, boost::geometry::strategy::envelope::cartesian<>{});
};

inline auto buffer(double distance, size_t num_points)
{
    return [=]<single T>(T const& geom) -> polygon auto {
        namespace bg = boost::geometry;
        namespace sb = bg::strategy::buffer;
        using point_circle = std::conditional_t<
            std::same_as<bg::cs_tag_t<T>, bg::geographic_tag>,
            sb::geographic_point_circle<>,
            sb::point_circle>;
        auto out = typename d2_t<T>::multi_polygon{};
        bg::buffer(
            geom,
            out,
            sb::distance_symmetric{distance},
            sb::side_straight{},
            sb::join_round{num_points},
            sb::end_round{num_points},
            point_circle{num_points});
        return std::move(out.at(0));
    };
}

/// Collections skip failures and succeed if nonempty.
template <tagged T1, same_tag<T1> T2>
bool transform(T1 const& a, T2& b, auto const& strategy)
{
    if constexpr (single<T1>)
        return boost::geometry::transform(a, b = {}, strategy);
    else if constexpr (multi<T1>) {
        b = {};
        for (auto const& v : a)
            if (!geometry::transform(v, b.emplace_back(), strategy))
                b.pop_back();
        return !b.empty();
    }
    else {
        auto vis = [&]<class T>(T const& v) {
            return geometry::transform(
                v, b.template emplace<variant_index_v<T>>(), strategy);
        };
        return std::visit(vis, a);
    }
}

/// Returns std::nullopt if none succeed.
auto transform(auto const&... strategies)
{
    return [strategy = pipeline(strategies...)]<tagged T>(T const& a) {
        auto b = std::make_optional<T>();
        if (!geometry::transform(a, *b, strategy))
            b.reset();
        return b;
    };
}

}  // namespace boat::geometry

#endif  // BOAT_GEOMETRY_ALGORITHM_HPP
