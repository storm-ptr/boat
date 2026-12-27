// Andrew Naplavkov

#ifndef GEOMETRY_H
#define GEOMETRY_H

#include <boat/geometry/model.hpp>
#include <optional>

class QString;

using boat::geometry::geographic;

geographic::variant checked_join(geographic::geometry_collection const&);
QString coordinate_text(geographic::point const&);
void correct_geometry(geographic::variant&);
QString geometry_text(geographic::variant const&);
std::optional<geographic::point> last_point(geographic::variant const&);
std::optional<geographic::point> parse_coordinates(QString const&);

#endif  // GEOMETRY_H
