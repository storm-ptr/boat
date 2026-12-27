// Andrew Naplavkov

#ifndef BOAT_GDAL_FIELDS_HPP
#define BOAT_GDAL_FIELDS_HPP

#include <boat/db/meta.hpp>
#include <boat/gdal/detail/fields/attribute.hpp>
#include <boat/gdal/detail/fields/fid.hpp>
#include <boat/gdal/detail/fields/geometry.hpp>

namespace boat::gdal::fields {

using field = std::variant<fid, attribute, geometry>;

inline constexpr std::pair<OGRFieldType, std::string_view> types[] = {
    {OFTInteger64, db::kind<int>::value},
    {OFTReal, db::kind<float>::value},
    {OFTString, db::kind<std::string>::value},
    {OFTBinary, db::kind<blob>::value},
    {OFTDateTime, db::kind<time_point>::value}};

inline OGRFieldType to_type(std::string_view kind)
{
    for (auto [type, name] : types)
        if (name == kind)
            return type;
    throw std::runtime_error(concat("OGRFieldType ", kind));
}

constexpr auto to_column = overloaded{
    [](auto const& v) {
        auto ret = db::column{
            .column_name = v.name,
            .type_name = to_lower(OGR_GetFieldTypeName(v.type))};
        auto type = v.type == OFTInteger ? OFTInteger64 : v.type;
        for (auto [ogr, kind] : types)
            if (ogr == type)
                ret.kind = kind;
        return ret;
    },
    [](geometry const& v) {
        return db::column{
            .kind{v.kind},
            .column_name = v.name,
            .type_name = to_lower(OGRGeometryTypeToName(v.type)),
            .srid = v.epsg,
            .epsg = v.epsg,
            .wkt = v.wkt,
            .proj4 = v.proj4};
    }};

inline auto to_index_key(OGRLayerH lyr)
{
    return overloaded{
        [](fid const& v) -> std::optional<db::index_key> {
            return db::index_key{
                .index_name = "pk",
                .column_name = v.name,
                .primary = true,
                .ordinal = 1};
        },
        [](attribute const& v) -> std::optional<db::index_key> {
            return std::nullopt;
        },
        [=](geometry const& v) -> std::optional<db::index_key> {
            if (!OGR_L_TestCapability(lyr, OLCFastSpatialFilter))
                return std::nullopt;
            return db::index_key{
                .index_name = concat("idx_", v.name),
                .column_name = v.name,
                .ordinal = 1};
        }};
}

inline std::vector<db::layer> to_layers(OGRFeatureDefnH fd)
{
    auto ret = std::vector<db::layer>{};
    for (int i{}, m = OGR_FD_GetGeomFieldCount(fd); i < m; ++i) {
        auto lyr = db::layer{
            .table_name = OGR_FD_GetName(fd),
            .column_name = OGR_GFld_GetNameRef(OGR_FD_GetGeomFieldDefn(fd, i))};
        if (lyr.column_name.empty())
            lyr.column_name = geometry::alias;
        ret.push_back(std::move(lyr));
    }
    return ret;
}

inline std::vector<field> make(
    OGRLayerH lyr,
    std::vector<std::string> const& cols = {})
{
    auto fd = OGR_L_GetLayerDefn(lyr);
    auto id = fid::make(lyr);
    auto n = OGR_FD_GetFieldCount(fd);
    auto find = [&](auto& col) -> field {
        if (id && id->name == col)
            return *id;
        for (int i{}; i < n; ++i)
            if (col == OGR_Fld_GetNameRef(OGR_FD_GetFieldDefn(fd, i)))
                return attribute::make(fd, i);
        if (auto i = OGR_FD_GetFieldIndex(fd, col.data()); i >= 0)
            return attribute::make(fd, i);
        if (auto i = OGR_FD_GetGeomFieldIndex(fd, col.data()); i >= 0)
            return geometry::make(fd, i);
        auto fld = geometry::make(fd, 0);
        if (fld.name != geometry::alias)
            throw std::runtime_error(concat("no field ", col));
        fld.name = col;
        return fld;
    };
    if (!cols.empty())
        return {std::from_range, cols | std::views::transform(find)};
    auto ret = std::vector<field>{};
    if (id)
        ret.push_back(*std::move(id));
    for (int i{}; i < n; ++i)
        ret.push_back(attribute::make(fd, i));
    for (int i{}, m = OGR_FD_GetGeomFieldCount(fd); i < m; ++i)
        ret.push_back(geometry::make(fd, i));
    return ret;
}

}  // namespace boat::gdal::fields

#endif  // BOAT_GDAL_FIELDS_HPP
