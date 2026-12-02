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
    auto row = rowCount();
    beginInsertRows({}, row, row);
    root_->children.push_back(
        std::make_unique<tree>(branch{named_source(val)}, root_.get()));
    endInsertRows();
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
    if (auto count = rowCount(idx))
        removeRows(0, count, idx);
    else
        Q_EMIT dataChanged(idx, idx);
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
    if (!idx.isValid())
        return {};
    switch (role) {
        case Qt::DisplayRole:
        case Qt::EditRole:
            if (auto l = item<leaf>(idx))
                return l->name();
            return QString::fromStdString(
                item<branch>(idx)->source.source_name);
        case Qt::CheckStateRole:
            if (auto l = item<leaf>(idx))
                return l->theme.hidden ? Qt::Unchecked : Qt::Checked;
            break;
    }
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
    if (item<leaf>(idx))
        ret |= Qt::ItemIsUserCheckable;
    if (item<branch>(idx))
        ret |= Qt::ItemIsEditable;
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

bool tree_model::removeRows(int position, int rows, QModelIndex const& parent)
{
    if (rows <= 0)
        return true;
    auto& children = to_tree(parent)->children;
    if (position < 0 || rows > std::ssize(children) - position)
        return false;
    beginRemoveRows(parent, position, position + rows - 1);
    children.erase(
        children.begin() + position, children.begin() + position + rows);
    endRemoveRows();
    return true;
}

void tree_model::copy_layer(QModelIndex const& idx)
{
    if (auto l = item<leaf>(idx); l && !l->theme.layer.raster)
        clipboard_ = *l;
}

void tree_model::on_pasted(QPersistentModelIndex per, leaf const& l)
{
    if (auto b = item<branch>(per); !b || b->state != branch_state::ready)
        return;
    auto ptr = to_tree(per);
    auto matches = [&lyr = l.theme.layer](auto const& child) {
        auto l = std::get_if<leaf>(&child->data);
        return l && l->theme.layer == lyr;
    };
    if (std::ranges::any_of(ptr->children, matches))
        return;
    auto row = rowCount(per);
    beginInsertRows(per, row, row);
    ptr->children.push_back(std::make_unique<tree>(l, ptr));
    endInsertRows();
}

void tree_model::finish_fetch(
    QPersistentModelIndex per,
    std::optional<tree_ptrs> children)
{
    auto b = item<branch>(per);
    if (!b || b->state != branch_state::fetching)
        return;
    b->state = children ? branch_state::ready : branch_state::blank;
    if (!children || children->empty()) {
        Q_EMIT dataChanged(per, per);
        return;
    }
    auto ptr = to_tree(per);
    for (auto& ch : *children)
        ch->parent = ptr;
    beginInsertRows(per, 0, static_cast<int>(children->size()) - 1);
    ptr->children = std::move(*children);
    endInsertRows();
}

void tree_model::request_stop()
{
    tasks_.request_stop();
    qInfo("stop requested");
}
