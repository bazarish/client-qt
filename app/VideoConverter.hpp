// Bazarish project (c) 2026
#pragma once

#include <QString>

#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>

namespace bazarish::app {

struct VideoFacts {
    std::int64_t bytes = 0;
    std::optional<std::chrono::milliseconds> length;
};

VideoFacts probeVideo(const QString& location);

bool needsConversion(const VideoFacts& facts);

using ConversionProgress = std::function<bool(double)>;

// Writes an MP4 of H.264 and AAC; returns false when progress asked to stop.
bool convertVideo(const QString& from, const QString& to, std::optional<std::chrono::milliseconds> cut,
    const ConversionProgress& progress);

}  // namespace bazarish::app
