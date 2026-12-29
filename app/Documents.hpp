// Bazarish project (c) 2026
#pragma once

#include "FileTransfer.hpp"

#include <QDir>
#include <QString>
#include <QUrl>

#include <memory>

namespace bazarish::app {

// A file picked on Android is a content:// document that only its provider can open.
inline bool isDocumentUri(const QString& target)
{
    return target.startsWith(QStringLiteral("content:"));
}

inline QString dialogTarget(const QString& fileUrl)
{
    const QUrl url(fileUrl);
    if (url.isLocalFile()) {
        return url.toLocalFile();
    }
    return isDocumentUri(fileUrl) ? fileUrl : QString();
}

struct FileFacts {
    QString name;
    qint64 size = -1;
};
FileFacts factsOf(const QString& location);
QString mimeOf(const QString& location);

// Android: the shared Downloads, where this app's own files are read and written by path.
QString downloadsFolder();
QString freePathIn(const QDir& folder, const QString& name);
#ifdef Q_OS_ANDROID
bool showDownloads();
bool showDocument(const QString& uri);
bool installPackage(const QString& path);
#endif

std::shared_ptr<const client::FileSource> deviceFiles();
// A folder on a path, or one Android lends as a document tree.
bool isFolder(const QString& location);

Bytes readWhole(const QString& location);

std::unique_ptr<client::FileOutput> openOutput(const QString& dest);

QString safeSaveName(const QString& offered);
void saveIntoFolder(const QDir& folder, const QString& fileName, const QByteArray& bytes);
void saveIntoDownloads(const QString& fileName, const QString& mime, const QByteArray& bytes);

}  // namespace bazarish::app
