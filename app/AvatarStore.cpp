// Bazarish project (c) 2026
#include "AvatarStore.hpp"

#include "ImageFormat.hpp"

#include <QBuffer>
#include <QImageReader>

namespace bazarish::app {

AvatarStore& AvatarStore::instance()
{
    static AvatarStore store;
    return store;
}

void AvatarStore::put(const QString& account, const QString& fingerprint, const QByteArray& imageData)
{
    if (fingerprint.isEmpty()) {
        return;
    }
    const Key key(account, fingerprint);
    {
        QWriteLocker locker(&lock_);
        images_.remove(key);
        if (pictureFormat(imageData).isEmpty()) {
            bytes_.remove(key);
        } else {
            bytes_.insert(key, imageData);
        }
    }
    ++revision_;
    emit revisionChanged();
}

bool AvatarStore::has(const QString& account, const QString& fingerprint) const
{
    QReadLocker locker(&lock_);
    return bytes_.contains(Key(account, fingerprint));
}

QImage AvatarStore::decode(QByteArray data)
{
    if (data.isEmpty()) {
        return {};
    }
    QBuffer buffer(&data);
    if (!buffer.open(QIODevice::ReadOnly)) {
        throw std::runtime_error("an avatar could not be opened for reading");
    }
    QImageReader reader(&buffer, pictureFormat(data));
    const QSize size = reader.size();
    if (!size.isValid() || size.width() > kMaxSide || size.height() > kMaxSide) {
        return {};
    }
    return reader.read();
}

QImage AvatarStore::image(const QString& account, const QString& fingerprint)
{
    const Key key(account, fingerprint);
    QByteArray data;
    {
        QReadLocker locker(&lock_);
        if (const auto decoded = images_.constFind(key); decoded != images_.constEnd()) {
            return *decoded;
        }
        data = bytes_.value(key);
    }
    const QImage decoded = decode(data);
    if (decoded.isNull()) {
        return {};
    }
    QWriteLocker locker(&lock_);
    if (bytes_.value(key) == data) {
        images_.insert(key, decoded);
    }
    return decoded;
}

}  // namespace bazarish::app
