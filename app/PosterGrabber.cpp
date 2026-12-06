// Bazarish project (c) 2026
#include "PosterGrabber.hpp"

#include <bazarish/Limits.hpp>

#include <QBuffer>
#include <QImage>
#include <QUrl>
#include <QVideoFrame>

#include <array>

namespace bazarish::app {

namespace {

constexpr int kPosterEdge = 320;
constexpr std::array<int, 3> kJpegQualities{80, 60, 40};

QUrl urlOf(const QString& source)
{
    const QUrl url(source);
    return url.scheme() == QStringLiteral("content") ? url : QUrl::fromLocalFile(source);
}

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
}

void PosterGrabber::finish(const QByteArray& poster)
{
    if (finished_) {
        return;
    }
    finished_ = true;
    player_.stop();
    emit done(poster);
    deleteLater();
}

}  // namespace bazarish::app
