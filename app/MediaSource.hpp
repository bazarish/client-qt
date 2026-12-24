// Bazarish project (c) 2026
#pragma once

#include <FileVault.hpp>
#include <TorrentBuild.hpp>

#include <QByteArray>
#include <QIODevice>

#include <atomic>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>

namespace bazarish::app {

class MediaSource final : public QIODevice {
    Q_OBJECT
public:
    MediaSource(std::shared_ptr<const client::FileVault> vault, std::filesystem::path file, const SecretBytes& key,
        qint64 size, QObject* parent = nullptr);
    // A plain file, coming in as far as note says; with no note, whole.
    MediaSource(std::filesystem::path file, std::shared_ptr<const client::FileVault> vault,
        std::filesystem::path note, qint64 size, QObject* parent = nullptr);
    MediaSource(QByteArray carried, QObject* parent = nullptr);

    bool isSequential() const override { return false; }
    qint64 size() const override { return size_; }
    qint64 bytesAvailable() const override;
    bool atEnd() const override;
    // Any thread: a read waiting for data ends, and every later one fails.
    void abandon();

protected:
    qint64 readData(char* data, qint64 maxSize) override;
    qint64 writeData(const char* data, qint64 maxSize) override;

private:
    qint64 have() const;
    bool endsAt(qint64 at, qint64 ready) const;
    qint64 fetch(qint64 at, char* data, qint64 maxSize);
    bool headKnown();

    const std::shared_ptr<const client::FileVault> vault_;
    const std::filesystem::path file_;
    const std::filesystem::path note_;
    const qint64 size_;
    const QByteArray carried_;
    std::optional<client::TorrentCipher> cipher_;
    std::filesystem::path opened_;
    std::ifstream in_;
    std::atomic<bool> abandoned_{false};
    bool headChecked_ = false;
    qint64 readTo_ = 0;
};

}  // namespace bazarish::app
