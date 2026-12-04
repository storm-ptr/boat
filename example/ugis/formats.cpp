// Andrew Naplavkov

#include "formats.h"
#include <QFileDialog>
#include <boat/gdal/drivers.hpp>
#include <map>

using namespace boat::gdal;
using enum driver_type;

static QString filter(driver const& drv)
{
    return QString{"%1 (*.%2)"}.arg(
        QString::fromStdString(drv.long_name),
        QString::fromStdString(drv.extensions).replace(' ', " *."));
}

QString open_file(QWidget* parent, QString const& filter)
{
    return QFileDialog::getOpenFileName(
        parent, {}, {}, filter, nullptr, QFileDialog::DontUseNativeDialog);
}

QString save_file(
    QWidget* parent,
    QString const& filter,
    QString const& path,
    QString* selected)
{
    return QFileDialog::getSaveFileName(
        parent, {}, path, filter, selected, QFileDialog::DontUseNativeDialog);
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
    if (path.isEmpty() || it == formats.end())
        return {};
    auto& drv = it->second;
    ensure_extension(path, QString::fromStdString(drv.extensions));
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

void ensure_extension(QString& path, QString const& extensions)
{
    auto exts = extensions.split(' ');
    for (auto& ext : exts)
        if (path.endsWith('.' + ext, Qt::CaseInsensitive))
            return;
    path += '.' + exts[0];
}
