// Andrew Naplavkov

#ifndef BOAT_GEOMETRY_ALGORITHM_HPP
#define BOAT_GEOMETRY_ALGORITHM_HPP

#include <boat/geometry/utility.hpp>
#include <boost/geometry.hpp>
#include <optional>

namespace boat::geometry {

template <box T>
d2_t<T>::multi_point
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

enum class transform_policy { stop, skip };

template <tagged T1, same_tag<T1> T2, class Strategy>
bool transform(
    transform_policy policy,
    T1 const& geom1,
    T2& geom2,
    Strategy const& strategy)
{
    if constexpr (single<T1>)
        return boost::geometry::transform(geom1, geom2 = {}, strategy);
    else if constexpr (multi<T1>) {
        geom2 = {};
        for (auto const& v : geom1)
            if (!transform(policy, v, geom2.emplace_back(), strategy)) {
                if (policy == transform_policy::stop)
                    return false;
                geom2.pop_back();
            }
        return !geom2.empty();
    }
    else
        return std::visit(
            [&]<class T>(T const& v) {
                return transform(
                    policy,
                    v,
                    geom2.template emplace<variant_index_v<T>>(),
                    strategy);
            },
            geom1);
}

template <tagged T1, same_tag<T1> T2, class Strategy>
bool transform(T1 const& geom1, T2& geom2, Strategy const& strategy)
{
    return transform(transform_policy::stop, geom1, geom2, strategy);
}

auto transform(auto const&... strategies)
{
    return overloaded{
        [strategy = pipeline(strategies...)]<tagged T>(
            transform_policy policy, T const& geom) {
            auto ret = std::make_optional<T>();
            if (!transform(policy, geom, *ret, strategy))
                ret.reset();
            return ret;
        },
        [](this auto&& self, tagged auto const& geom) {
            return self(transform_policy::stop, geom);
        }};
}

}  // namespace boat::geometry

#endif  // BOAT_GEOMETRY_ALGORITHM_HPP
