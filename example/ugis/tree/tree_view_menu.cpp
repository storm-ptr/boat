// Andrew Naplavkov

#include <QColorDialog>
#include <QContextMenuEvent>
#include <QInputDialog>
#include <QMenu>
#include <QMessageBox>
#include <QPen>
#include <boat/detail/uri.hpp>
#include "formats.h"
#include "map/map_view.h"
#include "select_source_dialog.h"
#include "tree_view.h"

static bool confirm(QWidget* parent, QString const& text)
{
    auto buttons = QMessageBox::Yes | QMessageBox::No;
    return QMessageBox::question(parent, {}, text, buttons, QMessageBox::No) ==
           QMessageBox::Yes;
}

void tree_view::add_style_actions(
    QMenu& menu,
    QPersistentModelIndex idx,
    leaf const& l)
{
    using boat::gui::theme;
    auto add_color = [&](char const* title, QColor current, auto field) {
        menu.addAction(title, this, [=, this] {
            auto color = QColorDialog::getColor(
                current, this, title, QColorDialog::ShowAlphaChannel);
            if (color.isValid())
                model_.set_style(idx, field, color.rgba());
        });
    };
    if (l.theme.fill)
        menu.addAction("clear fill", this, [this, idx] {
            model_.set_style(idx, &theme::fill, std::nullopt);
        });
    add_color("filling color", l.brush().color(), &theme::fill);
    add_color("outline color", l.pen().color(), &theme::color);
    menu.addAction(
        "outline width", this, [this, idx, current = l.pen().width()] {
            auto ok = false;
            auto width = QInputDialog::getInt(
                this, "outline width", {}, current, 0, 100, 1, &ok);
            if (ok)
                model_.set_style(idx, &theme::width, width);
        });
    menu.addSeparator();
}

void tree_view::save_scene()
{
    auto path = save_file(this, scene_filter, scene_path_);
    if (path.isEmpty())
        return;
    ensure_extension(path, "ugis");
    auto scene = model_.get_scene();
    scene.view = map_.view().view;
    if (write_scene(path, scene))
        scene_path_ = path;
    else
        QMessageBox::warning(this, {}, "save scene failed");
}

void tree_view::add_scene_actions(QMenu& menu, QPersistentModelIndex idx)
{
    menu.addAction("mount source", this, [this] {
        if (auto source = select_source(this))
            model_.mount(*source);
    });
    if (model_.is_mounted(idx))
        menu.addAction(
            "unmount source", this, [this, idx] { model_.unmount(idx); });
    menu.addSeparator();
    menu.addAction("new scene", this, [this] { replace_scene({}); });
    menu.addAction("open scene", this, [this] {
        if (auto path = open_file(this, scene_filter); !path.isEmpty())
            replace_scene(path);
    });
    menu.addAction("save scene", this, &tree_view::save_scene);
    if (model_.busy()) {
        menu.addSeparator();
        menu.addAction("cancel tasks", this, [this] {
            if (confirm(this, "cancel tasks?"))
                model_.request_stop();
        });
    }
}

void tree_view::contextMenuEvent(QContextMenuEvent* event)
{
    auto idx = QPersistentModelIndex{indexAt(event->pos())};
    auto l = model_.get<leaf>(idx);
    auto b = model_.get<branch>(idx);
    auto is_vector = l && !l->theme.layer.raster;
    auto menu = QMenu{this};
    auto add = [&](bool on, char const* title, auto fn) {
        if (on)
            menu.addAction(title, this, std::move(fn));
    };

    add(l || b, "describe in log", [&] { model_.describe(idx); });
    add(is_vector, "drop layer", [&] {
        if (confirm(this, "drop layer?"))
            model_.drop(idx);
    });
    add(bool(l), "locate on map", [&] { map_.locate(*l); });
    add(model_.can_refresh(idx), "refresh source", [&] {
        model_.refresh(idx);
    });
    add(bool(b), "rename source", [&] { edit(idx); });
    add(b && !boat::is_http_url(b->source.address), "sql", [&] {
        open_sql_(b->source);
    });
    menu.addSeparator();
    if (is_vector)
        add_style_actions(menu, idx, *l);

    add(is_vector, "copy layer", [&] { model_.copy_layer(idx); });
    add(bool(l), "copy layer as", [&] {
        if (auto file = select_layer_file(this, l->theme.layer.raster))
            model_.copy_layer_as(idx, file->path, file->driver);
    });
    add(model_.can_paste_to(idx), "paste layer", [&] {
        auto name = QInputDialog::getText(
            this,
            "paste layer",
            "table name",
            QLineEdit::Normal,
            model_.clipboard_name());
        if (!name.isEmpty())
            model_.paste_layer(idx, name);
    });
    menu.addSeparator();

    add_scene_actions(menu, idx);
    menu.exec(event->globalPos());
}
