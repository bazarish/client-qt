// Bazarish project (c) 2026
#include "Licenses.hpp"
#include "TestUtil.hpp"

#include <QFile>
#include <QSet>
#include <QString>
#include <QVariantMap>

#include <cstdio>
#include <stdexcept>

using namespace bazarish::app;

namespace {

void testShippedList()
{
    QFile file(QStringLiteral(BAZARISH_LICENSES));
    CHECK(file.open(QIODevice::ReadOnly));
    const QVariantList entries = licenseEntries(file.readAll());
    CHECK(!entries.isEmpty());
    const QVariantMap own = entries.first().toMap();
    CHECK(own.value(QStringLiteral("name")).toString() == QStringLiteral("Bazarish"));
    CHECK(own.value(QStringLiteral("text")).toString().contains(QStringLiteral("GNU GENERAL PUBLIC LICENSE")));
    QSet<QString> names;
    for (const QVariant& entry : entries) {
        const QVariantMap component = entry.toMap();
        const QString name = component.value(QStringLiteral("name")).toString();
        CHECK(!name.isEmpty());
        CHECK(!names.contains(name));
        names.insert(name);
        CHECK(!component.value(QStringLiteral("license")).toString().isEmpty());
        CHECK(!component.value(QStringLiteral("text")).toString().isEmpty());
    }
}

void testNoticeThenTexts()
{
    const QVariantList entries = licenseEntries(
        R"({"components": [{"name": "a", "license": "X", "notice": "(c) a", "texts": ["X"]}],
            "texts": {"X": "the X licence"}})");
    CHECK(entries.size() == 1);
    CHECK(entries.first().toMap().value(QStringLiteral("text")).toString()
        == QStringLiteral("(c) a\n\nthe X licence"));
}

void testUnknownTextRefused()
{
    bool refused = false;
    try {
        licenseEntries(R"({"components": [{"name": "a", "license": "X", "notice": "", "texts": ["Y"]}],
                           "texts": {"X": "the X licence"}})");
    } catch (const std::runtime_error&) {
        refused = true;
    }
    CHECK(refused);
}

}  // namespace

int main()
try {
    testShippedList();
    testNoticeThenTexts();
    testUnknownTextRefused();
    std::fprintf(stderr, "TestLicenses passed\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
