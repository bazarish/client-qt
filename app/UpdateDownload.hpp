// Bazarish project (c) 2026
#pragma once

#include "LatestRelease.hpp"
#include "TorrentShelf.hpp"

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantMap>

#include <filesystem>
#include <memory>

namespace bazarish::app {

// The application's own file of a release: fetched as a torrent, seeded for an hour, then forgotten.
class UpdateDownload : public QObject {
    Q_OBJECT
public:
    explicit UpdateDownload(std::filesystem::path folder, QObject* parent = nullptr);

    void start();
    // An empty destination: the application's own folder, where the file goes with the download.
    void fetch(const ReleaseFile& file, const QString& destination);
    void stop();
    void close();

signals:
    // Empty when there is none.
    void changed(const QVariantMap& row);

private:
    void look();
    void giveName(const std::filesystem::path& unverified);
    void refuse(const std::filesystem::path& file);
    void fail(const QString& phase);
    void tell(const QVariantMap& row);
    client::TorrentShelf& shelf(i2p::Router& router);

    const std::filesystem::path folder_;
    QTimer looking_;
    std::unique_ptr<client::TorrentShelf> shelf_;
    QVariantMap told_;
};

}  // namespace bazarish::app
