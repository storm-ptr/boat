// Andrew Naplavkov

#include <QDebug>
#include <boat/db/io.hpp>
#include <boat/gui/describe.hpp>
#include <boat/gui/qt.hpp>
#include "db.h"
#include "feature.h"
#include "tree.h"
#include "viewport.h"

namespace db = boat::db;
namespace geo = boat::geometry;
using box = geo::geographic::box;

namespace {

auto hit_test(QRectF area, leaf const& lyr, auto const& fwd)
{
    auto empty = QImage{area.size().toSize(), QImage::Format_Alpha8};
    empty.fill(0);
    return [&, area, empty](auto const& ll) {
        auto xy = fwd(ll);
        if (!xy)
            return false;
        auto mask = empty;
        auto art = QPainter{&mask};
        art.setRenderHint(QPainter::Antialiasing);
        art.translate(-area.topLeft());
        art.setPen(lyr.pen);
        art.setBrush(lyr.brush);
        boat::gui::draw_geometry(art)(*xy);
        art.end();
        return mask != empty;
    };
}

auto footprint(QRectF area, double width)
{
    auto pad = std::max<>(1., width);
    area.adjust(-pad, -pad, pad, pad);
    return geo::box_interpolate(
        box{{area.left(), area.top()}, {area.right(), area.bottom()}}, 2, 0);
}

std::optional<feature> find_in_layer(
    catalog_map& cats,
    boat::gui::caches::cache* cache,
    int limit,
    ptrdiff_t i,
    leaf const& lyr,
    auto ll,
    auto const& match,
    std::stop_token tok)
{
    auto cat = [&] -> auto& { return get_catalog(cats, lyr.address); };
    auto tbl = boat::gui::get_table(cache, lyr.cache_key, lyr.layer, cat);
    auto& col = lyr.layer.column_name;
    auto& fld = db::find(tbl.columns, col);
    auto tf = geo::transformation(geo::make_srs_variant(fld.epsg, fld.proj4));
    auto fwd = geo::transform(geo::forward(tf));
    auto inv = geo::transform(geo::backward(tf));
    auto rq = db::bbox{.layer_column = col, .limit = limit};
    for (auto& c : tbl.columns)
        if (!c.kind.empty())
            rq.select_list.push_back(c.column_name);
    auto boxes = geo::split_at_antimeridian(return_envelope<box>(ll));
    for (auto& part : boxes) {
        if (boxes.size() > 1)
            ll = geo::box_interpolate(part, 2, 0);
        auto xy = fwd(std::move(ll));
        if (tok.stop_requested())
            return {};
        if (!xy)
            continue;
        rq.bounds = geo::cartesian_envelope(*xy);
        auto rs = db::rowset{cat().select(tbl, rq, tok)};
        auto idx = std::ranges::find(rs.columns, col) - rs.columns.begin();
        if (idx == std::ssize(rs.columns))
            continue;
        for (auto& row : rs.rows) {
            if (tok.stop_requested())
                return {};
            if (idx >= std::ssize(row) ||
                !std::holds_alternative<boat::blob>(row[idx]))
                continue;
            auto geom = inv(db::get<geo::geographic::variant>(row[idx]));
            if (!geom || !match(*geom))
                continue;
            rs.rows.front().swap(row);
            rs.rows.resize(1);
            auto text = QString::fromStdString(boat::concat(rs)).trimmed();
            return feature{std::move(*geom), i, std::move(text)};
        }
    }
    return {};
}

}  // namespace

std::optional<feature> identify_feature(
    std::vector<leaf> const& layers,
    QPointF cursor,
    viewport const& vp,
    boat::gui::caches::cache* cache,
    int query_limit,
    std::stop_token tok)
{
    if (tok.stop_requested() || query_limit <= 0)
        return {};
    auto const& [v, ext] = vp;
    auto tf = geo::transformation(geo::ortho(v.center));
    auto mat = geo::affine(ext, v.center, v.resolution, tf);
    auto fwd = geo::transform(geo::forward(tf), geo::backward(mat));
    auto inv = geo::transform(geo::forward(mat), geo::backward(tf));
    auto cats = catalog_map{};
    auto pixel = QRectF{cursor, QSizeF{1, 1}};
    for (auto area : {pixel, pixel.adjusted(-1, -1, 1, 1)}) {
        area &= QRect{0, 0, ext.x(), ext.y()};
        for (auto [i, lyr] : std::views::enumerate(layers))
            try {
                if (tok.stop_requested())
                    return {};
                if (lyr.layer.raster)
                    continue;
                auto ll = inv(footprint(area, lyr.pen.widthF()));
                if (!ll)
                    continue;
                auto hit = find_in_layer(
                    cats,
                    cache,
                    query_limit,
                    i,
                    lyr,
                    std::move(*ll),
                    hit_test(area, lyr, fwd),
                    tok);
                if (hit)
                    return hit;
            }
            catch (std::exception const& e) {
                qWarning() << "identify error:" << e.what();
            }
    }
    return {};
}
