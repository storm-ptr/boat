// Andrew Naplavkov

#include <QDir>
#include <QPen>
#include <QSaveFile>
#include <boat/detail/string.hpp>
#include <boat/detail/uri.hpp>
#include <boat/gui/scene_json.hpp>
#include "tree.h"

namespace {

tree_ptr from_source(boat::gui::source const& in, tree* parent)
{
    auto state =
        in.children.empty() ? branch_state::blank : branch_state::ready;
    auto ret =
        std::make_unique<tree>(branch{named_source(in.db), state}, parent);
    for (auto const& child : in.children)
        if (auto thm = std::get_if<boat::gui::theme>(&child))
            ret->children.push_back(
                std::make_unique<tree>(leaf{*thm, in.db.address}, ret.get()));
        else
            ret->children.push_back(
                from_source(std::get<boat::gui::source>(child), ret.get()));
    return ret;
}

boat::gui::source to_source(tree const& in)
{
    auto ret = boat::gui::source{std::get<branch>(in.data).source};
    for (auto const& child : in.children)
        if (auto l = std::get_if<leaf>(&child->data))
            ret.children.emplace_back(l->theme);
        else
            ret.children.emplace_back(to_source(*child));
    return ret;
}

}  // namespace

QString leaf::name() const
{
    auto& lyr = theme.layer;
    return QString::fromStdString(boat::concat(
        lyr.schema_name,
        lyr.schema_name.empty() ? "" : ".",
        lyr.table_name,
        ".",
        lyr.column_name));
}

QPen leaf::pen() const
{
    return {QColor::fromRgba(theme.color), theme.width};
}

QBrush leaf::brush() const
{
    return theme.fill ? QBrush{QColor::fromRgba(*theme.fill)} : QBrush{};
}

boat::db::source named_source(boat::db::source source, std::string fallback)
{
    if (!QString::fromStdString(source.source_name).trimmed().isEmpty())
        return source;
    auto file = QFileInfo{QString::fromStdString(source.address)};
    if (file.isFile() || file.isDir()) {
        auto name = file.fileName();
        source.source_name =
            (name.isEmpty() ? file.dir().dirName() : name).toStdString();
        return source;
    }
    source.source_name = std::move(fallback);
    try {
        auto uri = boat::uri::parse(source.address);
        if (!uri.host_spec.empty() || !uri.path.empty())
            source.source_name = boat::concat(
                uri.host_spec, uri.path.empty() ? "" : "/", uri.path);
    }
    catch (std::exception const&) {
    }
    return source;
}

tree_ptr from_scene(boat::gui::scene const& in)
{
    auto ret = std::make_unique<tree>(branch{.state = branch_state::ready});
    for (auto const& source : in.sources)
        ret->children.push_back(from_source(source, ret.get()));
    return ret;
}

boat::gui::scene to_scene(tree const& in)
{
    auto ret = boat::gui::scene{};
    for (auto const& source : in.children)
        ret.sources.push_back(to_source(*source));
    return ret;
}

boat::gui::scene read_scene(QString const& path)
{
    auto file = QFile{path};
    boat::check(file.open(QIODevice::ReadOnly), "cannot open scene");
    auto text = file.readAll();
    boat::check(file.error() == QFileDevice::NoError, "cannot read scene");
    return boat::gui::read_scene_json(text.toStdString());
}

bool write_scene(QString const& path, boat::gui::scene const& in)
try {
    auto text = boat::gui::write_scene_json(in);
    auto file = QSaveFile{path};
    return file.open(QIODevice::WriteOnly) &&
           file.write(text.data(), static_cast<qint64>(text.size())) ==
               static_cast<qint64>(text.size()) &&
           file.commit();
}
catch (std::exception const&) {
    return false;
}
