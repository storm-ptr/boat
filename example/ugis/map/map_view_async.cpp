// Andrew Naplavkov

#include <QDebug>
#include <boat/db/io.hpp>
#include <boat/geometry/raster.hpp>
#include <boat/gui/fetch.hpp>
#include <boat/gui/qt.hpp>
#include "db.h"
#include "feature.h"
#include "map_view.h"
#include "tree/tree.h"

namespace geo = boat::geometry;
using point = geographic::point;

namespace {

std::optional<point> any_lonlat(leaf const& l, std::stop_token tok)
{
    if (tok.stop_requested())
        return {};
    auto& lyr = l.theme.layer;
    auto cat = make_catalog(l.address);
    if (lyr.raster) {
        auto rast = cat->get_raster(lyr);
        auto tf = geo::make<geo::srs::transformation<>>(rast.epsg, rast.proj4);
        return geo::transform(geo::forward(affine(rast)), geo::backward(tf))(
            point{rast.extent.x() * .5, rast.extent.y() * .5});
    }
    auto tbl = cat->get_table(lyr.schema_name, lyr.table_name);
    auto& col = lyr.column_name;
    auto it =
        std::ranges::find(tbl.columns, col, &boat::db::column::column_name);
    if (it == tbl.columns.end() || tok.stop_requested())
        return {};
    auto tf = geo::make<geo::srs::transformation<>>(it->epsg, it->proj4);
    auto rs =
        cat->select(tbl, boat::db::page{.select_list = {col}, .limit = 1}, tok);
    if (rs.empty() || !std::holds_alternative<boat::blob>(rs.value()))
        return {};
    auto p = last_point(boat::db::get<geographic::variant>(rs.value()));
    return p.and_then(geo::transform(geo::backward(tf)));
}

void draw_layers(
    QPainter& art,
    std::vector<leaf> const& leaves,
    boat::gui::layer_query q,
    auto const& drw)
{
    auto cats = catalog_map{};
    art.setRenderHint(QPainter::Antialiasing);
    art.setCompositionMode(QPainter::CompositionMode_Darken);
    for (auto& l : leaves)
        try {
            if (q.stop.stop_requested())
                return;
            art.setPen(l.pen());
            art.setBrush(l.brush());
            q.cache_key = l.cache_key;
            q.layer = l.theme.layer;
            q.catalog = [&] -> auto& { return get_catalog(cats, l.address); };
            for (auto var : fetch(q)) {
                if (q.stop.stop_requested())
                    return;
                auto vec = std::get_if<boat::gui::vector>(&var);
                art.setOpacity(vec && vec->partial ? .25 : 1.);
                std::visit(drw, var);
            }
        }
        catch (std::exception const& e) {
            qWarning() << "draw error:" << e.what();
        }
}

}  // namespace

void map_view::identify(QPoint cursor, viewport vp)
{
    clear_identify();
    watch_task(query_tasks_.run([=, this, leaves = leaves_](auto tok) {
        auto hit = identify_feature(leaves, cursor, vp, cache_, tok);
        if (hit && !tok.stop_requested()) {
            auto& [geom, i, attrs, label, text] = *hit;
            correct_geometry(geom);
            label = (leaves[i].name() + "  " + geometry_text(geom)).trimmed();
            text = QString::fromStdString(boat::concat(attrs)).trimmed();
        }
        post(this, [this, tok, hit = std::move(hit)] mutable {
            if (tok.stop_requested())
                return;
            set_feature(std::move(hit));
            panel()->show();
        });
    }));
}

void map_view::locate(leaf l)
{
    query_tasks_.request_stop();
    watch_task(query_tasks_.run([this, l = std::move(l)](auto tok) {
        post(this, [this, tok, mid = any_lonlat(l, tok)] {
            if (!tok.stop_requested() && mid)
                center_on(*mid);
        });
    }));
}

void map_view::locate(variant const& geom)
{
    if (auto p = last_point(geom))
        center_on(*p);
}

void map_view::log_cache_stats()
{
    auto summary = [](size_t n, size_t misses) {
        auto rate = n ? QString::asprintf("%.1f%%", 100. * misses / n) : "n/a";
        return QString{"%1/%2 (%3)"}.arg(misses).arg(n).arg(rate);
    };
    auto [n, m] = cache_->stats();
    auto [prev_n, prev_m] = std::exchange(last_cache_report_, {n, m});
    qInfo().noquote() << "cache misses/requests | total:" << summary(n, m)
                      << "| since last:" << summary(n - prev_n, m - prev_m);
}

void map_view::redraw()
{
    auto [view, ext] = this->view();
    if (ext.x() <= 0 || ext.y() <= 0)
        return;
    watch_task(render_tasks_.run([=, this, leaves = leaves_](auto tok) {
        if (tok.stop_requested())
            return;
        auto crs = geo::ortho(view.center);
        auto tf = geo::transformation(crs);
        auto mat = geo::affine(ext, view.center, tf, view.resolution);
        auto q = boat::gui::layer_query{
            .cache = cache_,
            .footprint = geo::geographic_interpolate(
                ext, mat, tf, view.resolution * boat::tile::half_size),
            .stop = tok};
        auto img = QImage{ext.x(), ext.y(), QImage::Format_RGBA8888};
        img.fill(Qt::white);
        auto art = QPainter{&img};
        auto drw = boat::gui::draw_variant(
            std::execution::seq,
            art,
            mat,
            crs,
            geo::densify_and_clip(
                view.resolution, visible_domain(view.center)));
        draw_layers(art, leaves, std::move(q), drw);
        if (tok.stop_requested())
            return;
        art.end();
        post(this, [=, this, img = std::move(img)] mutable {
            if (tok.stop_requested())
                return;
            img_ = std::move(img);
            img_view_ = view;
            update();
        });
    }));
}
