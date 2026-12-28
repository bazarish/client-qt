// Bazarish project (c) 2026
#include "CoreAccount.hpp"

#include "AccountDb.hpp"
#include "DeliveryStatus.hpp"
#include "SessionShared.hpp"
#include "SystemNotes.hpp"

#include "Session.hpp"

#include <QJsonArray>
#include <QJsonDocument>

#include <algorithm>
#include <limits>

namespace bazarish::app {

namespace {
constexpr int kRecentReactions = 6;
constexpr int kRecentEmoji = 40;
// QTimer counts in int milliseconds; a later expiry is armed again when this runs out.
constexpr qint64 kLongestTimerWaitMs = std::numeric_limits<int>::max();

QStringList withNewest(QStringList list, const QString& item, const int limit)
{
    list.removeAll(item);
    list.prepend(item);
    while (list.size() > limit) {
        list.removeLast();
    }
    return list;
}

std::string asJson(const QStringList& list)
{
    return QJsonDocument(QJsonArray::fromStringList(list))
        .toJson(QJsonDocument::Compact)
        .toStdString();
}
}  // namespace

void CoreAccount::pinMessage(const QString& peer, const qint64 localId, const bool pinned)
{
    const std::optional<GroupState> group = store_.groupState(peer);
    if (peer.isEmpty() || hasAliasSigil(peer) || isSavedChat(peer) || (group && !group->admin)) {
        return;
    }
    const StoredMessage row = store_.messageById(localId);
    if (row.id == 0 || row.peer != peer || row.e2eId.isEmpty() || row.pinnedMessage == pinned) {
        return;
    }
    if (!store_.setMessagePinned(peer, localId, pinned)) {
        reportUnsaved();
        return;
    }
    emit commands_.requestSendPin(peer, row.e2eId, !row.outgoing, pinned);
    emit events_.rowChanged(peer, localId);
    emit events_.pinsChanged(peer);
}

void CoreAccount::react(const QString& peer, const QString& e2eId, const QString& emoji)
{
    QString mine;
    for (const Reaction& reaction : store_.reactionsFor(peer, e2eId)) {
        if (reaction.reactor == contacts_.ownFingerprint()) {
            mine = reaction.emoji;
        }
    }
    const QString next = mine == emoji ? QString() : emoji;
    if (!next.isEmpty() && !standardReactions().contains(next)) {
        rememberReaction(next);
    }
    if (!store_.setReaction(peer, e2eId, contacts_.ownFingerprint(), next)) {
        reportUnsaved();
        return;
    }
    emit commands_.requestSendReaction(peer, e2eId, next);
    emit events_.reactionsChanged(peer, e2eId);
}

void CoreAccount::rememberReaction(const QString& emoji)
{
    const QString trimmed = emoji.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }
    recentReactions_ = withNewest(recentReactions_, trimmed, kRecentReactions);
    stored([this](client::AccountDb& db) { db.putText("recent-reactions", asJson(recentReactions_)); });
    emit events_.recentReactions(recentReactions_);
}

void CoreAccount::rememberEmoji(const QString& emoji)
{
    if (emoji.isEmpty()) {
        return;
    }
    recentEmoji_ = withNewest(recentEmoji_, emoji, kRecentEmoji);
    stored([this](client::AccountDb& db) { db.putText("recent-emoji", asJson(recentEmoji_)); });
    emit events_.recentEmoji(recentEmoji_);
}

void CoreAccount::pinChat(const QString& peer, const bool pinned)
{
    if (!store_.setPinned(peer, pinned)) {
        reportUnsaved();
        return;
    }
    emit events_.chatsChanged();
    emit commands_.requestSyncChatPin(peer, pinned);
}

void CoreAccount::clearChat(const QString& peer, const bool forEveryone)
{
    if (!store_.clearPeer(peer)) {
        reportUnsaved();
        return;
    }
    if (contacts_.state(peer).kind == QLatin1String("seeder")) {
        emit commands_.requestStopSeedingAll(peer);
    }
    if (!forEveryone) {
        emit commands_.requestSyncChatClear(peer);
        emit events_.peerReset(peer);
        return;
    }
    emit commands_.requestClearChatForEveryone(peer);
    (void)appendNote(peer, QStringLiteral("system"), chatClearedNote(true, QString()),
        DeliveryStatus::Received);
    emit events_.peerReset(peer);
}

void CoreAccount::setChatTimer(const QString& peer, const qint64 seconds)
{
    if (peer.isEmpty() || hasAliasSigil(peer) || store_.groupState(peer).has_value()
        || !client::isChatTimerChoice(seconds) || store_.chatTimer(peer) == seconds) {
        return;
    }
    if (!store_.setChatTimer(peer, seconds)) {
        reportUnsaved();
        return;
    }
    emit commands_.requestSendChatTimer(peer, seconds);
    emit events_.chatTimerChanged(peer, seconds);
    const qint64 id = appendNote(peer, QStringLiteral("system"),
        chatTimerNote(seconds, /*ours=*/true, contacts_.peerName(peer)), DeliveryStatus::Received);
    if (id != 0) {
        emit events_.rowAdded(peer, id, true);
    }
}

void CoreAccount::keepDraft(const QString& peer, const QString& text)
{
    if (!store_.setDraft(peer, text)) {
        reportUnsaved();
    }
}

void CoreAccount::sweepExpired()
{
    expiryTimer_.stop();
    const std::optional<QVector<RemovedRow>> removed = store_.removeExpired(nowMillis());
    if (!removed.has_value()) {
        reportUnsaved();
        return;
    }
    for (const RemovedRow& row : *removed) {
        emit events_.rowRemoved(row.peer, row.id, row.e2eId);
        emit events_.chatChanged(row.peer);
    }
    if (const std::optional<std::int64_t> next = store_.core().nextExpiryAt(); next.has_value()) {
        armExpiry(*next);
    }
}

void CoreAccount::armExpiry(const qint64 atMs)
{
    if (expiryTimer_.isActive() && atMs >= expiryDueMs_) {
        return;
    }
    expiryDueMs_ = atMs;
    const qint64 waitMs = std::clamp<qint64>(atMs - nowMillis(), 0, kLongestTimerWaitMs);
    expiryTimer_.start(static_cast<int>(waitMs));
}

void CoreAccount::forgetChat(const QString& peer)
{
    if (!store_.forgetPeer(peer)) {
        reportUnsaved();
        return;
    }
    emit events_.peerForgotten(peer);
}

void CoreAccount::clearSavedEverywhere()
{
    const QString saved = contacts_.ownFingerprint();
    if (!store_.clearPeer(saved)) {
        reportUnsaved();
        return;
    }
    emit events_.peerReset(saved);
    emit events_.chatsChanged();
    emit commands_.requestClearSaved();
}

void CoreAccount::clearSavedHere()
{
    const QString saved = contacts_.ownFingerprint();
    if (!store_.clearPeer(saved)) {
        reportUnsaved();
        return;
    }
    emit events_.peerReset(saved);
    emit events_.chatsChanged();
}

}  // namespace bazarish::app
