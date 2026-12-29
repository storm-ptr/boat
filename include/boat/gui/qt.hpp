// Andrew Naplavkov

#ifndef BOAT_GUI_QT_HPP
#define BOAT_GUI_QT_HPP

#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <boat/gui/detail/raster.hpp>

namespace boat::gui {

inline boost::gil::rgba8c_planar_step_view_t const_view(QImage const& img)
{
    check(img.format() == QImage::Format_RGBA8888, "QImage::Format_RGBA8888");
    auto bits = img.constBits();
    auto pixels = boost::gil::rgba8c_planar_step_ptr_t{
        {bits, bits + 1, bits + 2, bits + 3}, 4};
    return interleaved_view(
        img.width(), img.height(), pixels, img.bytesPerLine());
}

constexpr auto to_qt = overloaded{
    [](geometry::point auto&& v) { return QPointF(v.x(), v.y()); },
    [](this auto&& self, geometry::curve auto&& v) {
        return v | std::views::transform(self) | std::ranges::to<QList>();
    },
    [](this auto&& self, geometry::polygon auto&& v) {
        auto ret = QPainterPath{};
        ret.addPolygon(self(v.outer()));
        for (auto& item : v.inners())
            ret.addPolygon(self(item));
        return ret;
    }};

inline auto draw_geometry(QPainter& out)
{
    return geometry::visitor(
        [&](geometry::point auto&& v) { out.drawPoint(to_qt(v)); },
        [&](geometry::linestring auto&& v) { out.drawPolyline(to_qt(v)); },
        [&](geometry::polygon auto&& v) { out.drawPath(to_qt(v)); });
}

void draw_image(
    execution_policy auto policy,
    rgba8_view auto in,
    geometry::matrix const& in_affine,
    geometry::projection_parameters auto&& in_crs,
    QPainter& out,
    geometry::matrix const& out_affine,
    geometry::projection_parameters auto&& out_crs)
{
    auto img = QImage{};
    int x, y, w, h;
    out.window().getRect(&x, &y, &w, &h);
    auto rect = draw_image(
        policy,
        in,
        in_affine,
        in_crs,
        out_affine,
        out_crs,
        {{x, y}, {x + w, y + h}},
        [&](int w, int h) {
            img = QImage{w, h, QImage::Format_RGBA8888};
            return [bits = img.bits()](auto i, auto px) {
                for (int j{}; j < 4; ++j)
                    bits[4 * i + j] = px[j];
            };
        });
    if (rect)
        out.drawImage(to_qt(rect->min_corner()), img);
}

}  // namespace boat::gui

#endif  // BOAT_GUI_QT_HPP
