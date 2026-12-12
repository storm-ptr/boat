// Andrew Naplavkov

#ifndef VIEWPORT_H
#define VIEWPORT_H

#include <boat/gui/scene.hpp>

struct viewport {
    boat::gui::view view;
    boat::geometry::raster::point extent;
};

boat::geometry::geographic::polygon visible_domain(
    boat::geometry::geographic::point const& center);

std::optional<boat::geometry::geographic::geometry_collection> project(
    viewport const&,
    boat::geometry::geographic::variant const&);

#endif  // VIEWPORT_H
