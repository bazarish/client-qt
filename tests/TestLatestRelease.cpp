// Bazarish project (c) 2026
#include "LatestRelease.hpp"
#include "TestUtil.hpp"

#include <bazarish/Bytes.hpp>
#include <bazarish/Crypto.hpp>

#include <nlohmann/json.hpp>

#include <cstdio>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace bazarish::app;

namespace {

constexpr char kSystem[] = "linux_x64.AppImage";
constexpr char kFile[] = "bazarish_1.2.3_linux_x64.AppImage";
constexpr char kSeeder[] = "seeder.b32.i2p";
constexpr std::uint64_t kFileBytes = 78000000;

struct Signer {
    bazarish::Key classical = bazarish::Key::generateSigning();
    bazarish::Key pq = bazarish::Key::generateSigningPq();

    ReleaseKeys keys() const
    {
        return {bazarish::toBase64(classical.publicDer()), bazarish::toBase64(pq.publicDer())};
    }
};

struct SumLists {
    std::string sha256;
    std::string sha3;
};

SumLists sumsOf(const std::string& release)
{
    std::istringstream in(release);
    return {std::string(64, 'b') + "  " + kFile + "\n" + bazarish::toHex(bazarish::sha256(bazarish::Bytes(release.begin(), release.end())))
            + "  latest.json\n",
        std::string(64, 'e') + "  " + kFile + "\n" + sha3Of(in) + "  latest.json\n"};
}

nlohmann::json signaturesOf(const Signer& signer, const std::string& sums)
{
    const bazarish::Bytes text = bazarish::Bytes(sums.begin(), sums.end());
    return {{"ed25519", bazarish::toBase64(bazarish::sign(signer.classical, text))},
        {"mldsa65", bazarish::toBase64(bazarish::sign(signer.pq, text))}};
}

nlohmann::json answerWith(const Signer& signer, const std::string& release, const SumLists& sums)
{
    return {{"release", release}, {"sums", {{"sha256", sums.sha256}, {"sha3", sums.sha3}}},
        {"signatures", {{"sha256", signaturesOf(signer, sums.sha256)}, {"sha3", signaturesOf(signer, sums.sha3)}}},
        {"torrents", {{kFile, {{"infoHash", std::string(40, 'a')}, {"size", kFileBytes}, {"peers", {kSeeder}}}}}}};
}

LatestRelease parsed(const Signer& signer, const std::string& release)
{
    return parseLatestRelease(answerWith(signer, release, sumsOf(release)).dump(), kSystem, signer.keys());
}

bool answerRefused(const nlohmann::json& answer, const ReleaseKeys& keys)
{
    try {
        parseLatestRelease(answer.dump(), kSystem, keys);
        return false;
    } catch (const std::exception&) {
        return true;
    }
}

bool refused(const std::string& document)
{
    try {
        parsed(Signer(), document);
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

    const LatestRelease latest = parsed(Signer(), R"({"app": {"version": "1.2.3", "changelog": {"en": "Calls", "ru": "Звонки"}},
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

    const Signer signer;
    const std::string release = R"({"app": {"version": "1.2.3", "changelog": {"en": "Calls"}}, "packages": []})";
    const std::string newer = R"({"app": {"version": "1.3.0", "changelog": {"en": "Calls"}}, "packages": []})";
    const nlohmann::json good = answerWith(signer, release, sumsOf(release));
    const LatestRelease withFile = parseLatestRelease(good.dump(), kSystem, signer.keys());
    CHECK(withFile.file.has_value() && withFile.file->name == kFile);
    CHECK(withFile.file->sha3 == std::string(64, 'e'));
    CHECK(withFile.file->sha256 == std::string(64, 'b') && withFile.file->size == kFileBytes);
    CHECK(withFile.file->infoHash == std::string(40, 'a'));
    CHECK(withFile.file->peers == std::vector<std::string>{kSeeder});
    CHECK(!parseLatestRelease(good.dump(), "windows_x64.zip", signer.keys()).file.has_value());

    CHECK(answerRefused(good, Signer().keys()));
    CHECK(answerRefused(good, ReleaseKeys{signer.keys().ed25519, Signer().keys().mlDsa65}));
    CHECK(answerRefused(good, ReleaseKeys{Signer().keys().ed25519, signer.keys().mlDsa65}));
    CHECK(answerRefused(good, ReleaseKeys{}));
    nlohmann::json forged = good;
    forged["release"] = newer;
    CHECK(answerRefused(forged, signer.keys()));
    for (const char* const hash : {"sha256", "sha3"}) {
        forged = good;
        forged["sums"][hash] = "d" + good["sums"][hash].get<std::string>().substr(1);
        CHECK(answerRefused(forged, signer.keys()));
        forged = good;
        forged["sums"].erase(hash);
        CHECK(answerRefused(forged, signer.keys()));
        for (const char* const name : {"ed25519", "mldsa65"}) {
            forged = good;
            forged["signatures"][hash][name] = "";
            CHECK(answerRefused(forged, signer.keys()));
            forged["signatures"][hash].erase(name);
            CHECK(answerRefused(forged, signer.keys()));
        }
    }
    // A description only one of the lists names.
    const SumLists mixed{sumsOf(newer).sha256, sumsOf(release).sha3};
    CHECK(answerRefused(answerWith(signer, newer, mixed), signer.keys()));
    // FIPS 202 example: SHA3-256 of "abc".
    std::istringstream abc("abc");
    CHECK(sha3Of(abc) == "3a985da74fe225b2045c172d6bd390bd855f086e3e9d525b46bfe24511431532");
    // The files of another version are not offered under this one.
    CHECK(!parsed(signer, newer).file.has_value());
    std::printf("TestLatestRelease: all checks passed\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
