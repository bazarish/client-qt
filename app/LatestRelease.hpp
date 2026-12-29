// Bazarish project (c) 2026
#pragma once

#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <cstdint>
#include <istream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bazarish::app {

struct ReleaseFile {
    std::string name;
    std::string sha256;
    std::string sha3;
    std::string infoHash;
    std::uint64_t size = 0;
    // I2P hosts that always seed it.
    std::vector<std::string> peers;
};

struct LatestRelease {
    std::string version;
    QVariantMap changelog;
    // {name, version, changelog} of every server package.
    QVariantList packages;
    // For this system; nothing when the release has none.
    std::optional<ReleaseFile> file;
};

// "linux_x64.AppImage", as the release names its files; empty for a system it is not built for.
std::string_view releaseSystem();
std::string releaseFileName(std::string_view version, std::string_view system);

// Base64 of the DER public keys; a release carries the signatures of both.
struct ReleaseKeys {
    std::string ed25519;
    std::string mlDsa65;
};

// Throws unless both keys signed both lists of sums, SHA-256 and SHA3-256, and both match the description.
LatestRelease parseLatestRelease(std::string_view document, std::string_view system, const ReleaseKeys& keys);

// FIPS 202, in hex.
std::string sha3Of(std::istream& in);

// False when either is not a release.
bool newerRelease(std::string_view offered, std::string_view own);

// "1.2.3-rc4" of "1.2.3-rc4 (3fa2c1d)".
std::string_view releaseName(std::string_view version);

}  // namespace bazarish::app
