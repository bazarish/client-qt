// Bazarish project (c) 2026
#include "CoreAccount.hpp"

#include "DeliveryStatus.hpp"
#include "Documents.hpp"
#include "MediaKeys.hpp"
#include "MessageTypes.hpp"
#include "OutboundCourier.hpp"
#include "PosterGrabber.hpp"
#include "Stories.hpp"
#include "VideoConversion.hpp"
#include "SessionShared.hpp"
#include "TorrentShelf.hpp"

#include <MediaStore.hpp>

#include <bazarish/Bytes.hpp>
#include <bazarish/Limits.hpp>

#include <QFileInfo>
#include <QMimeDatabase>
#include <QVariantMap>

#include <algorithm>
#include <array>
#include <optional>

namespace bazarish::app {

namespace {

constexpr std::size_t kPictureReadBytes = 64 * 1024;
constexpr qint64 kProgressScale = 1000;
constexpr std::size_t kStoryOpIdBytes = 8;
constexpr char kConvertedMime[] = "video/mp4";

QString humanDeliveryPhase(const QString& phase)
{
    if (phase == QLatin1StringView(bazarish::client::kPhasePreparing)) {
        return CoreAccount::tr("Preparing an address to send from...");
    }
    if (phase == QLatin1StringView(bazarish::client::kPhaseDialing)) {
        return CoreAccount::tr("Reaching the recipient's server...");
    }
    if (phase == QLatin1StringView(bazarish::client::kPhaseSending)) {
        return CoreAccount::tr("Sending over I2P...");
    }
    if (phase == QLatin1StringView(bazarish::client::kPhaseWaiting)) {
        return CoreAccount::tr("Waiting for the recipient's server...");
    }
    if (phase == QLatin1StringView(bazarish::client::kPhaseOffline)) {
        return CoreAccount::tr("Waiting for the connection...");
    }
    return phase;
}

bool travelsAsTorrent(const QString& path, const qint64 size, const QString& name)
{
    return QFileInfo(path).isDir() || size > static_cast<qint64>(bazarish::kMaxMediaBytes)
        || name.toUtf8().size() > static_cast<qsizetype>(bazarish::kMaxMediaNameBytes);
}

QString savedTakesNoTorrent()
{
    return CoreAccount::tr("Files over %1 KiB and folders are not kept in Saved messages").arg(bazarish::kMaxMediaKiB);
}

QString sendOpId(const qint64 localId)
{
    return QStringLiteral("send:") + QString::number(localId);
}

// Messages.md: a new row never sorts above what the chat already holds.
StoredMessage outgoing(const QString& device, const QString& peer, const QString& type,
    const QString& e2eId, const QString& replyTo, const int status, const qint64 newestKey)
{
    StoredMessage m;
    m.peer = peer;
    m.outgoing = true;
    m.device = device;
    m.type = type;
    m.e2eId = e2eId;
    m.replyTo = replyTo;
    m.ts = nowMillis();
    m.orderKey = std::max(m.ts, newestKey + 1);
    m.status = status;
    return m;
}

}  // namespace

bool CoreAccount::isSavedChat(const QString& peer) const
{
    return !peer.isEmpty() && peer == contacts_.ownFingerprint();
}

void CoreAccount::sendText(
    const QString& peer, const QString& text, const QString& replyTo, const QString& e2eId)
{
    StoredMessage m = outgoing(ownDevice_, peer, QStringLiteral("text"), e2eId, replyTo,
        isSavedChat(peer) ? DeliveryStatus::Delivering : DeliveryStatus::Preparing,
        store_.newestOrderKey(peer));
    m.text = text;
    sendTextRow(std::move(m));
}

void CoreAccount::sendStoryReply(const QString& peer, const QString& text, const QString& story, const QString& e2eId)
{
    StoredMessage m = outgoing(
        ownDevice_, peer, QStringLiteral("text"), e2eId, {}, DeliveryStatus::Preparing, store_.newestOrderKey(peer));
    m.text = text;
    m.attRef = story;
    sendTextRow(std::move(m));
}

void CoreAccount::sendTextRow(StoredMessage m)
{
    const QString peer = m.peer;
    const bool saved = isSavedChat(peer);
    m.id = store_.append(m);
    if (m.id == 0) {
        reportUnsaved();
        return;
    }
    if (saved) {
        savedSends_.insert(m.id);
    }
    emit events_.rowAdded(peer, m.id, true);
    if (!saved) {
        log_.begin(sendOpId(m.id), QStringLiteral("send"),
            tr("To %1").arg(contacts_.peerName(peer)), tr("Sending..."), peer);
    }
    emit commands_.requestSendText(
        peer, m.text, m.id, m.e2eId, m.replyTo, store_.idPlacedBefore(m), false, m.attRef);
}

qint64 CoreAccount::beginSend(StoredMessage m, const QString& kind, const QString& title)
{
    m.id = store_.append(m);
    if (m.id == 0) {
        reportUnsaved();
        return 0;
    }
    emit events_.rowAdded(m.peer, m.id, true);
    log_.begin(sendOpId(m.id), kind, title, tr("Sending..."), m.peer);
    return m.id;
}

QString CoreAccount::mediaKeyOf(const StoredMessage& m)
{
    if (m.type == QStringLiteral("audio")) {
        return QString::fromLatin1(client::kVoiceKeyPrefix) + m.e2eId;
    }
    if (m.type == QStringLiteral("image")) {
        return QString::fromLatin1(client::kPictureKeyPrefix) + m.e2eId;
    }
    if (m.type == QStringLiteral("file") || m.type == QLatin1String(client::kTypeVideo)) {
        return QString::fromLatin1(client::kFileKeyPrefix) + m.e2eId;
    }
    return {};
}

QByteArray CoreAccount::mediaOf(const StoredMessage& m) const
{
    const QString key = mediaKeyOf(m);
    return key.isEmpty() ? QByteArray() : store_.media(key);
}

QByteArray CoreAccount::posterOf(const StoredMessage& m) const
{
    return store_.media(QString::fromLatin1(client::kPosterKeyPrefix) + m.e2eId);
}

void CoreAccount::dispatchSend(const StoredMessage& m, const QByteArray& media)
{
    const QString after = store_.idPlacedBefore(m);
    if (m.type == QStringLiteral("file") && !media.isEmpty()) {
        emit commands_.requestSendFileBytes(m.peer, media, m.attName, m.id, m.e2eId, m.replyTo,
            after, m.forwarded, m.text, m.partOf);
    } else if (m.type == QStringLiteral("file")) {
        emit commands_.requestSendFile(m.peer, m.attSrcPath, m.id, m.e2eId, m.replyTo, after,
            m.forwarded, m.text, m.partOf, store_.mediaKey(m.e2eId), posterOf(m));
    } else if (m.type == QLatin1String(client::kTypeVideo)) {
        if (store_.mediaKey(m.e2eId).isEmpty() && !isConvertedCopy(m.attSrcPath)) {
            convertMedia(m.id);
        } else {
            shipMedia(m);
        }
    } else if (m.type == QStringLiteral("audio")) {
        emit commands_.requestSendVoice(
            m.peer, media, m.attDurationMs, m.id, m.e2eId, m.replyTo, after, m.forwarded);
    } else if (m.type == QStringLiteral("image")) {
        emit commands_.requestSendPicture(m.peer, media, m.attName, m.attMime, m.id, m.e2eId,
            m.replyTo, after, m.forwarded, m.text, m.partOf);
    } else {
        emit commands_.requestSendText(
            m.peer, m.text, m.id, m.e2eId, m.replyTo, after, m.forwarded, m.attRef);
    }
}

void CoreAccount::sendFile(const QString& peer, const QString& path, const QString& replyTo,
    const QString& e2eId, const QString& text, const QString& partOf)
{
    const FileFacts facts = factsOf(path);
    StoredMessage m = outgoing(ownDevice_, peer, QStringLiteral("file"), e2eId, replyTo,
        isSavedChat(peer) ? DeliveryStatus::Delivering : DeliveryStatus::Preparing,
        store_.newestOrderKey(peer));
    m.attName = facts.name;
    m.attSize = facts.size;
    m.attMime = QFileInfo(path).isDir() ? QString::fromLatin1(bazarish::client::kFolderMime)
        : QMimeDatabase().mimeTypeForFile(facts.name, QMimeDatabase::MatchExtension).name();
    m.attSrcPath = path;
    m.text = text;
    m.partOf = partOf;
    const bool torrent = travelsAsTorrent(path, facts.size, facts.name);
    if (torrent && isSavedChat(peer)) {
        emit events_.actionFailed(savedTakesNoTorrent());
        return;
    }
    const std::optional<QString> key = torrent ? keepNewTorrentKey(e2eId) : QString();
    if (!key.has_value()) {
        return;
    }
    m.id = beginSend(m, QStringLiteral("file-up"), m.attName);
    if (m.id == 0) {
        return;
    }
    const auto send = [this, peer, path, id = m.id, e2eId, replyTo, after = store_.idPlacedBefore(m), text, partOf,
                          key = *key](const QByteArray& poster) {
        emit commands_.requestSendFile(peer, path, id, e2eId, replyTo, after, false, text, partOf, key, poster);
    };
    if (torrent && m.attMime != QLatin1StringView(client::kFolderMime)
        && client::playableKind(m.attName.toStdString()) == client::Playable::eVideo) {
        withPoster(m, path, send);
    } else {
        send({});
    }
}

void CoreAccount::sendMedia(const QString& peer, const QString& path, const QString& replyTo, const QString& e2eId)
{
    const FileFacts facts = factsOf(path);
    StoredMessage m = outgoing(ownDevice_, peer, QString::fromLatin1(client::kTypeVideo), e2eId, replyTo,
        DeliveryStatus::Preparing, store_.newestOrderKey(peer));
    m.attName = facts.name;
    m.attSize = facts.size;
    m.attMime = QMimeDatabase().mimeTypeForFile(facts.name, QMimeDatabase::MatchExtension).name();
    m.attSrcPath = path;
    m.id = beginSend(m, QStringLiteral("file-up"), m.attName);
    if (m.id == 0) {
        return;
    }
    withPoster(m, path, [this, id = m.id](const QByteArray&) { convertMedia(id); });
}

void CoreAccount::convertMedia(const qint64 id)
{
    const StoredMessage m = store_.messageById(id);
    auto* const conversion = new VideoConversion(m.attSrcPath, m.attName, {}, this);
    connect(conversion, &VideoConversion::converting, this, [this, peer = m.peer, e2eId = m.e2eId, id] {
        emit events_.transferStage(peer, e2eId, tr("Converting..."));
        log_.update(sendOpId(id), tr("Converting..."));
    });
    connect(conversion, &VideoConversion::progress, this, [this, peer = m.peer, e2eId = m.e2eId, id](double fraction) {
        emit events_.servedProgress(peer, e2eId, static_cast<qint64>(fraction * kProgressScale), kProgressScale, false);
        log_.update(sendOpId(id), tr("Converting..."), {}, fraction);
    });
    connect(conversion, &VideoConversion::ready, this, [this, conversion, id, from = m.attSrcPath](const QString& path) {
        conversion->deleteLater();
        StoredMessage row = store_.messageById(id);
        if (row.id != id) {
            return;
        }
        if (path != from) {
            const QFileInfo converted(path);
            row.attSrcPath = path;
            row.attName = converted.fileName();
            row.attMime = QString::fromLatin1(kConvertedMime);
            row.attSize = converted.size();
            if (!store_.setAttachmentSource(id, row.attSrcPath, row.attName, row.attMime, row.attSize)) {
                reportUnsaved();
                return;
            }
            emit events_.servedFinished(row.peer, row.e2eId, true, {}, false);
            emit events_.rowChanged(row.peer, id);
        }
        shipMedia(row);
    });
    connect(conversion, &VideoConversion::failed, this, [this, conversion, id](const QString& error) {
        conversion->deleteLater();
        onSendResult(id, false, tr("The video cannot be converted: %1").arg(error));
    });
    conversion->start();
}

void CoreAccount::shipMedia(const StoredMessage& m)
{
    QString key = store_.mediaKey(m.e2eId);
    const bool torrent = m.attSize > static_cast<qint64>(bazarish::kMaxMediaBytes);
    if (torrent && key.isEmpty()) {
        key = QString::fromStdString(toHex(randomBytes(client::kTorrentKeyBytes)));
        if (!store_.setMediaKey(m.e2eId, key)) {
            reportUnsaved();
            return;
        }
    }
    const auto send = [this, m, key](const QByteArray& poster) {
        emit commands_.requestSendMedia(
            m.peer, m.attSrcPath, key, m.id, m.e2eId, m.replyTo, store_.idPlacedBefore(m), m.forwarded, poster);
    };
    const QByteArray poster = posterOf(m);
    if (torrent && poster.isEmpty()) {
        withPoster(m, m.attSrcPath, send);
    } else {
        send(poster);
    }
}

void CoreAccount::publishVideoStory(const QString& path, const qint64 fromMs, const qint64 lengthMs,
    const QString& text, const int lifeDays, const bool only, const QStringList& contacts)
{
    const std::chrono::milliseconds most = std::chrono::seconds(client::kMaxStoryVideoSeconds);
    const VideoSpan span{std::chrono::milliseconds(std::max<qint64>(0, fromMs)),
        lengthMs > 0 ? std::min(std::chrono::milliseconds(lengthMs), most) : most};
    const QString opId = QStringLiteral("story-") + QString::fromStdString(toHex(randomBytes(kStoryOpIdBytes)));
    // ownership: allowed - this account is the conversion's Qt parent
    auto* const conversion = new VideoConversion(path, factsOf(path).name, span, this);
    connect(conversion, &VideoConversion::converting, this, [this, opId] {
        log_.begin(opId, QStringLiteral("convert"), tr("Story"), tr("Converting..."));
    });
    connect(conversion, &VideoConversion::progress, this, [this, opId](const double fraction) {
        log_.update(opId, tr("Converting..."), {}, fraction);
    });
    connect(conversion, &VideoConversion::ready, this,
        [this, conversion, opId, text, lifeDays, only, contacts](const QString& ready) {
            conversion->deleteLater();
            if (log_.has(opId)) {
                log_.finish(opId, true, tr("Done"));
            }
            const auto* const grabber = new PosterGrabber(ready, this);
            connect(grabber, &PosterGrabber::done, this,
                [this, ready, text, lifeDays, only, contacts](const QByteArray& poster) {
                    emit commands_.requestPublishVideoStory(ready, poster, text, lifeDays, only, contacts);
                });
        });
    connect(conversion, &VideoConversion::failed, this, [this, conversion, opId](const QString& error) {
        conversion->deleteLater();
        const QString text = tr("The video cannot be converted: %1").arg(error);
        if (log_.has(opId)) {
            log_.finish(opId, false, text);
        }
        emit events_.actionFailed(text);
    });
    conversion->start();
}

void CoreAccount::withPoster(
    const StoredMessage& m, const QString& path, const std::function<void(const QByteArray&)>& then)
{
    const auto* const grabber = new PosterGrabber(path, this);
    connect(grabber, &PosterGrabber::done, this, [this, peer = m.peer, id = m.id, e2eId = m.e2eId, then](
                                                     const QByteArray& poster) {
        if (store_.messageById(id).id != id) {
            return;
        }
        if (!keepPoster(e2eId, poster)) {
            onSendResult(id, false, tr("History not saved: %1").arg(store_.lastError()));
            return;
        }
        emit events_.rowChanged(peer, id);
        then(poster);
    });
}

bool CoreAccount::keepPoster(const QString& e2eId, const QByteArray& poster)
{
    if (poster.isEmpty() || store_.keepMedia(QString::fromLatin1(client::kPosterKeyPrefix) + e2eId, poster)) {
        return true;
    }
    reportUnsaved();
    return false;
}

std::optional<QString> CoreAccount::keepNewTorrentKey(const QString& e2eId)
{
    const QString key = QString::fromStdString(toHex(randomBytes(client::kTorrentKeyBytes)));
    if (!store_.setMediaKey(e2eId, key)) {
        reportUnsaved();
        return std::nullopt;
    }
    return key;
}

void CoreAccount::forwardTorrent(
    const StoredMessage& source, const QString& peer, const QString& e2eId, const QString& partOf)
{
    StoredMessage m = outgoing(ownDevice_, peer, QStringLiteral("file"), e2eId, {},
        DeliveryStatus::Preparing, store_.newestOrderKey(peer));
    m.forwarded = true;
    m.partOf = partOf;
    m.text = source.text;
    m.attName = source.attName;
    m.attSize = source.attSize;
    m.attMime = source.attMime;
    const QString key = store_.mediaKey(source.e2eId);
    if (!key.isEmpty() && !store_.setMediaKey(e2eId, key)) {
        reportUnsaved();
        return;
    }
    if (!keepPoster(e2eId, posterOf(source))) {
        return;
    }
    m.id = beginSend(m, QStringLiteral("file-up"), m.attName);
    if (m.id != 0) {
        emit commands_.requestShareDownload(peer, source.e2eId, m.id, e2eId, true);
    }
}

void CoreAccount::shareDownload(const QString& id, const QString& peer, const QString& e2eId)
{
    const auto found = downloads_.constFind(id);
    if (found == downloads_.cend()) {
        emit events_.actionFailed(tr("This download is no longer listed"));
        return;
    }
    StoredMessage m = outgoing(ownDevice_, peer, QStringLiteral("file"), e2eId, {},
        DeliveryStatus::Preparing, store_.newestOrderKey(peer));
    m.attName = found->value(QStringLiteral("name")).toString();
    m.attSize = found->value(QStringLiteral("size")).toLongLong();
    m.attMime = found->value(QStringLiteral("folder")).toBool() ? QString::fromLatin1(bazarish::client::kFolderMime)
        : QMimeDatabase().mimeTypeForFile(m.attName, QMimeDatabase::MatchExtension).name();
    m.attSrcPath = found->value(QStringLiteral("path")).toString();
    const QString key = found->value(QStringLiteral("key")).toString();
    if (!key.isEmpty() && !store_.setMediaKey(e2eId, key)) {
        reportUnsaved();
        return;
    }
    if (!keepPoster(e2eId, store_.media(QString::fromLatin1(client::kPosterKeyPrefix) + id))) {
        return;
    }
    m.id = beginSend(m, QStringLiteral("file-up"), m.attName);
    if (m.id != 0) {
        emit commands_.requestShareDownload(peer, id, m.id, e2eId, false);
    }
}

void CoreAccount::sendPicture(const QString& peer, const QByteArray& bytes, const QString& name,
    const QString& mime, const QString& replyTo, const QString& e2eId, const QString& text,
    const QString& partOf)
{
    StoredMessage m = outgoing(ownDevice_, peer, QStringLiteral("image"), e2eId, replyTo,
        isSavedChat(peer) ? DeliveryStatus::Delivering : DeliveryStatus::Preparing,
        store_.newestOrderKey(peer));
    m.attName = name;
    m.attSize = bytes.size();
    m.attMime = mime;
    m.hasPicture = true;
    m.text = text;
    m.partOf = partOf;
    m.id = beginSend(m, QStringLiteral("file-up"), m.attName);
    if (m.id == 0) {
        return;
    }
    if (!store_.keepMedia(mediaKeyOf(m), bytes) || !store_.setHasPicture(m.id, true)) {
        reportUnsaved();
    }
    emit commands_.requestSendPicture(peer, bytes, name, mime, m.id, e2eId, replyTo,
        store_.idPlacedBefore(m), false, text, partOf);
}

void CoreAccount::sendVoice(const QString& peer, const QByteArray& opus, const qint64 durationMs,
    const QString& wave, const QString& replyTo, const QString& e2eId)
{
    StoredMessage m = outgoing(ownDevice_, peer, QStringLiteral("audio"), e2eId, replyTo,
        isSavedChat(peer) ? DeliveryStatus::Delivering : DeliveryStatus::Preparing,
        store_.newestOrderKey(peer));
    m.attMime = QStringLiteral("audio/opus");
    m.attSize = opus.size();
    m.attDurationMs = durationMs;
    m.attWave = wave;
    m.id = beginSend(m, QStringLiteral("send"), tr("To %1").arg(contacts_.peerName(peer)));
    if (m.id == 0) {
        return;
    }
    if (!store_.keepMedia(mediaKeyOf(m), opus)) {
        reportUnsaved();
    }
    emit commands_.requestSendVoice(
        peer, opus, durationMs, m.id, e2eId, replyTo, store_.idPlacedBefore(m));
}

void CoreAccount::forwardMessage(const QString& fromPeer, const QString& e2eId,
    const QString& toPeer, const QString& newE2eId, const QString& partOf)
{
    const StoredMessage source = store_.messageByE2e(e2eId, fromPeer);
    if (source.id == 0) {
        return;
    }
    StoredMessage m = outgoing(ownDevice_, toPeer, source.type, newE2eId, QString(),
        DeliveryStatus::Preparing, store_.newestOrderKey(toPeer));
    m.text = source.text;
    m.forwarded = true;
    m.partOf = source.type == QStringLiteral("audio") ? QString() : partOf;
    QByteArray media;
    QString path;
    QString preview;
    if (source.type == QStringLiteral("audio")) {
        media = mediaOf(source);
        if (media.isEmpty()) {
            emit events_.actionFailed(tr("this voice message is no longer on this device"));
            return;
        }
        m.attMime = source.attMime;
        m.attSize = media.size();
        m.attDurationMs = source.attDurationMs;
        m.attWave = source.attWave;
        preview = tr("[voice]");
    } else if (source.type != QStringLiteral("text")) {
        m.attName = source.attName;
        m.attMime = source.attMime;
        m.attSize = source.attSize;
        if (source.type == QStringLiteral("image")) {
            media = mediaOf(source);
            const std::string saved = source.savedPath.toStdString();
            if (media.isEmpty() && !saved.empty() && deviceFiles()->exists(saved)) {
                const std::unique_ptr<bazarish::client::FileInput> input
                    = deviceFiles()->open(saved);
                std::array<unsigned char, kPictureReadBytes> buffer{};
                for (std::size_t got = input->read(buffer); got > 0; got = input->read(buffer)) {
                    media.append(reinterpret_cast<const char*>(buffer.data()),
                        static_cast<qsizetype>(got));
                }
            }
            if (media.isEmpty()) {
                emit events_.actionFailed(
                    tr("save this to your device first, then it can be forwarded"));
                return;
            }
            m.hasPicture = true;
        } else if (const QByteArray carried = mediaOf(source); !carried.isEmpty()) {
            media = carried;
        } else {
            path = source.outgoing ? source.attSrcPath : source.savedPath;
            const bool here = !path.isEmpty() && deviceFiles()->exists(path.toStdString());
            const bool torrent = !here || travelsAsTorrent(path, source.attSize, source.attName);
            if (torrent && isSavedChat(toPeer)) {
                emit events_.actionFailed(savedTakesNoTorrent());
                return;
            }
            if (!here) {
                forwardTorrent(source, toPeer, newE2eId, partOf);
                return;
            }
            if (torrent && (!keepNewTorrentKey(newE2eId).has_value() || !keepPoster(newE2eId, posterOf(source)))) {
                return;
            }
            m.attSrcPath = path;
        }
    }
    m.id = store_.append(m);
    if (m.id == 0) {
        reportUnsaved();
        return;
    }
    if (m.hasPicture && !store_.setHasPicture(m.id, true)) {
        reportUnsaved();
    }
    if (!media.isEmpty() && !store_.keepMedia(mediaKeyOf(m), media)) {
        reportUnsaved();
    }
    const bool saved = isSavedChat(toPeer);
    if (saved) {
        savedSends_.insert(m.id);
    }
    emit events_.rowAdded(toPeer, m.id, true);
    if (!saved) {
        log_.begin(sendOpId(m.id), QStringLiteral("send"),
            tr("To %1").arg(contacts_.peerName(toPeer)), tr("Forwarding..."), toPeer);
    }
    dispatchSend(m, media);
}

void CoreAccount::resend(const QString& peer, const qint64 localId)
{
    const StoredMessage stored = store_.messageById(localId);
    if (stored.id == 0 || stored.peer != peer) {
        return;
    }
    const QByteArray media = mediaOf(stored);
    if (stored.type == QStringLiteral("file") && media.isEmpty()) {
        if (stored.attSrcPath.isEmpty()
            || !deviceFiles()->exists(stored.attSrcPath.toStdString())) {
            emit events_.resendFilePickRequested();
            return;
        }
    } else if (stored.type == QStringLiteral("audio")) {
        if (media.isEmpty()) {
            emit events_.actionFailed(tr("this voice message is no longer on this device"));
            return;
        }
    } else if (stored.type == QStringLiteral("image")) {
        if (media.isEmpty()) {
            emit events_.actionFailed(tr("this picture is no longer on this device"));
            return;
        }
    }
    restartDelivery(peer, localId);
    const bool attachment
        = stored.type == QStringLiteral("file") || stored.type == QStringLiteral("image");
    QString title = tr("To %1").arg(contacts_.peerName(peer));
    if (stored.type == QStringLiteral("file")) {
        title = stored.attName.isEmpty() ? tr("file") : stored.attName;
    } else if (stored.type == QStringLiteral("image")) {
        title = stored.attName.isEmpty() ? tr("image") : stored.attName;
    }
    log_.begin(sendOpId(localId), attachment ? QStringLiteral("file-up") : QStringLiteral("send"),
        title, tr("Sending again..."), peer);
    dispatchSend(stored, media);
}

void CoreAccount::editMessage(
    const QString& peer, const qint64 localId, const QString& e2eId, const QString& text)
{
    if (!store_.editContent(localId, text, {})) {
        reportUnsaved();
        return;
    }
    restartDelivery(peer, localId);
    emit commands_.requestSendEdit(peer, e2eId, localId, text);
}

void CoreAccount::deleteMessage(const QString& peer, const qint64 localId, const QString& e2eId,
    const bool outgoing, const bool everyone)
{
    const StoredMessage row = store_.messageById(localId);
    if (!store_.removeById(localId)) {
        reportUnsaved();
        return;
    }
    if (row.type == QLatin1String(client::kTypeSeed) && !row.attRef.isEmpty()) {
        emit commands_.requestStopSeeding(peer, row.attRef);
    }
    log_.drop(sendOpId(localId));
    emit events_.rowRemoved(peer, localId, e2eId);
    if (e2eId.isEmpty()) {
        return;
    }
    if (everyone && outgoing) {
        emit commands_.requestSendDelete(peer, e2eId);
    } else {
        emit commands_.requestDeleteOnOwnDevices(peer, e2eId, !outgoing);
    }
}

void CoreAccount::watchUnsentRows()
{
    QVariantList rows;
    for (const client::UnsentRow& row : unsentAtOpen_) {
        const QString peer = QString::fromStdString(row.peer);
        if (isSavedChat(peer)) {
            savedSends_.insert(row.id);
        }
        rows.append(QVariantMap{{QStringLiteral("id"), static_cast<qint64>(row.id)},
            {QStringLiteral("peer"), peer},
            {QStringLiteral("e2eId"), QString::fromStdString(row.e2eId)}});
    }
    unsentAtOpen_.clear();
    if (!rows.isEmpty()) {
        emit commands_.watchUnsent(rows);
    }
}

void CoreAccount::restartDelivery(const QString& peer, const qint64 localId)
{
    if (!store_.updateStatus(localId, DeliveryStatus::Preparing)) {
        reportUnsaved();
    }
    if (isSavedChat(peer)) {
        savedSends_.insert(localId);
    }
    emit events_.rowChanged(peer, localId);
    emit events_.messageError(localId, {});
}

void CoreAccount::bumpStatus(const qint64 localId, const int status)
{
    const std::optional<bool> moved = store_.core().advanceStatus(localId, status);
    if (!moved) {
        reportUnsaved();
        return;
    }
    if (*moved) {
        emit events_.rowChanged(store_.messageById(localId).peer, localId);
    }
}

void CoreAccount::onSendProgress(const qint64 localId, const int state)
{
    if (state == DeliveryStatus::Preparing) {
        sendingStalled(localId);
        return;
    }
    if (state == DeliveryStatus::AtRecipientServer && savedSends_.contains(localId)) {
        bumpStatus(localId, DeliveryStatus::Delivered);
        log_.finish(sendOpId(localId), true, tr("Saved"));
        return;
    }
    bumpStatus(localId, state);
    if (state == DeliveryStatus::AtRecipientServer) {
        log_.finish(sendOpId(localId), true, tr("Handed to the recipient's server"));
    }
}

void CoreAccount::sendingStalled(const qint64 localId)
{
    const StoredMessage row = store_.messageById(localId);
    if (savedSends_.contains(localId) || row.status != DeliveryStatus::Delivering) {
        return;
    }
    if (!store_.updateStatus(localId, DeliveryStatus::Preparing)) {
        reportUnsaved();
        return;
    }
    emit events_.rowChanged(row.peer, localId);
}

void CoreAccount::onSendResult(const qint64 localId, const bool ok, const QString& error)
{
    if (ok) {
        emit events_.messageError(localId, {});
        if (savedSends_.remove(localId)) {
            bumpStatus(localId, DeliveryStatus::Delivered);
        }
        return;
    }
    savedSends_.remove(localId);
    bumpStatus(localId, DeliveryStatus::Failed);
    emit events_.messageError(localId, error);
    log_.finish(sendOpId(localId), false, tr("Failed: %1").arg(error));
}

void CoreAccount::onSendPhase(const qint64 localId, const QString& phase)
{
    const QString human = humanDeliveryPhase(phase);
    log_.update(sendOpId(localId), human);
    emit events_.messageError(localId,
        phase == QLatin1StringView(bazarish::client::kPhaseWaiting) ? human : QString());
}

}  // namespace bazarish::app
