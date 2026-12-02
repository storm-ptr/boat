// Andrew Naplavkov

#include <QDockWidget>
#include <QFontDatabase>
#include <QLabel>
#include <QPlainTextEdit>
#include <QStyle>
#include <QToolBar>
#include <boat/gui/qt.hpp>
#include "feature.h"
#include "map_view.h"
#include "tree/tree.h"

namespace geo = boat::geometry;

static auto magenta(auto style)
{
    style.setColor(QColor{255, 0, 255, style.color().alpha()});
    return style;
}

struct map_view::selection : QDockWidget {
    explicit selection(map_view&);
    QAction* locate;
    QPlainTextEdit fields;
    std::optional<feature> hit;
};

map_view::selection::selection(map_view& map) : QDockWidget(&map)
{
    setFeatures(DockWidgetClosable);
    auto bar = new QToolBar{this};
    auto title = new QLabel{bar};
    title->setTextFormat(Qt::PlainText);
    title->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    title->setMinimumWidth(1);
    bar->addWidget(title);
    connect(this, &QWidget::windowTitleChanged, title, &QLabel::setText);
    auto font = bar->font();
    font.setPixelSize(style()->pixelMetric(QStyle::PM_SmallIconSize));
    auto add = [&](QChar mark, QString const& name, auto* target, auto fn) {
        auto ret = bar->addAction(name, target, fn);
        ret->setIconText(mark);
        auto button = bar->widgetForAction(ret);
        button->setFont(font);
        button->setAccessibleName(name);
        button->setFixedSize(bar->iconSize());
        return ret;
    };
    locate = add(u'⌕', "locate on map", &map, [this, &map] {
        if (hit)
            map.locate(hit->geom);
    });
    locate->setEnabled(false);
    add(u'✕', "close", this, &QWidget::close);
    setTitleBarWidget(bar);
}

void map_view::init_panel()
{
    panel_ = new selection{*this};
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
    panel_->locate->setEnabled(false);
    panel_->setWindowTitle({});
    panel_->fields.clear();
    update();
}

void map_view::show_feature(std::optional<feature> hit)
{
    panel_->hit = std::move(hit);
    auto& selected = panel_->hit;
    panel_->locate->setEnabled(selected.has_value());
    panel_->setWindowTitle(
        selected ? leaves_[selected->leaf_index].name() : "identify feature");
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
        auto& l = leaves_[hit->leaf_index];
        art.setBrush(magenta(l.brush()));
        art.setPen(magenta(l.pen()));
        boat::gui::draw_geometry(art)(*geom);
    }
}
