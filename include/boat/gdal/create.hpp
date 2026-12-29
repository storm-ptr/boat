// Andrew Naplavkov

#ifndef BOAT_GDAL_CREATE_HPP
#define BOAT_GDAL_CREATE_HPP

#include <boat/gdal/detail/raster.hpp>

namespace boat::gdal {

inline dataset_ptr create(char const* file, char const* driver)
{
    init();
    char const* opts[] = {"SPATIALITE=YES", nullptr};
    auto ret = dataset_ptr{
        GDALCreate(get_driver(driver), file, 0, 0, 0, GDT_Unknown, opts)};
    boat::check(!!ret, error_or(concat("GDALCreate ", file)));
    return ret;
}

/// Requires at least one raster band.
inline dataset_ptr
create(char const* file, char const* driver, db::raster const& rast)
{
    init();
    auto type = GDALGetDataTypeByName(rast.bands.at(0).type_name.data());
    auto colors = to_colors(rast.bands);
    for (auto [band, color] : std::views::zip(rast.bands, colors))
        boat::check(color != GCI_Undefined, band.color_name);
    return create_raster(
        file, driver, rast.extent, type, colors, rast.affine, rast.crs);
}

template <gil::basic_view T>
dataset_ptr create_copy(
    char const* file,
    char const* driver,
    T img,
    geometry::matrix const& mat,
    geometry::spatial_reference const& crs)
{
    init();
    using layout_t =
        boost::gil::layout<typename boost::gil::color_space_type<T>::type>;
    using value_t = boost::gil::channel_type<T>::type;
    constexpr auto colors = as_colors<layout_t>();
    auto drv = get_driver(driver);
    auto ext = geometry::raster::point{int(img.width()), int(img.height())};
    auto ds = create_raster(
        "", "MEM", ext, as_data_type<value_t>(), colors, mat, crs);
    image_io(ds.get(), GF_Write, {{0, 0}, ext}, img, color_mapping<T>(colors));
    auto ret = dataset_ptr{GDALCreateCopy(drv, file, ds.get(), 1, 0, 0, 0)};
    boat::check(!!ret, error_or(concat("GDALCreateCopy ", file)));
    return ret;
}

}  // namespace boat::gdal

#endif  // BOAT_GDAL_CREATE_HPP
