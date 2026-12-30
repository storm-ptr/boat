// Andrew Naplavkov

#include "dialogs.h"
#include <QFileDialog>
#include <QMessageBox>

bool confirm(QWidget* parent, QString const& text)
{
    auto buttons = QMessageBox::Yes | QMessageBox::No;
    return QMessageBox::question(parent, {}, text, buttons, QMessageBox::No) ==
           QMessageBox::Yes;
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
    using enum QFileDialog::Option;
    auto opts = DontConfirmOverwrite | DontUseNativeDialog;
    return QFileDialog::getSaveFileName(
        parent, {}, path, filter, selected, opts);
}
