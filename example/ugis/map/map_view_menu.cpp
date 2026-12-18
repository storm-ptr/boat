// Andrew Naplavkov

#include <QClipboard>
#include <QContextMenuEvent>
#include <QDebug>
#include <QGuiApplication>
#include <QInputDialog>
#include <QMenu>
#include "map_view.h"
#include "tree/tree.h"

void map_view::contextMenuEvent(QContextMenuEvent* event)
{
    auto menu = QMenu{this};
    auto pos = event->pos();
    auto p = point_at(pos);
    if (p && std::ranges::any_of(
                 leaves_, [](auto& l) { return !l.theme.layer.raster; }))
        menu.addAction("identify feature", this, [this, pos, vp = view()] {
            identify(pos, vp);
        });
    if (p)
        menu.addAction("copy longitude, latitude", this, [p = *p] {
            QGuiApplication::clipboard()->setText(
                QString::asprintf("%.6f, %.6f", p.x(), p.y()));
        });
    menu.addAction("locate by longitude, latitude", this, [this] {
        auto text =
            QInputDialog::getText(this, "locate", "longitude, latitude");
        if (auto center = parse_coordinates(text))
            center_on(*center);
    });
    menu.addSeparator();
    if (hit_)
        menu.addAction("locate selection", this, &map_view::locate_selection);
    if (!ruler_.empty())
        menu.addAction(
            "locate ruler start", this, [this] { center_on(ruler_.front()); });
    if (p)
        menu.addAction("add ruler point", this, [this, p = *p] {
            ruler_.push_back(p);
            update();
        });
    if (ruler_.size() > 1)
        menu.addAction("remove last ruler point", this, [this] {
            ruler_.pop_back();
            update();
        });
    if (!ruler_.empty())
        menu.addAction("clear ruler", this, [this] {
            ruler_.clear();
            update();
        });
    menu.addSeparator();
    menu.addAction("save map as PNG", this, &map_view::save_png);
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
