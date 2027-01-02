// Bazarish project (c) 2026
#include "PictureStore.hpp"

#include "ImageFormat.hpp"

#pragma push_macro("emit")
#undef emit
#include <bazarish/Log.hpp>
#pragma pop_macro("emit")

#include <QBuffer>
#include <QImageReader>

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <vector>

namespace bazarish::app {

namespace {

constexpr qint64 kDecodedBudgetBytes = 64 * 1024 * 1024;
constexpr qint64 kCachedBudgetBytes = 32 * 1024 * 1024;
constexpr int kBytesPerPixel = 4;
constexpr qint64 kMostPixels = 120 * 1000 * 1000;
constexpr int kShrunkEdge = 2048;
const QString kProviderRoot = QStringLiteral("image://picture/");
constexpr QLatin1Char kAccountEnd('/');

qint64 decodedSize(const QImage& image)
{
    return static_cast<qint64>(image.width()) * image.height() * kBytesPerPixel;
}

}  // namespace

PictureStore& PictureStore::instance()
{
    static PictureStore store;
    return store;
}

QString PictureStore::url(const QString& account, const QString& key)
{
    return kProviderRoot + account + kAccountEnd + key;
}

PictureStore::Insert PictureStore::insert(const Key& key, const QByteArray& data, const bool held)
{
    if (pictureFormat(data).isEmpty()) {
        return Insert::eRefused;
    }
    const QWriteLocker locker(&lock_);
    if (entries_.contains(key)) {
        return Insert::eKept;
    }
    Entry entry;
    entry.held = held;
    entry.bytes = data;
    entry.usedAt = ++clock_;
    if (!held) {
        cachedBytes_ += data.size();
    }
    entries_.insert(key, entry);
    evictLocked();
    return Insert::eAdded;
}

bool PictureStore::keep(const Key& key, const QByteArray& data, const bool held)
{
    const Insert result = insert(key, data, held);
    if (result == Insert::eAdded) {
        emit pictureChanged(key.first, key.second);
    }
    return result != Insert::eRefused;
}

bool PictureStore::cache(const QString& account, const QString& key, const QByteArray& data)
{
    return keep(Key(account, key), data, false);
}

bool PictureStore::hold(const QString& account, const QString& key, const QByteArray& data)
{
    return keep(Key(account, key), data, true);
}

void PictureStore::offer(const QString& account, const QString& key, std::function<QByteArray()> load)
{
    const QWriteLocker locker(&lock_);
    Entry entry;
    entry.load = std::move(load);
    entry.usedAt = ++clock_;
    if (!entries_.contains(Key(account, key))) {
        entries_.insert(Key(account, key), entry);
    }
}

bool PictureStore::has(const QString& account, const QString& key) const
{
    const QReadLocker locker(&lock_);
    return entries_.contains(Key(account, key));
}

QImage PictureStore::image(const QString& account, const QString& key)
{
    const Key wanted(account, key);
    {
        const QReadLocker locker(&lock_);
        const auto found = entries_.constFind(wanted);
        if (found == entries_.constEnd()) {
            return {};
        }
        if (!found->decoded.isNull()) {
            return found->decoded;
        }
    }

    QByteArray data = bytes(account, key);
    QBuffer buffer(&data);
    if (!buffer.open(QIODevice::ReadOnly)) {
        throw std::runtime_error("a stored picture could not be opened for reading");
    }
    QImageReader reader(&buffer, pictureFormat(data));
    reader.setAutoTransform(true);
    const QSize size = reader.size();
    if (!size.isValid() || static_cast<qint64>(size.width()) * size.height() > kMostPixels) {
        bazarish::log::warn("a picture of {}x{} was not decoded", size.width(), size.height());
        return {};
    }
    if (static_cast<qint64>(size.width()) * size.height() * kBytesPerPixel > kDecodedBudgetBytes) {
        reader.setScaledSize(size.scaled(kShrunkEdge, kShrunkEdge, Qt::KeepAspectRatio));
    }
    const QImage decoded = reader.read();
    if (decoded.isNull()) {
        return {};
    }

    const QWriteLocker locker(&lock_);
    const auto found = entries_.find(wanted);
    if (found == entries_.end()) {
        return decoded;
    }
    if (found->decoded.isNull()) {
        found->decoded = decoded;
        decodedBytes_ += decodedSize(decoded);
    }
    found->usedAt = ++clock_;
    evictLocked();
    return decoded;
}

QByteArray PictureStore::bytes(const QString& account, const QString& key) const
{
    std::function<QByteArray()> load;
    {
        const QReadLocker locker(&lock_);
        const auto found = entries_.constFind(Key(account, key));
        if (found == entries_.constEnd() || !found->load) {
            return found == entries_.constEnd() ? QByteArray() : found->bytes;
        }
        load = found->load;
    }
    const QByteArray data = load();
    return pictureFormat(data).isEmpty() ? QByteArray() : data;
}

QHash<PictureStore::Key, PictureStore::Entry>::iterator PictureStore::eraseLocked(
    const QHash<Key, Entry>::iterator entry)
{
    decodedBytes_ -= decodedSize(entry->decoded);
    if (!entry->held) {
        cachedBytes_ -= entry->bytes.size();
    }
    return entries_.erase(entry);
}

void PictureStore::evictLocked()
{
    if (decodedBytes_ <= kDecodedBudgetBytes && cachedBytes_ <= kCachedBudgetBytes) {
        return;
    }
    std::vector<std::pair<quint64, Key>> byAge;
    byAge.reserve(entries_.size());
    for (auto it = entries_.constBegin(); it != entries_.constEnd(); ++it) {
        byAge.emplace_back(it->usedAt, it.key());
    }
    std::sort(byAge.begin(), byAge.end());
    for (const auto& [usedAt, key] : byAge) {
        if (decodedBytes_ <= kDecodedBudgetBytes && cachedBytes_ <= kCachedBudgetBytes) {
            return;
        }
        const auto found = entries_.find(key);
        if (found == entries_.end()) {
            continue;
        }
        // Over the decoded budget only the decoded copy goes: the bytes are the picture.
        if (decodedBytes_ > kDecodedBudgetBytes) {
            decodedBytes_ -= decodedSize(found->decoded);
            found->decoded = QImage();
        }
        if (cachedBytes_ > kCachedBudgetBytes && !found->held) {
            eraseLocked(found);
        }
    }
}

void PictureStore::remove(const QString& account, const QString& key)
{
    {
        const QWriteLocker locker(&lock_);
        const auto found = entries_.find(Key(account, key));
        if (found == entries_.end()) {
            return;
        }
        eraseLocked(found);
    }
    emit pictureChanged(account, key);
}

void PictureStore::dropCached(const QString& account)
{
    const QWriteLocker locker(&lock_);
    for (auto it = entries_.begin(); it != entries_.end();) {
        it = it.key().first == account && !it->held ? eraseLocked(it) : std::next(it);
    }
}

void PictureStore::forget(const QString& account)
{
    const QWriteLocker locker(&lock_);
    for (auto it = entries_.begin(); it != entries_.end();) {
        it = it.key().first == account ? eraseLocked(it) : std::next(it);
    }
}

QImage PictureProvider::requestImage(const QString& id, QSize* size, const QSize& requestedSize)
{
    const QString path = id.section(QLatin1Char('?'), 0, 0);
    const QImage image
        = PictureStore::instance().image(path.section(kAccountEnd, 0, 0), path.section(kAccountEnd, 1));
    if (image.isNull()) {
        return image;
    }
    if (size != nullptr) {
        *size = image.size();
    }
    if (requestedSize.isValid() && !requestedSize.isEmpty()) {
        return image.scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    return image;
}

}  // namespace bazarish::app
