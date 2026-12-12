// Andrew Naplavkov

#include <boat/gui/qt.hpp>
#include "map_view.h"

void map_view::draw_ruler(QPainter& art) const
{
    namespace bg = boost::geometry;
    using linestring = boat::geometry::geographic::linestring;
    if (ruler_.empty())
        return;
    auto path = QPainterPath{};
    if (auto xy = project(view(), ruler_))
        for (auto& part : *xy)
            path.addPolygon(boat::gui::to_qt(std::get<linestring>(part)));
    if (!path.elementCount())
        return;
    auto length = bg::length(
        ruler_, bg::strategies::length::geographic<bg::strategy::karney>{});
    auto end = path.currentPosition().toPoint();
    if (path.elementCount() == 1 || length == 0.)
        path.addEllipse(path.currentPosition(), 2, 2);
    art.setRenderHint(QPainter::Antialiasing);
    art.strokePath(path, QPen{Qt::white, 4});
    art.strokePath(path, QPen{Qt::black, 2});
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
