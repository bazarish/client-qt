// Bazarish project (c) 2026
#include "MediaSource.hpp"

#include <MediaStore.hpp>

#include <algorithm>
#include <chrono>
#include <thread>

namespace bazarish::app {

namespace {

constexpr std::chrono::milliseconds kWaitStep{200};
constexpr std::chrono::minutes kGiveUpAfter{5};

}  // namespace

MediaSource::MediaSource(std::filesystem::path file, const SecretBytes& key, const qint64 size, QObject* parent)
    : QIODevice(parent)
    , file_(std::move(file))
    , size_(size)
    , cipher_(std::in_place, key)
{
    QIODevice::open(QIODevice::ReadOnly);
}

MediaSource::MediaSource(QByteArray carried, QObject* parent)
    : QIODevice(parent)
    , size_(carried.size())
    , carried_(std::move(carried))
{
    QIODevice::open(QIODevice::ReadOnly);
}

qint64 MediaSource::have() const
{
    if (!cipher_.has_value()) {
        return size_;
    }
    return std::min<qint64>(size_, static_cast<qint64>(client::storedMediaHave(file_)));
}

qint64 MediaSource::bytesAvailable() const
{
    return std::max<qint64>(0, have() - pos()) + QIODevice::bytesAvailable();
}

void MediaSource::close()
{
    closing_ = true;
    QIODevice::close();
}

qint64 MediaSource::readData(char* data, const qint64 maxSize)
{
    const qint64 at = pos();
    if (at >= size_) {
        return 0;
    }
    if (!cipher_.has_value()) {
        const qint64 take = std::min(maxSize, size_ - at);
        std::copy_n(carried_.constData() + at, take, data);
        return take;
    }
    const auto giveUp = std::chrono::steady_clock::now() + kGiveUpAfter;
    qint64 ready = have();
    while (ready <= at) {
        if (closing_ || std::chrono::steady_clock::now() > giveUp) {
            return -1;
        }
        std::this_thread::sleep_for(kWaitStep);
        ready = have();
    }
    const std::optional<std::filesystem::path> stored = client::storedMediaData(file_);
    if (!stored.has_value()) {
        return -1;
    }
    if (*stored != opened_ || !in_.is_open()) {
        in_ = std::ifstream(*stored, std::ios::binary);
        opened_ = *stored;
    }
    const qint64 take = std::min(maxSize, ready - at);
    in_.clear();
    in_.seekg(at);
    in_.read(data, take);
    const qint64 got = in_.gcount();
    if (got <= 0) {
        return -1;
    }
    cipher_->apply(static_cast<std::uint64_t>(at), reinterpret_cast<std::uint8_t*>(data), static_cast<std::size_t>(got));
    return got;
}

qint64 MediaSource::writeData(const char*, qint64)
{
    return -1;
}

}  // namespace bazarish::app
