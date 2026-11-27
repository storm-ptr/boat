// Andrew Naplavkov

#include <QDockWidget>
#include <QFontDatabase>
#include <QPlainTextEdit>
#include <QStyle>
#include <QTextDocument>
#include <boat/gui/qt.hpp>
#include "feature.h"
#include "map_view.h"
#include "tree.h"

namespace geo = boat::geometry;

static auto magenta(auto style)
{
    style.setColor(QColor{255, 0, 255, style.color().alpha()});
    return style;
}

struct map_view::selection : QDockWidget {
    using QDockWidget::QDockWidget;
    QPlainTextEdit fields;
    std::optional<feature> hit;
};

void map_view::init_panel()
{
    panel_ = new selection{this};
    panel_->setFeatures(QDockWidget::DockWidgetClosable);
    auto& fields = panel_->fields;
    fields.setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    fields.setReadOnly(true);
    fields.setFrameStyle(QFrame::NoFrame);
    fields.document()->setDocumentMargin(0);
    fields.setLineWrapMode(QPlainTextEdit::NoWrap);
    panel_->setWidget(&fields);
    panel_->hide();
    connect(
        panel_, &QDockWidget::visibilityChanged, this, [this](bool visible) {
            if (!visible && panel_->isHidden())
                clear_identify();
        });
}

QWidget* map_view::panel() const
{
    return panel_;
}

void map_view::clear_identify()
{
    query_tasks_.request_stop();
    panel_->hit.reset();
    panel_->setWindowTitle({});
    panel_->fields.clear();
    update();
}

void map_view::show_feature(std::optional<feature> hit)
{
    panel_->hit = std::move(hit);
    auto& selected = panel_->hit;
    panel_->setWindowTitle(
        selected ? to_string(layers_[selected->layer].layer)
                 : "identify feature");
    auto& fields = panel_->fields;
    fields.setPlainText(selected ? selected->attributes : "no features found");
    auto end = fields.textCursor();
    end.movePosition(QTextCursor::End);
    fields.setFixedHeight(
        fields.cursorRect(end).bottom() + 2 +
        fields.style()->pixelMetric(QStyle::PM_ScrollBarExtent));
    panel_->show();
    update();
}

void map_view::draw_highlight(QPainter& art) const
{
    auto& hit = panel_->hit;
    if (!hit)
        return;
    auto [v, ext] = view();
    auto tf = geo::transformation(geo::ortho(v.center));
    auto mat = geo::affine(ext, v.center, v.resolution, tf);
    auto fwd = geo::transform(geo::forward(tf), geo::backward(mat));
    if (auto geom = fwd(hit->geom)) {
        art.setRenderHint(QPainter::Antialiasing);
        auto& lyr = layers_[hit->layer];
        art.setBrush(magenta(lyr.brush));
        art.setPen(magenta(lyr.pen));
        boat::gui::draw_geometry(art)(*geom);
    }
}
