// Bazarish project (c) 2026
#include "LatestRelease.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <charconv>
#include <limits>
#include <optional>
#include <stdexcept>

namespace bazarish::app {

namespace {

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

}  // namespace

std::string_view releaseName(const std::string_view version)
{
    return version.substr(0, version.find(' '));
}

LatestRelease parseLatestRelease(const std::string_view document)
{
    const nlohmann::json whole = nlohmann::json::parse(document);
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
    return latest;
}

bool newerRelease(const std::string_view offered, const std::string_view own)
{
    const std::optional<ReleaseNumbers> there = releaseNumbers(offered);
    const std::optional<ReleaseNumbers> here = releaseNumbers(own);
    return there.has_value() && here.has_value() && *there > *here;
}

}  // namespace bazarish::app
