// Andrew Naplavkov

#include "geometry.h"
#include <QList>
#include <QString>
#include <QStringView>
#include <boat/geometry/utility.hpp>
#include <boost/geometry/algorithms/area.hpp>
#include <boost/geometry/algorithms/correct.hpp>
#include <boost/geometry/algorithms/is_valid.hpp>
#include <boost/geometry/algorithms/length.hpp>
#include <boost/geometry/algorithms/unique.hpp>

namespace bg = boost::geometry;
namespace geo = boat::geometry;
using point = geographic::point;
using variant = geographic::variant;

variant checked_join(geographic::geometry_collection const& coll)
{
    auto var = geo::join(coll);
    auto msg = std::string{};
    if (auto pg = std::get_if<geographic::multi_polygon>(&var);
        pg && !bg::is_valid(*pg, msg)) {
        qWarning("ruler GeometryCollection: %s", msg.data());
        return coll;
    }
    return var;
}

QString coordinate_text(point const& p)
{
    return QString::asprintf("lon: %.6f, lat: %.6f", p.x(), p.y());
}

void correct_geometry(variant& geom)
{
    geo::visitor([](geo::single auto& v) {
        bg::unique(v);
        bg::correct(v);
    })(geom);
}

constexpr auto measure = boat::overloaded{
    [](geo::linear auto const& line) {
        auto length = double(bg::length(
            line, bg::strategies::length::geographic<bg::strategy::karney>{}));
        return length < 1e3 ? QString::asprintf("%.0f m", length)
                            : QString::asprintf("%.2f km", length / 1e3);
    },
    [](geo::polygonal auto const& polygon) {
        auto area = std::abs(bg::area(polygon));
        return area < 1e6 ? QString::asprintf("%.0f m\xc2\xb2", area)
                          : QString::asprintf("%.2f km\xc2\xb2", area / 1e6);
    },
    [](auto const&) { return QString{}; }};

QString geometry_text(variant const& geom)
{
    return std::visit(measure, geom);
}

std::optional<point> last_point(variant const& geom)
{
    return [](this auto&& self, auto const& v) -> std::optional<point> {
        if constexpr (geo::point<decltype(v)>)
            return v;
        else if constexpr (geo::polygon<decltype(v)>)
            return self(v.inners()).or_else([&] { return self(v.outer()); });
        else if constexpr (geo::dynamic<decltype(v)>)
            return std::visit(self, v);
        else {
            for (auto& part : v | std::views::reverse)
                if (auto p = self(part))
                    return p;
            return {};
        }
    }(geom);
}

std::optional<point> parse_coordinates(QString const& text)
{
    auto parts = QStringView{text}.split(u',');
    if (parts.size() != 2)
        return {};
    bool lon_ok, lat_ok;
    auto lon = parts[0].toDouble(&lon_ok), lat = parts[1].toDouble(&lat_ok);
    if (lon_ok && lat_ok && std::abs(lon) <= 180. && std::abs(lat) <= 90.)
        return point{lon, lat};
    return {};
}
