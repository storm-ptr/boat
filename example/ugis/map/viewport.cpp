// Andrew Naplavkov

#include "viewport.h"
#include <boat/detail/numbers.hpp>
#include <boost/geometry/strategies/agnostic/buffer_distance_symmetric.hpp>
#include <boost/geometry/strategies/geographic/buffer_point_circle.hpp>

geographic::polygon visible_domain(geographic::point const& center)
{
    namespace bg = boost::geometry;
    namespace sb = bg::strategy::buffer;
    constexpr auto horizon_inset = 1e-6;  // radians
    auto ret = geographic::polygon{};
    auto sphere = bg::srs::spheroid<double>{1., 1.};
    // Keep vertices off the equatorial crossings and just inside the horizon.
    sb::geographic_point_circle<bg::strategy::vincenty>{sphere, 7}.apply(
        center,
        sb::distance_symmetric{boat::numbers::pi / 2 - horizon_inset},
        ret.outer());
    std::ranges::reverse(ret.outer());
    return ret;
}
