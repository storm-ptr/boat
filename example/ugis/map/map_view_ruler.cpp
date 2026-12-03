// Andrew Naplavkov

#include <QPainter>
#include <QPainterPath>
#include <boat/geometry/raster.hpp>
#include "map_view.h"

namespace bg = boost::geometry;
namespace geo = boat::geometry;

namespace {

auto const geodesic =
    bg::strategies::line_interpolate::geographic<bg::strategy::karney>{};

auto ruler_path(
    viewport const& vp,
    geo::geographic::segment const& line,
    double length)
{
    auto const& [v, ext] = vp;
    auto tf = geo::transformation(geo::ortho(v.center));
    auto mat = geo::affine(ext, v.center, v.resolution, tf);
    auto screen = geo::transform(geo::forward(tf), geo::backward(mat));

    // Chord sagitta is about step^2 / (8R), or half a pixel.
    auto step = 2 * std::sqrt(boat::numbers::earth::mean_radius * v.resolution);
    auto ret = QPainterPath{};
    auto add =
        [&](this auto&& self, auto a, auto p, auto b, auto q, double meters)
        -> void {
        auto limit = p.has_value() == q.has_value() ? step : .5 * v.resolution;
        if (meters > limit) {
            auto mid = geo::geographic::point{};
            geodesic.line_interpolate(line).apply(a, b, .5, mid, meters);
            auto xy = screen(mid);
            self(a, p, mid, xy, meters * .5);
            self(mid, xy, b, q, meters * .5);
        }
        else if (p && q)
            ret.lineTo(q->x(), q->y());
        else if (q)
            ret.moveTo(q->x(), q->y());
    };
    auto const& [a, b] = line;
    auto start = screen(a);
    if (start)
        ret.moveTo(start->x(), start->y());
    add(a, start, b, screen(b), length);
    return ret;
}

}  // namespace

void map_view::draw_ruler(QPainter& art) const
{
    if (!ruler_)
        return;
    auto const& [a, b] = ruler_->line;
    auto length = bg::distance(a, b, geodesic);
    auto path = ruler_path(view(), ruler_->line, length);
    if (!path.elementCount())
        return;
    art.setRenderHint(QPainter::Antialiasing);
    art.strokePath(path, QPen{Qt::white, 4});
    art.strokePath(path, QPen{Qt::black, 2});
    auto end = path.currentPosition().toPoint();
    if (!rect().contains(end) && !path.intersects(QRectF{rect()}))
        return;
    auto text = length < 1000 ? QString::asprintf("%.0f m", length)
                              : QString::asprintf("%.2f km", length / 1000);
    auto label = art.fontMetrics().boundingRect(text).adjusted(-3, -1, 3, 1);
    label.moveTopLeft(
        {std::clamp(end.x() + 6, 0, std::max(0, width() - label.width())),
         std::clamp(end.y() + 6, 0, std::max(0, height() - label.height()))});
    art.fillRect(label, Qt::white);
    art.setPen(Qt::black);
    art.drawText(label, Qt::AlignCenter, text);
}
