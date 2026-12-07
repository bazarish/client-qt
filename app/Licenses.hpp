// Bazarish project (c) 2026
#pragma once

#include <QByteArray>
#include <QVariantList>

namespace bazarish::app {

// Each component as {name, license, text}: its notice followed by every licence text it names.
QVariantList licenseEntries(const QByteArray& json);

}
