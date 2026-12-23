// Andrew Naplavkov

#ifndef BOAT_GDAL_FIELDS_ATTRIBUTE_HPP
#define BOAT_GDAL_FIELDS_ATTRIBUTE_HPP

#include <boat/db/adapted/adapted.hpp>
#include <boat/gdal/detail/utility.hpp>

namespace boat::gdal::fields {

using duration = std::chrono::duration<double>;
using time_point = std::chrono::sys_time<duration>;

inline time_point get_date_time(OGRFeatureH feat, int index)
{
    namespace sc = std::chrono;
    int year, month, day, hour, minute, tz;
    float second;
    boat::check(
        OGR_F_GetFieldAsDateTimeEx(
            feat, index, &year, &month, &day, &hour, &minute, &second, &tz),
        "OGR_F_GetFieldAsDateTimeEx");
    auto ymd = sc::year(year) / month / day;
    auto offset = tz > OGR_TZFLAG_LOCALTIME
                      ? sc::minutes{15 * (tz - OGR_TZFLAG_UTC)}
                      : sc::minutes{};
    return sc::sys_days(ymd) + sc::hours(hour) + sc::minutes(minute) +
           duration(second) - offset;
}

inline void set_date_time(OGRFeatureH feat, int index, time_point tp, int tz)
{
    namespace sc = std::chrono;
    auto days = sc::floor<sc::days>(tp);
    auto ymd = sc::year_month_day{days};
    auto hms = sc::hh_mm_ss{tp - days};
    OGR_F_SetFieldDateTimeEx(
        feat,
        index,
        static_cast<int>(ymd.year()),
        static_cast<unsigned>(ymd.month()),
        static_cast<unsigned>(ymd.day()),
        hms.hours().count(),
        hms.minutes().count(),
        static_cast<float>(hms.seconds().count() + hms.subseconds().count()),
        tz);
}

struct attribute {
    std::string name;
    OGRFieldType type;
    int index;

    static attribute make(OGRFeatureDefnH fd, int index)
    {
        auto fld = OGR_FD_GetFieldDefn(fd, index);
        return {
            .name = OGR_Fld_GetNameRef(fld),
            .type = OGR_Fld_GetType(fld),
            .index = index};
    }

    db::variant read(OGRFeatureH feat) const
    {
        if (OGR_F_IsFieldNull(feat, index))
            return {};
        switch (type) {
            case OFTDateTime:
                return db::to_variant(get_date_time(feat, index));
            case OFTInteger:
            case OFTInteger64:
                return OGR_F_GetFieldAsInteger64(feat, index);
            case OFTReal:
                return OGR_F_GetFieldAsDouble(feat, index);
            case OFTString:
                return OGR_F_GetFieldAsString(feat, index);
            case OFTBinary: {
                int len;
                auto ptr = OGR_F_GetFieldAsBinary(feat, index, &len);
                return db::variant{
                    std::in_place_type<blob>,
                    as_bytes(ptr),
                    static_cast<size_t>(len)};
            }
            default:
                throw std::runtime_error(
                    concat(name, " ", OGR_GetFieldTypeName(type)));
        }
    }

    void write(OGRFeatureH feat, db::variant const& var, int tz) const
    {
        if (!var)
            return OGR_F_SetFieldNull(feat, index);
        switch (type) {
            case OFTDateTime:
                return set_date_time(feat, index, db::get<time_point>(var), tz);
            case OFTInteger:
            case OFTInteger64:
                return OGR_F_SetFieldInteger64(
                    feat, index, db::get<int64_t>(var));
            case OFTReal:
                return OGR_F_SetFieldDouble(feat, index, db::get<double>(var));
            case OFTString:
                return OGR_F_SetFieldString(
                    feat, index, std::get<std::string>(var).data());
            case OFTBinary: {
                auto const& buf = std::get<blob>(var);
                return OGR_F_SetFieldBinary(
                    feat, index, static_cast<int>(buf.size()), buf.data());
            }
            default:
                throw std::runtime_error(
                    concat(name, " ", OGR_GetFieldTypeName(type)));
        }
    }
};

}  // namespace boat::gdal::fields

#endif  // BOAT_GDAL_FIELDS_ATTRIBUTE_HPP
