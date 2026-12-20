// Andrew Naplavkov

#include <QClipboard>
#include <QContextMenuEvent>
#include <QDebug>
#include <QGuiApplication>
#include <QInputDialog>
#include <QMenu>
#include <boat/geometry/utility.hpp>
#include "dialogs.h"
#include "map_view.h"
#include "tree/tree.h"

void map_view::add_ruler_actions(QMenu& menu, std::optional<point> p)
{
    auto locate = [&](point start) {
        menu.addAction(
            "locate ruler start", this, [this, start] { center_on(start); });
    };
    auto edit = [&](char const* title, auto fn) {
        menu.addAction(title, this, [this, fn] {
            fn();
            update();
        });
    };
    auto add = [&](auto fn) {
        if (p)
            edit("add ruler point", [p = *p, fn] { fn(p); });
    };
    if (!ruler_)
        return add([this](point p) { ruler_ = p; });
    boat::geometry::visitor(
        [&](point const& start) {
            add([this, start](point p) {
                ruler_ = geographic::linestring{start, p};
            });
            locate(start);
        },
        [&](geographic::linestring& line) {
            add([&line](point p) { line.push_back(p); });
            if (line.size() > 2)
                edit("close ruler", [this, &line] {
                    auto polygon = geographic::polygon{};
                    polygon.outer().append_range(line);
                    polygon.outer().push_back(line.front());
                    ruler_ = std::move(polygon);
                });
            locate(line.front());
            edit("remove last ruler point", [this, &line] {
                if (line.size() == 2)
                    ruler_ = point{line.front()};
                else
                    line.pop_back();
            });
        },
        [&](geographic::polygon const& polygon) {
            auto& ring = polygon.outer();
            locate(ring.front());
            edit("remove last ruler point", [this, &ring] {
                ruler_ = geographic::linestring{ring.begin(), ring.end() - 2};
            });
        })(*ruler_);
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
