// Andrew Naplavkov

#ifndef SQL_VIEW_H
#define SQL_VIEW_H

#include <QWidget>
#include <string>
#include "task_group.h"

class QPlainTextEdit;
class QPushButton;
class QTabWidget;

class sql_view : public QWidget {
public:
    sql_view(std::string address, QTabWidget*);

private:
    void run();

    std::string address_;
    QPlainTextEdit* query_;
    QPlainTextEdit* output_;
    QPushButton* cancel_;
    bool closing_{};
    task_group tasks_{1};
};

#endif  // SQL_VIEW_H
