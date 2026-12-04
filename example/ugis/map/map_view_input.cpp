// Andrew Naplavkov

#include <QApplication>
#include <QtEvents>
#include <boat/geometry/raster.hpp>
#include "map_view.h"

namespace geo = boat::geometry;
using point = geo::geographic::point;

namespace {

constexpr auto lon_max = 180.;
constexpr auto lat_max = 85.;
constexpr auto res_min = 0.5972;
constexpr auto res_max = 19'567.88;

std::optional<boat::gui::view> bounded(boat::gui::view v)
{
    auto& [mid, res] = v;
    for (auto x : {mid.x(), mid.y(), res})
        if (!std::isfinite(x))
            return {};
    mid = geo::wrap({mid.x(), std::clamp(mid.y(), -lat_max, lat_max)});
    res = std::clamp(res, res_min, res_max);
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
    auto mat = geo::affine(view().extent, mid, res, fwd);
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

std::optional<point> map_view::point_at(QPointF cursor) const
{
    return unproject(view(), cursor)(map_.resolution);
}

void map_view::set_view(boat::gui::view const& v)
{
    query_tasks_.request_stop();
    auto const& [mid, res] = v;
    auto valid = std::abs(mid.x()) <= lon_max && std::abs(mid.y()) <= lat_max &&
                 res >= res_min && res <= res_max;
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
