// Andrew Naplavkov

#ifndef BOAT_GUI_VARIANT_HPP
#define BOAT_GUI_VARIANT_HPP

#include <boat/db/rowset.hpp>
#include <boat/geometry/raster.hpp>
#include <boost/gil.hpp>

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
    geometry::srs_variant crs;
};

using variant = std::variant<vector, raster>;

auto draw_variant(
    execution_policy auto policy,
    auto& out,
    geometry::matrix const& out_affine,
    geometry::srs_variant const& out_crs,
    double resolution)
{
    struct adl_ref {
        decltype(out) value;
        operator decltype(out)() const { return value; }
    };
    auto ref = adl_ref{out};
    auto ll_to_px =
        geometry::geographic_to_pixels(out_affine, out_crs, resolution);
    return overloaded{
        [=](vector const& in) {
            for (auto& ll : in.geoms)
                if (auto xy = ll_to_px(ll))
                    draw_geometry(ref)(*xy);
        },
        [=](raster const& in) {
            draw_image(
                policy,
                const_view(in.rgba),
                in.affine,
                in.crs,
                ref,
                out_affine,
                out_crs);
        }};
}

}  // namespace boat::gui

#endif  // BOAT_GUI_VARIANT_HPP
