// Andrew Naplavkov

#ifndef BOAT_GDAL_SRS_HPP
#define BOAT_GDAL_SRS_HPP

#include <ogr_srs_api.h>
#include <boat/gdal/detail/utility.hpp>
#include <boat/geometry/model.hpp>
#include <cstring>
#include <memory>

namespace boat::gdal {

using srs_ptr = unique_ptr<void, OSRRelease>;

inline geometry::spatial_reference get_srs(
    OGRSpatialReferenceH crs,
    int fallback = 0)
{
    if (!crs)
        return {.epsg = fallback};
    auto ret = geometry::spatial_reference{};
    auto name = OSRGetAuthorityName(crs, 0);
    auto code = OSRGetAuthorityCode(crs, 0);
    if (name && code && !std::strcmp(name, "EPSG"))
        ret.epsg = from_chars<int>(code);
    auto export_to = [&](auto fn, auto... args) {
        auto str = unique_ptr<char, CPLFree>{};
        check(fn(crs, std::out_ptr(str), args...));
        return std::string{str ? str.get() : ""};
    };
    ret.proj4 = export_to(OSRExportToProj4);
    ret.wkt = export_to(OSRExportToWktEx, nullptr);
    return ret;
}

inline srs_ptr make_srs(geometry::spatial_reference const& crs)
{
    auto ret = srs_ptr{OSRNewSpatialReference(0)};
    boat::check(!!ret, "OSRNewSpatialReference");
    if (crs.epsg > 0)
        check(OSRImportFromEPSG(ret.get(), crs.epsg));
    else if (auto ptr = const_cast<char*>(crs.wkt.data()); !crs.wkt.empty())
        check(OSRImportFromWkt(ret.get(), &ptr));
    else if (!crs.proj4.empty())
        check(OSRImportFromProj4(ret.get(), crs.proj4.data()));
    else
        throw std::runtime_error("no SRS");
    return ret;
}

}  // namespace boat::gdal

#endif  // BOAT_GDAL_SRS_HPP
