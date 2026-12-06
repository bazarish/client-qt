// Bazarish project (c) 2026
#include "PosterGrabber.hpp"
#include "TestUtil.hpp"

#include <bazarish/Limits.hpp>

#include <QBuffer>
#include <QEventLoop>
#include <QGuiApplication>
#include <QImage>
#include <QTimer>

#include <cstdio>

namespace {

constexpr int kWaitMs = 20000;

std::optional<QByteArray> grab(const QString& source)
{
    QEventLoop loop;
    std::optional<QByteArray> got;
    const auto* const grabber = new bazarish::app::PosterGrabber(source, &loop);
    QObject::connect(grabber, &bazarish::app::PosterGrabber::done, &loop, [&](const QByteArray& poster) {
        got = poster;
        loop.quit();
    });
    QTimer::singleShot(kWaitMs, &loop, &QEventLoop::quit);
    loop.exec();
    return got;
}

}  // namespace

int main(int argc, char** argv)
try {
    QGuiApplication app(argc, argv);
    const std::optional<QByteArray> poster = grab(QStringLiteral(BAZARISH_TEST_DATA "/clip.mp4"));
    CHECK(poster.has_value() && !poster->isEmpty());
    CHECK(static_cast<std::size_t>(poster->size()) <= bazarish::kMaxPosterBytes);
    const QImage frame = QImage::fromData(*poster, "JPEG");
    CHECK(!frame.isNull() && frame.width() > frame.height());
    std::printf("TestPosterGrabber: a video gives a JPEG frame\n");

    const std::optional<QByteArray> none = grab(QStringLiteral(BAZARISH_TEST_DATA "/../TestPosterGrabber.cpp"));
    CHECK(none.has_value() && none->isEmpty());
    std::printf("TestPosterGrabber: a file that is no video gives none\n");

    QImage huge(4000, 3000, QImage::Format_RGB32);
    for (int y = 0; y < huge.height(); ++y) {
        for (int x = 0; x < huge.width(); ++x) {
            huge.setPixel(x, y, qRgb(x * y % 256, (x ^ y) % 256, (x + y) % 256));
        }
    }
    const QByteArray noisy = bazarish::app::posterOf(huge);
    CHECK(static_cast<std::size_t>(noisy.size()) <= bazarish::kMaxPosterBytes);
    std::printf("TestPosterGrabber: a busy frame still fits the message\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
