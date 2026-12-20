// Andrew Naplavkov

#include <QFileDialog>
#include <QMessageBox>
#include <boat/db/catalog.hpp>
#include <boat/gdal/dataset.hpp>
#include <boat/geometry/raster.hpp>
#include "db.h"
#include "dialogs.h"
#include "formats.h"
#include "map_view.h"

namespace geo = boat::geometry;
using namespace boat::gdal;

void map_view::save_png()
{
    auto path = QFileDialog::getSaveFileName(this, {}, {}, "PNG (*.png)");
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

void map_view::save_ruler()
try {
    auto path = save_file(this, "GeoJSON (*.geojson)");
    if (path.isEmpty())
        return;
    ensure_extension(path, "geojson");
    auto geom = *ruler_;
    boost::geometry::correct(geom);
    auto cat = make_gdal_catalog(path.toUtf8().constData(), "GeoJSON");
    auto tbl = cat->create(
        {.table_name = "ruler",
         .columns = {{.column_name = "geometry", .epsg = 4326}}});
    cat->insert(tbl, {{"geometry"}, {{boat::db::to_variant(geom)}}});
}
catch (std::exception const& e) {
    QMessageBox::warning(this, {}, QString::fromUtf8(e.what()));
}
