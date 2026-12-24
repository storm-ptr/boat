// Andrew Naplavkov

#include "main_window.h"
#include <QCoreApplication>
#include <QFontDatabase>
#include <QPlainTextEdit>
#include <QPointer>
#include <QSplitter>
#include <QTabWidget>
#include <numbers>
#include "map/map_view.h"
#include "sql_view.h"
#include "tree/tree_view.h"

namespace {

QtMessageHandler old_handler;
QPointer<QPlainTextEdit> log_ptr;

void message_handler(
    QtMsgType type,
    QMessageLogContext const& ctx,
    QString const& msg)
{
    post(
        QCoreApplication::instance(),
        [fmt = qFormatLogMessage(type, ctx, msg)] {
            if (log_ptr)
                log_ptr->appendPlainText(fmt);
        });
}

}  // namespace

main_window::main_window(QString const& scene_path)
{
    setWindowTitle("ugis");
    auto height = 600;
    auto width = qRound(height * std::numbers::phi);
    resize(width, height);

    auto log = new QPlainTextEdit{this};
    log->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    log->setReadOnly(true);
    log->setMaximumBlockCount(10'000);

    auto page = new QSplitter{Qt::Vertical, this};
    auto map = new map_view{page};
    page->addWidget(map->panel());
    page->setChildrenCollapsible(false);
    page->setStretchFactor(0, 1);
    page->setSizes({height, 1});

    auto tabs = new QTabWidget{this};
    tabs->setTabPosition(QTabWidget::East);
    tabs->setElideMode(Qt::ElideRight);
    tabs->addTab(page, "map");
    tabs->addTab(log, "log");
    connect(log, &QPlainTextEdit::textChanged, tabs, [tabs, log] {
        if (tabs->currentWidget() != log)
            tabs->setTabText(tabs->indexOf(log), "log *");
    });
    connect(tabs, &QTabWidget::currentChanged, log, [tabs, log](int index) {
        if (tabs->widget(index) == log)
            tabs->setTabText(index, "log");
    });

    auto open_sql = [tabs](auto const& source) {
        auto view = new sql_view{source.address, tabs};
        auto name = QString::fromStdString(source.source_name);
        auto index = tabs->addTab(view, name);
        tabs->setTabToolTip(index, name);
        tabs->setCurrentIndex(index);
        view->setFocus();
    };
    auto tree = new tree_view{*map, open_sql, this};
    connect(tree->model(), &QAbstractItemModel::modelReset, tabs, [tabs, page] {
        tabs->setCurrentWidget(page);  //< show map tab
    });

    auto splitter = new QSplitter{Qt::Horizontal, this};
    splitter->addWidget(tree);
    splitter->addWidget(tabs);
    auto tree_width = qRound(width / (std::numbers::phi + 1));
    splitter->setSizes({tree_width, width - tree_width});
    setCentralWidget(splitter);
    statusBar();  //< show status bar at startup

    qSetMessagePattern("[%{time hh:mm:ss}] %{type}: %{message}");
    log_ptr = log;
    old_handler = qInstallMessageHandler(message_handler);
    if (!scene_path.isEmpty())
        post(tree, [tree, scene_path] { tree->replace_scene(scene_path); });
}

main_window::~main_window()
{
    qInstallMessageHandler(old_handler);
    log_ptr.clear();
}
