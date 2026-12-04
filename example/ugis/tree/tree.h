// Andrew Naplavkov

#ifndef TREE_H
#define TREE_H

#include <QtGui/qwindowdefs.h>
#include <boat/gui/caches/cache.hpp>
#include <boat/gui/scene.hpp>

enum class branch_state { blank, fetching, ready };

struct branch {
    boat::db::source source;
    branch_state state{};
};

struct leaf {
    boat::gui::theme theme;
    std::string address;
    size_t cache_key = boat::gui::caches::next_key();

    QString name() const;
    QPen pen() const;
    QBrush brush() const;
};

struct tree;
using tree_ptr = std::unique_ptr<tree>;
using tree_ptrs = std::vector<tree_ptr>;

struct tree {
    std::variant<branch, leaf> data;
    tree* parent{};
    tree_ptrs children;

    QString name() const;
};

boat::db::source named_source(
    boat::db::source,
    std::string fallback = "source");

tree_ptr from_scene(boat::gui::scene const&);
boat::gui::scene to_scene(tree const&);
boat::gui::scene read_scene(QString const& path);
bool write_scene(QString const& path, boat::gui::scene const&);

#endif  // TREE_H
