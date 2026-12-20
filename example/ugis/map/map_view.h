// Andrew Naplavkov

#ifndef MAP_VIEW_H
#define MAP_VIEW_H

#include <QTimer>
#include <QWidget>
#include <boat/gui/caches/cache.hpp>
#include "feature.h"
#include "task_group.h"
#include "viewport.h"

class QMenu;

class map_view : public QWidget {
public:
    using geographic = boat::geometry::geographic;
    using point = geographic::point;

    explicit map_view(QWidget* parent = nullptr);
    ~map_view() override;
    QWidget* panel() const;
    void locate(leaf);
    std::optional<geographic::variant> const& ruler() const { return ruler_; }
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

    void add_ruler_actions(QMenu&, std::optional<point>);
    void center_on(point const&);
    void clear_identify();
    static QString coordinate_text(point const&);
    void draw_highlight(QPainter&) const;
    void draw_map(QPainter&) const;
    void draw_ruler(QPainter&) const;
    void identify(QPoint cursor, viewport);
    void init_panel();
    void locate_selection();
    void pan_to(QPoint);
    static std::optional<point> parse_coordinates(QString const&);
    std::optional<point> point_at(QPointF) const;
    void redraw();
    void save_png();
    void save_ruler();
    void schedule_paint();
    void set_feature(std::optional<feature>);
    void update_cursor();
    void track_cursor(std::optional<point>);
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
    std::optional<geographic::variant> ruler_;

    std::optional<feature> hit_;
    selection* panel_{};

    task_group query_tasks_{1};
    task_group render_tasks_{1};
};

#endif  // MAP_VIEW_H
