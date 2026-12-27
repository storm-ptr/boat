// Andrew Naplavkov

#include <QMessageBox>
#include <boat/geometry/raster.hpp>
#include <boat/gui/qt.hpp>
#include "feature.h"
#include "map_view.h"

namespace geo = boat::geometry;
namespace bg = boost::geometry;

static void draw_label(QPainter& art, QPoint vertex, QString const& text)
{
    if (text.isEmpty())
        return;
    constexpr auto gap = 6;
    auto label = art.fontMetrics().boundingRect(text).adjusted(-3, -1, 3, 1);
    label.moveTopLeft(vertex + QPoint{gap, gap});
    if (label.right() > art.window().right())
        label.moveLeft(std::max(0, vertex.x() - gap - label.width()));
    if (label.bottom() > art.window().bottom())
        label.moveTop(std::max(0, vertex.y() - gap - label.height()));
    art.fillRect(label, Qt::white);
    art.setPen(Qt::black);
    art.drawText(label, Qt::AlignCenter, text);
}

void map_view::draw_overlays(QPainter& art) const
{
    auto const& [mid, res] = map_;
    auto tf = geo::transformation(geo::ortho(mid));
    auto mat = geo::affine(view().extent, mid, tf, res);
    auto ll2px = geo::transform(geo::forward(tf), geo::backward(mat));
    auto project = geo::densify_and_clip(res, visible_domain(mid))(ll2px);
    art.setRenderHint(QPainter::Antialiasing);
    if (hit_)
        if (auto px = project(hit_->geom))
            draw_highlight(art, *px);
    auto px = project(ruler_);
    if (!px)
        return;
    art.setBrush(Qt::NoBrush);
    for (auto pen : {QPen{Qt::white, 5}, QPen{Qt::black, 3}}) {
        art.setPen(pen);
        boat::gui::draw_geometry(art)(*px);
    }
    auto end = last_point(ruler_.back()).and_then(ll2px);
    if (!end)
        return;
    auto pos = boat::gui::to_qt(*end).toPoint();
    if (!rect().contains(pos))
        return;
    art.setBrush(Qt::black);
    art.setPen(QPen{Qt::white, 2});
    art.drawEllipse(pos, 4, 4);
    draw_label(art, pos, ruler_label_);
}

void map_view::set_ruler(collection coll)
{
    auto msg = std::string{};
    std::ranges::for_each(coll, correct_geometry);
    if (!bg::is_valid(coll, msg)) {
        qWarning("ruler: %s", msg.data());
        QMessageBox::warning(this, {}, msg.data());
        return;
    }
    ruler_label_ = coll.empty() ? QString{} : geometry_text(coll.back());
    ruler_ = std::move(coll);
    update();
}
