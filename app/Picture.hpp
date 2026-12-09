// Bazarish project (c) 2026
#pragma once

#include <QByteArray>
#include <QImage>
#include <QRectF>
#include <QString>

namespace bazarish::app {

struct PreparedPicture {
    QByteArray bytes;
    QString name;
    QString mime;

    bool isEmpty() const { return bytes.isEmpty(); }
};

PreparedPicture preparePicture(const QImage& image, const QString& baseName);
// Applies the camera's orientation tag: the re-encoded bytes carry none.
PreparedPicture preparePictureFile(const QString& location);
// part is in fractions of the upright picture.
PreparedPicture preparePictureFile(const QString& location, const QRectF& part);

}  // namespace bazarish::app
