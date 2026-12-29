// Bazarish project (c) 2026
#pragma once

#include "TorrentShelf.hpp"

#include <QString>
#include <QVariantMap>

namespace bazarish::app {

QVariantMap downloadRow(const client::TorrentItem& item, const QString& chat);

}  // namespace bazarish::app
