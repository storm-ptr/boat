// Andrew Naplavkov

#ifndef TASK_GROUP_H
#define TASK_GROUP_H

#include <QThreadPool>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>
#include <concepts>
#include <stop_token>
#include <utility>
#include <vector>

template <std::invocable F>
void post(QObject* obj, F&& fn)
{
    QMetaObject::invokeMethod(obj, std::forward<F>(fn), Qt::QueuedConnection);
}

class task_group {
    std::vector<QFuture<void>> futures_;
    QThreadPool pool_;
    std::stop_source source_;

public:
    explicit task_group(int num_threads = QThread::idealThreadCount())
    {
        pool_.setMaxThreadCount(num_threads);
        pool_.setThreadPriority(QThread::LowPriority);
    }

    ~task_group() { source_.request_stop(); }

    template <std::invocable<std::stop_token> F>
    QFuture<void> run(F&& fn)
    {
        std::erase_if(futures_, [](auto& fut) { return fut.isFinished(); });
        return futures_.emplace_back(QtConcurrent::run(
            &pool_, std::forward<F>(fn), source_.get_token()));
    }

    bool busy() const
    {
        return std::ranges::any_of(futures_, &QFuture<void>::isRunning);
    }

    void request_stop()
    {
        source_.request_stop();
        source_ = std::stop_source{};
    }
};

#endif  // TASK_GROUP_H
