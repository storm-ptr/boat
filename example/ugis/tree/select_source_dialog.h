// Andrew Naplavkov

#ifndef SELECT_SOURCE_DIALOG_H
#define SELECT_SOURCE_DIALOG_H

#include <boat/db/meta.hpp>
#include <optional>

class QWidget;

std::optional<boat::db::source> select_source(QWidget* parent);

#endif  // SELECT_SOURCE_DIALOG_H
