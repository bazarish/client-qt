// Bazarish project (c) 2026
#include "MediaSource.hpp"

#include <MediaStore.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <string_view>
#include <stdexcept>
#include <system_error>
#include <thread>

namespace bazarish::app {

namespace {

constexpr std::chrono::milliseconds kWaitStep{200};
constexpr std::chrono::minutes kGiveUpAfter{5};
// A read this far past what is in jumps ahead of an in-order fetch, as to an index at the end: it ends there.
constexpr qint64 kStreamAheadBytes = 1024 * 1024;
// Tags and the last Ogg page sit this close to the end; a reader looks them up there before it plays.
constexpr qint64 kTailBytes = 128 * 1024;

std::filesystem::path partOf(const std::filesystem::path& file)
{
    std::filesystem::path part = file;
    part += bazarish::i2p::kTorrentPartSuffix;
    return part;
}

}  // namespace

MediaSource::MediaSource(std::shared_ptr<const client::FileVault> vault, std::filesystem::path file,
    const SecretBytes& key, const qint64 size, QObject* parent)
    : QIODevice(parent)
    , vault_(std::move(vault))
    , file_(std::move(file))
    , note_(file_)
    , size_(size)
    , cipher_(std::in_place, key)
{
    if (!QIODevice::open(QIODevice::ReadOnly)) {
        throw std::runtime_error("a media source could not be opened");
    }
}

MediaSource::MediaSource(std::filesystem::path file, std::shared_ptr<const client::FileVault> vault,
    std::filesystem::path note, const qint64 size, QObject* parent)
    : QIODevice(parent)
    , vault_(std::move(vault))
    , file_(std::move(file))
    , note_(std::move(note))
    , size_(size)
{
    if (!QIODevice::open(QIODevice::ReadOnly)) {
        throw std::runtime_error("a media source could not be opened");
    }
}

MediaSource::MediaSource(QByteArray carried, QObject* parent)
    : QIODevice(parent)
    , size_(carried.size())
    , carried_(std::move(carried))
{
    if (!QIODevice::open(QIODevice::ReadOnly)) {
        throw std::runtime_error("a media source could not be opened");
    }
}

qint64 MediaSource::have() const
{
    std::error_code failed;
    if (file_.empty() || note_.empty() || (!cipher_.has_value() && std::filesystem::is_regular_file(file_, failed))) {
        return size_;
    }
    return std::min<qint64>(size_, static_cast<qint64>(client::storedMediaHave(*vault_, note_)));
}

// Never 0 before the end: Qt's FFmpeg reader takes nothing available for the end of the file, so reads wait instead.
qint64 MediaSource::bytesAvailable() const
{
    return std::max<qint64>(0, have() - pos()) + QIODevice::bytesAvailable();
}

bool MediaSource::endsAt(const qint64 at, const qint64 ready) const
{
    if (at >= size_ || at >= ready + kStreamAheadBytes) {
        return true;
    }
    return at >= ready && at >= size_ - kTailBytes && at - readTo_ > kTailBytes;
}

// Qt's FFmpeg reader learns of an end only here: a read that gives 0 is asked again without a pause.
bool MediaSource::atEnd() const
{
    return endsAt(pos(), have());
}

void MediaSource::abandon()
{
    abandoned_ = true;
}

bool MediaSource::headKnown()
{
    std::array<char, client::kMediaHeadBytes> head{};
    qint64 got = 0;
    while (got < static_cast<qint64>(head.size())) {
        const qint64 read = fetch(got, head.data() + got, static_cast<qint64>(head.size()) - got);
        if (read <= 0) {
            return false;
        }
        got += read;
    }
    return client::knownMediaHead(std::string_view(head.data(), head.size()));
}

qint64 MediaSource::readData(char* data, const qint64 maxSize)
{
    if (abandoned_) {
        return -1;
    }
    if (!headChecked_) {
        if (!headKnown()) {
            abandoned_ = true;
            return -1;
        }
        headChecked_ = true;
    }
    const qint64 at = pos();
    const qint64 got = fetch(at, data, maxSize);
    if (got > 0) {
        readTo_ = at + got;
    }
    return got;
}

qint64 MediaSource::fetch(const qint64 at, char* data, const qint64 maxSize)
{
    if (abandoned_) {
        return -1;
    }
    if (at >= size_) {
        return 0;
    }
    if (file_.empty()) {
        const qint64 take = std::min(maxSize, size_ - at);
        std::copy_n(carried_.constData() + at, take, data);
        return take;
    }
    std::error_code failed;
    const auto giveUp = std::chrono::steady_clock::now() + kGiveUpAfter;
    qint64 ready = have();
    if (endsAt(at, ready)) {
        return 0;
    }
    while (ready <= at) {
        if (abandoned_ || std::chrono::steady_clock::now() > giveUp) {
            return -1;
        }
        std::this_thread::sleep_for(kWaitStep);
        ready = have();
    }
    const qint64 take = std::min(maxSize, ready - at);
    if (cipher_.has_value()) {
        const bazarish::ByteBuffer read(reinterpret_cast<std::uint8_t*>(data), static_cast<std::size_t>(take));
        if (!vault_->read(file_, static_cast<std::uint64_t>(at), read)) {
            return -1;
        }
        cipher_->apply(static_cast<std::uint64_t>(at), read);
        return take;
    }
    const std::filesystem::path kept = std::filesystem::is_regular_file(file_, failed) ? file_ : partOf(file_);
    if (kept != opened_ || !in_.is_open()) {
        in_ = std::ifstream(kept, std::ios::binary);
        opened_ = kept;
    }
    in_.clear();
    in_.seekg(at);
    in_.read(data, take);
    const qint64 got = in_.gcount();
    return got > 0 ? got : -1;
}

qint64 MediaSource::writeData(const char*, qint64)
{
    return -1;
}

}  // namespace bazarish::app
