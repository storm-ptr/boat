// Andrew Naplavkov

#ifndef BOAT_GDAL_CREATE_HPP
#define BOAT_GDAL_CREATE_HPP

#include <boat/gdal/detail/raster.hpp>

namespace boat::gdal {

inline dataset_ptr create(char const* file, char const* driver)
{
    init();
    char const* opts[] = {"SPATIALITE=YES", nullptr};
    auto drv = GDALGetDriverByName(driver);
    boat::check(!!drv, error_or(concat("GDALGetDriverByName ", driver)));
    auto ret = dataset_ptr{GDALCreate(drv, file, 0, 0, 0, GDT_Unknown, opts)};
    boat::check(!!ret, error_or(concat("GDALCreate ", file)));
    return ret;
}

/// Requires at least one raster band.
inline dataset_ptr
create(char const* file, char const* driver, db::raster const& rast)
{
    init();
    auto drv = GDALGetDriverByName(driver);
    boat::check(!!drv, error_or(concat("GDALGetDriverByName ", driver)));
    auto ret = dataset_ptr{GDALCreate(
        drv,
        file,
        rast.extent.x(),
        rast.extent.y(),
        static_cast<int>(rast.bands.size()),
        GDALGetDataTypeByName(rast.bands.at(0).type_name.data()),
        0)};
    boat::check(!!ret, error_or(concat("GDALCreate ", file)));
    auto a = std::array{
        rast.xorig,
        rast.xscale,
        rast.xskew,
        rast.yorig,
        rast.yskew,
        rast.yscale};
    check(GDALSetGeoTransform(ret.get(), a.data()));
    auto crs = make_srs(rast.epsg, rast.wkt, rast.proj4);
    check(GDALSetSpatialRef(ret.get(), crs.get()));
    for (auto [i, band] : std::views::enumerate(rast.bands)) {
        auto b = GDALGetRasterBand(ret.get(), int(i + 1));
        auto ci = GDALGetColorInterpretationByName(band.color_name.data());
        boat::check(ci != GCI_Undefined, band.color_name);
        check(GDALSetRasterColorInterpretation(b, ci));
    }
    return ret;
}

inline dataset_ptr create_copy(
    char const* file,
    char const* driver,
    db::raster const& rast,
    gil::any_image_view img)
{
    auto ds = create("", "MEM", rast);
    write(ds.get(), rast, {{0, 0}, rast.extent}, img);
    auto drv = GDALGetDriverByName(driver);
    boat::check(!!drv, error_or(concat("GDALGetDriverByName ", driver)));
    auto ret = dataset_ptr{GDALCreateCopy(drv, file, ds.get(), 1, 0, 0, 0)};
    boat::check(!!ret, error_or(concat("GDALCreateCopy ", file)));
    return ret;
}

}  // namespace boat::gdal

#endif  // BOAT_GDAL_CREATE_HPP
