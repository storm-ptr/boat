// Andrew Naplavkov

#ifndef BOAT_GEOMETRY_RASTER_HPP
#define BOAT_GEOMETRY_RASTER_HPP

#include <boat/geometry/algorithm.hpp>
#include <boat/geometry/srs.hpp>
#include <boost/qvm/map_vec_mat.hpp>
#include <boost/qvm/vec_operations.hpp>

namespace boat::geometry {

/// Maps pixels to spatial coordinates.
inline matrix affine(raster::point ext, cartesian::segment const& mid_pixel)
{
    namespace qvm = boost::qvm;
    auto&& [a, b] = mid_pixel;
    auto scale = boost::geometry::distance(a, b);
    return qvm::translation_mat(qvm::vec{{a.x(), a.y()}}) *
           qvm::rotz_mat<3>(.5 * numbers::pi - boost::geometry::azimuth(a, b)) *
           qvm::diag_mat(qvm::vec{{scale, -scale, 1.}}) *
           qvm::translation_mat(-qvm::vec{{ext.x() * .5, ext.y() * .5}});
}

/// Maps pixels to spatial coordinates.
matrix affine(
    raster::point ext,
    geographic::point const& mid,
    auto const& crs,
    double resolution)
{
    if constexpr (projection_or_transformation<decltype(crs)>)
        return affine(ext, mid, transform(forward(crs)), resolution);
    else if constexpr (srs_spec<decltype(crs)>)
        return affine(ext, mid, transformation(crs), resolution);
    else {
        auto a = cartesian{}(*crs(mid));
        auto b = cartesian{}(*crs(add_meters(mid, resolution, 0.)));
        return affine(ext, {a, b});
    }
}

namespace detail {

template <single T>
T densified(T const& geom, double step)
{
    namespace bg = boost::geometry;
    using karney = bg::strategies::densify::geographic<bg::strategy::karney>;
    auto add = [](auto const& a, auto const& b, auto& out, double step) {
        // Upper bound in metres per degree along any meridian or parallel.
        constexpr auto r = numbers::earth::equatorial_radius;
        constexpr auto scale =
            numbers::degree * r * (r / numbers::earth::polar_radius);
        auto span = std::abs(a.x() - b.x()) + std::abs(a.y() - b.y());
        if (span * scale < step)
            return;
        karney{}.densify(a).apply(a, b, out, step);
    };
    struct segment {
        decltype(add) apply;
    };
    struct strategy : karney {
        decltype([](auto const&) { return segment{}; }) densify;
    };
    auto ret = T{};
    bg::densify(geom, ret, step, strategy{});
    return ret;
}

template <single G>
std::vector<G> clip(G& g, geographic::polygon const& mask, double step)
{
    namespace bg = boost::geometry;
    auto sphere = bg::strategies::relate::spherical<>{};
    auto ret = std::vector<G>{};
    auto box = geographic{}(cartesian_envelope(g));
    if (!bg::disjoint(box, mask, sphere)) {
        bg::correct(g, sphere);
        bg::intersection(g, mask, ret, sphere);
        auto arc =
            bg::strategies::densify::spherical<>{numbers::earth::mean_radius};
        for (auto& p : ret)
            bg::densify(std::exchange(p, {}), p, step, arc);
    }
    return ret;
}

}  // namespace detail

inline auto densify_and_clip(double resolution, geographic::polygon const& mask)
{
    auto step = 2 * std::sqrt(numbers::earth::mean_radius * resolution);
    return [=](auto ll_to_px) {
        return [=]<ogc T>(T const& geom)
            requires std::same_as<d2_t<T>, geographic>
        {
            auto ret = std::make_optional<geographic::geometry_collection>();
            auto append = [&](auto const& part) {
                if (auto xy = ll_to_px(part)) {
                    ret->emplace_back(std::move(*xy));
                    return true;
                }
                return false;
            };
            visitor([&]<single G>(G const& v) {
                auto dense = detail::densified(v, step);
                if (append(dense))
                    return;
                if constexpr (!point<G>)
                    std::ranges::for_each(
                        detail::clip(dense, mask, step), append);
            })(geom);
            if (ret->empty())
                ret.reset();
            return ret;
        };
    };
}

}  // namespace boat::geometry

#endif  // BOAT_GEOMETRY_RASTER_HPP
