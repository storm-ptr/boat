// Andrew Naplavkov

#ifndef BOAT_GDAL_IMAGE_IO_HPP
#define BOAT_GDAL_IMAGE_IO_HPP

#include <boat/gdal/detail/utility.hpp>
#include <boat/geometry/utility.hpp>
#include <boat/gil.hpp>

namespace boat::gdal {

template <class T>
consteval GDALDataType as_data_type()
{
    // clang-format off
    return std::same_as<T, uint8_t>  ? GDT_Byte
         : std::same_as<T, int8_t>   ? GDT_Int8
         : std::same_as<T, uint16_t> ? GDT_UInt16
         : std::same_as<T, int16_t>  ? GDT_Int16
         : std::same_as<T, uint32_t> ? GDT_UInt32
         : std::same_as<T, int32_t>  ? GDT_Int32
         : std::same_as<T, uint64_t> ? GDT_UInt64
         : std::same_as<T, int64_t>  ? GDT_Int64
         : std::same_as<T, float>    ? GDT_Float32
         : std::same_as<T, double>   ? GDT_Float64
         : throw std::out_of_range("GDALDataType");
    // clang-format on
}

template <gil::basic_view T>
void image_io(
    GDALDatasetH ds,
    GDALRWFlag rw,
    geometry::raster::box const& rect,
    T img,
    std::vector<int> bands = {})
{
    using value_t = boost::gil::channel_type<T>::type;
    constexpr int num_channels = boost::gil::num_channels<T>::value;
    constexpr bool planar = boost::gil::is_planar<T>::value;
    if (bands.empty())
        bands.assign_range(std::views::iota(0, num_channels));
    for (int& i : bands)
        ++i;
    auto [x, y, w, h] = geometry::xywh(rect);
    for (size_t i{}; i < (planar ? bands.size() : 1); ++i) {
        check(GDALDatasetRasterIO(
            ds,
            rw,
            x,
            y,
            w,
            h,
            const_cast<value_t*>(&img(0, 0)[i]),
            static_cast<int>(img.width()),
            static_cast<int>(img.height()),
            as_data_type<value_t>(),
            static_cast<int>(planar ? 1 : bands.size()),
            bands.data() + i,
            static_cast<int>(img.pixels().pixel_size()),
            static_cast<int>(img.pixels().row_size()),
            sizeof(value_t)));
    }
}

}  // namespace boat::gdal

#endif  // BOAT_GDAL_IMAGE_IO_HPP
