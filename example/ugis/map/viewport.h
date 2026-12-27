// Andrew Naplavkov

#ifndef VIEWPORT_H
#define VIEWPORT_H

#include <boat/gui/scene.hpp>
#include "geometry.h"

struct viewport {
    boat::gui::view view;
    boat::geometry::raster::point extent;
};

geographic::polygon visible_domain(geographic::point const& center);

#endif  // VIEWPORT_H
