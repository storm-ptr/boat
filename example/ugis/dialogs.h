// Andrew Naplavkov

#ifndef DIALOGS_H
#define DIALOGS_H

#include <QString>

class QWidget;

bool confirm(QWidget*, QString const& text);
QString open_file(QWidget*, QString const& filter);

QString save_file(
    QWidget*,
    QString const& filter,
    QString const& path = {},
    QString* selected = nullptr);

#endif  // DIALOGS_H
