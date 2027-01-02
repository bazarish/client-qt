// Bazarish project (c) 2026
#pragma once

#include <QByteArray>
#include <QHash>
#include <QImage>
#include <QObject>
#include <QPair>
#include <QQuickImageProvider>
#include <QReadWriteLock>
#include <QString>

#include <functional>

namespace bazarish::app {

inline const QString kAppPictures = QStringLiteral("app");

class PictureStore : public QObject {
    Q_OBJECT
public:
    static PictureStore& instance();
    static QString url(const QString& account, const QString& key);

    bool cache(const QString& account, const QString& key, const QByteArray& bytes);
    bool hold(const QString& account, const QString& key, const QByteArray& bytes);

    // A picture too big to keep: load brings its bytes, on any thread, each time they are needed.
    void offer(const QString& account, const QString& key, std::function<QByteArray()> load);

    bool has(const QString& account, const QString& key) const;

    QImage image(const QString& account, const QString& key);

    QByteArray bytes(const QString& account, const QString& key) const;

    void remove(const QString& account, const QString& key);

    void dropCached(const QString& account);

    void forget(const QString& account);

signals:
    void pictureChanged(const QString& account, const QString& key);

private:
    explicit PictureStore(QObject* parent = nullptr)
        : QObject(parent)
    {
    }

    using Key = QPair<QString, QString>;

    struct Entry {
        bool held = false;
        QByteArray bytes;
        std::function<QByteArray()> load;
        QImage decoded;
        quint64 usedAt = 0;
    };

    enum class Insert { eRefused, eKept, eAdded };
    bool keep(const Key& key, const QByteArray& bytes, bool held);
    Insert insert(const Key& key, const QByteArray& bytes, bool held);
    QHash<Key, Entry>::iterator eraseLocked(QHash<Key, Entry>::iterator entry);
    void evictLocked();

    mutable QReadWriteLock lock_;
    QHash<Key, Entry> entries_;
    quint64 clock_ = 0;
    qint64 decodedBytes_ = 0;
    qint64 cachedBytes_ = 0;
};

class PictureProvider : public QQuickImageProvider {
public:
    PictureProvider()
        : QQuickImageProvider(QQuickImageProvider::Image)
    {
    }

    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;
};

}  // namespace bazarish::app
