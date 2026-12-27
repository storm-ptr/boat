// Andrew Naplavkov

#ifndef BOAT_GUI_VECTOR_HPP
#define BOAT_GUI_VECTOR_HPP

#include <boat/db/meta.hpp>
#include <boat/gui/variant.hpp>
#include <boost/unordered/unordered_flat_set.hpp>

namespace boat::gui {

using feature_rows = boost::unordered_flat_set<db::row>;

inline void remove_seen(vector& v, feature_rows const& seen)
{
    auto& rows = v.attributes.rows;
    auto items = std::views::zip(rows, v.geoms);
    auto tail = std::ranges::remove_if(items, [&](auto const& item) {
        return seen.contains(std::get<0>(item));
    });
    auto size = tail.begin() - items.begin();
    rows.resize(size);
    v.geoms.resize(size);
}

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
    auto [x, y, w, h] = geo::xywh(box);
    auto mid = bg::return_centroid<geo::cartesian::point>(box);
    auto cell = [&](double delta, double span) {
        return int(std::clamp(side * delta / span, 0., side - 1.));
    };
    for (auto i : ids) {
        auto& geom = geoms[i];
        double best = INFINITY;
        auto p = mid;
        auto fn = [&](auto&& v) {
            auto q = geo::cartesian{}(v);
            if (auto d = bg::comparable_distance(q, mid); d < best) {
                best = d;
                p = q;
            }
        };
        geo::visitor([&](geo::single auto&& v) { bg::for_each_point(v, fn); })(
            geom);
        if (best < INFINITY) {
            auto& winner = ret[cell(p.y() - y, h) * side + cell(p.x() - x, w)];
            if (winner < 0 ||
                bg::num_points(geom) > bg::num_points(geoms[winner]))
                winner = i;
        }
    }
    std::erase(ret, -1);
    return ret;
}

vector to_vector(db::rowset rs, db::bbox const& rq, auto const& xy2ll)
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
        if (auto g = xy2ll(std::move(geoms[i]))) {
            ret.geoms.push_back(std::move(*g));
            ret.attributes.rows.push_back(std::move(rs.rows[i]));
        }
    return ret;
}

}  // namespace boat::gui

#endif  // BOAT_GUI_VECTOR_HPP
