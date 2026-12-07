// Bazarish project (c) 2026
#pragma once

#include <QByteArray>
#include <QImage>
#include <QMediaPlayer>
#include <QObject>
#include <QString>
#include <QVideoSink>

namespace bazarish::app {

class PosterGrabber : public QObject {
    Q_OBJECT
public:
    PosterGrabber(const QString& source, QObject* parent);

signals:
    void done(const QByteArray& poster);

private:
    void finish(const QByteArray& poster);

#ifndef Q_OS_ANDROID
    QMediaPlayer player_;
    QVideoSink sink_;
#endif
    bool finished_ = false;
};

QByteArray posterOf(const QImage& frame);

}  // namespace bazarish::app
