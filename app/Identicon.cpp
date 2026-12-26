// Bazarish project (c) 2026
#include "Identicon.hpp"

#include "AvatarStore.hpp"

#include <qrencode.h>

#include <algorithm>
#include <memory>
#include <stdexcept>

#include <QColor>
#include <QCryptographicHash>
#include <QPainter>
#include <QUrl>

namespace bazarish::app {

namespace {

constexpr int kDefaultAvatarSide = 96;
constexpr int kDefaultQrSide = 320;
constexpr int kQrQuietModules = 2;

}  // namespace

QImage renderIdenticon(const QString& id, const int dim)
{
    const QByteArray hash
        = QCryptographicHash::hash(id.toUtf8(), QCryptographicHash::Sha256);
    const int hue = static_cast<unsigned char>(hash[0]) * 360 / 256;
    const QColor fg = QColor::fromHsl(hue, 160, 120);
    const QColor bg = QColor::fromHsl(hue, 40, 240);

    QImage image(dim, dim, QImage::Format_ARGB32);
    image.fill(bg);
    QPainter painter(&image);
    painter.setPen(Qt::NoPen);
    painter.setBrush(fg);

    const int cells = 5;
    const double cell = static_cast<double>(dim) / cells;
    for (int row = 0; row < cells; ++row) {
        for (int col = 0; col < (cells + 1) / 2; ++col) {
            const int bit = row * 3 + col;
            if ((static_cast<unsigned char>(hash[1 + bit]) & 1) == 0) {
                continue;
            }
            const QRectF left(col * cell, row * cell, cell + 1, cell + 1);
            const QRectF right((cells - 1 - col) * cell, row * cell, cell + 1, cell + 1);
            painter.drawRect(left);
            painter.drawRect(right);
        }
    }
    painter.end();
    return image;
}

IdenticonProvider::IdenticonProvider()
    : QQuickImageProvider(QQuickImageProvider::Image, QQuickImageProvider::ForceAsynchronousImageLoading)
{
}

QImage IdenticonProvider::requestImage(
    const QString& id, QSize* size, const QSize& requestedSize)
{
    const int dim = requestedSize.width() > 0 ? requestedSize.width() : kDefaultAvatarSide;
    if (size != nullptr) {
        *size = QSize(dim, dim);
    }
    return renderIdenticon(id, dim);
}

namespace {

struct QrcodeFree {
    void operator()(QRcode* const code) const { QRcode_free(code); }
};

}  // namespace

// Cut here: a scene-graph mask is a shader effect, which the software renderer does not draw.
QImage circled(const QImage& square)
{
    QImage mask(square.size(), QImage::Format_ARGB32_Premultiplied);
    mask.fill(Qt::transparent);
    QPainter cut(&mask);
    cut.setRenderHint(QPainter::Antialiasing, true);
    cut.setPen(Qt::NoPen);
    cut.setBrush(Qt::black);
    cut.drawEllipse(QRectF(QPointF(0, 0), QSizeF(square.size())));
    cut.end();

    QImage rounded = square.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QPainter keep(&rounded);
    keep.setCompositionMode(QPainter::CompositionMode_DestinationIn);
    keep.drawImage(0, 0, mask);
    keep.end();
    return rounded;
}

AvatarProvider::AvatarProvider()
    : QQuickImageProvider(QQuickImageProvider::Image, QQuickImageProvider::ForceAsynchronousImageLoading)
{
}

QImage AvatarProvider::requestImage(
    const QString& id, QSize* size, const QSize& requestedSize)
{
    const int dim = requestedSize.width() > 0 ? requestedSize.width() : kDefaultAvatarSide;
    const QString path = id.section('?', 0, 0);
    const QString account = path.section('/', 0, 0);
    const QString fingerprint = path.section('/', 1);
    const bool round = id.section('?', 1).contains(QLatin1String("round=1"));

    if (size != nullptr) {
        *size = QSize(dim, dim);
    }
    const QImage square = avatarImage(fingerprint, AvatarStore::instance().image(account, fingerprint), dim);
    return round ? circled(square) : square;
}

QImage avatarImage(const QString& fingerprint, const QImage& picture, const int dim)
{
    if (picture.isNull()) {
        return renderIdenticon(fingerprint, dim);
    }
    const int side = std::min(picture.width(), picture.height());
    const QImage square
        = picture.copy((picture.width() - side) / 2, (picture.height() - side) / 2, side, side);
    return square.scaled(dim, dim, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}

QrImageProvider::QrImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QImage QrImageProvider::requestImage(
    const QString& id, QSize* size, const QSize& requestedSize)
{
    const int dim = requestedSize.width() > 0 ? requestedSize.width() : kDefaultQrSide;
    QImage image(dim, dim, QImage::Format_RGB32);
    image.fill(Qt::white);

    const QString text = QUrl::fromPercentEncoding(id.toUtf8());
    const QByteArray utf8 = text.toUtf8();
    const std::unique_ptr<QRcode, QrcodeFree> qr(
        QRcode_encodeString8bit(utf8.constData(), 0, QR_ECLEVEL_M));
    if (qr == nullptr) {
        throw std::runtime_error("the text could not be encoded as a QR code");
    }
    const int span = qr->width + 2 * kQrQuietModules;
    const double cell = static_cast<double>(dim) / span;
    QPainter painter(&image);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Qt::black);
    for (int y = 0; y < qr->width; ++y) {
        for (int x = 0; x < qr->width; ++x) {
            if (qr->data[y * qr->width + x] & 1) {
                painter.drawRect(QRectF((x + kQrQuietModules) * cell, (y + kQrQuietModules) * cell,
                    cell + 1, cell + 1));
            }
        }
    }
    painter.end();
    if (size != nullptr) {
        *size = QSize(dim, dim);
    }
    return image;
}

}  // namespace bazarish::app
