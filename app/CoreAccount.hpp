// Bazarish project (c) 2026
#pragma once

#include "AccountCommands.hpp"
#include "CallTones.hpp"
#include "AccountEvents.hpp"
#include "ContactBook.hpp"
#include "DeliveryStatus.hpp"
#include "FederationFetch.hpp"
#include "LinkFailure.hpp"
#include "MessageIngest.hpp"
#include "OperationLog.hpp"
#include "Session.hpp"
#include "TranscriptStore.hpp"

#include <QHash>
#include <QJsonArray>
#include <QObject>
#include <QSet>
#include <QThread>
#include <QPointer>
#include <QTimer>

#include <bazarish/I2p.hpp>

#include <atomic>
#include <memory>
#include <functional>
#include <optional>
#include <stop_token>
#include <vector>

namespace bazarish::client {
class AccountDb;
class LoginSigner;
}

namespace bazarish::app {

class SessionWorker;

struct StoreUpkeep {
    QString problem;
    qint64 removed = 0;
    bool compacted = false;
    QString reason;
    qint64 before = 0;
    qint64 after = 0;
};

class CoreAccount : public QObject {
    Q_OBJECT
public:
    QByteArray avatarOf(const QString& fingerprint) const { return avatars_.value(fingerprint); }
    explicit CoreAccount(const QString& accountId, QObject* parent = nullptr);
    ~CoreAccount() override;

    CoreAccount(const CoreAccount&) = delete;
    CoreAccount& operator=(const CoreAccount&) = delete;

    AccountCommands& commands() { return commands_; }
    AccountEvents& events() { return events_; }
    QString accountId() const { return accountId_; }
    QString passphrase() const { return passphrase_; }
    QString fingerprint() const { return contacts_.ownFingerprint(); }
    QString displayName() const { return displayName_; }
    bool online() const { return online_; }
    bool reachable() const { return reachable_ && transport_ == i2p::TransportState::eUp && receivingStopped_.isEmpty(); }
    QString activeFacade() const { return activeFacade_; }
    bool hasServer() const { return hasServer_; }
    bool serverless() const { return serverKnown_ && !hasServer_; }
    client::Session::CallState callState() const { return call_.state; }
    bool callEnding() const { return callEnding_; }
    QString callPeer() const { return call_.peer; }
    QString callPeerName() const { return contacts_.peerName(call_.peer); }
    int unreadTotal() const { return unread_; }

    void open(const QString& file, const QString& passphrase, bool startOnline);
    void goOnline();
    void goOffline();
    void rebuildI2pLinks();
    // Through the newest message the contact sent, as a reader at the bottom of the chat would.
    void markChatRead(const QString& peer);
    void setPresenceFocused(bool focused);
    void setPresenceAway(bool away);
    void leavePresenceNow();
    void transportChanged();
    void deviceWoke();
    bool working() const;
    void replayOperations();
    void windowGone();
    void beginShutdown();

signals:
    void changed();
    void callChanged();
    void workMoved();
    void messageNotification(const QString& peer, const QString& fromName, const QString& preview);
    void backlogNotification(const QString& peer, const QString& fromName, int messages, int reactions,
        const QString& preview);
    void backlogSummary(int messages, int chats);
    void reactionNotification(const QString& peer, const QString& fromName, const QString& emoji,
        const QString& targetPreview);
    void chatAllRead(const QString& peer);

private slots:
    void noteCommandQueued();

private:
    void shutdown();
    void onCommandFinished();
    void showSlowCommands();
    void close();
    void onSyncReachable(bool ok, const QString& gatewayRefusal, client::LinkFailure failure);
    client::LinkFailure shownFailure() const;
    int attemptStatus() const;
    void announcePresence();
    void recountUnread();
    void signLogin(const QString& challenge);
    void sendLogin(const QString& challenge);
    QString loginUnavailableText() const;
    void showLoginStage(const QString& op, const QString& challenge, qint64 startedAtMs,
        client::FetchStage stage);
    void finishLoginSend(const QString& op, const QString& challenge, qint64 startedAtMs,
        std::optional<int> status, const QString& problem);
    void fetchLogin(const QString& link);
    void callServer(const QString& call, const QString& host, const QString& method, const QString& target,
        const QString& contentType, const QByteArray& body);
    void saveServer(const QString& host, const QString& name, const QString& kind);
    void searchCatalog(const QString& call, const QString& query);
    void cancelCatalogSearch();
    void forgetServer(const QString& host);
    void loadServers();
    void takeServers(const QByteArray& hosts);
    bool storeServers(const QJsonArray& hosts);
    void cancelLoginFetch(const QString& link);
    void showLoginFetchStage(const QString& op, const QString& link, client::FetchStage stage);
    void finishLoginFetch(const QString& op, const QString& link,
        const std::optional<std::string>& challenge, const QString& problem);
    void onMessageReceived(const bazarish::client::IncomingMessage& message);
    void viewConversation(const QString& peer);
    void markRead(const QString& peer, qint64 id, const QString& e2eId, qint64 sentAtMs);
    void flushReadSync();
    void tellOfReaction(const QString& peer, const QString& target, const QString& emoji);
    void noteReactionToFlash(const QString& peer, const QString& target);
    void forgetReactionFlash(const QString& peer);
    void persistReactionsToFlash();
    void reportUnsaved();
    bool stored(const std::function<void(client::AccountDb&)>& write);
    void noteReceivingStopped(const QString& reason);
    void armExpiry(qint64 atMs);
    bool isSavedChat(const QString& peer) const;
    int shownUnread() const;
    void sendText(
        const QString& peer, const QString& text, const QString& replyTo, const QString& e2eId);
    void convertMedia(qint64 id);
    void shipMedia(const StoredMessage& m);
    void sendStoryReply(const QString& peer, const QString& text, const QString& story, const QString& e2eId);
    void sendTextRow(StoredMessage m);
    qint64 beginSend(StoredMessage m, const QString& kind, const QString& title);
    static QString mediaKeyOf(const StoredMessage& m);
    QByteArray mediaOf(const StoredMessage& m) const;
    QByteArray posterOf(const StoredMessage& m) const;
    void dispatchSend(const StoredMessage& m, const QByteArray& media);
    void forwardTorrent(const StoredMessage& source, const QString& peer, const QString& e2eId, const QString& partOf);
    std::optional<QString> keepNewTorrentKey(const QString& e2eId);
    void sendMedia(const QString& peer, const QString& path, const QString& replyTo, const QString& e2eId);
    void publishVideoStory(const QString& path, qint64 fromMs, qint64 lengthMs, const QString& text, int lifeDays,
        bool only, const QStringList& contacts);
    void sendFile(const QString& peer, const QString& path, const QString& replyTo,
        const QString& e2eId, const QString& text, const QString& partOf);
    bool keepPoster(const QString& e2eId, const QByteArray& poster);
    void withPoster(const StoredMessage& m, const QString& path, const std::function<void(const QByteArray&)>& then);
    void shareDownload(const QString& id, const QString& peer, const QString& e2eId);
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
    void rememberReaction(const QString& emoji);
    void rememberEmoji(const QString& emoji);
    void chooseAliasDeposit(const QString& id);
    void pinChat(const QString& peer, bool pinned);
    void clearChat(const QString& peer, bool forEveryone);
    void setChatTimer(const QString& peer, qint64 seconds);
    void keepDraft(const QString& peer, const QString& text);
    void sweepExpired();
    void forgetChat(const QString& peer);
    void clearSavedEverywhere();
    void clearSavedHere();
    void addByInvite(const QString& uri, const QString& intro);
    void addByAlias(const QString& alias, const QString& intro);
    void retryContactAdd(const QString& peer);
    void retryContactRequest(const QString& fingerprint);
    void sendContactAdd(const QString& uri, const QString& intro, const QString& requestId);
    void onContactAddResumed(
        const QString& opId, const QString& uri, const QString& intro, const QString& requestId);
    void trackContactAdd(
        const QString& opId, const QString& uri, const QString& intro, const QString& requestId);
    void onContactAddRateLimited(
        const QString& opId, const QString& fingerprint, const QString& requestId);
    void syncAgreeingRows();
    struct PendingContactRequest {
        QString uri;
        QString intro;
        QString requestId;
    };
    void repeatContactAdd(const QString& chat, const PendingContactRequest& pending);
    void startAliasAdd(const QString& alias, const QString& intro, const QString& requestId,
        const QString& chat);
    void trackAliasAdd(const QString& opId, const QString& alias, const QString& intro,
        const QString& requestId, const QString& chat);
    void writeConversationNote(const QString& peer, const QString& text);
    // The row id, or 0 when the store refused it (already reported).
    qint64 appendNote(const QString& peer, const QString& type, const QString& text,
        DeliveryStatus::Value status);
    void onRoutingTold(const QString& peer, bool delivered);
    void openContactProgress(const QString& peer, const QString& opId);
    void noteContactProgress(const QString& peer, const QString& opId);
    void writeContactProgress(const QString& opId, const QString& text);
    void onContactAddStage(const QString& opId, const QString& status);
    void onContactAddDone(const QString& opId, bool ok, const QString& status);
    void settleContactAdd(const QString& opId, bool ok, const QString& note);
    void onContactAlreadyKnown(const QString& opId, const QString& fingerprint);
    void onContactAliasUnknown(const QString& opId, const QString& status);
    void onContactAddResolved(const QString& opId, const QString& fingerprint);
    void onContactRequestSent(const QString& fingerprint, const QString& intro,
        const QString& requestId, qint64 sentAtMs);
    void onCallStateChanged(int state, const QString& peer, const QString& callId, bool muted,
        const QString& stage, bool peerRinging, qint64 connectedAtMs);
    void onCallLogged(const QString& peer, bool incoming, int outcome);
    void acceptCall();
    void declineCall();
    void endCall();
    void onCallEndFailed(bool declining, const QString& reason);
    void onConnectRequested();
    void onConnectProgress(int percent, const QString& phase);
    void onSyncProgress(bool syncing, bool shown, qint64 takenBytes, qint64 totalBytes);
    void releaseHeldReads();
    void releaseHeldNotices();
    void holdNotice(const QString& peer, bool reaction, const QString& preview);
    bool receiptsGoTo(const QString& peer) const;
    void settleConnect(bool connected, const QString& note);
    void sendCallback(
        const QString& peer, const QString& data, const QString& ref, const QString& label);
    void sendCommand(const QString& peer, const QString& command, const QString& args,
        const QString& label, const QString& keyRef);
    void saveAttachment(
        const QString& peer, const QString& e2eId, const QString& dest, qint64 token);
    void settleCarriedSave(qint64 token, bool ok, const QString& error, const QString& path);
    void onTransferStage(const QString& peer, const QString& e2eId, const QString& stage);
    void onTransferStopped(const QString& peer, const QString& e2eId);
    void onServedProgress(const QString& peer, const QString& e2eId, qint64 sent, qint64 total);
    void onServedFinished(const QString& peer, const QString& e2eId, bool ok, const QString& error,
        bool fetching, const QString& savedTo);
    void onDownloadFinished(qint64 token, bool ok, const QString& error);
    void settleDownload(qint64 token, bool ok, const QString& error, const QString& path);
    void compact();
    void trim(const QString& peer, int keep);
    void keepStoreInBackground(const QString& peer, std::optional<int> keep);
    void finishStoreUpkeep(const StoreUpkeep& done, bool trimmed);
    void restartDelivery(const QString& peer, qint64 localId);
    void bumpStatus(qint64 localId, int status);
    void sendingStalled(qint64 localId);
    void onSendProgress(qint64 localId, int state);
    void onSendResult(qint64 localId, bool ok, const QString& error);
    void onSendPhase(qint64 localId, const QString& phase);
    client::AccountDb& accountDb();

    QString accountId_;
    AccountCommands commands_;
    AccountEvents events_;
    QString displayName_;
    QString activeFacade_;
    bool hasServer_ = false;
    bool serverKnown_ = false;
    bool reachable_ = false;
    QString gatewayRefusal_;
    QString receivingStopped_;
    client::LinkFailure linkFailure_ = client::LinkFailure::eNone;
    std::optional<client::LinkStage> attemptStage_;
    i2p::TransportState transport_ = i2p::transportState();
    int unread_ = 0;
    bool linksRebuilding_ = false;
    QThread thread_;
    std::stop_source catalogStop_;
    QPointer<SessionWorker> worker_;
    std::shared_ptr<client::LoginSigner> loginSigner_;
    bool loginRefused_ = false;
    // The one challenge fetch in flight; a new one or the window's back gives it up.
    QString loginFetchOp_;
    QString loginFetchLink_;
    std::shared_ptr<std::atomic<bool>> loginFetchCancelled_;
    TranscriptStore store_;
    ContactBook contacts_;
    MessageIngest ingest_{store_, contacts_};
    QString accountPath_;
    QString passphrase_;
    QString ownDevice_;
    std::unique_ptr<client::AccountDb> accountDb_;
    QStringList reactionsToFlash_;
    QStringList recentEmoji_;
    QStringList recentReactions_;
    QString viewedPeer_;
    bool startOnline_ = true;
    bool online_ = false;
    bool sendReceipts_ = true;
    QHash<QString, qint64> lastReadAckedId_;
    QHash<QString, qint64> pendingReadSync_;
    QTimer readSyncTimer_;
    // While the backlog comes in nothing about reading leaves; each peer gets one receipt after.
    bool catchingUp_ = false;
    struct HeldReceipt {
        qint64 sentAtMs = 0;
        QString e2eId;
    };
    QHash<QString, HeldReceipt> heldReceipts_;
    struct HeldNotice {
        int messages = 0;
        int reactions = 0;
        QString preview;
    };
    QHash<QString, HeldNotice> heldNotices_;
    QStringList heldNoticeOrder_;
    QHash<QString, qint64> readElsewhereAtMs_;
    QTimer presenceOrderTimer_;
    bool presenceFocused_ = false;
    bool presenceAway_ = false;
    QTimer expiryTimer_;
    qint64 expiryDueMs_ = 0;
    OperationLog log_;
    QSet<qint64> savedSends_;
    // Outgoing rows still on their way when the profile last closed; the outbox resumes them.
    std::vector<client::UnsentRow> unsentAtOpen_;
    void watchUnsentRows();
    struct ContactProgressRow {
        qint64 id = 0;
        QString peer;
    };
    QHash<QString, ContactProgressRow> contactProgressRows_;
    QHash<QString, QString> aliasChats_;
    QHash<QString, QByteArray> avatars_;
    // A bot action started from a message's keyboard, by op id: the message it came from.
    QHash<QString, QString> keyPresses_;
    QHash<QString, PendingContactRequest> refusedRequests_;
    QSet<QString> agreeingShown_;
    struct CallView {
        client::Session::CallState state = client::Session::CallState::eIdle;
        QString peer;
        QString id;
        QString stage;
        qint64 connectedAtMs = 0;
    };
    CallView call_;
    bool connecting_ = false;
    int connectPercent_ = 0;
    QHash<QString, QVariantMap> downloads_;
    QHash<QString, QString> transferStages_;
    QString callOpId_;
    bool callEndedLocally_ = false;
    bool callEnding_ = false;
    CallTones callTones_;
    struct QueuedCommand {
        QString id;
        QString title;
        qint64 queuedAtMs = 0;
        bool shown = false;
    };
    QHash<int, const char*> commandTitles_;
    QList<QueuedCommand> commandQueue_;
    qint64 commandSeq_ = 0;
    QTimer commandTimer_;
};

}  // namespace bazarish::app
