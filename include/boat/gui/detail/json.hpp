// Andrew Naplavkov

#ifndef BOAT_GUI_JSON_HPP
#define BOAT_GUI_JSON_HPP

#include <boat/gui/scene.hpp>
#include <charconv>
#include <format>
#include <nlohmann/json.hpp>

namespace boat::gui {

using json = nlohmann::ordered_json;
constexpr unsigned max_group_depth = 32;

inline json::array_t const& array(json const& obj, char const* key)
{
    static auto const empty = json::array_t{};
    auto it = obj.find(key);
    return it == obj.end() ? empty : it->get_ref<json::array_t const&>();
}

inline uint32_t color(json const& value, char const* field)
{
    auto const& str = value.get_ref<std::string const&>();
    check((str.size() == 7 || str.size() == 9) && str.front() == '#', field);
    uint32_t ret = 0;
    auto [ptr, ec] =
        std::from_chars(str.data() + 1, str.data() + str.size(), ret, 16);
    check(ec == std::errc{} && ptr == str.data() + str.size(), field);
    return str.size() == 7 ? ret | 0xff000000 : ret;
}

inline std::string color(uint32_t value)
{
    return value >> 24 == 255 ? std::format("#{:06X}", value & 0xffffff)
                              : std::format("#{:08X}", value);
}

inline void validate(theme const& thm)
{
    check(!thm.layer.table_name.empty(), "table_name");
    check(!thm.layer.column_name.empty(), "column_name");
    check(std::isfinite(thm.width) && thm.width >= 0, "width");
}

inline theme read_theme(json const& obj)
{
    auto ret = theme{
        {.schema_name = obj.value("schema_name", std::string{}),
         .table_name = obj.at("table_name").get<std::string>(),
         .column_name = obj.at("column_name").get<std::string>(),
         .raster = obj.value("raster", false)}};
    ret.hidden = obj.value("hidden", false);
    ret.width = obj.value("width", ret.width);
    if (obj.contains("color"))
        ret.color = color(obj["color"], "color");
    if (obj.contains("fill"))
        ret.fill = color(obj["fill"], "fill");
    validate(ret);
    return ret;
}

inline group read_group(json const& obj, unsigned depth = 0)
{
    check(depth < max_group_depth, "group depth");
    auto ret = group{
        {.source_name = obj.value("source_name", std::string{}),
         .address = obj.at("address").get<std::string>()}};
    check(!ret.source.address.empty(), "address");
    for (auto const& child : array(obj, "children"))
        if (child.contains("address"))
            ret.children.emplace_back(read_group(child, depth + 1));
        else
            ret.children.emplace_back(read_theme(child));
    return ret;
}

inline json write_theme(theme const& thm)
{
    validate(thm);
    auto ret = json{
        {"table_name", thm.layer.table_name},
        {"column_name", thm.layer.column_name}};
    if (!thm.layer.schema_name.empty())
        ret["schema_name"] = thm.layer.schema_name;
    if (thm.layer.raster)
        ret["raster"] = true;
    if (thm.hidden)
        ret["hidden"] = true;
    if (thm.color != 0xff000000)
        ret["color"] = color(thm.color);
    if (thm.width != 1)
        ret["width"] = thm.width;
    if (thm.fill)
        ret["fill"] = color(*thm.fill);
    return ret;
}

inline json write_group(group const& grp, unsigned depth = 0)
{
    check(depth < max_group_depth, "group depth");
    check(!grp.source.address.empty(), "address");
    auto ret = json{{"address", grp.source.address}};
    if (!grp.source.source_name.empty())
        ret["source_name"] = grp.source.source_name;
    for (auto const& child : grp.children)
        if (auto thm = std::get_if<theme>(&child))
            ret["children"].push_back(write_theme(*thm));
        else
            ret["children"].push_back(
                write_group(std::get<group>(child), depth + 1));
    return ret;
}

}  // namespace boat::gui

#endif  // BOAT_GUI_JSON_HPP
