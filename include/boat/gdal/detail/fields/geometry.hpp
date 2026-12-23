// Andrew Naplavkov

#ifndef BOAT_GDAL_FIELDS_GEOMETRY_HPP
#define BOAT_GDAL_FIELDS_GEOMETRY_HPP

#include <boat/db/adapted/adapted.hpp>
#include <boat/gdal/detail/utility.hpp>

namespace boat::gdal::fields {

struct geometry {
    static constexpr auto alias = "_ogr_geometry_";
    static constexpr auto kind =
        db::kind<boat::geometry::geographic::variant>::value;

    std::string name;
    OGRwkbGeometryType type;
    int epsg;
    std::string wkt;
    std::string proj4;
    int index;

    static geometry make(OGRFeatureDefnH fd, int index)
    {
        auto fld = OGR_FD_GetGeomFieldDefn(fd, index);
        auto crs = OGR_GFld_GetSpatialRef(fld);
        auto name = std::string{OGR_GFld_GetNameRef(fld)};
        if (name.empty())
            name = alias;
        return {
            .name = std::move(name),
            .type = OGR_GFld_GetType(fld),
            .epsg = crs ? get_epsg(crs) : 4326,
            .wkt = crs ? get_wkt(crs) : "",
            .proj4 = crs ? get_proj4(crs) : "",
            .index = index};
    }

    db::variant read(OGRFeatureH feat) const
    {
        auto geom = OGR_F_GetGeomFieldRef(feat, index);
        auto len = geom && !OGR_G_IsEmpty(geom) ? OGR_G_WkbSizeEx(geom) : 0u;
        if (!len)
            return {};
        auto wkb = blob{len, std::byte{}};
        check(OGR_G_ExportToWkb(
            geom,
            std::endian::native == std::endian::little ? wkbNDR : wkbXDR,
            reinterpret_cast<unsigned char*>(wkb.data())));
        return wkb;
    }

    void write(OGRFeatureH feat, db::variant const& var, int) const
    {
        if (!var)
            return;
        auto& wkb = std::get<blob>(var);
        auto geom = OGRGeometryH{};
        check(OGR_G_CreateFromWkbEx(wkb.data(), 0, &geom, wkb.size()));
        check(OGR_F_SetGeomFieldDirectly(feat, index, geom));
    }
};

}  // namespace boat::gdal::fields

#endif  // BOAT_GDAL_FIELDS_GEOMETRY_HPP
