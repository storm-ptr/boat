// Andrew Naplavkov

#ifndef BOAT_GUI_FETCH_HPP
#define BOAT_GUI_FETCH_HPP

#include <boat/geometry/grid.hpp>
#include <boat/gui/describe.hpp>
#include <boat/gui/detail/tile.hpp>
#include <boat/gui/detail/vector.hpp>

namespace boat::gui {

struct layer_query {
    std::shared_ptr<caches::cache> cache;
    size_t cache_key;
    db::layer layer;
    catalog_getter catalog;
    geometry::geographic::grid footprint;
    int limit = 512;
    std::stop_token stop;
};

namespace detail {

namespace geo = geometry;

inline std::generator<variant> vectors(layer_query const& q)
{
    namespace bgi = boost::geometry::index;
    auto tbl = get_table(q.cache.get(), q.cache_key, q.layer, q.catalog);
    auto& col = q.layer.column_name;
    auto rq = db::bbox{.layer_column = col, .limit = q.limit};
    for (auto& c : tbl.columns)
        if (!c.kind.empty() && c.column_name != col)
            rq.select_list.push_back(c.column_name);
    rq.select_list.push_back(col);
    auto& fld = db::find(tbl.columns, col);
    auto tf = geo::make<geo::srs::transformation<>>(fld.epsg, fld.proj4);
    auto xy2ll = geo::transform(geo::backward(tf));
    auto seen = feature_rows{};
    auto done = bgi::rtree<geo::cartesian::box, bgi::rstar<4>>{};
    for (auto& box : geo::make_boxes(q.footprint, tf)) {
        if (q.stop.stop_requested())
            co_return;
        if (done.qbegin(bgi::contains(box)) != done.qend())
            continue;
        auto a = box.min_corner(), b = box.max_corner();
        auto key = std::tuple{q.cache_key, a.x(), a.y(), b.x(), b.y(), q.limit};
        auto read = [&] {
            rq.bounds = box;
            auto rs = q.catalog().select(tbl, rq, q.stop);
            if (q.stop.stop_requested())
                return vector{};
            return to_vector(std::move(rs), rq, xy2ll);
        };
        auto vec = get_or_invoke(q.cache.get(), key, q.stop, read);
        remove_seen(vec, seen);
        if (!vec.partial) {
            done.insert(box);
            seen.insert(vec.attributes.rows.begin(), vec.attributes.rows.end());
        }
        if (!vec.geoms.empty() && !q.stop.stop_requested())
            co_yield std::move(vec);
    }
}

inline std::generator<variant> rasters(layer_query const& q)
{
    auto& grid = q.footprint;
    if (grid.empty())
        co_return;
    auto r = get_raster(q.cache.get(), q.cache_key, q.layer, q.catalog);
    auto meters = std::next(grid.begin(), grid.size() > 1)->first;
    auto mat = affine(r);
    auto crs = geo::make<decltype(raster::crs)>(r.epsg, r.proj4);
    auto tf =
        std::visit([](auto const& v) { return geo::transformation(v); }, crs);
    auto uncached = std::vector<tile>{};
    for (auto& t : tiles(grid.begin()->second, meters, r.extent, mat, tf)) {
        auto any =
            q.cache ? q.cache->get(std::pair{q.cache_key, t}) : std::any{};
        if (!any.has_value()) {
            uncached.push_back(t);
            continue;
        }
        co_yield raster{
            std::any_cast<decltype(raster::rgba)>(std::move(any)),
            mat * t.affine(r.extent),
            crs};
    }
    if (uncached.empty() || q.stop.stop_requested())
        co_return;
    for (auto [t, img] : q.catalog().read(r, std::move(uncached))) {
        auto rgba = gil::to<decltype(raster::rgba)>(const_view(img));
        if (q.cache)
            q.cache->put(std::pair{q.cache_key, t}, rgba);
        co_yield raster{std::move(rgba), mat * t.affine(r.extent), crs};
        if (q.stop.stop_requested())
            co_return;
    }
}

}  // namespace detail

inline std::generator<variant> fetch(layer_query const& q)
{
    return q.layer.raster ? detail::rasters(q) : detail::vectors(q);
}

}  // namespace boat::gui

#endif  // BOAT_GUI_FETCH_HPP
