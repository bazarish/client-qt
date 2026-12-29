// Bazarish project (c) 2026
#include "LatestRelease.hpp"

#include <bazarish/Bytes.hpp>
#include <bazarish/Crypto.hpp>

#include <nlohmann/json.hpp>

#include <openssl/evp.h>

#include <QtGlobal>

#include <array>
#include <charconv>
#include <limits>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace bazarish::app {

namespace {

#if defined(Q_OS_ANDROID) && defined(Q_PROCESSOR_ARM_64)
constexpr std::string_view kSystem = "arm64.apk";
#elif defined(Q_OS_ANDROID) && defined(Q_PROCESSOR_X86_64)
constexpr std::string_view kSystem = "x64.apk";
#elif defined(Q_OS_LINUX) && defined(Q_PROCESSOR_ARM_64)
constexpr std::string_view kSystem = "linux_arm64.AppImage";
#elif defined(Q_OS_LINUX) && defined(Q_PROCESSOR_X86_64)
constexpr std::string_view kSystem = "linux_x64.AppImage";
#elif defined(Q_OS_WIN) && defined(Q_PROCESSOR_ARM_64)
constexpr std::string_view kSystem = "windows_arm64.zip";
#elif defined(Q_OS_WIN) && defined(Q_PROCESSOR_X86_64)
constexpr std::string_view kSystem = "windows_x64.zip";
#else
constexpr std::string_view kSystem;
#endif

constexpr std::size_t kChunkBytes = 1024 * 1024;
constexpr char kDescription[] = "latest.json";
constexpr std::size_t kVersionNumbers = 3;
constexpr std::string_view kCandidateMark = "-rc";
constexpr int kFinalRelease = std::numeric_limits<int>::max();

using ReleaseNumbers = std::array<int, kVersionNumbers + 1>;

bool takeNumber(std::string_view& text, int& number)
{
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
    if (error != std::errc() || number < 0) {
        return false;
    }
    text.remove_prefix(static_cast<std::size_t>(end - text.data()));
    return true;
}

std::optional<ReleaseNumbers> releaseNumbers(std::string_view version)
{
    version = releaseName(version);
    ReleaseNumbers numbers{};
    for (std::size_t at = 0; at < kVersionNumbers; ++at) {
        if (at > 0) {
            if (!version.starts_with('.')) {
                return std::nullopt;
            }
            version.remove_prefix(1);
        }
        if (!takeNumber(version, numbers[at])) {
            return std::nullopt;
        }
    }
    if (version.empty()) {
        numbers.back() = kFinalRelease;
        return numbers;
    }
    if (!version.starts_with(kCandidateMark)) {
        return std::nullopt;
    }
    version.remove_prefix(kCandidateMark.size());
    numbers.back() = 1;
    if (!version.empty() && (!takeNumber(version, numbers.back()) || !version.empty())) {
        return std::nullopt;
    }
    return numbers;
}

QVariantMap changelogOf(const nlohmann::json& entry)
{
    QVariantMap changelog;
    for (const auto& [language, text] : entry.at("changelog").items()) {
        changelog.insert(QString::fromStdString(language), QString::fromStdString(text.get<std::string>()));
    }
    return changelog;
}

using Sums = std::map<std::string, std::string>;

Sums signedSums(const nlohmann::json& document, const char* const hash, const ReleaseKeys& keys)
{
    const std::string text = document.at("sums").at(hash).get<std::string>();
    const Bytes signedText = Bytes(text.begin(), text.end());
    const nlohmann::json& signatures = document.at("signatures").at(hash);
    const auto signedBy = [&](const std::string& key, const char* const name) {
        return verify(Key::fromPublicDer(fromBase64(key)), signedText, fromBase64(signatures.at(name).get<std::string>()));
    };
    if (!signedBy(keys.ed25519, "ed25519") || !signedBy(keys.mlDsa65, "mldsa65")) {
        throw std::runtime_error("the release key did not sign the sums");
    }
    Sums sums;
    std::istringstream lines(text);
    std::string digest;
    std::string name;
    while (lines >> digest >> name) {
        sums[name] = digest;
    }
    return sums;
}

std::optional<ReleaseFile> fileFor(const nlohmann::json& torrents, const Sums& sha256Sums, const Sums& sha3Sums,
    const std::string& version, const std::string_view system)
{
    ReleaseFile file;
    file.name = releaseFileName(version, system);
    const auto found = sha256Sums.find(file.name);
    if (found == sha256Sums.end()) {
        return std::nullopt;
    }
    file.sha256 = found->second;
    file.sha3 = sha3Sums.at(file.name);
    const nlohmann::json& torrent = torrents.at(file.name);
    file.infoHash = torrent.at("infoHash").get<std::string>();
    file.size = torrent.at("size").get<std::uint64_t>();
    file.peers = torrent.at("peers").get<std::vector<std::string>>();
    return file;
}

}  // namespace

std::string_view releaseSystem()
{
    return kSystem;
}

std::string releaseFileName(const std::string_view version, const std::string_view system)
{
    return "bazarish_" + std::string(version) + "_" + std::string(system);
}

std::string_view releaseName(const std::string_view version)
{
    return version.substr(0, version.find(' '));
}

LatestRelease parseLatestRelease(
    const std::string_view document, const std::string_view system, const ReleaseKeys& keys)
{
    const nlohmann::json answer = nlohmann::json::parse(document);
    const Sums sha256Sums = signedSums(answer, "sha256", keys);
    const Sums sha3Sums = signedSums(answer, "sha3", keys);
    const std::string text = answer.at("release").get<std::string>();
    std::istringstream described(text);
    if (sha256Sums.at(kDescription) != toHex(sha256(Bytes(text.begin(), text.end())))
        || sha3Sums.at(kDescription) != sha3Of(described)) {
        throw std::runtime_error("the description is not the signed one");
    }
    const nlohmann::json whole = nlohmann::json::parse(text);
    const nlohmann::json& app = whole.at("app");
    LatestRelease latest;
    latest.version = app.at("version").get<std::string>();
    if (!releaseNumbers(latest.version).has_value()) {
        throw std::runtime_error("not a release version");
    }
    latest.changelog = changelogOf(app);
    for (const nlohmann::json& package : whole.at("packages")) {
        latest.packages.append(QVariantMap{
            {QStringLiteral("name"), QString::fromStdString(package.at("name").get<std::string>())},
            {QStringLiteral("version"), QString::fromStdString(package.at("version").get<std::string>())},
            {QStringLiteral("changelog"), changelogOf(package)},
        });
    }
    latest.file = fileFor(answer.at("torrents"), sha256Sums, sha3Sums, latest.version, system);
    return latest;
}

std::string sha3Of(std::istream& in)
{
    const std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> context(EVP_MD_CTX_new(), &EVP_MD_CTX_free);
    if (context == nullptr || EVP_DigestInit_ex(context.get(), EVP_sha3_256(), nullptr) != 1) {
        throw std::runtime_error("SHA3-256 is unavailable");
    }
    std::vector<char> chunk(kChunkBytes);
    while (in) {
        in.read(chunk.data(), static_cast<std::streamsize>(chunk.size()));
        if (EVP_DigestUpdate(context.get(), chunk.data(), static_cast<std::size_t>(in.gcount())) != 1) {
            throw std::runtime_error("SHA3-256 failed");
        }
    }
    Bytes digest(static_cast<std::size_t>(EVP_MD_get_size(EVP_sha3_256())));
    if (in.bad() || EVP_DigestFinal_ex(context.get(), digest.data(), nullptr) != 1) {
        throw std::runtime_error("SHA3-256 failed");
    }
    return toHex(digest);
}

bool newerRelease(const std::string_view offered, const std::string_view own)
{
    const std::optional<ReleaseNumbers> there = releaseNumbers(offered);
    const std::optional<ReleaseNumbers> here = releaseNumbers(own);
    return there.has_value() && here.has_value() && *there > *here;
}

}  // namespace bazarish::app
