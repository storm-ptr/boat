// Andrew Naplavkov

#ifndef MAP_VIEW_H
#define MAP_VIEW_H

#include <QTimer>
#include <QWidget>
#include <boat/gui/caches/cache.hpp>
#include <memory>
#include <optional>
#include <vector>
#include "task_group.h"
#include "viewport.h"

namespace boat::db {
struct rowset;
}

struct feature;
struct leaf;

class map_view : public QWidget {
public:
    using collection = geographic::geometry_collection;
    using point = geographic::point;
    using variant = geographic::variant;

    explicit map_view(QWidget* parent = nullptr);
    ~map_view() override;
    void locate(leaf);
    QWidget* panel() const;
    collection const& ruler() const { return ruler_; }
    void set_leaves(std::vector<leaf>);
    void set_view(boat::gui::view const&);
    viewport view() const;

protected:
    void contextMenuEvent(QContextMenuEvent*) override;
    void leaveEvent(QEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override { schedule_paint(); }
    void wheelEvent(QWheelEvent*) override;

private:
    struct selection;

    void center_on(point const&);
    void clear_identify();
    void draw_highlight(QPainter&, collection const&) const;
    void draw_map(QPainter&) const;
    void draw_overlays(QPainter&) const;
    void identify(QPoint cursor, viewport);
    void init_panel();
    void locate(variant const&);
    void log_cache_stats();
    void pan_to(QPoint);
    std::optional<point> point_at(QPointF) const;
    void redraw();
    void save_geojson(variant const&, boat::db::rowset const* = {});
    void save_png();
    void schedule_paint();
    void set_feature(std::shared_ptr<feature>);
    void set_ruler(collection);
    void track_cursor(std::optional<point>);
    void update_cursor();
    void watch_task(QFuture<void>);

    std::vector<leaf> leaves_;
    std::shared_ptr<boat::gui::caches::cache> cache_;
    boat::gui::caches::cache_stats last_cache_report_;

    boat::gui::view map_;
    QTimer map_timer_;

    QImage img_;
    QTimer img_timer_;
    boat::gui::view img_view_;

    std::optional<QPoint> pan_;
    collection ruler_;
    QString ruler_label_;

    std::shared_ptr<feature> hit_;
    selection* panel_{};

    task_group query_tasks_{1};
    task_group render_tasks_{1};
};

#endif  // MAP_VIEW_H
