// Bazarish project (c) 2026
#include "LatestRelease.hpp"
#include "TestUtil.hpp"

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace bazarish::app;

namespace {

bool refused(const std::string& document)
{
    try {
        parseLatestRelease(document);
        return false;
    } catch (const std::exception&) {
        return true;
    }
}

}  // namespace

int main()
try {
    CHECK(newerRelease("1.0.1", "1.0.0 (abc1234)"));
    CHECK(newerRelease("1.10.0", "1.9.9"));
    CHECK(newerRelease("1.0.0", "1.0.0-rc (abc1234)"));
    CHECK(newerRelease("1.0.0-rc2", "1.0.0-rc"));
    CHECK(newerRelease("1.0.0-rc10", "1.0.0-rc9"));
    CHECK(!newerRelease("1.0.0", "1.0.0 (abc1234)"));
    CHECK(!newerRelease("1.0.0-rc", "1.0.0-rc (abc1234)"));
    CHECK(!newerRelease("1.0.0-rc2", "1.0.0"));
    CHECK(!newerRelease("0.9.9", "1.0.0"));
    CHECK(!newerRelease("1.0.0", "dev (abc1234)"));
    CHECK(!newerRelease("1.0", "0.9.0"));
    CHECK(!newerRelease("1.0.0-beta", "0.9.0"));
    CHECK(!newerRelease("-1.0.0", "0.9.0"));
    CHECK(!newerRelease("99999999999.0.0", "0.9.0"));

    CHECK(releaseName("1.0.0-rc (abc1234)") == "1.0.0-rc");

    const LatestRelease latest = parseLatestRelease(
        R"({"app": {"version": "1.2.3", "changelog": {"en": "Calls", "ru": "Звонки"}},
            "packages": [{"name": "bazarish-bot", "version": "1.2.3", "changelog": {"en": "Groups"}}]})");
    CHECK(latest.version == "1.2.3");
    CHECK(latest.changelog.value(QStringLiteral("ru")).toString() == QStringLiteral("Звонки"));
    CHECK(latest.packages.size() == 1);
    const QVariantMap bot = latest.packages.first().toMap();
    CHECK(bot.value(QStringLiteral("name")).toString() == QStringLiteral("bazarish-bot"));
    CHECK(bot.value(QStringLiteral("version")).toString() == QStringLiteral("1.2.3"));
    CHECK(bot.value(QStringLiteral("changelog")).toMap().value(QStringLiteral("en")).toString() == QStringLiteral("Groups"));
    CHECK(refused("<html></html>"));
    CHECK(refused(R"({"app": {"version": "1.2.3", "changelog": {"en": "Calls"}}, "packages": [{"name": "a", "version": "1"}]})"));
    CHECK(refused(R"({"packages": []})"));
    CHECK(refused(R"({"app": {"version": "latest", "changelog": {}}, "packages": []})"));
    CHECK(refused(R"({"app": {"version": "1.2.3", "changelog": {"en": 1}}, "packages": []})"));
    CHECK(refused(R"({"app": {"version": "1.2.3", "changelog": {"en": "Calls"}}})"));
    CHECK(refused(R"({"app": {"version": "1.2.3"}, "packages": []})"));
    std::printf("TestLatestRelease: all checks passed\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
