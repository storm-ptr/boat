// Andrew Naplavkov

#include "viewport.h"
#include <boat/geometry/raster.hpp>

namespace geo = boat::geometry;

geo::geographic::polygon visible_domain(geo::geographic::point const& center)
{
    namespace bg = boost::geometry;
    namespace sb = bg::strategy::buffer;
    constexpr auto horizon_inset = 1e-6;  // radians
    auto ret = geo::geographic::polygon{};
    auto sphere = geo::srs::spheroid<double>{1., 1.};
    // Keep vertices off the equatorial crossings and just inside the horizon.
    sb::geographic_point_circle<bg::strategy::vincenty>{sphere, 7}.apply(
        center,
        sb::distance_symmetric{boat::numbers::pi / 2 - horizon_inset},
        ret.outer());
    std::ranges::reverse(ret.outer());
    return ret;
}

std::optional<geo::geographic::geometry_collection> project(
    viewport const& vp,
    geo::geographic::variant const& geom)
{
    auto const& [v, ext] = vp;
    auto tf = geo::transformation(geo::ortho(v.center));
    auto mat = geo::affine(ext, v.center, tf, v.resolution);
    auto op = geo::densify_and_clip(v.resolution, visible_domain(v.center));
    return op(geo::transform(geo::forward(tf), geo::backward(mat)))(geom);
}
