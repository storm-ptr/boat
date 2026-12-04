// Andrew Naplavkov

#include <QClipboard>
#include <QContextMenuEvent>
#include <QDebug>
#include <QGuiApplication>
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
    auto measure = p ? menu.addAction("measure from here") : nullptr;
    if (p)
        menu.addAction("copy coordinates", this, [p = *p] {
            QGuiApplication::clipboard()->setText(coordinate_text(p));
        });
    menu.addSeparator();
    if (hit_)
        menu.addAction("locate selection", this, &map_view::locate_selection);
    if (ruler_)
        menu.addAction(
            "locate ruler start", this, [this, p = ruler_->line.first] {
                center_on(p);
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
    if (menu.exec(event->globalPos()) == measure && p) {
        ruler_ = ruler{{*p, *p}, true};
        setFocus();
        update_cursor();
        update();
    }
}
