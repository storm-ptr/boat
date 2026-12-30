// Andrew Naplavkov

#include "formats.h"
#include <QFileInfo>
#include <QStringList>
#include <boat/gdal/drivers.hpp>
#include <map>
#include "dialogs.h"

using namespace boat::gdal;
using enum driver_type;

static QString filter(driver const& drv)
{
    return QString{"%1 (*.%2)"}.arg(
        QString::fromStdString(drv.long_name),
        QString::fromStdString(drv.extensions).replace(' ', " *."));
}

std::optional<layer_file> select_layer_file(QWidget* parent, bool raster)
{
    auto formats = std::map<QString, driver>{};
    for (auto drv : drivers(raster ? Raster : Vector, driver_op::Create))
        formats.try_emplace(filter(drv), std::move(drv));
    auto filters = std::views::keys(formats) | std::ranges::to<QStringList>();
    auto selected = QString{};
    auto path = save_file(parent, filters.join(";;"), {}, &selected);
    auto it = formats.find(selected);
    if (it == formats.end())
        return {};
    auto& drv = it->second;
    if (!ensure_extension(parent, path, QString::fromStdString(drv.extensions)))
        return {};
    return layer_file{std::move(path), QString::fromStdString(drv.short_name)};
}

QString open_filter()
{
    auto list = QStringList{};
    for (auto type : {Raster, Vector})
        for (auto drv : drivers(type, driver_op::Open))
            list.append(filter(drv));
    list.sort();
    list.removeDuplicates();
    list.append("All files (*.*)");
    return list.join(";;");
}

bool ensure_extension(QWidget* parent, QString& path, QString const& extensions)
{
    if (path.isEmpty())
        return false;
    auto exts = extensions.split(' ');
    if (std::ranges::none_of(exts, [&](auto& ext) {
            return path.endsWith('.' + ext, Qt::CaseInsensitive);
        }))
        path += '.' + exts[0];
    return !QFileInfo::exists(path) ||
           confirm(parent, "overwrite " + path + "?");
}
