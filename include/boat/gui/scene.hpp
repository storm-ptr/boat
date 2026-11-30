// Andrew Naplavkov

#ifndef BOAT_GUI_SCENE_HPP
#define BOAT_GUI_SCENE_HPP

#include <boat/db/meta.hpp>
#include <optional>

namespace boat::gui {

struct view {
    geometry::geographic::point center{0, 0};
    double resolution = 9'783.94;  ///< Metres per pixel.
};

struct theme {
    db::layer layer{};
    uint32_t color = 0xff000000;   ///< ARGB.
    double width = 1;              ///< Pixels; 0 selects a cosmetic pen.
    std::optional<uint32_t> fill;  ///< ARGB.
    bool hidden = false;
};

struct group {
    db::source source;
    std::vector<std::variant<theme, group>> children;
};

struct scene {
    std::vector<group> groups;
    gui::view view;
};

}  // namespace boat::gui

#endif  // BOAT_GUI_SCENE_HPP
