// Andrew Naplavkov

#ifndef BOAT_GUI_VECTOR_HPP
#define BOAT_GUI_VECTOR_HPP

#include <boat/db/meta.hpp>
#include <boat/gui/variant.hpp>

namespace boat::gui {

inline std::vector<ptrdiff_t> sample(
    geometry::geographic::geometry_collection const& geoms,
    geometry::cartesian::box const& box,
    int limit)
{
    namespace bg = boost::geometry;
    namespace geo = geometry;
    auto ids = std::views::iota(ptrdiff_t{}, std::ssize(geoms));
    if (limit <= 0)
        return ids | std::ranges::to<std::vector>();
    auto side = size_t(std::sqrt(2. * limit));
    auto ret = std::vector<ptrdiff_t>(side * side, -1);
    auto a = box.min_corner(), b = box.max_corner();
    auto mid = bg::return_centroid<geo::cartesian::point>(box);
    auto cell = [&](auto v, auto lo, auto hi) {
        return int(std::clamp(side * (v - lo) / (hi - lo), 0., side - 1.));
    };
    for (auto i : ids) {
        auto& geom = geoms[i];
        double best = INFINITY;
        auto p = mid;
        auto fn = [&](auto&& v) {
            auto q = geo::cartesian{}(v);
            auto d = bg::comparable_distance(q, mid);
            if (d < best) {
                best = d;
                p = q;
            }
        };
        geo::visitor([&](geo::single auto&& v) { bg::for_each_point(v, fn); })(
            geom);
        if (best < INFINITY) {
            auto& winner = ret
                [cell(p.y(), a.y(), b.y()) * side + cell(p.x(), a.x(), b.x())];
            if (winner < 0 ||
                bg::num_points(geom) > bg::num_points(geoms[winner]))
                winner = i;
        }
    }
    std::erase(ret, -1);
    return ret;
}

vector to_vector(db::rowset rs, db::bbox const& rq, auto const& inv)
{
    auto ret = vector{.partial = std::ssize(rs.rows) >= rq.limit};
    ret.attributes.columns = std::move(rs.columns);
    std::erase_if(rs.rows, [](auto const& row) {
        return row.empty() || !std::holds_alternative<blob>(row.back());
    });
    auto geoms = geometry::geographic::geometry_collection{};
    for (auto& row : rs.rows)
        geoms.push_back(db::get<geometry::geographic::variant>(row.back()));
    for (auto i : sample(geoms, rq.bounds, ret.partial ? rq.limit : 0))
        if (auto g = inv(std::move(geoms[i]))) {
            ret.geoms.push_back(std::move(*g));
            ret.attributes.rows.push_back(std::move(rs.rows[i]));
        }
    return ret;
}

}  // namespace boat::gui

#endif  // BOAT_GUI_VECTOR_HPP
