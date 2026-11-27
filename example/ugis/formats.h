// Andrew Naplavkov

#ifndef FORMATS_H
#define FORMATS_H

#include <QString>
#include <optional>

class QWidget;

constexpr auto scene_filter = "ugis scene (*.ugis)";

struct layer_file {
    QString path;
    QString driver;
};

std::optional<layer_file> select_layer_file(QWidget*, bool raster);
QString open_filter();
QString open_file(QWidget*, QString const& filter);

QString save_file(
    QWidget*,
    QString const& filter,
    QString const& path = {},
    QString* selected = nullptr);

QString ensure_extension(QString path, QString const& extension);

#endif  // FORMATS_H
