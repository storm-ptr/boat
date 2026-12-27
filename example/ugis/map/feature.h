// Andrew Naplavkov

#ifndef FEATURE_H
#define FEATURE_H

#include <QString>
#include <boat/db/rowset.hpp>
#include <memory>
#include <stop_token>
#include "geometry.h"

namespace boat::gui::caches {
struct cache;
}

class QPoint;
struct leaf;
struct viewport;

struct feature {
    geographic::variant geom;
    ptrdiff_t leaf_index;
    boat::db::rowset attributes;
    QString label;
    QString text;
};

std::shared_ptr<feature> identify_feature(
    std::vector<leaf> const&,
    QPoint cursor,
    viewport const&,
    std::shared_ptr<boat::gui::caches::cache>,
    std::stop_token);

#endif  // FEATURE_H
