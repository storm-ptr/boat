// Andrew Naplavkov

#ifndef BOAT_DB_REFLECTION_HPP
#define BOAT_DB_REFLECTION_HPP

#include <boat/db/meta.hpp>
#include <boat/db/rowset.hpp>
#include <boost/type_index/ctti_type_index.hpp>

namespace boat::db {

/// Joins nested field names with underscores.
template <class T>
table to_table()
{
    auto ret = table{.table_name{
        boost::typeindex::ctti_type_index::type_id<T>().pretty_name()}};
    ret.table_name.erase(0, ret.table_name.find_last_of(' ') + 1);
    detail::for_each_column<T>([&](auto name, auto kind_) {
        auto& col = ret.columns.emplace_back();
        col.column_name = std::move(name);
        col.kind = kind_;
        if (col.kind == kind<geometry::geographic::variant>::value)
            col.crs.emplace().epsg = 4326;
    });
    return ret;
}

}  // namespace boat::db

#endif  // BOAT_DB_REFLECTION_HPP
