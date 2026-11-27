// Andrew Naplavkov

#ifndef TREE_VIEW_H
#define TREE_VIEW_H

#include <QTreeView>
#include "tree_model.h"

class map_view;
class QMenu;

class tree_view : public QTreeView {
public:
    using sql_handler = std::function<void(boat::db::source const&)>;

    explicit tree_view(map_view&, sql_handler, QWidget* parent = nullptr);
    void replace_scene(QString const& path);

protected:
    void contextMenuEvent(QContextMenuEvent*) override;
    void dragEnterEvent(QDragEnterEvent*) override;
    void dragMoveEvent(QDragMoveEvent*) override;
    void dropEvent(QDropEvent*) override;
    void paintEvent(QPaintEvent*) override;

private:
    void add_scene_actions(QMenu&, QPersistentModelIndex);
    void add_style_actions(QMenu&, QPersistentModelIndex, leaf const&);
    void save_scene();
    map_view& map_;
    sql_handler open_sql_;
    tree_model model_;
    QString scene_path_;
};

#endif  // TREE_VIEW_H
