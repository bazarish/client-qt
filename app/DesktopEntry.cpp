// Bazarish project (c) 2026
#include "DesktopEntry.hpp"

#pragma push_macro("emit")
#undef emit
#include <bazarish/Links.hpp>
#include <bazarish/Log.hpp>
#pragma pop_macro("emit")

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QString>

#include <stdexcept>

namespace bazarish::app {

namespace {

const char* const kEntryName = "bazarish";
const char* const kWmClass = "Bazarish";
constexpr int kInstalledIconSize = 512;

QByteArray contentOf(const QString& path)
{
    QFile in(path);
    if (!in.open(QIODevice::ReadOnly)) {
        throw std::runtime_error(
            "desktop entry: cannot read " + path.toStdString() + ": " + in.errorString().toStdString());
    }
    return in.readAll();
}

void writeFile(const QString& path, const QByteArray& content)
{
    QFile out(path);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        throw std::runtime_error(
            "desktop entry: cannot write " + path.toStdString() + ": " + out.errorString().toStdString());
    }
    if (out.write(content) != content.size()) {
        throw std::runtime_error(
            "desktop entry: cannot write " + path.toStdString() + ": " + out.errorString().toStdString());
    }
}

bool writeIfMissing(const QString& path, const QByteArray& content)
{
    if (QFile::exists(path)) {
        return false;
    }
    writeFile(path, content);
    return true;
}

}  // namespace

void ensureDesktopEntry()
{
    // An AppImage runs from the runtime's mount; APPIMAGE names the image file itself.
    const QByteArray image = qgetenv("APPIMAGE");
    const QString binary = image.isEmpty() ? QCoreApplication::applicationFilePath()
                                           : QString::fromLocal8Bit(image);
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (dataDir.isEmpty()) {
        return;
    }
    const QString appsDir = dataDir + QStringLiteral("/applications");
    const QString iconDir = dataDir + QStringLiteral("/icons/hicolor/%1x%1/apps")
                                          .arg(kInstalledIconSize);
    if (!QDir().mkpath(appsDir) || !QDir().mkpath(iconDir)) {
        throw std::runtime_error("desktop entry: cannot create " + appsDir.toStdString());
    }

    const QString iconPath
        = iconDir + QStringLiteral("/") + QLatin1String(kEntryName) + QStringLiteral(".png");
    const QByteArray icon = contentOf(QStringLiteral(":/icon/bazarish.png"));
    if (!QFile::exists(iconPath) || contentOf(iconPath) != icon) {
        writeFile(iconPath, icon);
        bazarish::log::info("desktop entry: icon written to {}", iconPath.toStdString());
    }

    const QString entryPath
        = appsDir + QStringLiteral("/") + QLatin1String(kEntryName) + QStringLiteral(".desktop");
    const QString entry = QStringLiteral(
        "[Desktop Entry]\n"
        "Type=Application\n"
        "Name=Bazarish\n"
        "Comment=I2P messenger\n"
        "Exec=\"%1\" %u\n"
        "Icon=%2\n"
        "Categories=Network;InstantMessaging;\n"
        "MimeType=x-scheme-handler/%4;\n"
        "Terminal=false\n"
        "StartupWMClass=%3\n")
                              .arg(binary, QLatin1String(kEntryName),
                                  QLatin1String(kWmClass), QLatin1String(bazarish::kUriScheme));
    if (writeIfMissing(entryPath, entry.toUtf8())) {
        bazarish::log::info("desktop entry written to {}", entryPath.toStdString());
        // Until the database is rebuilt the desktop hands bazarish:// to nobody.
        if (!QProcess::startDetached(QStringLiteral("update-desktop-database"), {appsDir})) {
            bazarish::log::warn("update-desktop-database did not run; bazarish:// links"
                                " reach this client after the next login");
        }
    }
}

}  // namespace bazarish::app
