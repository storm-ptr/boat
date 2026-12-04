// Andrew Naplavkov

#include "tree_view.h"
#include <QDragEnterEvent>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPushButton>
#include "map/map_view.h"

tree_view::tree_view(map_view& map, sql_handler open_sql, QWidget* parent)
    : QTreeView(parent), map_(map), open_sql_(std::move(open_sql)), model_(this)
{
    setModel(&model_);
    setAcceptDrops(true);
    setHeaderHidden(true);
    auto sync = [this] { map_.set_leaves(model_.checked_leaves()); };
    auto changed = [sync](auto const&, auto const&, auto const& roles) {
        if (roles.empty() || roles.contains(Qt::CheckStateRole))
            sync();
    };
    connect(&model_, &tree_model::dataChanged, &map, changed);
    connect(&model_, &tree_model::rowsInserted, &map, sync);
    connect(&model_, &tree_model::rowsRemoved, &map, sync);
    connect(&model_, &tree_model::modelReset, &map, sync);
}

void tree_view::replace_scene(QString const& path)
{
    if (model_.rowCount()) {
        auto box = QMessageBox{
            QMessageBox::Question,
            {},
            "replace scene?",
            QMessageBox::Cancel,
            this};
        auto replace = box.addButton("replace", QMessageBox::AcceptRole);
        box.setDefaultButton(QMessageBox::Cancel);
        box.exec();
        if (box.clickedButton() != replace)
            return;
    }
    try {
        auto scene = path.isEmpty() ? boat::gui::scene{} : read_scene(path);
        model_.set_scene(scene);
        map_.set_view(scene.view);
        scene_path_ = path;
    }
    catch (std::exception const& e) {
        QMessageBox::warning(
            this, "open scene failed", QString::fromUtf8(e.what()));
    }
}

void tree_view::dragEnterEvent(QDragEnterEvent* event)
{
    dragMoveEvent(event);
}

void tree_view::dragMoveEvent(QDragMoveEvent* event)
{
    event->setDropAction(Qt::CopyAction);
    event->setAccepted(
        (event->possibleActions() & Qt::CopyAction) &&
        std::ranges::any_of(event->mimeData()->urls(), &QUrl::isLocalFile));
}

void tree_view::dropEvent(QDropEvent* event)
{
    event->setDropAction(Qt::CopyAction);
    event->accept();
    auto urls = event->mimeData()->urls();
    if (urls.size() == 1) {
        auto path = urls.front().toLocalFile();
        if (path.endsWith(".ugis", Qt::CaseInsensitive))
            return replace_scene(path);
    }
    for (auto& url : urls)
        if (url.isLocalFile())
            model_.mount(
                {.source_name = url.fileName().toStdString(),
                 .address = url.toLocalFile().toStdString()});
}

void tree_view::paintEvent(QPaintEvent* event)
{
    QTreeView::paintEvent(event);
    if (model_.rowCount())
        return;
    auto art = QPainter{viewport()};
    art.setPen(palette().color(QPalette::PlaceholderText));
    art.drawText(
        viewport()->rect(),
        Qt::AlignCenter | Qt::TextSingleLine,
        "right-click to mount a source or open a scene");
}
