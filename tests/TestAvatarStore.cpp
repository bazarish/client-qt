// Bazarish project (c) 2026
#include "AvatarStore.hpp"
#include "TestUtil.hpp"

#include <QBuffer>
#include <QGuiApplication>
#include <QImage>

#include <cstdio>
#include <cstdlib>

using namespace bazarish::app;

namespace {

constexpr int kAvatarEdge = 64;
constexpr int kOtherEdge = 32;
constexpr int kOverEdge = AvatarStore::kMaxSide * 2;

const QString kAccount = QStringLiteral("account");
const QString kOther = QStringLiteral("other");

QByteArray encoded(const int edge, const char* format)
{
    QImage image(edge, edge, QImage::Format_RGB32);
    image.fill(Qt::darkGreen);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    CHECK(buffer.open(QIODevice::WriteOnly));
    CHECK(image.save(&buffer, format));
    return bytes;
}

}  // namespace

int main(int argc, char** argv)
try {
    QGuiApplication app(argc, argv);
    AvatarStore& store = AvatarStore::instance();

    store.put(kAccount, QStringLiteral("png"), encoded(kAvatarEdge, "PNG"));
    CHECK(store.has(kAccount, QStringLiteral("png")));
    CHECK(store.image(kAccount, QStringLiteral("png")).width() == kAvatarEdge);

    store.put(kAccount, QStringLiteral("jpeg"), encoded(kAvatarEdge, "JPEG"));
    CHECK(!store.image(kAccount, QStringLiteral("jpeg")).isNull());

    store.put(kAccount, QStringLiteral("svg"),
        QByteArrayLiteral("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"8\" height=\"8\">"
                          "<rect width=\"8\" height=\"8\"/></svg>"));
    CHECK(!store.has(kAccount, QStringLiteral("svg")));
    CHECK(store.image(kAccount, QStringLiteral("svg")).isNull());

    store.put(kAccount, QStringLiteral("gif"), QByteArrayLiteral("GIF89a\x01\x00\x01\x00\x00\x00\x00;"));
    CHECK(!store.has(kAccount, QStringLiteral("gif")));

    store.put(kAccount, QStringLiteral("huge"), encoded(kOverEdge, "PNG"));
    CHECK(store.image(kAccount, QStringLiteral("huge")).isNull());

    store.put(kAccount, QStringLiteral("png"), QByteArray());
    CHECK(!store.has(kAccount, QStringLiteral("png")));
    CHECK(store.image(kAccount, QStringLiteral("png")).isNull());

    const QString person = QStringLiteral("person");
    store.put(kAccount, person, encoded(kAvatarEdge, "PNG"));
    store.put(kOther, person, encoded(kOtherEdge, "PNG"));
    CHECK(store.image(kAccount, person).width() == kAvatarEdge);
    CHECK(store.image(kOther, person).width() == kOtherEdge);
    store.put(kOther, person, QByteArray());
    CHECK(!store.has(kOther, person));
    CHECK(store.image(kAccount, person).width() == kAvatarEdge);
    return 0;
} catch (...) {
    return testutil::failed();
}
