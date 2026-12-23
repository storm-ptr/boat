// Andrew Naplavkov

#include <QClipboard>
#include <QContextMenuEvent>
#include <QDebug>
#include <QGuiApplication>
#include <QInputDialog>
#include <QMenu>
#include <QMessageBox>
#include <boat/geometry/algorithm.hpp>
#include "dialogs.h"
#include "map_view.h"
#include "tree/tree.h"

void map_view::add_ruler_actions(QMenu& menu, std::optional<point> p)
{
    using collection = geographic::geometry_collection;
    using linestring = geographic::linestring;
    using polygon = geographic::polygon;
    auto locate = [&](point start) {
        menu.addAction(
            "locate ruler start", this, [this, start] { center_on(start); });
    };
    auto edit = [&](char const* title, auto fn) {
        menu.addAction(title, this, [this, fn] {
            auto prev = ruler_;
            fn();
            auto msg = std::string{};
            boost::geometry::correct(*ruler_);
            if (boost::geometry::is_valid(*ruler_, msg))
                return update();
            ruler_ = std::move(prev);
            QMessageBox::warning(this, {}, msg.data());
        });
    };
    auto add = [&](auto fn) {
        if (p)
            edit("add ruler point", [p = *p, fn] { fn(p); });
    };
    if (!ruler_)
        return add([this](point p) { ruler_ = p; });
    auto gc = std::get_if<collection>(&*ruler_);
    auto& v = gc ? gc->back() : *ruler_;
    auto remove = [&](auto fn) { edit("remove last ruler point", fn); };
    boat::geometry::visitor(
        [&](point const& start) {
            add([&v, start](point p) { v = linestring{start, p}; });
            locate(start);
            if (gc)
                remove([this, gc] { ruler_ = auto(gc->front()); });
        },
        [&](linestring& line) {
            add([&line](point p) { line.push_back(p); });
            if (line.size() > 2)
                edit("close ruler", [this, gc, &line] {
                    auto pg = gc ? std::get<polygon>(std::move(gc->front()))
                                 : polygon{};
                    auto& ring = gc ? pg.inners().emplace_back() : pg.outer();
                    ring.push_back(line.back());
                    ring.append_range(line);
                    ruler_ = std::move(pg);
                });
            locate(line.front());
            remove([&v, &line] {
                line.pop_back();
                if (line.size() == 1)
                    v = point{line.front()};
            });
        },
        [&](polygon& pg) {
            add([this, &pg](point p) { ruler_ = collection{pg, p}; });
            auto& holes = pg.inners();
            auto& ring = holes.empty() ? pg.outer() : holes.back();
            locate(ring.front());
            remove([&] {
                auto ls = linestring{ring.begin() + 1, ring.end() - 1};
                if (holes.empty())
                    ruler_ = std::move(ls);
                else {
                    holes.pop_back();
                    ruler_ = collection{pg, std::move(ls)};
                }
            });
        })(v);
    menu.addAction("clear ruler", this, [this] {
        if (!confirm(this, "clear ruler?"))
            return;
        ruler_.reset();
        update();
    });
}

void map_view::contextMenuEvent(QContextMenuEvent* event)
{
    auto menu = QMenu{this};
    auto pos = event->pos();
    auto p = point_at(pos);
    if (p)
        menu.addAction("copy longitude, latitude", this, [p = *p] {
            QGuiApplication::clipboard()->setText(
                QString::asprintf("%.6f, %.6f", p.x(), p.y()));
        });
    if (p && std::ranges::any_of(
                 leaves_, [](auto& l) { return !l.theme.layer.raster; }))
        menu.addAction("identify feature", this, [this, pos, vp = view()] {
            identify(pos, vp);
        });
    menu.addAction("locate by longitude, latitude", this, [this] {
        auto text =
            QInputDialog::getText(this, "locate", "longitude, latitude");
        if (auto center = parse_coordinates(text))
            center_on(*center);
    });
    if (hit_)
        menu.addAction("locate selection", this, &map_view::locate_selection);
    menu.addSeparator();
    add_ruler_actions(menu, p);
    menu.addSeparator();
    menu.addAction("save map as PNG", this, &map_view::save_png);
    if (ruler_)
        menu.addAction("save ruler as GeoJSON", this, &map_view::save_ruler);
    menu.addSeparator();
    menu.addAction("cache statistics in log", this, [this] {
        auto now = cache_->stats();
        auto prev = std::exchange(last_cache_report_, now);
        auto summary = [](size_t requests, size_t misses) {
            auto rate =
                requests ? QString::asprintf("%.1f%%", 100. * misses / requests)
                         : "n/a";
            return QString{"%1/%2 (%3)"}.arg(misses).arg(requests).arg(rate);
        };
        qInfo().noquote().nospace()
            << "cache misses/requests | total: "
            << summary(now.requests, now.misses) << " | since last: "
            << summary(now.requests - prev.requests, now.misses - prev.misses);
    });
    menu.exec(event->globalPos());
}
