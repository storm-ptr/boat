// Andrew Naplavkov

#ifndef BOAT_GUI_WX_HPP
#define BOAT_GUI_WX_HPP

#include <wx/graphics.h>
#include <boat/gui/detail/raster.hpp>

namespace boat::gui {

wxGraphicsPath& add(geometry::curve auto&& in, wxGraphicsPath& out)
{
    out.MoveToPoint(in.at(0).x(), in.at(0).y());
    for (size_t i = 1; i < in.size(); ++i)
        out.AddLineToPoint(in[i].x(), in[i].y());
    return out;
}

inline auto draw_geometry(wxGraphicsContext& out)
{
    return geometry::visitor(
        [&](geometry::point auto&& v) { out.DrawEllipse(v.x(), v.y(), 1, 1); },
        [&](geometry::linestring auto&& v) {
            auto path = out.CreatePath();
            out.StrokePath(add(v, path));
        },
        [&](geometry::polygon auto&& v) {
            auto path = out.CreatePath();
            add(v.outer(), path).CloseSubpath();
            for (auto& item : v.inners())
                add(item, path).CloseSubpath();
            out.DrawPath(path);
        });
}

void draw_image(
    execution_policy auto policy,
    rgba8_view auto in,
    geometry::matrix const& in_affine,
    geometry::projection_parameters auto&& in_crs,
    wxGraphicsContext& out,
    geometry::matrix const& out_affine,
    geometry::projection_parameters auto&& out_crs)
{
    auto img = wxImage{};
    wxDouble w, h;
    out.GetSize(&w, &h);
    auto rect = draw_image(
        policy,
        in,
        in_affine,
        in_crs,
        out_affine,
        out_crs,
        {{0, 0}, {int(std::ceil(w)), int(std::ceil(h))}},
        [&](int w, int h) {
            img = wxImage{w, h};
            img.InitAlpha();
            return [rgb = img.GetData(), a = img.GetAlpha()](auto i, auto px) {
                for (int j{}; j < 3; ++j)
                    rgb[3 * i + j] = px[j];
                a[i] = px[3];
            };
        });
    if (rect) {
        auto [x, y, w, h] = geometry::xywh(*rect);
        out.DrawBitmap(out.CreateBitmapFromImage(img), x, y, w, h);
    }
}

}  // namespace boat::gui

#endif  // BOAT_GUI_WX_HPP
