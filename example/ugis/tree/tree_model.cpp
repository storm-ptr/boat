// Andrew Naplavkov

#include "tree_model.h"

tree_model::tree_model(QObject* parent)
    : QAbstractItemModel(parent), root_(from_scene({}))
{
}

tree* tree_model::to_tree(QModelIndex const& idx) const
{
    if (idx.isValid())
        return static_cast<tree*>(idx.internalPointer());
    return root_.get();
}

std::vector<leaf> tree_model::checked_leaves() const
{
    auto ret = std::vector<leaf>{};
    auto collect = [&](this auto&& self, tree const& node) -> void {
        if (auto l = std::get_if<leaf>(&node.data); l && !l->theme.hidden)
            ret.push_back(*l);
        for (auto& ch : node.children)
            self(*ch);
    };
    collect(*root_);
    return ret;
}

bool tree_model::is_mounted(QModelIndex const& idx) const
{
    return to_tree(idx)->parent == root_.get();
}

bool tree_model::can_paste_to(QModelIndex const& idx) const
{
    return clipboard_ && item<branch>(idx);
}

QString tree_model::clipboard_name() const
{
    return clipboard_
               ? QString::fromStdString(clipboard_->theme.layer.table_name)
               : QString{};
}

bool tree_model::can_refresh(QModelIndex const& idx) const
{
    auto b = item<branch>(idx);
    return b && b->state != branch_state::fetching;
}

void tree_model::mount(boat::db::source const& val)
{
    auto ch = std::make_unique<tree>(branch{named_source(val)});
    insert_children({}, rowCount(), {&ch, 1});
}

void tree_model::unmount(QModelIndex const& idx)
{
    if (is_mounted(idx))
        removeRows(idx.row(), 1);
}

void tree_model::refresh(QModelIndex const& idx)
{
    if (!can_refresh(idx))
        return;
    item<branch>(idx)->state = branch_state::blank;
    fetchMore(idx);
}

void tree_model::set_scene(boat::gui::scene const& scene)
{
    auto root = from_scene(scene);
    beginResetModel();
    root_ = std::move(root);
    endResetModel();
}

QVariant tree_model::data(QModelIndex const& idx, int role) const
{
    if (idx.isValid() && (role == Qt::DisplayRole || role == Qt::EditRole))
        return to_tree(idx)->name();
    if (auto l = item<leaf>(idx); l && role == Qt::CheckStateRole)
        return l->theme.hidden ? Qt::Unchecked : Qt::Checked;
    return {};
}

bool tree_model::hasChildren(QModelIndex const& parent) const
{
    return parent.isValid() ? item<branch>(parent) != nullptr : rowCount() > 0;
}

bool tree_model::canFetchMore(QModelIndex const& parent) const
{
    auto b = item<branch>(parent);
    return b && b->state == branch_state::blank;
}

Qt::ItemFlags tree_model::flags(QModelIndex const& idx) const
{
    auto ret = QAbstractItemModel::flags(idx);
    if (idx.isValid())
        ret |= item<leaf>(idx) ? Qt::ItemIsUserCheckable : Qt::ItemIsEditable;
    return ret;
}

QModelIndex tree_model::index(int row, int column, QModelIndex const& parent)
    const
{
    if (!hasIndex(row, column, parent))
        return {};
    return createIndex(row, column, to_tree(parent)->children[row].get());
}

QModelIndex tree_model::parent(QModelIndex const& idx) const
{
    auto ptr = to_tree(idx)->parent;
    if (!ptr || ptr == root_.get())
        return {};
    for (auto [row, ch] : std::views::enumerate(ptr->parent->children))
        if (ch.get() == ptr)
            return createIndex(int(row), 0, ptr);
    return {};
}

int tree_model::rowCount(QModelIndex const& parent) const
{
    return static_cast<int>(to_tree(parent)->children.size());
}

bool tree_model::setData(
    QModelIndex const& idx,
    QVariant const& value,
    int role)
{
    if (auto b = item<branch>(idx); b && role == Qt::EditRole) {
        auto name = value.toString().trimmed();
        if (name.isEmpty())
            return false;
        b->source.source_name = name.toStdString();
        Q_EMIT dataChanged(idx, idx, {Qt::DisplayRole, Qt::EditRole});
        return true;
    }
    auto l = item<leaf>(idx);
    if (role != Qt::CheckStateRole || !l)
        return false;
    auto ok = false;
    auto state = value.toInt(&ok);
    if (!ok || (state != Qt::Checked && state != Qt::Unchecked))
        return false;
    if (auto hidden = state == Qt::Unchecked; l->theme.hidden != hidden) {
        l->theme.hidden = hidden;
        Q_EMIT dataChanged(idx, idx, {role});
    }
    return true;
}

void tree_model::copy_layer(QModelIndex const& idx)
{
    if (auto l = item<leaf>(idx); l && !l->theme.layer.raster)
        clipboard_ = *l;
}

void tree_model::request_stop()
{
    tasks_.request_stop();
    qInfo("stop requested");
}
