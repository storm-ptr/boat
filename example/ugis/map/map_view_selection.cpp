// Andrew Naplavkov

#include <QDockWidget>
#include <QFontDatabase>
#include <QPlainTextEdit>
#include <QStyle>
#include <boat/gui/qt.hpp>
#include "feature.h"
#include "map_view.h"
#include "tree/tree.h"

static auto magenta(auto style)
{
    style.setColor(QColor{255, 0, 255, style.color().alpha()});
    return style;
}

struct map_view::selection : QDockWidget {
    using QDockWidget::QDockWidget;
    QPlainTextEdit fields;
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
    if (hit_)
        set_feature({});
}

void map_view::set_leaves(std::vector<leaf> leaves)
{
    query_tasks_.request_stop();
    if (hit_) {
        auto key = leaves_[hit_->leaf_index].cache_key;
        auto it = std::ranges::find(leaves, key, &leaf::cache_key);
        if (it == leaves.end())
            set_feature({});
        else
            hit_->leaf_index = it - leaves.begin();
    }
    leaves_ = std::move(leaves);
    schedule_paint();
}

void map_view::set_feature(std::shared_ptr<feature> hit)
{
    hit_ = std::move(hit);
    panel_->setWindowTitle(hit_ ? hit_->label : "identify feature");
    auto& fields = panel_->fields;
    fields.setPlainText(hit_ ? hit_->text : "no selection");
    if (hit_ || panel_->isHidden()) {
        auto end = fields.textCursor();
        end.movePosition(QTextCursor::End);
        fields.setFixedHeight(
            fields.cursorRect(end).bottom() + 2 +
            fields.style()->pixelMetric(QStyle::PM_ScrollBarExtent));
    }
    update();
}

void map_view::draw_highlight(QPainter& art, collection const& px) const
{
    auto& l = leaves_[hit_->leaf_index];
    art.setBrush(magenta(l.brush()));
    art.setPen(magenta(l.pen()));
    boat::gui::draw_geometry(art)(px);
}
