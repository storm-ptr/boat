// Andrew Naplavkov

#include "select_source_dialog.h"
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardItemModel>
#include <boat/detail/address.hpp>
#include "dialogs.h"
#include "formats.h"
#include "tree.h"

namespace {

void add_group(QComboBox* box, QString const& header, QStringList items)
{
    if (box->count())
        box->insertSeparator(box->count());
    box->addItem(header);
    auto sep =
        qobject_cast<QStandardItemModel*>(box->model())->item(box->count() - 1);
    auto font = box->font();
    font.setBold(true);
    sep->setFont(font);
    sep->setFlags(Qt::NoItemFlags);
    items.sort();
    box->addItems(items);
}

void populate(QComboBox* address)
{
    auto gdal = QStringList{
        boat::config::mysql_gdal_address.data(),
        boat::config::postgres_gdal_address.data(),
        R"(wms:https://gibs.earthdata.nasa.gov/twms/epsg4326/best/twms.cgi?request=GetTileService)",
        "/vsicurl/https://download.osgeo.org/gdal/data/gtiff/small_world.tif",
        R"(/vsicurl/https://raw.githubusercontent.com/OSGeo/gdal/master/autotest/ogr/data/shp/CoHI_GCS12.shp)"};
    if (auto adr = boat::config::mssql_gdal_address(); !adr.empty())
        gdal.append(QString::fromStdString(adr));
    add_group(address, "gdal", std::move(gdal));
    add_group(
        address,
        "slippy",
        {"http://mt.google.com/vt/lyrs=s&z={z}&x={x}&y={y}?agent=ugis",
         "https://tile.openstreetmap.org/{z}/{x}/{y}.png?agent=ugis&ssl=0"});
    auto sql = QStringList{
        boat::config::mysql_address.data(),
        boat::config::postgres_address.data(),
        "sqlite:///C:/home/gis_data/sqlite/california_roads.sqlite"};
    for (auto& adr : boat::config::odbc_address())
        sql.append(QString::fromStdString(adr));
    add_group(address, "sql", std::move(sql));
    address->setCurrentIndex(-1);
}

}  // namespace

std::optional<boat::db::source> select_source(QWidget* parent)
{
    auto dialog = QDialog{parent};
    dialog.setWindowTitle("select source");
    dialog.resize(640, 0);
    auto name = QLineEdit{};
    auto address = QComboBox{};
    address.setEditable(true);
    address.setInsertPolicy(QComboBox::NoInsert);
    populate(&address);
    address.setSizeAdjustPolicy(
        QComboBox::AdjustToMinimumContentsLengthWithIcon);
    address.setMinimumContentsLength(60);
    auto source = [&] {
        return boat::db::source{
            name.text().toStdString(), address.currentText().toStdString()};
    };
    auto browse = QPushButton{"..."};
    QObject::connect(&browse, &QPushButton::clicked, &dialog, [&] {
        if (auto path = open_file(&dialog, open_filter()); !path.isEmpty()) {
            address.setEditText(path);
            if (name.text().trimmed().isEmpty())
                name.setText(QFileInfo(path).fileName());
        }
    });
    auto address_row = new QHBoxLayout{};
    address_row->addWidget(&address, 1);
    address_row->addWidget(&browse);
    auto form = QFormLayout{&dialog};
    form.addRow("name", &name);
    form.addRow("address", address_row);
    auto buttons =
        QDialogButtonBox{QDialogButtonBox::Ok | QDialogButtonBox::Cancel};
    auto ok = buttons.button(QDialogButtonBox::Ok);
    auto update_ok = [&, ok] {
        ok->setEnabled(
            !name.text().trimmed().isEmpty() &&
            !address.currentText().trimmed().isEmpty());
    };
    QObject::connect(
        &buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(
        &buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(&name, &QLineEdit::textChanged, ok, update_ok);
    QObject::connect(&address, &QComboBox::editTextChanged, ok, update_ok);
    QObject::connect(&address, &QComboBox::activated, &dialog, [&] {
        if (name.text().trimmed().isEmpty())
            name.setText(
                QString::fromStdString(named_source(source(), "").source_name));
    });
    form.addRow(&buttons);
    update_ok();
    if (dialog.exec() == QDialog::Accepted)
        return source();
    return {};
}
