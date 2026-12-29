// Andrew Naplavkov

#ifndef BOAT_DB_META_HPP
#define BOAT_DB_META_HPP

#include <boat/geometry/model.hpp>
#include <cstdint>
#include <string>
#include <vector>

namespace boat::db {

struct source {
    std::string source_name;
    std::string address;
};

struct layer {
    std::string schema_name;
    std::string table_name;
    std::string column_name;
    bool raster;

    friend bool operator==(layer const&, layer const&) = default;
};

struct column {
    std::string kind;
    std::string column_name;
    std::string type_name;  ///< Lowercase.
    int length;
    int srid;
    geometry::spatial_reference crs;
};

column const& find(range_of<column> auto&& cols, std::string_view column_name)
{
    auto it = std::ranges::find(cols, column_name, &column::column_name);
    check(it != cols.end(), column_name);
    return *it;
}

inline bool has_coord_sys(column const& col)
{
    auto& crs = col.crs;
    return crs.epsg > 0 || !crs.proj4.empty() || !crs.wkt.empty();
}

struct index_key {
    std::string schema_name;
    std::string index_name;
    std::string column_name;
    bool descending;
    bool partial;
    bool primary;
    bool unique;
    int ordinal;  ///< One-based.
};

struct table {
    std::string dbms;  ///< Lowercase.
    std::string schema_name;
    std::string table_name;
    std::vector<column> columns;
    std::vector<index_key> index_keys;
};

inline auto indices(table const& tbl)
{
    return tbl.index_keys | std::views::chunk_by([](auto& lhs, auto& rhs) {
               return lhs.ordinal < rhs.ordinal;
           });
}

struct bbox {
    std::vector<std::string> select_list;
    std::string layer_column;
    geometry::cartesian::box bounds;  //< Layer column's SRS.
    int limit;
};

struct order_key {
    std::string column_name;
    bool descending;
};

struct page {
    std::vector<std::string> select_list;
    std::vector<order_key> order_by;
    size_t offset;
    int limit;
};

struct band {
    std::string color_name;  ///< Lowercase.
    std::string type_name;   ///< Lowercase.
};

struct raster {
    std::string schema_name;
    std::string table_name;
    std::string column_name;
    std::vector<band> bands;
    geometry::raster::point extent;
    geometry::matrix affine;  ///< Maps pixels to spatial coordinates.
    int srid;
    geometry::spatial_reference crs;
};

}  // namespace boat::db

#endif  // BOAT_DB_META_HPP
