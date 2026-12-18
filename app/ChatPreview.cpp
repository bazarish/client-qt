// Bazarish project (c) 2026
#include "ChatPreview.hpp"

#include "Markup.hpp"
#include "SystemNotes.hpp"
#include "TorrentShelf.hpp"

#include "Stories.hpp"

#include <QObject>

namespace bazarish::app {
namespace {

QString attachmentLabel(const QString& type, const QString& mime)
{
    if (mime == QLatin1String(bazarish::client::kFolderMime)) {
        return QObject::tr("[folder]");
    }
    if (type == QStringLiteral("audio")) {
        return QObject::tr("[voice]");
    }
    if (type == QStringLiteral("image")) {
        return QObject::tr("[image]");
    }
    if (type == QStringLiteral("video")) {
        return QObject::tr("[video]");
    }
    return QObject::tr("[file]");
}

}  // namespace

QString chatPreviewOf(const TranscriptStore::LastMessage& last)
{
    QString preview;
    if (last.type == QLatin1String(bazarish::client::kTypeStoryReaction)) {
        preview = QObject::tr("Reaction to the story: %1").arg(last.text);
    } else if (!last.text.isEmpty()) {
        preview = isServiceMessage(last.type) ? systemNoteText(last.text)
                                              : markup::toPlain(last.text);
    } else if (last.type.isEmpty()) {
        return {};
    } else if (last.attachment.isEmpty()) {
        preview = attachmentLabel(last.type, last.mime);
    } else {
        preview = attachmentLabel(last.type, last.mime) + QLatin1Char(' ') + last.attachment;
    }
    return last.author.isEmpty() ? preview : QObject::tr("%1: %2").arg(last.author, preview);
}

}  // namespace bazarish::app
