// Andrew Naplavkov

#include <boat/gui/qt.hpp>
#include "map_view.h"

namespace geo = boat::geometry;
namespace bg = boost::geometry;

constexpr auto ruler_text = boat::overloaded{
    [](geo::linestring auto const& line) {
        auto length = bg::length(
            line, bg::strategies::length::geographic<bg::strategy::karney>{});
        return length < 1e3 ? QString::asprintf("%.0f m", length)
                            : QString::asprintf("%.2f km", length / 1e3);
    },
    [](geo::polygon auto const& polygon) {
        auto area = std::abs(bg::area(polygon));
        return area < 1e6 ? QString::asprintf("%.0f m\xc2\xb2", area)
                          : QString::asprintf("%.2f km\xc2\xb2", area / 1e6);
    },
    [](auto const&) { return QString{}; }};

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
    for (auto pen : {QPen{Qt::white, 5}, QPen{Qt::black, 3}}) {
        art.setPen(pen);
        boat::gui::draw_geometry(art)(*xy);
    }
    auto text = std::visit(ruler_text, *ruler_);
    if (text.isEmpty())
        return;
    auto label = art.fontMetrics().boundingRect(text).adjusted(-3, -1, 3, 1);
    label.moveTopLeft(
        {std::clamp(end.x() + 6, 0, std::max(0, width() - label.width())),
         std::clamp(end.y() + 6, 0, std::max(0, height() - label.height()))});
    art.fillRect(label, Qt::white);
    art.setPen(Qt::black);
    art.drawText(label, Qt::AlignCenter, text);
}
