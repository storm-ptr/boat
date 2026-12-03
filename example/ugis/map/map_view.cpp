// Andrew Naplavkov

#include "map_view.h"
#include <QApplication>
#include <QMainWindow>
#include <QScopeGuard>
#include <QStatusBar>
#include <QtEvents>
#include <boat/gui/caches/lru.hpp>
#include <boat/gui/qt.hpp>
#include "tree/tree.h"

namespace geo = boat::geometry;
using point = geo::geographic::point;

namespace {

constexpr auto lon_max = 180.;
constexpr auto lat_max = 85.;
constexpr auto res_min = 0.5972;
constexpr auto res_max = 19'567.88;

std::optional<boat::gui::view> bounded(boat::gui::view v)
{
    for (auto x : {v.center.x(), v.center.y(), v.resolution})
        if (!std::isfinite(x))
            return {};
    v.center =
        geo::wrap({v.center.x(), std::clamp(v.center.y(), -lat_max, lat_max)});
    v.resolution = std::clamp(v.resolution, res_min, res_max);
    return v;
}

auto unproject(viewport const& vp, QPointF cursor)
{
    return [=, tf = geo::transformation(geo::ortho(vp.view.center))](auto res) {
        auto mat = geo::affine(vp.extent, vp.view.center, res, tf);
        return geo::transform(geo::forward(mat), geo::backward(tf))(
            point(cursor.x(), cursor.y()));
    };
}

}  // namespace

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

void map_view::keyPressEvent(QKeyEvent* event)
{
    if (event->key() != Qt::Key_Escape || !ruler_)
        return QWidget::keyPressEvent(event);
    ruler_.reset();
    update_cursor();
    update();
}

void map_view::leaveEvent(QEvent*)
{
    track_cursor({});
}

void map_view::mouseMoveEvent(QMouseEvent* event)
{
    pan_to(event->pos());
    track_cursor(point_at(event->position()));
}

void map_view::pan_to(QPoint pos)
{
    if (!pan_ || pan_->pos == pos)
        return;
    auto delta = pos - pan_->pos;
    if (!pan_->active) {
        if (delta.manhattanLength() < QApplication::startDragDistance())
            return;
        pan_->active = true;
        update_cursor();
    }
    pan_->pos = pos;
    auto const& [mid, res] = map_;
    auto tf = geo::transformation(geo::ortho(mid));
    auto fwd = geo::transform(geo::forward(tf));
    auto xy = fwd(mid);
    if (!xy)
        return;
    auto mat = geo::affine({width(), height()}, mid, res, fwd);
    auto cursor = geo::transform(geo::forward(mat))(point(pos.x(), pos.y()));
    auto pole_y = boat::numbers::earth::mean_radius *
                  std::cos(mid.y() * boat::numbers::degree);
    auto flip = cursor && std::copysign(1., mid.y()) * cursor->y() > pole_y;
    auto dx = (flip ? delta.x() : -delta.x()) * res;
    if (auto ll = geo::transform(geo::backward(tf))(
            point{xy->x() + dx, xy->y() + delta.y() * res}))
        center_on(*ll);
}

void map_view::center_on(point const& p)
{
    set_view(bounded({p, map_.resolution}).value_or(map_));
}

void map_view::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton)
        return;
    pan_ = pan{event->pos(), !ruler_ || !ruler_->tracking};
    update_cursor();
}

void map_view::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || !pan_)
        return;
    pan_to(event->pos());
    track_cursor(point_at(event->position()), !pan_->active);
    pan_.reset();
    update_cursor();
}

void map_view::paintEvent(QPaintEvent*)
{
    auto const& [mid, res] = map_;
    auto const& [img_mid, img_res] = img_view_;
    auto art = QPainter{this};
    art.fillRect(rect(), Qt::white);
    auto guard = qScopeGuard([&] {
        draw_highlight(art);
        draw_ruler(art);
    });
    if (img_.isNull())
        return;
    if (boost::geometry::equals(img_mid, mid) && img_res == res &&
        img_.size() == size())
        return art.drawImage(0, 0, img_);
    auto img_crs = geo::ortho(img_mid);
    auto img_mat =
        geo::affine({img_.width(), img_.height()}, img_mid, img_res, img_crs);
    auto map_crs = geo::ortho(mid);
    auto map_mat = geo::affine({width(), height()}, mid, res, map_crs);
    auto bits = img_.constBits();
    auto gil = boost::gil::interleaved_view(
        img_.width(),
        img_.height(),
        boost::gil::make_step_iterator(
            boost::gil::planar_pixel_iterator<uchar const*, boost::gil::rgba_t>{
                bits, bits + 1, bits + 2, bits + 3},
            4),
        img_.bytesPerLine());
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

void map_view::set_leaves(std::vector<leaf> leaves)
{
    if (auto result = panel(); result->isHidden())
        clear_identify();
    else
        result->hide();
    leaves_ = std::move(leaves);
    schedule_paint();
}

std::optional<point> map_view::point_at(QPointF cursor) const
{
    return unproject(view(), cursor)(map_.resolution);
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
        setCursor(Qt::ClosedHandCursor);
    else if (ruler_ && ruler_->tracking)
        setCursor(Qt::CrossCursor);
    else
        setCursor(
            query_tasks_.busy() || render_tasks_.busy() ? Qt::BusyCursor
                                                        : Qt::ArrowCursor);
}

void map_view::set_view(boat::gui::view const& v)
{
    query_tasks_.request_stop();
    auto valid = std::abs(v.center.x()) <= lon_max &&
                 std::abs(v.center.y()) <= lat_max && v.resolution >= res_min &&
                 v.resolution <= res_max;
    map_ = valid ? v : boat::gui::view{};
    schedule_paint();
}

void map_view::wheelEvent(QWheelEvent* event)
{
    auto const& [mid, res] = map_;
    auto pos = event->position();
    auto factor = std::pow(2., event->angleDelta().y() / 8. / 60.);
    auto next = bounded({mid, res / factor}).value_or(map_);
    auto ll = unproject(view(), pos);
    auto a = ll(res), b = ll(next.resolution);
    if (a && b)
        next.center = {mid.x() + a->x() - b->x(), mid.y() + a->y() - b->y()};
    set_view(bounded(next).value_or(map_));
    track_cursor(point_at(pos));
}
