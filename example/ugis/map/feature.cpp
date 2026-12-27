// Andrew Naplavkov

#include "feature.h"
#include <boat/geometry/raster.hpp>
#include <boat/gui/fetch.hpp>
#include <boat/gui/qt.hpp>
#include "db.h"
#include "tree/tree.h"
#include "viewport.h"

namespace gui = boat::gui;
namespace geo = boat::geometry;

namespace {

auto hit_test(QPoint cursor, QRect bounds, auto ll2px)
{
    auto area = QRect{cursor - QPoint{1, 1}, QSize{3, 3}} & bounds;
    auto center = cursor - area.topLeft();
    auto empty = QImage{area.size(), QImage::Format_Alpha8};
    empty.fill(0);
    return [=](auto const& ll, leaf const& l, bool partial) {
        auto px = ll2px(ll);
        if (!px)
            return std::pair{false, false};
        auto mask = empty;
        auto art = QPainter{&mask};
        art.setRenderHint(QPainter::Antialiasing);
        art.setOpacity(partial ? .25 : 1.);
        art.translate(-area.topLeft());
        art.setPen(l.pen());
        art.setBrush(l.brush());
        gui::draw_geometry(art)(*px);
        art.end();
        return std::pair{
            mask.constScanLine(center.y())[center.x()] != 0, mask != empty};
    };
}

std::shared_ptr<feature>
find_hit(std::vector<leaf> const& leaves, gui::layer_query q, auto const& test)
{
    auto cats = catalog_map{};
    auto nearby = std::shared_ptr<feature>{};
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
                    nearby = std::make_shared<feature>(std::move(geoms[j]), i);
                    nearby->attributes.columns = rs.columns;
                    nearby->attributes.rows.push_back(std::move(row));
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

}  // namespace

std::shared_ptr<feature> identify_feature(
    std::vector<leaf> const& leaves,
    QPoint cursor,
    viewport const& vp,
    std::shared_ptr<gui::caches::cache> cache,
    std::stop_token tok)
{
    auto const& [mid, res] = vp.view;
    auto ext = vp.extent;
    auto bounds = QRect{0, 0, ext.x(), ext.y()};
    if (!bounds.contains(cursor) || tok.stop_requested())
        return {};
    auto tf = geo::transformation(geo::ortho(mid));
    auto mat = geo::affine(ext, mid, tf, res);
    auto q = gui::layer_query{
        .cache = std::move(cache),
        .footprint = geo::geographic_interpolate(
            ext, mat, tf, res * boat::tile::half_size),
        .stop = tok};
    auto ll2px = geo::transform(geo::forward(tf), geo::backward(mat));
    auto op = geo::densify_and_clip(res, visible_domain(mid));
    return find_hit(leaves, std::move(q), hit_test(cursor, bounds, op(ll2px)));
}
