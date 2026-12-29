// Bazarish project (c) 2026
#pragma once

#include <QByteArray>
#include <QMetaMethod>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVariantList>

namespace bazarish::app {

inline const QSet<QByteArray> kSelfDescribingCommands = {
    "requestConnect", "requestSendText", "requestSendFile", "requestSendFileBytes", "requestSendMedia",
    "requestSendPicture", "requestSendVoice", "requestSendCallback", "requestSendCommand",
    "requestAddByInvite", "requestAddByAlias", "requestAcceptContact", "requestQuoteAliasDeposit",
    "requestCheckAliasDeposit",
    "requestExport", "requestSaveAttachment",
    "requestPublishThisDeviceAddress", "requestPublishFreshAddress",
    "requestRevokeDevice", "requestClearDeviceQueue", "requestLeaveAccount", "requestReviewDevices",
    "requestCloseAccountOnServer", "requestGeneratePersonalKey", "requestLoadPersonalKey",
    "requestReplacePersonalKey", "requestPublishPersonalDest", "requestSetAliasBinding",
    "requestAliasWallet", "requestOpenAliasDeposit", "requestRedeemAliasDeposit", "requestBuyAlias",
    "requestRenewAlias", "requestAliasReceivingCode", "requestOfferAlias", "requestAcceptAlias",
    "requestGiveAliasTokens", "requestTakeAliasTokens", "requestShowAliasGift", "requestReturnAliasGift", "requestMakeAliasStorage",
    "requestRemoveAliasDeposit", "requestForgetExpiredAliasTokens",
    "requestSetAvatar", "requestClearAvatar", "requestSetStatus", "requestShareDownload",
};

inline bool listedWhileQueued(const QMetaMethod& command)
{
    return command.methodType() == QMetaMethod::Signal && command.name().startsWith("request")
        && !kSelfDescribingCommands.contains(command.name());
}

class AccountCommands : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;

signals:
    void viewConversation(const QString& peer);
    void sendLogin(const QString& challenge);
    void fetchLogin(const QString& link);
    void callServer(const QString& call, const QString& host, const QString& method, const QString& target,
        const QString& contentType, const QByteArray& body);
    void saveServer(const QString& host, const QString& name, const QString& kind);
    void searchCatalog(const QString& call, const QString& query);
    void cancelCatalogSearch();
    void forgetServer(const QString& host);
    void cancelLoginFetch(const QString& link);
    void markRead(const QString& peer, qint64 id, const QString& e2eId, qint64 sentAtMs);
    void forgetReactionFlash(const QString& peer);
    void aliasesShown(bool shown);
    void sendText(
        const QString& peer, const QString& text, const QString& replyTo, const QString& e2eId);
    void sendStoryReply(const QString& peer, const QString& text, const QString& story, const QString& e2eId);
    void sendFile(const QString& peer, const QString& path, const QString& replyTo,
        const QString& e2eId, const QString& text, const QString& partOf);
    void sendMedia(const QString& peer, const QString& path, const QString& replyTo, const QString& e2eId);
    void fetchMedia(const QString& peer, const QString& e2eId);
    void sendPicture(const QString& peer, const QByteArray& bytes, const QString& name,
        const QString& mime, const QString& replyTo, const QString& e2eId, const QString& text,
        const QString& partOf);
    void sendVoice(const QString& peer, const QByteArray& opus, qint64 durationMs,
        const QString& wave, const QString& replyTo, const QString& e2eId);
    void forwardMessage(const QString& fromPeer, const QString& e2eId, const QString& toPeer,
        const QString& newE2eId, const QString& partOf);
    void resend(const QString& peer, qint64 localId);
    void editMessage(
        const QString& peer, qint64 localId, const QString& e2eId, const QString& text);
    void deleteMessage(
        const QString& peer, qint64 localId, const QString& e2eId, bool outgoing, bool everyone);
    void react(const QString& peer, const QString& e2eId, const QString& emoji);
    void pinMessage(const QString& peer, qint64 localId, bool pinned);
    void rememberEmoji(const QString& emoji);
    void chooseAliasDeposit(const QString& id);
    void pinChat(const QString& peer, bool pinned);
    void clearChat(const QString& peer, bool forEveryone);
    void setChatTimer(const QString& peer, qint64 seconds);
    void keepDraft(const QString& peer, const QString& text);
    void forgetChat(const QString& peer);
    void clearSavedEverywhere();
    void clearSavedHere();
    void addByInvite(const QString& uri, const QString& intro);
    void addByAlias(const QString& alias, const QString& intro);
    void retryContactAdd(const QString& peer);
    void retryContactRequest(const QString& fingerprint);
    void acceptCall();
    void declineCall();
    void endCall();
    void sendCallback(
        const QString& peer, const QString& data, const QString& ref, const QString& label);
    void sendCommand(const QString& peer, const QString& command, const QString& args,
        const QString& label, const QString& keyRef);
    void saveAttachment(
        const QString& peer, const QString& e2eId, const QString& dest, qint64 token);
    void trim(const QString& peer, int keep);
    void compact();
    void requestPublishThisDeviceAddress();
    void requestPublishFreshAddress();
    void requestConnect(const QStringList& facades, const QString& serverFp,
        const QStringList& reseedUrls);
    void requestSendText(const QString& peer, const QString& text, qint64 localId,
        const QString& e2eId, const QString& replyTo, const QString& after, bool forwarded = false,
        const QString& story = {});
    void requestSendFile(const QString& peer, const QString& localPath, qint64 localId,
        const QString& e2eId, const QString& replyTo, const QString& after, bool forwarded,
        const QString& text, const QString& partOf, const QString& key, const QByteArray& poster);
    void requestSendMedia(const QString& peer, const QString& localPath, const QString& key,
        qint64 localId, const QString& e2eId, const QString& replyTo, const QString& after, bool forwarded,
        const QByteArray& poster);
    void requestFetchMedia(const QString& peer, const QString& e2eId);
    void requestSendFileBytes(const QString& peer, const QByteArray& bytes, const QString& name,
        qint64 localId, const QString& e2eId, const QString& replyTo, const QString& after,
        bool forwarded, const QString& text, const QString& partOf);
    void requestSendPicture(const QString& peer, const QByteArray& bytes, const QString& name,
        const QString& mime, qint64 localId, const QString& e2eId, const QString& replyTo,
        const QString& after, bool forwarded, const QString& text, const QString& partOf);
    void requestSendVoice(const QString& peer, const QByteArray& opus, qint64 durationMs,
        qint64 localId, const QString& e2eId, const QString& replyTo, const QString& after,
        bool forwarded = false);
    void requestSendReceipt(const QString& peer, const QString& refId);
    void watchUnsent(const QVariantList& rows);
    void requestAckPending(const QString& pendingId);
    void requestAskGroupMembers(const QString& peer);
    void requestSendReaction(const QString& peer, const QString& refId, const QString& emoji);
    void requestSendPin(const QString& peer, const QString& refId, bool incoming, bool pinned);
    void requestSendCallback(const QString& opId, const QString& peer, const QString& data,
        const QString& ref);
    void requestSendCommand(const QString& opId, const QString& peer, const QString& command,
        const QString& args);
    void requestSendEdit(const QString& peer, const QString& refId, const QString& text);
    void requestSendDelete(const QString& peer, const QString& refId);
    void requestStopSeedingAll(const QString& peer);
    void requestDeleteSeed(const QString& peer, const QString& infoHash, const QString& e2eId);
    void requestDeleteOnOwnDevices(const QString& peer, const QString& refId, bool incoming);
    void requestUnsend(const QString& refId);
    void requestDropChatFiles(const QString& peer);
    void requestSetAvatar(const QByteArray& jpeg);
    void requestClearAvatar();
    void requestSetDisplayName(const QString& name);
    void requestSetStatus(const QString& status);
    void requestPublishPhotoStory(const QByteArray& bytes, const QString& name, const QString& mime,
        const QString& text, int lifeDays, bool only, const QStringList& contacts);
    void requestPublishVideoStory(const QString& localPath, const QByteArray& poster, const QString& text,
        int lifeDays, bool only, const QStringList& contacts);
    void requestDeleteStory(const QString& id);
    void requestReactToStory(const QString& author, const QString& id, const QString& emoji);
    void requestOpenStory(const QString& author, const QString& id);
    void requestFetchStory(const QString& author, const QString& id);
    void requestSetStoryFetching(bool asItComes);
    void publishVideoStory(const QString& localPath, qint64 fromMs, qint64 lengthMs, const QString& text,
        int lifeDays, bool only, const QStringList& contacts);
    void requestRenameContact(const QString& peer, const QString& name);
    void requestRemoveContact(const QString& peer);
    void requestClearSaved();
    void requestSetBlocked(const QString& peer, bool blocked);
    void requestSetContactNotifications(const QString& peer, bool on);
    void requestSetContactCalls(const QString& peer, bool allowed);
    void requestSetContactStories(const QString& peer, bool taken);
    void requestSyncChatPin(const QString& peer, bool pinned);
    void requestSyncRead(const QString& peer, qint64 sentAtMs);
    void requestSyncChatClear(const QString& peer);
    void requestEmitSettings();
    void requestSyncServers(const QByteArray& hosts);
    void requestClearChatForEveryone(const QString& peer);
    void requestSendChatTimer(const QString& peer, qint64 seconds);
    void requestAddByInvite(const QString& uri, const QString& intro, const QString& opId,
        const QString& requestId);
    void requestAddByAlias(const QString& alias, const QString& intro, const QString& opId,
        const QString& requestId);
    void requestAcceptContact(const QString& peer);
    void requestSignLoginSig(const QString& challenge);
    void watchConnectionLog(bool on);
    void watchDownloads(bool on);
    void requestAddDownload(const QString& source, const QString& folder);
    void requestSeedDownload(const QString& path, bool encrypted);
    void requestSaveTorrentFile(const QString& id, const QString& path);
    void shareDownload(const QString& id, const QString& peer, const QString& e2eId);
    void requestShareDownload(
        const QString& peer, const QString& id, qint64 localId, const QString& e2eId, bool forwarded);
    void requestContactsFromDevices();
    void requestClearConnectionLog();
    void requestSaveAttachment(const QString& peer, const QString& e2eId,
        const QString& announcedSha256, const QString& destPath, qint64 token);
    void requestExport(const QString& path, const QString& password, bool primary);
    void requestStartPairing(bool primary);
    void requestStopPairing();
    void requestSetSync(bool on);
    void requestRebuildI2p();
    void requestCancelTransfer(const QString& e2eId);
    void requestSeedAgain(const QString& e2eId);
    void requestPauseDownload(const QString& id);
    void requestResumeDownload(const QString& id);
    void requestSeedForever(const QString& id, bool on);
    void requestVerifyDownload(const QString& id);
    void requestRemoveDownload(const QString& id, bool withData);
    void listDownloadFiles(const QString& id);
    void requestRelocateDownload(const QString& id, const QString& path);
    void requestGeneratePersonalKey();
    void requestLoadPersonalKey(const QString& path);
    void requestReplacePersonalKey();
    void requestSetAliasBinding(const QString& alias, bool on);
    void requestAliasWallet();
    void requestOpenAliasDeposit();
    void requestRedeemAliasDeposit(const QString& id);
    void requestQuoteAliasDeposit(const QString& id);
    void requestCheckAliasDeposit(const QString& id);
    void requestBuyAlias(const QString& nameWithWord, int years);
    void requestRenewAlias(const QString& alias);
    void requestAliasReceivingCode(const QString& nameWithWord);
    void requestOfferAlias(const QString& alias, const QString& receivingCode);
    void requestAcceptAlias(const QString& nameWithWord, const QString& offerCode);
    void requestGiveAliasTokens(int usd);
    void requestTakeAliasTokens(const QString& code);
    void requestShowAliasGift(const QString& id);
    void requestRemoveAliasDeposit(const QString& id);
    void requestReturnAliasGift(const QString& id, int usd);
    void requestMakeAliasStorage();
    void requestForgetExpiredAliasTokens();
    void requestRetryRoutingTo(const QString& peer);
    void requestSetAcceptCalls(bool accept);
    void requestSetSendReceipts(bool on);
    void requestSetShowPresence(bool on);
    void watchPresence(const QStringList& peers);
    void watchOverview(bool open);
    void presenceTyped(const QString& peer);
    void presenceStoppedTyping(const QString& peer);
    void requestSetDelegationDays(int days);
    void requestPublishPersonalDest(bool renew);
    void requestDisablePersonalDest();
    void requestRevokeDevice(const QString& deviceId);
    void requestClearDeviceQueue(const QString& deviceId);
    void requestLeaveAccount();
    void requestReviewDevices(const QStringList& revoke);
    void readContactDevices(const QString& peer);
    void requestForgetPendingAdd(const QString& opId);
    void requestCloseAccountOnServer();
    void requestStartCall(const QString& peer);
    void requestAcceptCall(const QString& callId);
    void requestDeclineCall(const QString& callId);
    void requestEndCall();
    void requestSetCallMuted(bool muted);
};

}  // namespace bazarish::app
