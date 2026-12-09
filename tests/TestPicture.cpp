// Bazarish project (c) 2026
#include "Picture.hpp"
#include "TurnedJpeg.hpp"
#include "TestUtil.hpp"

#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QTemporaryDir>

#include <cstdio>
#include <cstdlib>

using bazarish::test::kTurnedHigh;
using bazarish::test::kTurnedWide;

namespace {

constexpr int kRedLeast = 200;
constexpr int kTaggedEdge = 64;

void checkNoMetadata(const QString& folder, const char* const format, const QImage::Format pixels)
{
    const QByteArray marker = QByteArrayLiteral("where-it-was-taken");
    QImage tagged(kTaggedEdge, kTaggedEdge, pixels);
    tagged.fill(Qt::red);
    tagged.setText(QStringLiteral("Comment"), QString::fromLatin1(marker));
    tagged.setText(QStringLiteral("XML:com.adobe.xmp"), QString::fromLatin1(marker));
    const QString path = folder + QStringLiteral("/tagged.") + QString::fromLatin1(format).toLower();
    CHECK(tagged.save(path, format));
    QFile written(path);
    CHECK(written.open(QIODevice::ReadOnly));
    CHECK(written.readAll().contains(marker));

    const bazarish::app::PreparedPicture picture = bazarish::app::preparePictureFile(path);
    CHECK(!picture.isEmpty());
    CHECK(!picture.bytes.contains(marker));
    QImage sent;
    CHECK(sent.loadFromData(picture.bytes));
    CHECK(sent.textKeys().isEmpty());
}

}  // namespace

int main(int argc, char** argv)
try {
    QGuiApplication app(argc, argv);
    QTemporaryDir folder;
    CHECK(folder.isValid());
    const QString path = folder.filePath(QStringLiteral("camera.jpg"));
    QFile file(path);
    CHECK(file.open(QIODevice::WriteOnly));
    const QByteArray original = bazarish::test::turnedLeftJpeg();
    CHECK(!original.isEmpty());
    CHECK(file.write(original) == original.size());
    file.close();
    CHECK(QImage(path).width() == kTurnedWide);

    const bazarish::app::PreparedPicture picture = bazarish::app::preparePictureFile(path);
    CHECK(!picture.isEmpty());
    CHECK(picture.name == QStringLiteral("camera.jpg"));
    QImage sent;
    CHECK(sent.loadFromData(picture.bytes));
    CHECK(sent.width() == kTurnedHigh && sent.height() == kTurnedWide);
    CHECK(qRed(sent.pixel(kTurnedHigh / 2, kTurnedWide / 4)) > kRedLeast);
    CHECK(qRed(sent.pixel(kTurnedHigh / 2, kTurnedWide * 3 / 4)) < kRedLeast);

    const QRectF upperHalf(0, 0, 1, 0.5);
    const bazarish::app::PreparedPicture upper = bazarish::app::preparePictureFile(path, upperHalf);
    QImage cropped;
    CHECK(cropped.loadFromData(upper.bytes));
    CHECK(cropped.width() == kTurnedHigh && cropped.height() == kTurnedWide / 2);
    CHECK(qRed(cropped.pixel(kTurnedHigh / 2, kTurnedWide / 4)) > kRedLeast);
    const bazarish::app::PreparedPicture lower
        = bazarish::app::preparePictureFile(path, upperHalf.translated(0, upperHalf.height()));
    CHECK(cropped.loadFromData(lower.bytes));
    CHECK(qRed(cropped.pixel(kTurnedHigh / 2, kTurnedWide / 4)) < kRedLeast);
    CHECK(bazarish::app::preparePictureFile(path, QRectF()).isEmpty());

    CHECK(!picture.bytes.contains(QByteArrayLiteral("Exif")));
    checkNoMetadata(folder.path(), "JPEG", QImage::Format_RGB32);
    checkNoMetadata(folder.path(), "PNG", QImage::Format_ARGB32);

    std::printf("TestPicture: all checks passed\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
