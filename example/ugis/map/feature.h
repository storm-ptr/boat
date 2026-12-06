// Andrew Naplavkov

#ifndef FEATURE_H
#define FEATURE_H

#include <QString>
#include <boat/geometry/vocabulary.hpp>
#include <optional>
#include <stop_token>

namespace boat::gui::caches {
struct cache;
}

class QPoint;
struct leaf;
struct viewport;

struct feature {
    boat::geometry::geographic::variant geom;
    ptrdiff_t leaf_index;
    QString attributes;
};

std::optional<feature> identify_feature(
    std::vector<leaf> const&,
    QPoint cursor,
    viewport const&,
    std::shared_ptr<boat::gui::caches::cache>,
    std::stop_token);

#endif  // FEATURE_H
