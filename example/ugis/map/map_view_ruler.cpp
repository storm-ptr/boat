// Andrew Naplavkov

#include <boat/gui/qt.hpp>
#include "map_view.h"

namespace geo = boat::geometry;
namespace bg = boost::geometry;

std::optional<double> map_view::ruler_measurement() const
{
    if (auto line = std::get_if<geographic::linestring>(&*ruler_))
        return bg::length(
            *line, bg::strategies::length::geographic<bg::strategy::karney>{});
    if (auto polygon = std::get_if<geographic::polygon>(&*ruler_))
        return std::abs(bg::area(*polygon));
    return {};
}

void map_view::draw_ruler(QPainter& art) const
{
    if (!ruler_)
        return;
    auto xy = project(view(), *ruler_);
    if (!xy)
        return;
    auto box = geo::cartesian_envelope(*xy);
    auto end = boat::gui::to_qt(box.max_corner()).toPoint();
    if (!rect().intersects(
            QRect{boat::gui::to_qt(box.min_corner()).toPoint(), end}))
        return;
    art.setRenderHint(QPainter::Antialiasing);
    art.setBrush(Qt::NoBrush);
    for (auto pen : {QPen{Qt::white, 4}, QPen{Qt::black, 2}}) {
        art.setPen(pen);
        boat::gui::draw_geometry(art)(*xy);
    }
    auto value = ruler_measurement();
    if (!value)
        return;
    auto area = std::holds_alternative<geographic::polygon>(*ruler_);
    auto scale = area ? 1e6 : 1e3;
    auto text =
        *value < scale
            ? QString::asprintf(area ? "%.0f m²" : "%.0f m", *value)
            : QString::asprintf(area ? "%.2f km²" : "%.2f km", *value / scale);
    auto label = art.fontMetrics().boundingRect(text).adjusted(-3, -1, 3, 1);
    label.moveTopLeft(
        {std::clamp(end.x() + 6, 0, std::max(0, width() - label.width())),
         std::clamp(end.y() + 6, 0, std::max(0, height() - label.height()))});
    art.fillRect(label, Qt::white);
    art.setPen(Qt::black);
    art.drawText(label, Qt::AlignCenter, text);
}
