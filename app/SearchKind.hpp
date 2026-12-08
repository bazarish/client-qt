// Bazarish project (c) 2026
#pragma once

#include "TranscriptStore.hpp"

#include <QObject>
#include <QtQmlIntegration>

namespace bazarish::app {

namespace SearchKind {
Q_NAMESPACE
QML_ELEMENT

enum Value {
    All = static_cast<int>(SearchFilter::eAll),
    Pictures = static_cast<int>(SearchFilter::ePictures),
    Files = static_cast<int>(SearchFilter::eFiles),
    Voice = static_cast<int>(SearchFilter::eVoice),
    Links = static_cast<int>(SearchFilter::eLinks),
    Mentions = static_cast<int>(SearchFilter::eMentions),
};
Q_ENUM_NS(Value)

}  // namespace SearchKind

}  // namespace bazarish::app
