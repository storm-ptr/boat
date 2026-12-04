// Andrew Naplavkov

#include "tree_model.h"

static bool same_item(tree const& a, tree const& b)
{
    if (a.data.index() != b.data.index())
        return false;
    if (auto l = std::get_if<leaf>(&a.data))
        return l->theme.layer == std::get<leaf>(b.data).theme.layer;
    return std::get<branch>(a.data).source.address ==
           std::get<branch>(b.data).source.address;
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

void tree_model::insert_children(
    QModelIndex const& parent,
    int row,
    std::span<tree_ptr> added)
{
    auto ptr = to_tree(parent);
    for (auto& ch : added)
        ch->parent = ptr;
    beginInsertRows(parent, row, row + int(added.size()) - 1);
    ptr->children.insert_range(
        ptr->children.begin() + row, added | std::views::as_rvalue);
    endInsertRows();
}

void tree_model::on_pasted(QPersistentModelIndex per, leaf const& l)
{
    if (auto b = item<branch>(per); !b || b->state != branch_state::ready)
        return;
    auto ch = std::make_unique<tree>(l);
    if (std::ranges::none_of(to_tree(per)->children, [&](auto& old) {
            return same_item(*old, *ch);
        }))
        insert_children(per, rowCount(per), {&ch, 1});
}

void tree_model::finish_fetch(
    QPersistentModelIndex per,
    std::optional<tree_ptrs> children)
{
    auto b = item<branch>(per);
    if (!b || b->state != branch_state::fetching)
        return;
    auto& rows = to_tree(per)->children;
    b->state =
        children || !rows.empty() ? branch_state::ready : branch_state::blank;
    if (!children) {
        Q_EMIT dataChanged(per, per);
        return;
    }
    auto count = int(children->size());
    for (int row = 0; row < count;) {
        auto& next = (*children)[row];
        auto first = rows.begin() + row;
        auto it = std::find_if(
            first, rows.end(), [&](auto& ch) { return same_item(*ch, *next); });
        if (it == rows.end()) {
            auto n = first == it ? count - row : 1;
            insert_children(per, row, std::span{*children}.subspan(row, n));
            row += n;
            continue;
        }
        if (it != first) {
            auto from = int(it - rows.begin());
            beginMoveRows(per, from, from, per, row);
            std::rotate(first, it, it + 1);
            endMoveRows();
        }
        if (auto l = std::get_if<leaf>(&(*first)->data))
            l->cache_key = std::get<leaf>(next->data).cache_key;
        else
            std::get<branch>((*first)->data).source =
                std::move(std::get<branch>(next->data).source);
        ++row;
    }
    removeRows(count, rowCount(per) - count, per);
    if (count)
        Q_EMIT dataChanged(index(0, 0, per), index(count - 1, 0, per));
    else
        Q_EMIT dataChanged(per, per);
}
