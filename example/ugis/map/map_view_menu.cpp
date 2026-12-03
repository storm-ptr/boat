// Andrew Naplavkov

#include <QClipboard>
#include <QContextMenuEvent>
#include <QDebug>
#include <QFileDialog>
#include <QGuiApplication>
#include <QMenu>
#include <QMessageBox>
#include <boat/gdal/dataset.hpp>
#include <boat/geometry/raster.hpp>
#include "formats.h"
#include "map_view.h"
#include "tree/tree.h"

namespace geo = boat::geometry;

namespace {

void save_png(QString const& path, QPixmap const& image, viewport const& vp)
{
    auto const& [v, ext] = vp;
    auto crs = geo::ortho(v.center);
    auto mat = geo::affine(ext, v.center, v.resolution, crs);
    boat::check(image.save(path), "save png");
    auto ds = boat::gdal::open(path.toUtf8().constData());
    auto px = 1. / image.devicePixelRatio();
    auto a = std::array{
        mat.a[0][2],
        mat.a[0][0] * px,
        mat.a[0][1] * px,
        mat.a[1][2],
        mat.a[1][0] * px,
        mat.a[1][1] * px};
    boat::gdal::check(GDALSetGeoTransform(ds.get(), a.data()));
    auto srs = boat::gdal::make_srs(0, {}, crs.str());
    boat::gdal::check(GDALSetSpatialRef(ds.get(), srs.get()));
    boat::gdal::check(GDALClose(ds.release()));
}

}  // namespace

void map_view::contextMenuEvent(QContextMenuEvent* event)
{
    auto menu = QMenu{this};
    auto pos = event->pos();
    auto p = point_at(pos);
    if (p && std::ranges::any_of(
                 leaves_, [](auto& l) { return !l.theme.layer.raster; }))
        menu.addAction("identify feature", this, [this, pos, vp = view()] {
            identify(pos, vp);
        });
    auto measure = p ? menu.addAction("measure from here") : nullptr;
    menu.addAction("save map as PNG", this, [this] {
        auto path = QFileDialog::getSaveFileName(this, {}, {}, "PNG (*.png)");
        if (path.isEmpty())
            return;
        try {
            save_png(ensure_extension(std::move(path), ".png"), grab(), view());
        }
        catch (std::exception const& e) {
            QMessageBox::warning(this, {}, QString::fromUtf8(e.what()));
        }
    });
    if (p)
        menu.addAction("copy coordinates", this, [p = *p] {
            QGuiApplication::clipboard()->setText(coordinate_text(p));
        });
    menu.addAction("cache statistics in log", this, [this] {
        auto now = cache_->stats();
        auto prev = std::exchange(last_cache_report_, now);
        auto summary = [](size_t requests, size_t misses) {
            auto rate =
                requests ? QString::asprintf("%.1f%%", 100. * misses / requests)
                         : "n/a";
            return QString{"%1/%2 (%3)"}.arg(misses).arg(requests).arg(rate);
        };
        qInfo().noquote().nospace()
            << "cache misses/requests | total: "
            << summary(now.requests, now.misses) << " | since last: "
            << summary(now.requests - prev.requests, now.misses - prev.misses);
    });
    if (auto action = menu.exec(event->globalPos());
        action && action == measure) {
        ruler_ = ruler{{*p, *p}, true};
        setFocus();
        update_cursor();
        update();
    }
}
