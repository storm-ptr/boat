// Andrew Naplavkov

#ifndef BOAT_GDAL_RASTER_HPP
#define BOAT_GDAL_RASTER_HPP

#include <boat/db/meta.hpp>
#include <boat/gdal/detail/gil.hpp>
#include <boat/gdal/detail/image_io.hpp>
#include <boat/gdal/detail/srs.hpp>
#include <boat/tile.hpp>

namespace boat::gdal {

inline dataset_ptr create_raster(
    char const* file,
    char const* driver,
    geometry::raster::point ext,
    GDALDataType type,
    std::span<GDALColorInterp const> colors,
    geometry::matrix const& mat,
    geometry::spatial_reference const& crs)
{
    auto drv = get_driver(driver);
    auto ret = dataset_ptr{
        GDALCreate(drv, file, ext.x(), ext.y(), int(colors.size()), type, 0)};
    boat::check(!!ret, error_or(concat("GDALCreate ", file)));
    auto const& [xx, xy, x0] = mat.a[0];
    auto const& [yx, yy, y0] = mat.a[1];
    auto a = std::array{x0, xx, xy, y0, yx, yy};
    check(GDALSetGeoTransform(ret.get(), a.data()));
    check(GDALSetSpatialRef(ret.get(), make_srs(crs).get()));
    for (auto [i, color] : std::views::enumerate(colors)) {
        auto b = GDALGetRasterBand(ret.get(), int(i + 1));
        check(GDALSetRasterColorInterpretation(b, color));
    }
    return ret;
}

inline auto get_bands(GDALDatasetH ds)
{
    return std::views::iota(0, GDALGetRasterCount(ds)) |
           std::views::transform([=](int i) -> db::band {
               auto b = GDALGetRasterBand(ds, i + 1);
               return {
                   to_lower(GDALGetColorInterpretationName(
                       GDALGetRasterColorInterpretation(b))),
                   to_lower(GDALGetDataTypeName(GDALGetRasterDataType(b)))};
           }) |
           std::ranges::to<std::vector>();
}

inline db::raster get_raster(GDALDatasetH ds)
{
    auto a = std::array<double, 6>{};
    check(GDALGetGeoTransform(ds, a.data()));
    auto& [x0, xx, xy, y0, yx, yy] = a;
    auto crs = get_srs(GDALGetSpatialRef(ds));
    return {
        .table_name{"_layer"},
        .column_name{"raster"},
        .bands{get_bands(ds)},
        .extent{GDALGetRasterXSize(ds), GDALGetRasterYSize(ds)},
        .affine{{{xx, xy, x0}, {yx, yy, y0}, {0., 0., 1.}}},
        .srid = crs.epsg,
        .crs = std::move(crs)};
}

auto to_colors(range_of<db::band> auto&& bands)
{
    return bands | std::views::transform([](auto& b) {
               return GDALGetColorInterpretationByName(b.color_name.data());
           }) |
           std::ranges::to<std::vector>();
}

inline gil::any_image
read(GDALDatasetH ds, db::raster const& rast, tile const& t)
{
    auto& name = rast.bands.at(0).type_name;
    auto type = GDALGetDataTypeByName(name.data());
    auto colors = to_colors(rast.bands);
    auto ret = gil::any_image{};
    auto found = false;
    boost::mp11::mp_for_each<gil::channel_types>([&]<class T>(T) {
        if (type != as_data_type<T>())
            return;
        boost::mp11::mp_for_each<gil::layouts>([&]<class L>(L) {
            if (std::ranges::equal(colors, as_colors<L>())) {
                ret.emplace<gil::image<T, L>>();
                found = true;
            }
        });
    });
    if (!found) {
        auto os = std::ostringstream{} << "unsupported raster " << name;
        for (auto c : colors)
            os << " " << GDALGetColorInterpretationName(c);
        throw std::runtime_error{os.str()};
    }
    auto rect = t.rect(rast.extent);
    auto [x, y, w, h] = geometry::xywh(rect);
    auto px = tile::scale(rast.extent, t.z);
    ret.recreate(w / px + (w % px != 0), h / px + (h % px != 0));
    visit([&](auto v) { image_io(ds, GF_Read, rect, v); }, view(ret));
    return ret;
}

inline void write(
    GDALDatasetH ds,
    db::raster const& rast,
    geometry::raster::box const& rect,
    gil::any_image_view img)
{
    visit(
        [&]<class T>(T v) {
            image_io(
                ds, GF_Write, rect, v, color_mapping<T>(to_colors(rast.bands)));
        },
        img);
}

}  // namespace boat::gdal

#endif  // BOAT_GDAL_RASTER_HPP
