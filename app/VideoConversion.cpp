// Bazarish project (c) 2026
#include "VideoConversion.hpp"
#include "AppSettings.hpp"
#include "PathText.hpp"

#include <QDir>
#include <QFileInfo>
#include <QTemporaryDir>

#undef emit
#include <bazarish/Log.hpp>

#include <stdexcept>

namespace bazarish::app {
namespace {

constexpr char kConvertedFolder[] = "converted";
constexpr char kJobPattern[] = "/XXXXXXXX";
constexpr char kConvertedSuffix[] = ".mp4";

QString convertedRoot()
{
    return pathText(appRoot() / kConvertedFolder);
}

QString newJobFolder()
{
    if (!QDir().mkpath(convertedRoot())) {
        throw std::runtime_error("no room for a converted video");
    }
    QTemporaryDir job(convertedRoot() + QLatin1String(kJobPattern));
    if (!job.isValid()) {
        throw std::runtime_error("no room for a converted video: " + job.errorString().toStdString());
    }
    job.setAutoRemove(false);
    return job.path();
}

}  // namespace

void clearConvertedCopies()
{
    QDir root(convertedRoot());
    if (root.exists() && !root.removeRecursively()) {
        throw std::runtime_error("the converted videos of a past run cannot be removed");
    }
}

bool isConvertedCopy(const QString& path)
{
    return QFileInfo(path).absolutePath().startsWith(convertedRoot() + QLatin1Char('/'));
}

VideoConversion::VideoConversion(const QString& from, const QString& name, const VideoSpan& span, QObject* parent)
    : QObject(parent)
    , from_(from)
    , name_(name)
    , span_(span)
{
}

VideoConversion::~VideoConversion()
{
    worker_.request_stop();
    if (worker_.joinable()) {
        worker_.join();
    }
}

void VideoConversion::start()
{
    worker_ = std::jthread([this](const std::stop_token& stop) {
        QString folder;
        try {
            if (!needsConversion(probeVideo(from_), span_)) {
                Q_EMIT ready(from_);
                return;
            }
            folder = newJobFolder();
            const QString to = QDir(folder).filePath(QFileInfo(name_).completeBaseName() + kConvertedSuffix);
            Q_EMIT converting();
            const bool whole = convertVideo(from_, to, span_, [&](const double fraction) {
                Q_EMIT progress(fraction);
                return !stop.stop_requested();
            });
            if (whole) {
                Q_EMIT ready(to);
                return;
            }
        } catch (const std::exception& e) {
            Q_EMIT failed(QString::fromUtf8(e.what()));
        }
        if (!folder.isEmpty() && !QDir(folder).removeRecursively()) {
            bazarish::log::warn("a partly converted video was not removed");
        }
    });
}

}  // namespace bazarish::app
