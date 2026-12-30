// Andrew Naplavkov

#include <QMessageBox>
#include <QTemporaryDir>
#include <boat/db/catalog.hpp>
#include <boat/gdal/create.hpp>
#include <boat/geometry/raster.hpp>
#include <boat/gui/qt.hpp>
#include <filesystem>
#include "db.h"
#include "dialogs.h"
#include "formats.h"
#include "map_view.h"

namespace db = boat::db;
namespace geo = boat::geometry;

void map_view::save_png()
try {
    auto path = save_file(this, "PNG (*.png)");
    if (path.isEmpty())
        return;
    ensure_extension(path, "png");
    auto [v, ext] = view();
    auto crs = geo::ortho(v.center);
    auto mat = geo::affine(ext, v.center, crs, v.resolution);
    auto image = grab().toImage().convertToFormat(QImage::Format_RGBA8888);
    auto px = 1. / image.devicePixelRatio();
    boat::gdal::create_copy(
        path.toUtf8().constData(),
        "PNG",
        boat::gui::const_view(image),
        mat * boost::qvm::diag_mat(boost::qvm::vec{{px, px, 1.}}),
        {.proj4 = crs.str()});
}
catch (std::exception const& e) {
    QMessageBox::warning(this, {}, QString::fromUtf8(e.what()));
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
    tbl.columns.back().crs.emplace().epsg = 4326;
    auto dir = QTemporaryDir{path + ".XXXXXX"};
    boat::check(dir.isValid(), "temporary directory");
    auto tmp = dir.filePath("data.geojson");
    {
        auto cat = make_gdal_catalog(tmp.toUtf8().constData(), "GeoJSON");
        cat->insert(cat->create(tbl), {.rows = std::move(rs.rows)});
    }
    std::filesystem::rename(tmp.toStdU16String(), path.toStdU16String());
}
catch (std::exception const& e) {
    QMessageBox::warning(this, {}, QString::fromUtf8(e.what()));
}
