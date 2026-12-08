// Bazarish project (c) 2026
#pragma once

#include <QObject>
#include <QString>

#include <chrono>
#include <optional>
#include <thread>

namespace bazarish::app {

void clearConvertedCopies();
bool isConvertedCopy(const QString& path);

class VideoConversion : public QObject {
    Q_OBJECT
public:
    VideoConversion(const QString& from, const QString& name, std::optional<std::chrono::milliseconds> cut,
        QObject* parent);
    ~VideoConversion() override;
    void start();

signals:
    void converting();
    void progress(double fraction);
    void ready(const QString& path);
    void failed(const QString& error);

private:
    QString from_;
    QString name_;
    std::optional<std::chrono::milliseconds> cut_;
    std::jthread worker_;
};

}  // namespace bazarish::app
