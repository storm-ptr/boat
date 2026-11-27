// Andrew Naplavkov

#include <QDebug>
#include <boat/db/catalog.hpp>
#include "copy_layer.h"
#include "db.h"
#include "tree.h"

void copy_raster(
    leaf const& l,
    char const* dst,
    char const* drv,
    std::stop_token tok)
{
    if (tok.stop_requested())
        return;
    auto cat1 = make_catalog(l.address);
    auto rast1 = cat1->get_raster(l.theme.layer);
    if (tok.stop_requested())
        return;
    auto cat2 = make_gdal_catalog(dst, drv, &rast1);
    auto rast2 = cat2->get_raster(cat2->layers().at(0));
    auto z = boat::tile::zmax(rast1.extent);
    auto done = size_t{};
    qInfo() << "copying tiles";
    for (auto chunk :
         boat::tile::all(rast1.extent, z) | std::views::chunk(100)) {
        auto batch = std::vector{std::from_range, chunk};
        for (auto [tile, img] : cat1->read(rast1, batch)) {
            if (tok.stop_requested())
                return;
            cat2->write(
                rast2, tile.rect(rast2.extent), boost::gil::const_view(img));
        }
        done += batch.size();
        qInfo() << "copied" << done << "tiles";
    }
    qInfo() << "copied all tiles";
}

leaf copy_vector(
    leaf l,
    char const* dst,
    char const* drv,
    char const* name,
    std::stop_token tok)
{
    auto address = std::exchange(l.address, dst);
    l.cache_key = boat::gui::caches::next_key();
    if (tok.stop_requested())
        return l;
    auto cat1 = make_catalog(address);
    auto& lyr = l.theme.layer;
    auto tbl1 = cat1->get_table(lyr.schema_name, lyr.table_name);
    if (tok.stop_requested())
        return l;
    auto cat2 = drv ? make_gdal_catalog(dst, drv) : make_catalog(dst, true);
    auto tbl2 = tbl1;
    tbl2.schema_name.clear();
    tbl2.table_name = name;
    tbl2 = cat2->create(tbl2);
    lyr.schema_name = tbl2.schema_name;
    lyr.table_name = tbl2.table_name;
    cat2->set_autocommit(false);
    qInfo() << "copying rows";
    for (auto done = size_t{};;) {
        auto rs = cat1->select(
            tbl1, boat::db::page{.offset = done, .limit = 20'000}, tok);
        if (rs.empty() || tok.stop_requested())
            break;
        cat2->insert(tbl2, rs, tok);
        if (tok.stop_requested())
            break;
        cat2->commit();
        done += rs.rows.size();
        qInfo() << "copied" << done << "rows";
    }
    cat2->set_autocommit(true);
    if (!tok.stop_requested())
        qInfo() << "copied all rows";
    return l;
}
