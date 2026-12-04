// Andrew Naplavkov

#include "map_view.h"
#include <QMainWindow>
#include <QStatusBar>
#include <boat/gui/caches/lru.hpp>
#include <boat/gui/qt.hpp>
#include "tree/tree.h"

namespace geo = boat::geometry;

map_view::map_view(QWidget* parent)
    : QWidget(parent), cache_(std::make_shared<boat::gui::caches::lru>(2'000))
{
    init_panel();
    setFocusPolicy(Qt::ClickFocus);
    setMouseTracking(true);
    setAttribute(Qt::WA_OpaquePaintEvent);
    img_timer_.setSingleShot(true);
    map_timer_.setSingleShot(true);
    connect(&img_timer_, &QTimer::timeout, this, &map_view::redraw);
    connect(&map_timer_, &QTimer::timeout, this, qOverload<>(&QWidget::update));
}

map_view::~map_view() = default;

void map_view::paintEvent(QPaintEvent*)
{
    auto art = QPainter{this};
    art.fillRect(rect(), Qt::white);
    if (!img_.isNull())
        draw_map(art);
    draw_highlight(art);
    draw_ruler(art);
}

void map_view::draw_map(QPainter& art) const
{
    auto const& [mid, res] = map_;
    auto const& [img_mid, img_res] = img_view_;
    if (boost::geometry::equals(img_mid, mid) && img_res == res &&
        img_.size() == size())
        return art.drawImage(0, 0, img_);
    auto img_crs = geo::ortho(img_mid);
    auto img_mat =
        geo::affine({img_.width(), img_.height()}, img_mid, img_res, img_crs);
    auto map_crs = geo::ortho(mid);
    auto map_mat = geo::affine({width(), height()}, mid, res, map_crs);
    auto bits = img_.constBits();
    auto pixels = boost::gil::rgba8c_planar_step_ptr_t{
        {bits, bits + 1, bits + 2, bits + 3}, 4};
    auto gil = interleaved_view(
        img_.width(), img_.height(), pixels, img_.bytesPerLine());
    boat::gui::draw_image(
        std::execution::par, gil, img_mat, img_crs, art, map_mat, map_crs);
}

void map_view::schedule_paint()
{
    render_tasks_.request_stop();
    img_timer_.start(350);
    if (!map_timer_.isActive())
        map_timer_.start(75);
}

QString map_view::coordinate_text(point const& p)
{
    return QString::asprintf("lon: %.6f, lat: %.6f", p.x(), p.y());
}

void map_view::track_cursor(std::optional<point> p, bool finish)
{
    if (auto mw = qobject_cast<QMainWindow*>(window()))
        mw->statusBar()->showMessage(p ? coordinate_text(*p) : QString{});
    if (p && ruler_ && ruler_->tracking) {
        ruler_->line.second = *p;
        ruler_->tracking = !finish;
        update();
    }
}

viewport map_view::view() const
{
    return {map_, {width(), height()}};
}

void map_view::watch_task(QFuture<void> fut)
{
    update_cursor();
    fut.then(this, [this] { update_cursor(); });
}

void map_view::update_cursor()
{
    if (pan_ && pan_->active)
        return setCursor(Qt::ClosedHandCursor);
    if (ruler_ && ruler_->tracking)
        return setCursor(Qt::CrossCursor);
    auto busy = query_tasks_.busy() || render_tasks_.busy();
    setCursor(busy ? Qt::BusyCursor : Qt::ArrowCursor);
}
