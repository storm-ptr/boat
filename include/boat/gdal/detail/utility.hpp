// Andrew Naplavkov

#ifndef BOAT_GDAL_UTILITY_HPP
#define BOAT_GDAL_UTILITY_HPP

#include <cpl_conv.h>
#include <cpl_string.h>
#include <gdal.h>
#include <boat/detail/config.hpp>
#include <boat/detail/string.hpp>
#include <format>
#include <functional>
#include <generator>
#include <mutex>

namespace boat::gdal {

using dataset_ptr = unique_ptr<void, GDALClose>;
using feature_ptr = unique_ptr<void, OGR_F_Destroy>;

inline void init()
{
    static auto flag = std::once_flag{};
    std::call_once(flag, [] {
        auto sec = std::to_string(std::chrono::seconds{timeout}.count());
        CPLSetConfigOption("GDAL_FILENAME_IS_UTF8", "YES");
        CPLSetConfigOption("GDAL_HTTP_CONNECTTIMEOUT", sec.data());
        CPLSetConfigOption("GDAL_HTTP_TIMEOUT", sec.data());
        GDALAllRegister();
    });
}

inline std::string error_or(std::string_view default_value)
{
    auto ret = std::string{CPLGetLastErrorMsg()};
    if (ret.empty())
        ret = default_value;
    return ret;
}

inline void check(CPLErr ec)
{
    if (CE_None != ec)
        throw std::runtime_error(error_or(concat("gdal CPLErr ", ec)));
}

inline void check(OGRErr ec)
{
    if (OGRERR_NONE != ec)
        throw std::runtime_error(error_or(concat("gdal OGRErr ", ec)));
}

inline GDALDriverH get_driver(char const* name)
{
    auto ret = GDALGetDriverByName(name);
    boat::check(!!ret, error_or(concat("GDALGetDriverByName ", name)));
    return ret;
}

inline std::string_view get_driver_name(GDALDatasetH ds)
{
    return GDALGetDriverShortName(GDALGetDatasetDriver(ds));
}

inline auto subdatasets(GDALDatasetH ds)
    -> std::generator<std::pair<char const*, char const*>>
{
    auto meta = GDALGetMetadata(ds, "SUBDATASETS");
    for (int i = 1;; ++i) {
        auto desc = CSLFetchNameValue(
            meta, std::format("SUBDATASET_{}_DESC", i).data());
        auto name = CSLFetchNameValue(
            meta, std::format("SUBDATASET_{}_NAME", i).data());
        if (!desc || !name)
            co_return;
        co_yield {desc, name};
    }
}

inline auto execute(GDALDatasetH ds, char const* sql, char const* dialect)
{
    auto release = std::bind_front(GDALDatasetReleaseResultSet, ds);
    return std::unique_ptr<void, decltype(release)>{
        GDALDatasetExecuteSQL(ds, sql, 0, dialect), release};
}

inline void set_autocommit(GDALDatasetH ds, bool on)
{
    if (!GDALDatasetTestCapability(ds, ODsCTransactions))
        return;
    check(
        on ? GDALDatasetRollbackTransaction(ds)
           : GDALDatasetStartTransaction(ds, 0));
}

inline void commit(GDALDatasetH ds)
{
    if (!GDALDatasetTestCapability(ds, ODsCTransactions))
        return;
    check(GDALDatasetCommitTransaction(ds));
    check(GDALDatasetStartTransaction(ds, 0));
}

}  // namespace boat::gdal

#endif  // BOAT_GDAL_UTILITY_HPP
