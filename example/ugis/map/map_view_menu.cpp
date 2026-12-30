// Andrew Naplavkov

#include <QClipboard>
#include <QContextMenuEvent>
#include <QGuiApplication>
#include <QInputDialog>
#include <QMenu>
#include <boat/geometry/utility.hpp>
#include <boost/geometry/algorithms/covered_by.hpp>
#include <boost/geometry/algorithms/equals.hpp>
#include <boost/geometry/io/wkt/write.hpp>
#include <limits>
#include "dialogs.h"
#include "feature.h"
#include "map_view.h"
#include "tree/tree.h"

namespace geo = boat::geometry;

using collection = geographic::geometry_collection;
using linestring = geographic::linestring;
using point = geographic::point;
using polygon = geographic::polygon;

namespace {

void append(collection& coll, point p)
{
    if (auto start = std::get_if<point>(&coll.back()))
        coll.back() = linestring{*start, p};
    else
        std::get<linestring>(coll.back()).push_back(p);
}

void close_ring(collection& coll, bool hole)
{
    auto ls = std::get<linestring>(std::move(coll.back()));
    coll.pop_back();
    if (!hole)
        coll.emplace_back(polygon{});
    auto& pg = std::get<polygon>(coll.back());
    auto& ring = hole ? pg.inners().emplace_back() : pg.outer();
    if (!boost::geometry::equals(ls.front(), ls.back()))
        ring.push_back(ls.back());
    ring.append_range(ls);
}

void copy_wkt(geographic::variant const& geom)
{
    auto wkt = boost::geometry::to_wkt(
        geom, std::numeric_limits<double>::max_digits10);
    QGuiApplication::clipboard()->setText(QString::fromStdString(wkt));
}

void remove_last_point(collection& coll)
{
    auto& v = coll.back();
    if (auto ls = std::get_if<linestring>(&v)) {
        ls->pop_back();
        if (ls->size() == 1)
            v = point{ls->front()};
    }
    else if (auto pg = std::get_if<polygon>(&v)) {
        auto& holes = pg->inners();
        auto& ring = holes.empty() ? pg->outer() : holes.back();
        auto open = linestring{ring.begin() + 1, ring.end() - 1};
        if (holes.empty())
            coll.pop_back();
        else
            holes.pop_back();
        coll.emplace_back(std::move(open));
    }
    else
        coll.pop_back();
}

}  // namespace

void map_view::contextMenuEvent(QContextMenuEvent* event)
{
    auto menu = QMenu{this};
    auto add = [&](auto name, auto fn) { menu.addAction(name, this, fn); };
    auto pos = event->pos();
    auto p = point_at(pos);
    if (p)
        add("copy longitude, latitude", [p = *p] {
            QGuiApplication::clipboard()->setText(
                QString::asprintf("%.6f, %.6f", p.x(), p.y()));
        });
    if (p && std::ranges::any_of(
                 leaves_, [](auto& l) { return !l.theme.layer.raster; }))
        add("identify feature",
            [this, pos, vp = view()] { identify(pos, vp); });
    add("locate by longitude, latitude", [this] {
        auto text =
            QInputDialog::getText(this, "locate", "longitude, latitude");
        if (auto center = parse_coordinates(text))
            center_on(*center);
    });
    if (auto hit = hit_) {
        menu.addSeparator();
        add("copy selection as WKT", [hit] { copy_wkt(hit->geom); });
        add("locate selection", [this, hit] { locate(hit->geom); });
        add("save selection as GeoJSON",
            [this, hit] { save_geojson(hit->geom, &hit->attributes); });
        add("use selection as ruler", [this, hit] {
            if (ruler_.empty() || confirm(this, "replace ruler?"))
                set_ruler(geo::split(hit->geom));
        });
    }
    menu.addSeparator();
    auto edit = [&](auto name, auto fn, auto... args) {
        add(name, [this, fn, args...] {
            auto coll = ruler_;
            fn(coll, args...);
            set_ruler(std::move(coll));
        });
    };
    auto n = ruler_.size();
    auto v = n ? &ruler_.back() : nullptr;
    auto ls = std::get_if<linestring>(v);
    if (p && (ls || std::get_if<point>(v)))
        edit("append ruler point", append, *p);
    if (ls && ls->size() >= 3) {
        auto pg = n > 1 ? std::get_if<polygon>(&ruler_[n - 2]) : nullptr;
        if (pg && boost::geometry::covered_by(*ls, *pg))
            edit("close ruler as hole", close_ring, true);
        edit("close ruler as polygon", close_ring, false);
    }
    if (v) {
        add("copy ruler as WKT", [this] { copy_wkt(checked_join(ruler_)); });
        add("locate ruler", [this] { locate(ruler_.back()); });
    }
    if (p)
        edit("new ruler point", [p](auto& coll) { coll.push_back(*p); });
    if (v) {
        edit("remove last ruler point", remove_last_point);
        add("save ruler as GeoJSON",
            [this] { save_geojson(checked_join(ruler_)); });
        add("clear ruler", [this] {
            if (confirm(this, "clear ruler?"))
                set_ruler({});
        });
    }
    menu.addSeparator();
    add("cache statistics in log", &map_view::log_cache_stats);
    add("save map as PNG", &map_view::save_png);
    menu.exec(event->globalPos());
}
