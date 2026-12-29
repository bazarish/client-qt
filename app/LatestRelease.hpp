// Bazarish project (c) 2026
#pragma once

#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <string>
#include <string_view>

namespace bazarish::app {

struct LatestRelease {
    std::string version;
    QVariantMap changelog;
    // {name, version, changelog} of every server package.
    QVariantList packages;
};

LatestRelease parseLatestRelease(std::string_view document);

// False when either is not a release.
bool newerRelease(std::string_view offered, std::string_view own);

// "1.2.3-rc4" of "1.2.3-rc4 (3fa2c1d)".
std::string_view releaseName(std::string_view version);

}  // namespace bazarish::app
