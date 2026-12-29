// Andrew Naplavkov

#ifndef BOAT_GEOMETRY_SRS_HPP
#define BOAT_GEOMETRY_SRS_HPP

#include <boat/detail/numbers.hpp>
#include <boat/geometry/model.hpp>
#include <boost/geometry/srs/epsg.hpp>
#include <boost/geometry/srs/transformation.hpp>
#include <boost/geometry/strategies/transform/matrix_transformers.hpp>
#include <boost/geometry/strategies/transform/srs_transformer.hpp>
#include <format>
#include <utility>

namespace boat::geometry {

namespace srs = boost::geometry::srs;

template <class T>
concept projection_parameters =
    boost::geometry::projections::dynamic_parameters<
        std::remove_cvref_t<T>>::is_specialized;

template <class T>
concept projection_or_transformation =
    specialized<T, srs::projection> || specialized<T, srs::transformation>;

template <class T>
concept projection_like =
    projection_parameters<T> || projection_or_transformation<T>;

static auto const lonlat = srs::proj4{" +proj=lonlat +datum=WGS84 +no_defs"};

inline srs::proj4 ortho(geographic::point const& v)
{
    return srs::proj4{std::format(
        " +proj=ortho +x_0=0 +y_0=0 +units=m +no_defs"
        " +a={} +b={} +lat_0={} +lon_0={}",
        numbers::earth::equatorial_radius,
        numbers::earth::polar_radius,
        v.y(),
        v.x())};
}

/// From WGS 84 lon/lat to the specified CRS.
srs::transformation<> transformation(projection_parameters auto const& v)
{
    return {lonlat, v};
}

/// Prefers positive EPSG to PROJ.4. Throws if neither is available.
template <class T>
T make(spatial_reference const& crs)
{
    auto init = [](auto v) {
        if constexpr (std::same_as<T, srs::transformation<>>)
            return transformation(v);
        else
            return T{std::move(v)};
    };
    if (crs.epsg > 0)
        return init(srs::epsg{crs.epsg});
    if (!crs.proj4.empty())
        return init(srs::proj4{crs.proj4});
    throw std::runtime_error("no SRS");
}

constexpr auto forward = overloaded{
    [](matrix const& v) {
        return boost::geometry::strategy::transform::
            matrix_transformer<double, 2, 2>{v};
    },
    []<projection_or_transformation T>(T const& v) {
        return boost::geometry::strategy::transform::srs_forward_transformer<T>{
            v};
    },
    [](this auto&& self, projection_parameters auto const& v) {
        return self(transformation(v));
    }};

constexpr auto backward = overloaded{
    [](matrix const& v) { return forward(inverse(v)); },
    []<projection_or_transformation T>(T const& v) {
        return boost::geometry::strategy::transform::srs_inverse_transformer<T>{
            v};
    },
    [](this auto&& self, projection_parameters auto const& v) {
        return self(transformation(v));
    }};

}  // namespace boat::geometry

#endif  // BOAT_GEOMETRY_SRS_HPP
