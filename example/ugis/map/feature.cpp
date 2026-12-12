// Andrew Naplavkov

#include "feature.h"
#include <boat/db/io.hpp>
#include <boat/geometry/raster.hpp>
#include <boat/gui/fetch.hpp>
#include <boat/gui/qt.hpp>
#include "db.h"
#include "tree/tree.h"
#include "viewport.h"

namespace gui = boat::gui;
namespace geo = boat::geometry;

static auto hit_test(QPoint cursor, QRect bounds, auto ll_to_px)
{
    auto area = QRect{cursor - QPoint{1, 1}, QSize{3, 3}} & bounds;
    auto center = cursor - area.topLeft();
    auto empty = QImage{area.size(), QImage::Format_Alpha8};
    empty.fill(0);
    return [=](auto const& ll, leaf const& l, bool partial) {
        auto xy = ll_to_px(ll);
        if (!xy)
            return std::pair{false, false};
        auto mask = empty;
        auto art = QPainter{&mask};
        art.setRenderHint(QPainter::Antialiasing);
        art.setOpacity(partial ? .25 : 1.);
        art.translate(-area.topLeft());
        art.setPen(l.pen());
        art.setBrush(l.brush());
        gui::draw_geometry(art)(*xy);
        art.end();
        return std::pair{
            mask.constScanLine(center.y())[center.x()] != 0, mask != empty};
    };
}

static std::optional<feature>
find_hit(std::vector<leaf> const& leaves, gui::layer_query q, auto const& test)
{
    auto cats = catalog_map{};
    auto nearby = std::optional<feature>{};
    for (auto [i, l] : std::views::enumerate(leaves))
        try {
            if (q.stop.stop_requested())
                return {};
            if (l.theme.layer.raster)
                continue;
            q.cache_key = l.cache_key;
            q.layer = l.theme.layer;
            q.catalog = [&] -> auto& { return get_catalog(cats, l.address); };
            for (auto var : gui::fetch(q)) {
                auto& [geoms, rs, partial] = std::get<gui::vector>(var);
                for (auto [j, row] : std::views::enumerate(rs.rows)) {
                    if (q.stop.stop_requested())
                        return {};
                    auto [exact, any] = test(geoms[j], l, partial);
                    if (!any || (nearby && !exact))
                        continue;
                    auto hit = boat::db::rowset{rs.columns};
                    hit.rows.push_back(std::move(row));
                    nearby = feature{
                        std::move(geoms[j]),
                        i,
                        QString::fromStdString(boat::concat(hit)).trimmed()};
                    if (exact)
                        return nearby;
                }
            }
        }
        catch (std::exception const& e) {
            qWarning("identify error: %s", e.what());
        }
    return nearby;
}

std::optional<feature> identify_feature(
    std::vector<leaf> const& leaves,
    QPoint cursor,
    viewport const& vp,
    std::shared_ptr<gui::caches::cache> cache,
    std::stop_token tok)
{
    auto const& [v, ext] = vp;
    auto bounds = QRect{0, 0, ext.x(), ext.y()};
    if (!bounds.contains(cursor) || tok.stop_requested())
        return {};
    auto crs = geo::ortho(v.center);
    auto tf = geo::transformation(crs);
    auto mat = geo::affine(ext, v.center, tf, v.resolution);
    auto q = gui::layer_query{
        .cache = std::move(cache),
        .footprint = geo::geographic_interpolate(
            ext, mat, crs, v.resolution * boat::tile::half_size),
        .stop = tok};
    auto ll_to_px =
        geo::densify_and_clip(v.resolution, visible_domain(v.center))(
            geo::transform(geo::forward(tf), geo::backward(mat)));
    return find_hit(
        leaves, std::move(q), hit_test(cursor, bounds, std::move(ll_to_px)));
}
