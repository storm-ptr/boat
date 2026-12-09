// Andrew Naplavkov

#ifndef BOAT_GEOMETRY_SRS_HPP
#define BOAT_GEOMETRY_SRS_HPP

#include <boat/detail/numbers.hpp>
#include <boat/geometry/geometries.hpp>
#include <boost/geometry/srs/epsg.hpp>
#include <boost/geometry/srs/transformation.hpp>
#include <boost/geometry/strategies/transform/matrix_transformers.hpp>
#include <boost/geometry/strategies/transform/srs_transformer.hpp>
#include <format>

namespace boat::geometry {

namespace srs = boost::geometry::srs;

using srs_variant = std::variant<srs::epsg, srs::proj4>;

template <class T>
constexpr bool is_srs_spec = std::is_constructible_v<srs::projection<>, T>;

template <class... Ts>
constexpr bool is_srs_spec<std::variant<Ts...>> = (is_srs_spec<Ts> && ...);

template <class T>
concept srs_spec = is_srs_spec<std::remove_cvref_t<T>>;

template <class T>
concept projection_or_transformation =
    specialized<T, srs::projection> || specialized<T, srs::transformation>;

static auto const lonlat = srs::proj4{" +proj=lonlat +datum=WGS84 +no_defs"};

inline auto ortho(geographic::point const& v)
{
    return srs::proj4{std::format(
        " +proj=ortho +x_0=0 +y_0=0 +units=m +no_defs"
        " +a={} +b={} +lat_0={} +lon_0={}",
        numbers::earth::equatorial_radius,
        numbers::earth::polar_radius,
        v.y(),
        v.x())};
}

auto transformation(srs_spec auto const& a, srs_spec auto const& b)
{
    if constexpr (specialized<decltype(a), std::variant>)
        return std::visit([&](auto&& a) { return transformation(a, b); }, a);
    else if constexpr (specialized<decltype(b), std::variant>)
        return std::visit([&](auto&& b) { return transformation(a, b); }, b);
    else
        return srs::transformation<>(a, b);
}

/// From WGS 84 lon/lat to the specified CRS.
auto transformation(srs_spec auto const& v)
{
    return transformation(lonlat, v);
}

inline auto forward(matrix const& v)
{
    return boost::geometry::strategy::transform::
        matrix_transformer<double, 2, 2>{v};
}

template <projection_or_transformation T>
auto forward(T const& v)
{
    return boost::geometry::strategy::transform::srs_forward_transformer<T>{v};
}

inline auto backward(matrix const& v)
{
    return forward(inverse(v));
}

template <projection_or_transformation T>
auto backward(T const& v)
{
    return boost::geometry::strategy::transform::srs_inverse_transformer<T>{v};
}

/// Prefers positive EPSG to PROJ.4; throws if neither is available.
inline srs_variant make_srs_variant(int epsg, std::string const& proj4)
{
    if (epsg > 0)
        return srs::epsg{epsg};
    if (!proj4.empty())
        return srs::proj4{proj4};
    throw std::runtime_error("no SRS");
}

}  // namespace boat::geometry

#endif  // BOAT_GEOMETRY_SRS_HPP
