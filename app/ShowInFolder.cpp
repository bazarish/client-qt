// Bazarish project (c) 2026
#include <bazarish/Log.hpp>

#include "ShowInFolder.hpp"

#include "Documents.hpp"

#include <QDesktopServices>
#include <QFileInfo>
#include <QUrl>
#ifdef BAZARISH_HAVE_QTDBUS
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#endif

namespace bazarish::app {

void showInFolder(const QString& path)
{
    if (path.isEmpty()) {
        return;
    }
    const QFileInfo info(path);
#ifdef Q_OS_ANDROID
    if (isDocumentUri(path)) {
        if (!showDocument(path)) {
            bazarish::log::warn("nothing on the phone showed a picked document or folder");
        }
        return;
    }
    if (!showDownloads()) {
        bazarish::log::warn("nothing on the phone opened Downloads");
    }
    return;
#endif
#if defined(Q_OS_LINUX) && defined(BAZARISH_HAVE_QTDBUS)
    if (info.exists()) {
        QDBusInterface fm(QStringLiteral("org.freedesktop.FileManager1"),
            QStringLiteral("/org/freedesktop/FileManager1"),
            QStringLiteral("org.freedesktop.FileManager1"), QDBusConnection::sessionBus());
        if (fm.isValid()) {
            const QStringList uris{QUrl::fromLocalFile(info.absoluteFilePath()).toString()};
            const QDBusReply<void> reply = fm.call(QStringLiteral("ShowItems"), uris, QString());
            if (reply.isValid()) {
                return;
            }
        }
    }
#endif
    const QString dir = info.absolutePath();
    if (!dir.isEmpty() && !QDesktopServices::openUrl(QUrl::fromLocalFile(dir))) {
        bazarish::log::warn("nothing opened the folder of a saved file");
    }
}

}  // namespace bazarish::app
