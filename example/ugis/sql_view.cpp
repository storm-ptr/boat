// Andrew Naplavkov

#include "sql_view.h"
#include <QBoxLayout>
#include <QFontDatabase>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QTabWidget>
#include <boat/db/command.hpp>
#include <boat/db/io.hpp>
#include "db.h"

namespace {

QString format(boat::db::rowset rows)
{
    if (rows.columns.empty())
        return "completed";
    auto count = rows.rows.size();
    rows.rows.resize(std::min<>(count, 100uz));
    auto ret = QString::fromStdString(boat::concat(rows));
    ret +=
        rows.rows.size() == count
            ? QString("%1 rows").arg(count)
            : QString("%1 of %2 rows shown").arg(rows.rows.size()).arg(count);
    return ret;
}

}  // namespace

sql_view::sql_view(std::string address, QTabWidget* tabs)
    : QWidget(tabs), address_(std::move(address))
{
    auto run_button = new QPushButton{"run", this};
    cancel_ = new QPushButton{"cancel", this};
    cancel_->setEnabled(false);
    auto close = new QPushButton{"close", this};
    auto show_address = new QPushButton{"address", this};
    show_address->setCheckable(true);
    auto bar = new QHBoxLayout{};
    for (auto button : {run_button, cancel_, close, show_address}) {
        button->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        bar->addWidget(button);
    }
    auto address_field = new QLineEdit{QString::fromStdString(address_), this};
    address_field->setReadOnly(true);
    auto policy = address_field->sizePolicy();
    policy.setRetainSizeWhenHidden(true);
    address_field->setSizePolicy(policy);
    address_field->hide();
    bar->addWidget(address_field, 1);

    auto split = new QSplitter{Qt::Vertical, this};
    split->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    query_ = new QPlainTextEdit{split};
    output_ = new QPlainTextEdit{split};
    output_->setLineWrapMode(QPlainTextEdit::NoWrap);
    output_->setReadOnly(true);

    auto layout = new QVBoxLayout{this};
    layout->addLayout(bar);
    layout->addWidget(split, 1);
    connect(run_button, &QPushButton::clicked, this, &sql_view::run);
    connect(cancel_, &QPushButton::clicked, this, [this] {
        tasks_.request_stop();
    });
    connect(close, &QPushButton::clicked, this, [this, tabs] {
        closing_ = true;
        tabs->removeTab(tabs->indexOf(this));
        tasks_.request_stop();
        if (!tasks_.busy())
            deleteLater();
    });
    connect(
        show_address,
        &QPushButton::toggled,
        address_field,
        &QWidget::setVisible);
}

void sql_view::run()
{
    auto sql = query_->toPlainText().toStdString();
    if (sql.empty())
        return;
    tasks_.request_stop();
    cancel_->setEnabled(true);
    output_->clear();
    auto fut = tasks_.run([this, sql = std::move(sql)](auto tok) {
        if (tok.stop_requested())
            return;
        auto text = QString{};
        try {
            auto rows = make_command(address_)->exec(sql, tok);
            if (tok.stop_requested())
                return;
            text = format(std::move(rows));
        }
        catch (std::exception const& e) {
            qWarning("sql error: %s", e.what());
            text = "error: " + QString::fromUtf8(e.what());
        }
        post(this, [this, tok, text = std::move(text)] {
            if (!tok.stop_requested())
                output_->setPlainText(text);
        });
    });
    fut.then(this, [this] {
        auto busy = tasks_.busy();
        cancel_->setEnabled(busy);
        if (closing_ && !busy)
            deleteLater();
    });
}
