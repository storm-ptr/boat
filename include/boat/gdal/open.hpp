// Andrew Naplavkov

#ifndef BOAT_GDAL_OPEN_HPP
#define BOAT_GDAL_OPEN_HPP

#include <boat/gdal/detail/utility.hpp>

namespace boat::gdal {

inline dataset_ptr open(char const* file, bool update = false)
{
    init();
    char const* opts[] = {
        "@ARRAY_AS_STRING=YES",
        "@DATE_AS_STRING=YES",
        "MSSQLSPATIAL_USE_BCP=NO",
        nullptr};
    auto flags = update ? GDAL_OF_UPDATE : GDAL_OF_READONLY;
    auto ret = dataset_ptr{GDALOpenEx(file, flags, 0, opts, 0)};
    boat::check(!!ret, error_or(concat("GDALOpenEx ", file)));
    return ret;
}

}  // namespace boat::gdal

#endif  // BOAT_GDAL_OPEN_HPP
