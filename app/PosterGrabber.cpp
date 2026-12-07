// Bazarish project (c) 2026
#include "PosterGrabber.hpp"

#include <bazarish/Limits.hpp>

#include <QBuffer>
#include <QImage>
#include <QUrl>
#include <QVideoFrame>

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <QPointer>
#include <QThreadPool>
#endif

#include <array>

namespace bazarish::app {

namespace {

constexpr int kPosterEdge = 320;
constexpr std::array<int, 3> kJpegQualities{80, 60, 40};

#ifdef Q_OS_ANDROID
// Hardware-decoded frames cannot be read back without a window, so Android hands over the frame itself.
QByteArray framePng(const QString& source)
{
    const QJniObject png = QJniObject::callStaticObjectMethod("org/bazarish/client/Documents", "videoFrame",
        "(Landroid/content/Context;Ljava/lang/String;I)[B",
        QNativeInterface::QAndroidApplication::context().object(), QJniObject::fromString(source).object<jstring>(),
        static_cast<jint>(kPosterEdge));
    if (!png.isValid()) {
        return {};
    }
    QJniEnvironment env;
    const auto array = png.object<jbyteArray>();
    QByteArray bytes(env->GetArrayLength(array), Qt::Uninitialized);
    env->GetByteArrayRegion(array, 0, static_cast<jsize>(bytes.size()), reinterpret_cast<jbyte*>(bytes.data()));
    return bytes;
}
#else
QUrl urlOf(const QString& source)
{
    const QUrl url(source);
    return url.scheme() == QStringLiteral("content") ? url : QUrl::fromLocalFile(source);
}
#endif

}  // namespace

QByteArray posterOf(const QImage& frame)
{
    const QImage scaled = frame.scaled(kPosterEdge, kPosterEdge, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    for (const int quality : kJpegQualities) {
        QByteArray jpeg;
        QBuffer out(&jpeg);
        if (out.open(QIODevice::WriteOnly) && scaled.save(&out, "JPEG", quality)
            && static_cast<std::size_t>(jpeg.size()) <= kMaxPosterBytes) {
            return jpeg;
        }
    }
    return {};
}

PosterGrabber::PosterGrabber(const QString& source, QObject* const parent)
    : QObject(parent)
{
#ifdef Q_OS_ANDROID
    QThreadPool::globalInstance()->start([grabber = QPointer<PosterGrabber>(this), source]() {
        const QByteArray poster = posterOf(QImage::fromData(framePng(source), "PNG"));
        QMetaObject::invokeMethod(QCoreApplication::instance(), [grabber, poster]() {
            if (grabber) {
                grabber->finish(poster);
            }
        });
    });
#else
    player_.setVideoSink(&sink_);
    connect(&sink_, &QVideoSink::videoFrameChanged, this, [this](const QVideoFrame& frame) {
        if (frame.isValid()) {
            finish(posterOf(frame.toImage()));
        }
    });
    connect(&player_, &QMediaPlayer::mediaStatusChanged, this, [this](const QMediaPlayer::MediaStatus status) {
        if (status == QMediaPlayer::InvalidMedia || status == QMediaPlayer::EndOfMedia) {
            finish({});
        }
    });
    connect(&player_, &QMediaPlayer::errorOccurred, this, [this]() { finish({}); });
    player_.setSource(urlOf(source));
    player_.play();
#endif
}

void PosterGrabber::finish(const QByteArray& poster)
{
    if (finished_) {
        return;
    }
    finished_ = true;
#ifndef Q_OS_ANDROID
    player_.stop();
#endif
    emit done(poster);
    deleteLater();
}

}  // namespace bazarish::app
