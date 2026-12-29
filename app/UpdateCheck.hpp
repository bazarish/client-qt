// Bazarish project (c) 2026
#pragma once

#include "LatestRelease.hpp"

#include <QObject>
#include <QTimer>

#include <optional>
#include <stop_token>

namespace bazarish::app {

class UpdateCheck : public QObject {
    Q_OBJECT
public:
    explicit UpdateCheck(QObject* parent = nullptr);
    ~UpdateCheck() override;

    void start();
    void setEnabled(bool on);
    // The clock of a sleeping device stood still.
    void deviceWoke();
    void stop();

signals:
    void found(const bazarish::app::LatestRelease& latest);

private:
    void arm();
    void check();
    void finish(const std::optional<LatestRelease>& latest);

    QTimer due_;
    bool running_ = false;
    std::stop_source stop_;
};

}  // namespace bazarish::app
