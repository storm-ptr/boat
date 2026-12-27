// Andrew Naplavkov

#ifndef BOAT_GUI_VARIANT_HPP
#define BOAT_GUI_VARIANT_HPP

#include <boat/db/rowset.hpp>
#include <boat/geometry/algorithm.hpp>
#include <boat/geometry/srs.hpp>
#include <boost/gil.hpp>
#include <functional>

namespace boat::gui {

struct vector {
    geometry::geographic::geometry_collection geoms;
    db::rowset attributes;
    bool partial = false;  ///< Query limit reached.
};

template <class T>
concept rgba8_view =
    specialized<T, boost::gil::image_view> &&
    std::same_as<typename T::value_type, boost::gil::rgba8_pixel_t>;

struct raster {
    boost::gil::rgba8_image_t rgba;
    geometry::matrix affine;  ///< Maps pixels to spatial coordinates.
    std::variant<geometry::srs::epsg, geometry::srs::proj4> crs;
};

using variant = std::variant<vector, raster>;

template <class Op = std::identity>
auto draw_variant(
    execution_policy auto policy,
    auto& out,
    geometry::matrix const& out_affine,
    geometry::projection_parameters auto const& out_crs,
    Op op = {})
{
    namespace geo = geometry;
    struct adl_ref {
        decltype(out) value;
        operator decltype(out)() const { return value; }
    };
    auto ref = adl_ref{out};
    auto ll2px =
        op(std::bind_front(
            geo::transform(geo::forward(out_crs), geo::backward(out_affine)),
            geo::transform_policy::skip));
    return overloaded{
        [ref, ll2px = std::move(ll2px)](vector const& in) {
            for (auto& ll : in.geoms)
                if (auto px = ll2px(ll))
                    draw_geometry(ref)(*px);
        },
        [=](raster const& in) {
            auto img = const_view(in.rgba);
            auto draw = [&](auto const& v) {
                draw_image(policy, img, in.affine, v, ref, out_affine, out_crs);
            };
            std::visit(draw, in.crs);
        }};
}

}  // namespace boat::gui

#endif  // BOAT_GUI_VARIANT_HPP
