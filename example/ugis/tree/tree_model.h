// Andrew Naplavkov

#ifndef TREE_MODEL_H
#define TREE_MODEL_H

#include <QAbstractItemModel>
#include "geometry.h"
#include "task_group.h"
#include "tree.h"

class tree_model : public QAbstractItemModel {
public:
    explicit tree_model(QObject* parent);
    void add_geometry(QModelIndex const&, geographic::variant);
    bool busy() { return tasks_.busy(); }
    bool can_paste_to(QModelIndex const&) const;
    bool can_refresh(QModelIndex const&) const;
    QString clipboard_name() const;
    void copy_layer(QModelIndex const&);

    void copy_layer_as(
        QModelIndex const&,
        QString const& path,
        QString const& driver);

    void describe(QModelIndex const&);
    void drop(QModelIndex const&);

    template <class T>
    std::optional<T> get(QModelIndex const& idx) const
    {
        if (auto ptr = item<T>(idx))
            return *ptr;
        return {};
    }

    std::vector<leaf> checked_leaves() const;
    bool is_mounted(QModelIndex const&) const;
    void mount(boat::db::source const&);
    void set_scene(boat::gui::scene const&);
    boat::gui::scene get_scene() const { return to_scene(*root_); }
    void paste_layer(QModelIndex const&, QString const& name);
    void request_stop();
    void refresh(QModelIndex const&);
    void unmount(QModelIndex const&);

    void set_style(QModelIndex const& idx, auto field, auto value)
    {
        if (auto l = item<leaf>(idx); l && !l->theme.layer.raster) {
            l->theme.*field = value;
            Q_EMIT dataChanged(idx, idx);
        }
    }

    bool canFetchMore(QModelIndex const&) const override;
    int columnCount(QModelIndex const&) const override { return 1; }
    QVariant data(QModelIndex const&, int = Qt::DisplayRole) const override;
    void fetchMore(QModelIndex const&) override;
    Qt::ItemFlags flags(QModelIndex const&) const override;
    bool hasChildren(QModelIndex const&) const override;
    QModelIndex index(int, int, QModelIndex const& = {}) const override;
    QModelIndex parent(QModelIndex const&) const override;
    bool removeRows(int, int, QModelIndex const& = {}) override;
    int rowCount(QModelIndex const& = {}) const override;

    bool setData(QModelIndex const&, QVariant const&, int = Qt::EditRole)
        override;

private:
    void finish_fetch(QPersistentModelIndex, std::optional<tree_ptrs>);
    void insert_children(QModelIndex const&, int row, std::span<tree_ptr>);
    void on_pasted(QPersistentModelIndex, leaf const&);
    tree* to_tree(QModelIndex const&) const;

    template <class T>
    T* item(QModelIndex const& idx) const
    {
        return idx.isValid() ? std::get_if<T>(&to_tree(idx)->data) : nullptr;
    }

    tree_ptr root_;
    std::optional<leaf> clipboard_;
    task_group tasks_;
};

#endif  // TREE_MODEL_H
