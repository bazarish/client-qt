// Bazarish project (c) 2026
#include "PictureStore.hpp"
#include "TurnedJpeg.hpp"
#include "TestUtil.hpp"

#include <QBuffer>
#include <QGuiApplication>
#include <QImage>
#include <QImageReader>
#include <QRandomGenerator>
#include <QStringList>

#include <algorithm>
#include <cstdio>
#include <cstdlib>

using namespace bazarish::app;

namespace {

const QString kAccount = QStringLiteral("first");
const QString kOtherAccount = QStringLiteral("second");
const QString kProviderRoot = QStringLiteral("image://picture/");
constexpr int kSmallEdge = 8;
// Decoded at 4 bytes a pixel this is 16 MiB: a handful passes the decoded budget.
constexpr int kLargeEdge = 2048;
constexpr int kLargePictures = 6;
// Noise does not compress: four of these pass the budget for kept bytes.
constexpr int kNoisyEdge = 2048;
constexpr int kNoisyPictures = 4;
constexpr quint32 kHugeEdge = 30000;
// PNG (RFC 2083): 8-byte signature, then IHDR's length, type, width, height ... CRC.
constexpr int kIhdrTypeAt = 12;
constexpr int kIhdrWidthAt = 16;
constexpr int kIhdrHeightAt = 20;
constexpr int kIhdrCrcAt = 29;
constexpr int kIhdrCoveredBytes = 17;
constexpr quint32 kCrcPolynomial = 0xEDB88320u;
constexpr int kBitsPerByte = 8;
constexpr quint32 kByteMask = 0xFFu;

QByteArray png(const QImage& image)
{
    QByteArray bytes;
    QBuffer buffer(&bytes);
    CHECK(buffer.open(QIODevice::WriteOnly));
    CHECK(image.save(&buffer, "PNG"));
    return bytes;
}

quint32 crc32(const QByteArray& bytes)
{
    quint32 crc = ~0u;
    for (const char byte : bytes) {
        crc ^= static_cast<quint8>(byte);
        for (int bit = 0; bit < kBitsPerByte; ++bit) {
            crc = (crc >> 1) ^ ((crc & 1u) != 0 ? kCrcPolynomial : 0u);
        }
    }
    return ~crc;
}

void putBigEndian(QByteArray& bytes, const int at, const quint32 value)
{
    constexpr int kWordBytes = 4;
    for (int i = 0; i < kWordBytes; ++i) {
        bytes[at + i] = static_cast<char>((value >> (kBitsPerByte * (kWordBytes - 1 - i))) & kByteMask);
    }
}

QByteArray claimingHugeSize()
{
    QImage tiny(1, 1, QImage::Format_RGB32);
    tiny.fill(Qt::black);
    QByteArray bytes = png(tiny);
    putBigEndian(bytes, kIhdrWidthAt, kHugeEdge);
    putBigEndian(bytes, kIhdrHeightAt, kHugeEdge);
    putBigEndian(bytes, kIhdrCrcAt, crc32(bytes.mid(kIhdrTypeAt, kIhdrCoveredBytes)));
    return bytes;
}

QByteArray flat(const int edge, const QColor& color)
{
    QImage image(edge, edge, QImage::Format_RGB32);
    image.fill(color);
    return png(image);
}

QByteArray noise(const int edge)
{
    QImage image(edge, edge, QImage::Format_RGB32);
    for (int y = 0; y < edge; ++y) {
        auto* line = reinterpret_cast<quint32*>(image.scanLine(y));
        for (int x = 0; x < edge; ++x) {
            line[x] = QRandomGenerator::global()->generate();
        }
    }
    return png(image);
}

void decodedBudgetKeepsEveryPicture()
{
    PictureStore& store = PictureStore::instance();
    store.forget(kAccount);
    for (int i = 0; i < kLargePictures; ++i) {
        const QString id = QStringLiteral("large%1").arg(i);
        CHECK(store.cache(kAccount, id, flat(kLargeEdge, QColor::fromHsv(i * 40, 200, 200))));
        CHECK(!store.image(kAccount, id).isNull());
    }
    for (int i = 0; i < kLargePictures; ++i) {
        const QString id = QStringLiteral("large%1").arg(i);
        CHECK(store.has(kAccount, id));
        CHECK(store.image(kAccount, id).size() == QSize(kLargeEdge, kLargeEdge));
    }
}

void keptBytesBudgetLetsTheOldestGoAndPutBringsItBack()
{
    PictureStore& store = PictureStore::instance();
    store.forget(kAccount);
    QByteArray first;
    for (int i = 0; i < kNoisyPictures; ++i) {
        const QByteArray bytes = noise(kNoisyEdge);
        if (i == 0) {
            first = bytes;
        }
        CHECK(store.cache(kAccount, QStringLiteral("noisy%1").arg(i), bytes));
    }
    CHECK(!store.has(kAccount, QStringLiteral("noisy0")));
    CHECK(store.has(kAccount, QStringLiteral("noisy%1").arg(kNoisyPictures - 1)));

    QStringList announced;
    const QMetaObject::Connection watching = QObject::connect(&store,
        &PictureStore::pictureChanged, [&announced](const QString& account, const QString& id) { announced << account + id; });
    CHECK(store.cache(kAccount, QStringLiteral("noisy0"), first));
    CHECK(store.has(kAccount, QStringLiteral("noisy0")));
    CHECK(!store.image(kAccount, QStringLiteral("noisy0")).isNull());
    CHECK(!store.cache(kAccount, QStringLiteral("text"), QByteArrayLiteral("not a picture")));
    QObject::disconnect(watching);
    CHECK(announced == QStringList{kAccount + QStringLiteral("noisy0")});
}

// What another client sent straight from its camera shows the way its gallery did.
void cameraOrientationIsApplied()
{
    PictureStore& store = PictureStore::instance();
    store.forget(kAccount);
    const QString e2eId = QStringLiteral("turned");
    CHECK(store.cache(kAccount, e2eId, bazarish::test::turnedLeftJpeg()));
    const QImage shown = store.image(kAccount, e2eId);
    CHECK(shown.width() == bazarish::test::kTurnedHigh);
    CHECK(shown.height() == bazarish::test::kTurnedWide);
}

void hugeHeaderIsNotDecoded()
{
    PictureStore& store = PictureStore::instance();
    store.forget(kAccount);
    const QByteArray bytes = claimingHugeSize();
    QBuffer buffer;
    buffer.setData(bytes);
    CHECK(buffer.open(QIODevice::ReadOnly));
    CHECK(QImageReader(&buffer).size() == QSize(kHugeEdge, kHugeEdge));
    CHECK(store.cache(kAccount, QStringLiteral("huge"), bytes));
    CHECK(store.image(kAccount, QStringLiteral("huge")).isNull());
}

void accountsKeepTheirPicturesApart()
{
    PictureStore& store = PictureStore::instance();
    store.forget(kAccount);
    store.forget(kOtherAccount);
    const QString key = QStringLiteral("pending-1");
    CHECK(store.hold(kAccount, key, flat(kSmallEdge, Qt::red)));
    CHECK(!store.has(kOtherAccount, key));
    CHECK(store.hold(kOtherAccount, key, flat(kSmallEdge, Qt::blue)));

    PictureProvider provider;
    const auto shown = [&provider, &key](const QString& account) {
        const QString id = PictureStore::url(account, key).mid(kProviderRoot.size());
        return provider.requestImage(id + QStringLiteral("?v=1"), nullptr, {}).pixelColor(0, 0);
    };
    CHECK(shown(kAccount) == QColor(Qt::red));
    CHECK(shown(kOtherAccount) == QColor(Qt::blue));

    store.remove(kOtherAccount, key);
    CHECK(store.has(kAccount, key));
    store.forget(kAccount);
    CHECK(!store.has(kAccount, key));
}

void whatTheDatabaseLacksOutlivesTheCache()
{
    PictureStore& store = PictureStore::instance();
    store.forget(kAccount);
    const QString held = QStringLiteral("held");
    const QString cached = QStringLiteral("cached");
    CHECK(store.hold(kAccount, held, noise(kNoisyEdge)));
    CHECK(store.cache(kAccount, cached, flat(kSmallEdge, Qt::red)));
    store.dropCached(kOtherAccount);
    CHECK(store.has(kAccount, cached));
    store.dropCached(kAccount);
    CHECK(!store.has(kAccount, cached));
    CHECK(store.has(kAccount, held));
    for (int i = 0; i < kNoisyPictures; ++i) {
        CHECK(store.cache(kAccount, QStringLiteral("noisy%1").arg(i), noise(kNoisyEdge)));
    }
    CHECK(store.has(kAccount, held));
}

void anOfferedPictureIsReadWhenDrawn()
{
    PictureStore& store = PictureStore::instance();
    const QString key = QStringLiteral("offered");
    const QByteArray large = png(QImage(kLargeEdge * 2, kLargeEdge * 2 + 2, QImage::Format_RGB32));
    int reads = 0;
    store.offer(kAccount, key, [&reads, large]() {
        ++reads;
        return large;
    });
    CHECK(store.has(kAccount, key) && reads == 0);
    const QImage drawn = store.image(kAccount, key);
    CHECK(reads == 1 && std::max(drawn.width(), drawn.height()) == kLargeEdge);
    CHECK(store.image(kAccount, key) == drawn && reads == 1);
    CHECK(store.bytes(kAccount, key) == large && reads == 2);

    store.offer(kAccount, QStringLiteral("text"), []() { return QByteArrayLiteral("not a picture"); });
    CHECK(store.image(kAccount, QStringLiteral("text")).isNull());
    CHECK(store.bytes(kAccount, QStringLiteral("text")).isEmpty());
    store.dropCached(kAccount);
    CHECK(!store.has(kAccount, key));
}

}  // namespace

int main(int argc, char** argv)
try {
    QGuiApplication app(argc, argv);
    decodedBudgetKeepsEveryPicture();
    keptBytesBudgetLetsTheOldestGoAndPutBringsItBack();
    cameraOrientationIsApplied();
    hugeHeaderIsNotDecoded();
    accountsKeepTheirPicturesApart();
    whatTheDatabaseLacksOutlivesTheCache();
    anOfferedPictureIsReadWhenDrawn();
    std::printf("TestPictureStore: ok\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
