// Bazarish project (c) 2026
#include "DownloadRow.hpp"

#include "PathText.hpp"

#include <QVariantList>

namespace bazarish::app {

namespace {

QString downloadPhase(const bazarish::client::TorrentItem& item)
{
    if (item.preparing) {
        return QStringLiteral("preparing");
    }
    if (item.checking) {
        return QStringLiteral("checking");
    }
    switch (item.state.phase) {
    case bazarish::i2p::TorrentPhase::eFetchingInfo:
        return QStringLiteral("info");
    case bazarish::i2p::TorrentPhase::eChecking:
        return QStringLiteral("checking");
    case bazarish::i2p::TorrentPhase::eDownloading:
        return QStringLiteral("downloading");
    case bazarish::i2p::TorrentPhase::eSeeding:
        return QStringLiteral("seeding");
    case bazarish::i2p::TorrentPhase::eStopped:
        return QStringLiteral("stopped");
    case bazarish::i2p::TorrentPhase::eFailed:
        return QStringLiteral("failed");
    }
    return QStringLiteral("failed");
}

}  // namespace

QVariantMap downloadRow(const bazarish::client::TorrentItem& item, const QString& chat)
{
    QVariantList leechers;
    for (const bazarish::i2p::TorrentPeer& peer : item.leechers) {
        leechers.append(QVariantMap{{QStringLiteral("host"), QString::fromStdString(peer.host)},
            {QStringLiteral("have"), peer.of > 0 ? static_cast<double>(peer.pieces) / peer.of : 0.0}});
    }
    QVariantList seederPeers;
    for (const bazarish::i2p::TorrentPeer& peer : item.state.peers) {
        if (peer.whole()) {
            seederPeers.append(QVariantMap{{QStringLiteral("host"), QString::fromStdString(peer.host)},
                {QStringLiteral("have"), 1.0}});
        }
    }
    const double progress = item.state.length > 0
        ? static_cast<double>(item.state.length - item.state.left) / static_cast<double>(item.state.length)
        : 0.0;
    return {
        {QStringLiteral("id"), QString::fromStdString(item.id)},
        {QStringLiteral("peer"), QString::fromStdString(item.peer)},
        {QStringLiteral("chat"), chat},
        {QStringLiteral("infoHash"), item.state.infoHash == bazarish::i2p::TorrentHash{} ? QString()
                : QString::fromStdString(bazarish::i2p::torrentHashText(item.state.infoHash))},
        {QStringLiteral("uploaded"), static_cast<qint64>(item.state.uploaded)},
        {QStringLiteral("downloaded"), static_cast<qint64>(item.state.downloaded)},
        {QStringLiteral("onDisk"), item.onDisk},
        {QStringLiteral("key"), QString::fromStdString(item.key)},
        {QStringLiteral("stored"), item.stored},
        {QStringLiteral("magnet"), QString::fromStdString(item.magnet)},
        {QStringLiteral("verifiable"), item.verifiable},
        {QStringLiteral("matchedAt"), static_cast<qint64>(item.matchedAtMs)},
        {QStringLiteral("name"), QString::fromStdString(item.name)},
        {QStringLiteral("encrypted"), item.encrypted},
        {QStringLiteral("own"), item.own},
        {QStringLiteral("size"), static_cast<qint64>(item.size)},
        {QStringLiteral("progress"), progress},
        {QStringLiteral("downloadRate"), static_cast<qint64>(item.state.downloadRate)},
        {QStringLiteral("uploadRate"), static_cast<qint64>(item.state.uploadRate)},
        {QStringLiteral("seeders"), item.seeders},
        {QStringLiteral("leechers"), leechers},
        {QStringLiteral("leecherCount"), item.leecherCount},
        {QStringLiteral("seederPeers"), seederPeers},
        {QStringLiteral("seedUntil"), static_cast<qint64>(item.seedUntilMs)},
        {QStringLiteral("forever"), item.endless},
        {QStringLiteral("addedAt"), static_cast<qint64>(item.addedAtMs)},
        {QStringLiteral("phase"), downloadPhase(item)},
        {QStringLiteral("error"), QString::fromStdString(item.state.error)},
        {QStringLiteral("path"), pathText(item.path)},
        {QStringLiteral("folder"), item.folder},
        {QStringLiteral("lost"), item.lost == bazarish::client::DataLoss::eMissing ? QStringLiteral("missing")
                : item.lost == bazarish::client::DataLoss::eChanged              ? QStringLiteral("changed")
                                                                                 : QString()},
    };
}

}  // namespace bazarish::app
