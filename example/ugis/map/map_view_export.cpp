// Andrew Naplavkov

#include <QMessageBox>
#include <boat/db/catalog.hpp>
#include <boat/gdal/dataset.hpp>
#include <boat/geometry/raster.hpp>
#include "db.h"
#include "dialogs.h"
#include "formats.h"
#include "map_view.h"

namespace db = boat::db;
namespace geo = boat::geometry;
using namespace boat::gdal;

void map_view::save_png()
{
    auto path = save_file(this, "PNG (*.png)");
    if (path.isEmpty())
        return;
    try {
        ensure_extension(path, "png");
        auto [v, ext] = view();
        auto crs = geo::ortho(v.center);
        auto mat = geo::affine(ext, v.center, crs, v.resolution);
        auto image = grab();
        boat::check(image.save(path), "save png");
        auto ds = open(path.toUtf8().constData());
        auto px = 1. / image.devicePixelRatio();
        auto const& [xx, xy, x0] = mat.a[0];
        auto const& [yx, yy, y0] = mat.a[1];
        auto a = std::array{x0, xx * px, xy * px, y0, yx * px, yy * px};
        check(GDALSetGeoTransform(ds.get(), a.data()));
        auto srs = make_srs(0, {}, crs.str());
        check(GDALSetSpatialRef(ds.get(), srs.get()));
        check(GDALClose(ds.release()));
    }
    catch (std::exception const& e) {
        QMessageBox::warning(this, {}, QString::fromUtf8(e.what()));
    }
}

void map_view::save_geojson(variant const& geom, db::rowset const* attrs)
try {
    auto path = save_file(this, "GeoJSON (*.geojson)");
    if (path.isEmpty())
        return;
    ensure_extension(path, "geojson");
    auto tbl = db::table{.table_name = attrs ? "selection" : "ruler"};
    auto rs = attrs ? *attrs : db::rowset{{"geometry"}, {{db::null{}}}};
    auto& row = rs.rows.front();
    row.back() = db::to_variant(geom);
    auto kind = boat::overloaded{
        [](db::null) { return db::kind<std::string>::value; },
        []<class T>(T const&) { return db::kind<T>::value; }};
    for (auto [name, value] : std::views::zip(rs.columns, row))
        tbl.columns.push_back(
            {.kind = std::visit(kind, value), .column_name = name});
    tbl.columns.back().epsg = 4326;
    auto cat = make_gdal_catalog(path.toUtf8().constData(), "GeoJSON");
    cat->insert(cat->create(tbl), rs);
}
catch (std::exception const& e) {
    QMessageBox::warning(this, {}, QString::fromUtf8(e.what()));
}
