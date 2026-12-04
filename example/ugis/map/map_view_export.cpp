// Andrew Naplavkov

#include <QFileDialog>
#include <QMessageBox>
#include <boat/gdal/dataset.hpp>
#include <boat/geometry/raster.hpp>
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
        path = ensure_extension(std::move(path), ".png");
        auto [v, ext] = view();
        auto crs = geo::ortho(v.center);
        auto mat = geo::affine(ext, v.center, v.resolution, crs);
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
