// Andrew Naplavkov

#include <QDebug>
#include <boat/db/catalog.hpp>
#include <boat/db/io.hpp>
#include <boat/geometry/algorithm.hpp>
#include <boat/geometry/srs.hpp>
#include <filesystem>
#include "copy_layer.h"
#include "db.h"
#include "tree_model.h"

namespace geo = boat::geometry;

namespace {

tree_ptrs fetch_children(boat::db::source const& src)
{
    auto cat = make_catalog(src.address);
    auto ret = tree_ptrs{};
    for (auto& source : cat->sources())
        ret.push_back(std::make_unique<tree>(branch{named_source(source)}));
    for (auto& lyr : cat->layers())
        ret.push_back(std::make_unique<tree>(
            leaf{{.layer = lyr, .hidden = true}, src.address}));
    std::ranges::sort(ret, {}, &tree::name);
    qInfo() << "fetched" << ret.size() << "items from" << src.source_name;
    return ret;
}

void run(task_group& tasks, auto fn)
{
    tasks.run([fn = std::move(fn)](auto tok) mutable {
        try {
            fn(tok);
        }
        catch (std::exception const& e) {
            qWarning() << e.what();
        }
    });
}

}  // namespace

void tree_model::add_geometry(
    QModelIndex const& idx,
    boat::geometry::geographic::variant geom)
{
    auto l = item<leaf>(idx);
    if (!l || l->theme.layer.raster)
        return;
    auto per = QPersistentModelIndex{idx};
    run(tasks_, [this, per, l = *l, geom = std::move(geom)](auto tok) mutable {
        if (tok.stop_requested())
            return;
        auto& layer = l.theme.layer;
        auto cat = make_catalog(l.address, true);
        auto tbl = cat->get_table(layer.schema_name, layer.table_name);
        auto& col = boat::db::find(tbl.columns, layer.column_name);
        boost::geometry::correct(geom);
        auto crs = geo::make_srs_variant(col.epsg, col.proj4);
        auto out = geo::transform(geo::forward(geo::transformation(crs)))(geom);
        boat::check(!!out, "cannot transform ruler geometry");
        if (tok.stop_requested())
            return;
        cat->insert(tbl, {{col.column_name}, {{boat::db::to_variant(*out)}}});
        cat.reset();
        post(this, [this, per] {
            if (auto l = item<leaf>(per)) {
                l->cache_key = boat::gui::caches::next_key();
                Q_EMIT dataChanged(per, per);
            }
        });
    });
}

void tree_model::copy_layer_as(
    QModelIndex const& idx,
    QString const& path,
    QString const& driver)
{
    auto l = item<leaf>(idx);
    if (!l)
        return;
    clipboard_.reset();
    auto adr = path.toStdString();
    auto drv = driver.toStdString();
    run(tasks_, [=, this, l = *l](auto tok) {
        if (auto& lyr = l.theme.layer; lyr.raster)
            copy_raster(l, adr.data(), drv.data(), tok);
        else
            copy_vector(l, adr.data(), drv.data(), lyr.table_name.data(), tok);
        make_catalog(adr);
        post(this, [=] {
            if (tok.stop_requested())
                return;
            mount(
                {.source_name = std::filesystem::path(adr).filename().string(),
                 .address = adr});
            qInfo() << "copy_layer_as completed";
        });
    });
}

void tree_model::describe(QModelIndex const& idx)
{
    if (auto b = item<branch>(idx)) {
        qInfo().noquote().nospace() << "\n" << b->source.address;
        return;
    }
    auto l = item<leaf>(idx);
    if (!l)
        return;
    run(tasks_, [l = *l](auto tok) {
        if (tok.stop_requested())
            return;
        auto cat = make_catalog(l.address);
        if (auto& lyr = l.theme.layer; lyr.raster)
            qInfo().noquote() << boat::concat(cat->get_raster(lyr));
        else
            qInfo().noquote() << boat::concat(
                cat->get_table(lyr.schema_name, lyr.table_name));
    });
}

void tree_model::drop(QModelIndex const& idx)
{
    auto l = item<leaf>(idx);
    if (!l || l->theme.layer.raster)
        return;
    auto per = QPersistentModelIndex{idx};
    auto adr = l->address;
    auto scm = l->theme.layer.schema_name;
    auto tbl = l->theme.layer.table_name;
    run(tasks_, [=](auto tok) {
        if (tok.stop_requested())
            return;
        make_catalog(adr, true)->drop(scm, tbl);
        qInfo() << "dropped" << boat::concat(scm, scm.empty() ? "" : ".", tbl);
        post(this, [this, per] {
            if (per.isValid() && item<leaf>(per))
                removeRows(per.row(), 1, per.parent());
        });
    });
}

void tree_model::fetchMore(QModelIndex const& idx)
{
    auto per = QPersistentModelIndex{idx};
    auto b = item<branch>(per);
    if (!b || b->state != branch_state::blank)
        return;
    b->state = branch_state::fetching;
    tasks_.run([this, per, src = b->source](auto tok) {
        auto children = std::optional<tree_ptrs>{};
        try {
            if (!tok.stop_requested())
                children = fetch_children(src);
        }
        catch (std::exception const& e) {
            qWarning() << e.what();
        }
        post(this, [this, tok, per, children = std::move(children)] mutable {
            finish_fetch(
                per, tok.stop_requested() ? std::nullopt : std::move(children));
        });
    });
}

void tree_model::paste_layer(QModelIndex const& idx, QString const& name)
{
    if (!can_paste_to(idx))
        return;
    auto per = QPersistentModelIndex{idx};
    auto b = item<branch>(idx);
    run(tasks_,
        [=,
         this,
         l = *clipboard_,
         adr = b->source.address,
         nm = name.toStdString()](auto tok) {
            post(
                this,
                [=,
                 this,
                 l = copy_vector(l, adr.data(), nullptr, nm.data(), tok)] {
                    if (tok.stop_requested())
                        return;
                    on_pasted(per, l);
                    qInfo() << "paste_layer completed";
                });
        });
}
