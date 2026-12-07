// Bazarish project (c) 2026
#include "SessionController.hpp"

#include "Documents.hpp"
#include "SessionShared.hpp"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QUrl>

#pragma push_macro("emit")
#undef emit
#include <bazarish/Log.hpp>
#pragma pop_macro("emit")

#if defined(Q_OS_LINUX) && defined(BAZARISH_HAVE_QTDBUS)
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#endif

namespace bazarish::app {

void SessionController::saveAttachmentToFile(const QString& peer, const QString& e2eId,
    const QString& fileUrl, qint64 token)
{
    const QString dest = dialogTarget(fileUrl);
    if (dest.isEmpty()) {
        conversation_.finishDownloadForId(
            token, false, tr("Choose where to save the file"));
        return;
    }
    conversation_.setDownloadProgressForId(token, 0, 0);
    emit commands_.saveAttachment(peer, e2eId, dest, token);
}

void SessionController::saveFolderInto(const QString& peer, const QString& e2eId,
    const QString& name, const QString& folderUrl, qint64 token)
{
    const QString into = dialogTarget(folderUrl);
    if (into.isEmpty()) {
        conversation_.finishDownloadForId(token, false, tr("Choose where to save the folder"));
        return;
    }
    const QDir parent(into);
    const QString base = safeSaveName(name);
    QString dest = parent.filePath(base);
    for (int copy = 2; QFileInfo::exists(dest); ++copy) {
        dest = parent.filePath(QStringLiteral("%1 (%2)").arg(base).arg(copy));
    }
    conversation_.setDownloadProgressForId(token, 0, 0);
    emit commands_.saveAttachment(peer, e2eId, dest, token);
}

void SessionController::saveAttachmentToDownloads(
    const QString& peer, const QString& e2eId, const QString& name, qint64 token)
{
    const QString dest = freePathIn(QDir(downloadsFolder()), safeSaveName(name));
    conversation_.setDownloadProgressForId(token, 0, 0);
    emit commands_.saveAttachment(peer, e2eId, dest, token);
}

QUrl SessionController::defaultSaveUrl(const QString& fileName) const
{
    return QUrl::fromLocalFile(QDir(downloadsFolder()).filePath(safeSaveName(fileName)));
}

void SessionController::onTransferStage(
    const QString& peer, const QString& e2eId, const QString& stage)
{
    TransferProgress& progress = transfers_[e2eId];
    progress.peer = peer;
    progress.stage = stage;
    progress.finished = false;
    if (peer != activePeer_) {
        return;
    }
    const StoredMessage m = store_.messageByE2e(e2eId, peer);
    if (m.id != 0) {
        conversation_.setTransferStageForId(m.id, stage);
    }
}

void SessionController::onSeedState(const QString& peer, const QString& e2eId, const QString& state)
{
    if (state.isEmpty()) {
        seedStates_.remove(e2eId);
    } else {
        seedStates_[e2eId] = {peer, state};
    }
    if (peer != activePeer_) {
        return;
    }
    const StoredMessage m = store_.messageByE2e(e2eId, peer);
    if (m.id != 0) {
        conversation_.setSeedStateForId(m.id, state);
    }
}

void SessionController::onServedProgress(
    const QString& peer, const QString& e2eId, qint64 sent, qint64 total, const bool fetching)
{
    TransferProgress& progress = transfers_[e2eId];
    progress.peer = peer;
    progress.sent = sent;
    progress.total = total;
    progress.fetching = fetching;
    if (peer != activePeer_) {
        return;
    }
    const StoredMessage m = store_.messageByE2e(e2eId, peer);
    if (m.id == 0) {
        return;
    }
    if (fetching) {
        conversation_.setDownloadProgressForId(m.id, sent, total);
    } else {
        conversation_.setUploadProgressForId(
            m.id, total > 0 ? static_cast<double>(sent) / static_cast<double>(total) : -1.0);
    }
}

void SessionController::onServedFinished(
    const QString& peer, const QString& e2eId, const bool ok, const QString& error, const bool fetching)
{
    const StoredMessage m = store_.messageByE2e(e2eId, peer);
    if (m.id == 0 || peer != activePeer_) {
        TransferProgress& kept = transfers_[e2eId];
        kept.peer = peer;
        kept.stage.clear();
        kept.finished = true;
        kept.ok = ok;
        kept.fetching = fetching;
        kept.error = error;
        return;
    }
    transfers_.remove(e2eId);
    conversation_.setTransferStageForId(m.id, {});
    if (fetching) {
        conversation_.finishDownloadForId(m.id, ok, error);
        return;
    }
    conversation_.setUploadProgressForId(m.id, -1.0);
    if (!ok) {
        conversation_.setErrorForId(m.id, error);
    }
}

void SessionController::cancelTransfer(const QString& e2eId)
{
    emit commands_.requestCancelTransfer(e2eId);
}

void SessionController::seedAgain(const QString& e2eId)
{
    emit commands_.requestSeedAgain(e2eId);
}

void SessionController::pauseDownload(const QString& id)
{
    emit commands_.requestPauseDownload(id);
}

void SessionController::resumeDownload(const QString& id)
{
    emit commands_.requestResumeDownload(id);
}

void SessionController::seedForever(const QString& id, const bool on)
{
    emit commands_.requestSeedForever(id, on);
}

void SessionController::verifyDownload(const QString& id)
{
    emit commands_.requestVerifyDownload(id);
}

void SessionController::removeDownload(const QString& id, const bool withData)
{
    emit commands_.requestRemoveDownload(id, withData);
}

void SessionController::listDownloadFiles(const QString& id)
{
    emit commands_.listDownloadFiles(id);
}

void SessionController::relocateDownload(const QString& id, const QString& url)
{
    const QString path = dialogTarget(url);
    if (!path.isEmpty()) {
        emit commands_.requestRelocateDownload(id, path);
    }
}

void SessionController::watchDownloads(const bool on)
{
    emit commands_.watchDownloads(on);
}

QUrl SessionController::downloadFolder() const
{
    return QUrl::fromLocalFile(downloadsFolder());
}

void SessionController::addDownload(const QString& source, const QString& folderUrl)
{
    const QString folder = dialogTarget(folderUrl);
    const QString trimmed = source.trimmed();
    const QString torrentFile = dialogTarget(trimmed);
    if (folder.isEmpty() || (torrentFile.isEmpty() && !trimmed.startsWith(QStringLiteral("magnet:")))) {
        emit actionFailed(tr("Choose a magnet link or a .torrent file and a folder"));
        return;
    }
    emit commands_.requestAddDownload(torrentFile.isEmpty() ? trimmed : torrentFile, folder);
}

void SessionController::seedFile(const QString& fileUrl, const bool encrypted)
{
    const QString file = dialogTarget(fileUrl);
    if (!file.isEmpty()) {
        emit commands_.requestSeedDownload(file, encrypted);
    }
}

void SessionController::saveTorrentFile(const QString& id, const QString& fileUrl)
{
    const QString file = dialogTarget(fileUrl);
    if (!file.isEmpty()) {
        emit commands_.requestSaveTorrentFile(id, file);
    }
}

void SessionController::shareDownload(const QString& id, const QString& peer)
{
    unblockBeforeWriting(peer);
    emit commands_.shareDownload(id, peer, newE2eId());
}

void SessionController::replayTransfersForActivePeer()
{
    QStringList settled;
    for (auto it = transfers_.constBegin(); it != transfers_.constEnd(); ++it) {
        if (it.value().peer != activePeer_) {
            continue;
        }
        const StoredMessage m = store_.messageByE2e(it.key(), activePeer_);
        if (m.id == 0) {
            continue;
        }
        if (it.value().finished) {
            conversation_.setTransferStageForId(m.id, {});
            if (it.value().fetching) {
                conversation_.finishDownloadForId(m.id, it.value().ok, it.value().error);
            } else {
                conversation_.setUploadProgressForId(m.id, -1.0);
                if (!it.value().ok) {
                    conversation_.setErrorForId(m.id, it.value().error);
                }
            }
            settled << it.key();
            continue;
        }
        conversation_.setTransferStageForId(m.id, it.value().stage);
        if (it.value().total > 0) {
            if (it.value().fetching) {
                conversation_.setDownloadProgressForId(m.id, it.value().sent, it.value().total);
            } else {
                conversation_.setUploadProgressForId(m.id,
                    static_cast<double>(it.value().sent) / static_cast<double>(it.value().total));
            }
        }
    }
    for (const QString& id : settled) {
        transfers_.remove(id);
    }
    for (auto it = seedStates_.constBegin(); it != seedStates_.constEnd(); ++it) {
        if (it.value().first != activePeer_) {
            continue;
        }
        if (const StoredMessage m = store_.messageByE2e(it.key(), activePeer_); m.id != 0) {
            conversation_.setSeedStateForId(m.id, it.value().second);
        }
    }
}

void SessionController::onDownloadFinished(qint64 token, bool ok, const QString& error)
{
    conversation_.finishDownloadForId(token, ok, error);
}

bool SessionController::fileExists(const QString& path) const
{
    return !path.isEmpty() && deviceFiles()->exists(path.toStdString());
}

void SessionController::showInFolder(const QString& path) const
{
    if (path.isEmpty()) {
        return;
    }
    const QFileInfo info(path);
#ifdef Q_OS_ANDROID
    if (isDocumentUri(path)) {
        if (!showDocument(path)) {
            bazarish::log::warn("nothing on the phone showed a picked document or folder");
        }
        return;
    }
    if (!(info.isFile() ? QDesktopServices::openUrl(QUrl::fromLocalFile(info.absoluteFilePath())) : showDownloads())) {
        bazarish::log::warn("nothing on the phone opened a saved file or Downloads");
    }
    return;
#endif
#if defined(Q_OS_LINUX) && defined(BAZARISH_HAVE_QTDBUS)
    if (info.exists()) {
        QDBusInterface fm(QStringLiteral("org.freedesktop.FileManager1"),
            QStringLiteral("/org/freedesktop/FileManager1"),
            QStringLiteral("org.freedesktop.FileManager1"), QDBusConnection::sessionBus());
        if (fm.isValid()) {
            const QStringList uris{QUrl::fromLocalFile(info.absoluteFilePath()).toString()};
            const QDBusReply<void> reply = fm.call(QStringLiteral("ShowItems"), uris, QString());
            if (reply.isValid()) {
                return;
            }
        }
    }
#endif
    const QString dir = info.absolutePath();
    if (!dir.isEmpty()) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
    }
}

}  // namespace bazarish::app
