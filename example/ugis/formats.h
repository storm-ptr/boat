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
bool ensure_extension(QWidget*, QString& path, QString const& extensions);

#endif  // FORMATS_H
