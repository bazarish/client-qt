// Bazarish project (c) 2026
#pragma once

#include "AccountCommands.hpp"
#include "AccountEvents.hpp"
#include "AccountDb.hpp"
#include "ContactBook.hpp"
#include "LinkStatus.hpp"
#include "Models.hpp"
#include "PendingAttachments.hpp"
#include "SearchResults.hpp"
#include "Picture.hpp"
#include "TranscriptStore.hpp"
#include "VoiceNote.hpp"
#include "WireLog.hpp"

#include <bazarish/Limits.hpp>

#include <QColor>
#include <QElapsedTimer>
#include <QHash>
#include <QJsonValue>
#include <QSet>
#include <QSortFilterProxyModel>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

class QMediaPlayer;

#include <functional>
#include <memory>
#include <optional>

namespace bazarish::app {

class SessionController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString fingerprint READ fingerprint NOTIFY identityChanged)
    Q_PROPERTY(QString displayName READ displayName NOTIFY identityChanged)
    Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged)
    Q_PROPERTY(bool online READ online NOTIFY onlineChanged)
    Q_PROPERTY(bool reachable READ reachable NOTIFY reachableChanged)
    Q_PROPERTY(QString gatewayRefusal READ gatewayRefusal NOTIFY reachableChanged)
    Q_PROPERTY(int linkFailure READ linkFailure NOTIFY reachableChanged)
    Q_PROPERTY(bool i2pBusy READ i2pBusy NOTIFY i2pStatusChanged)
    Q_PROPERTY(QVariantList ownDevices READ ownDevices NOTIFY devicesChanged)
    Q_PROPERTY(QVariantList devicesToReview READ devicesToReview NOTIFY devicesChanged)
    Q_PROPERTY(QString deviceId READ deviceId NOTIFY deviceStateChanged)
    Q_PROPERTY(bool primaryDevice READ primaryDevice NOTIFY deviceStateChanged)
    Q_PROPERTY(bool deviceRevoked READ deviceRevoked NOTIFY deviceStateChanged)
    Q_PROPERTY(qint64 epochReserveUntil READ epochReserveUntil NOTIFY deviceStateChanged)
    Q_PROPERTY(QVariantMap publishedCard READ publishedCard NOTIFY deviceStateChanged)
    Q_PROPERTY(bool epochReserveLow READ epochReserveLow NOTIFY deviceStateChanged)
    Q_PROPERTY(int contactDevicesRevision READ contactDevicesRevision NOTIFY contactDevicesChanged)
    Q_PROPERTY(bool voiceRecording READ voiceRecording NOTIFY voiceChanged)
    Q_PROPERTY(qint64 voiceElapsedMs READ voiceElapsedMs NOTIFY voiceChanged)
    Q_PROPERTY(qint64 voicePositionMs READ voicePositionMs NOTIFY voiceChanged)
    Q_PROPERTY(qreal voiceLevel READ voiceLevel NOTIFY voiceChanged)
    Q_PROPERTY(bool voiceTakeReady READ voiceTakeReady NOTIFY voiceChanged)
    Q_PROPERTY(qint64 voiceTakeMs READ voiceTakeMs NOTIFY voiceChanged)
    Q_PROPERTY(qint64 voiceTakeBytes READ voiceTakeBytes NOTIFY voiceChanged)
    Q_PROPERTY(QString voiceTakeWave READ voiceTakeWave NOTIFY voiceChanged)
    Q_PROPERTY(bool voiceTakePlaying READ voiceTakePlaying NOTIFY voiceChanged)
    Q_PROPERTY(QString voiceError READ voiceError NOTIFY voiceChanged)
    Q_PROPERTY(qreal voiceSpeed READ voiceSpeed NOTIFY voiceChanged)
    Q_PROPERTY(QString voicePlaying READ voicePlaying NOTIFY voiceChanged)
    Q_PROPERTY(QString voicePlayingPeer READ voicePlayingPeer NOTIFY voiceChanged)
    Q_PROPERTY(qint64 voicePlayingDurationMs READ voicePlayingDurationMs NOTIFY voiceChanged)
    Q_PROPERTY(QString voicePlayingWave READ voicePlayingWave NOTIFY voiceChanged)
    Q_PROPERTY(bool voicePaused READ voicePaused NOTIFY voiceChanged)
    Q_PROPERTY(bool awaitingApproval READ awaitingApproval NOTIFY approvalChanged)
    Q_PROPERTY(bool accountHeld READ accountHeld NOTIFY approvalChanged)
    Q_PROPERTY(QString approvalNote READ approvalNote NOTIFY approvalChanged)
    Q_PROPERTY(QString receivingStopped READ receivingStopped NOTIFY receivingStoppedChanged)
    Q_PROPERTY(bool approvalRefused READ approvalRefused NOTIFY approvalChanged)
    Q_PROPERTY(bool overviewKnown READ overviewKnown NOTIFY i2pStatusChanged)
    Q_PROPERTY(bool overviewFresh READ overviewFresh NOTIFY i2pStatusChanged)
    Q_PROPERTY(bool overviewFailed READ overviewFailed NOTIFY i2pStatusChanged)
    Q_PROPERTY(bool storageNearlyFull READ storageNearlyFull NOTIFY storageChanged)
    Q_PROPERTY(bool storageFull READ storageFull NOTIFY storageChanged)
    Q_PROPERTY(QString activeFacadeHost READ activeFacade NOTIFY facadeInfoChanged)
    Q_PROPERTY(QStringList configuredFacades READ configuredFacades NOTIFY facadeInfoChanged)
    Q_PROPERTY(bool connecting READ connecting NOTIFY connectStateChanged)
    Q_PROPERTY(QString connectPhase READ connectPhase NOTIFY connectStateChanged)
    Q_PROPERTY(int connectPercent READ connectPercent NOTIFY connectStateChanged)
    Q_PROPERTY(QString connectError READ connectError NOTIFY connectStateChanged)
    Q_PROPERTY(bool syncing READ syncing NOTIFY syncStateChanged)
    Q_PROPERTY(qreal syncProgress READ syncProgress NOTIFY syncStateChanged)
    Q_PROPERTY(QString pairUri READ pairUri NOTIFY pairingChanged)
    Q_PROPERTY(QString pairCode READ pairCode NOTIFY pairingChanged)
    Q_PROPERTY(QString pairStatus READ pairStatus NOTIFY pairingChanged)
    Q_PROPERTY(double pairProgress READ pairProgress NOTIFY pairingChanged)
    Q_PROPERTY(bool pairing READ pairing NOTIFY pairingChanged)
    Q_PROPERTY(QString loginSendChallenge READ loginSendChallenge NOTIFY loginSendChanged)
    Q_PROPERTY(bool loginSending READ loginSending NOTIFY loginSendChanged)
    Q_PROPERTY(bool loginAccepted READ loginAccepted NOTIFY loginSendChanged)
    Q_PROPERTY(QString loginSendStatus READ loginSendStatus NOTIFY loginSendChanged)
    Q_PROPERTY(qint64 loginSendStartedAt READ loginSendStartedAt NOTIFY loginSendChanged)
    Q_PROPERTY(QString loginFetchLink READ loginFetchLink NOTIFY loginFetchChanged)
    Q_PROPERTY(bool loginFetching READ loginFetching NOTIFY loginFetchChanged)
    Q_PROPERTY(QString loginFetchStatus READ loginFetchStatus NOTIFY loginFetchChanged)
    Q_PROPERTY(QString loginFetchedChallenge READ loginFetchedChallenge NOTIFY loginFetchChanged)
    Q_PROPERTY(QString serverFingerprint READ serverFingerprint NOTIFY facadeInfoChanged)
    Q_PROPERTY(QStringList configuredReseeds READ configuredReseeds NOTIFY facadeInfoChanged)
    Q_PROPERTY(QString serverLink READ serverLink NOTIFY facadeInfoChanged)
    Q_PROPERTY(QString activePeer READ activePeer NOTIFY activePeerChanged)
    Q_PROPERTY(QString activePeerName READ activePeerName NOTIFY activePeerNameChanged)
    Q_PROPERTY(bool activeIsGroup READ activeIsGroup NOTIFY activeGroupChanged)
    Q_PROPERTY(qint64 activeChatTimer READ activeChatTimer NOTIFY activeChatTimerChanged)
    Q_PROPERTY(QVariantList activePins READ activePins NOTIFY activePinsChanged)
    Q_PROPERTY(bool canPin READ canPin NOTIFY activeGroupChanged)
    Q_PROPERTY(QVariantList activeBotMenu READ activeBotMenu NOTIFY activeBotMenuChanged)
    Q_PROPERTY(QString playingMedia READ playingMedia WRITE setPlayingMedia NOTIFY playingMediaChanged)
    Q_PROPERTY(QObject* track READ track NOTIFY trackChanged)
    Q_PROPERTY(QString trackPlaying READ trackPlaying NOTIFY trackChanged)
    Q_PROPERTY(QString trackPlayingPeer READ trackPlayingPeer NOTIFY trackChanged)
    Q_PROPERTY(QString trackPlayingName READ trackPlayingName NOTIFY trackChanged)
    Q_PROPERTY(QVariantList downloads READ downloads NOTIFY downloadsChanged)
    Q_PROPERTY(QStringList downloadIds MEMBER downloadIds_ NOTIFY downloadIdsChanged)
    Q_PROPERTY(bool uploading MEMBER uploading_ NOTIFY transferActivityChanged)
    Q_PROPERTY(bool downloading MEMBER downloading_ NOTIFY transferActivityChanged)
    Q_PROPERTY(bool searching MEMBER searching_ NOTIFY transferActivityChanged)
    Q_PROPERTY(QUrl downloadFolder READ downloadFolder CONSTANT)
    Q_PROPERTY(bool activeAliasLookup READ activeAliasLookup NOTIFY activePeerChanged)
    Q_PROPERTY(bool activeIsChannel READ activeIsChannel NOTIFY activeGroupChanged)
    Q_PROPERTY(qint64 activeGroupMembers READ activeGroupMembers NOTIFY activeGroupChanged)
    Q_PROPERTY(bool activeGroupWrite READ activeGroupWrite NOTIFY activeGroupChanged)
    Q_PROPERTY(qint64 activeHistoryTotal READ activeHistoryTotal NOTIFY activeGroupChanged)
    Q_PROPERTY(qint64 activeHistoryDone READ activeHistoryDone NOTIFY activeGroupChanged)
    Q_PROPERTY(bool activeGroupAdmin READ activeGroupAdmin NOTIFY activeGroupChanged)
    // In byte order; the member list window sorts them for the language.
    Q_PROPERTY(QStringList activeMembers READ activeMembers NOTIFY activeMembersChanged)
    Q_PROPERTY(bool activeMemberListHeld READ activeMemberListHeld NOTIFY activeMembersChanged)
    Q_PROPERTY(QStringList activeContactable READ activeContactable NOTIFY activeMembersChanged)
    Q_PROPERTY(QString activeOwnName READ activeOwnName NOTIFY activeMembersChanged)
    Q_PROPERTY(bool atNewest READ atNewest NOTIFY pagingChanged)
    Q_PROPERTY(bool hasMoreOlder READ hasMoreOlder NOTIFY pagingChanged)
    Q_PROPERTY(QString accountId READ accountId CONSTANT)
    Q_PROPERTY(int unreadOtherChats READ unreadOtherChats NOTIFY unreadOtherChatsChanged)
    Q_PROPERTY(QObject* contacts READ contacts CONSTANT)
    Q_PROPERTY(QObject* chatList READ chatList CONSTANT)
    Q_PROPERTY(QObject* conversation READ conversation CONSTANT)
    Q_PROPERTY(QObject* operations READ operations CONSTANT)
    Q_PROPERTY(int activeOperations READ activeOperations NOTIFY operationsChanged)
    Q_PROPERTY(bool sendReceipts READ sendReceipts WRITE setSendReceipts NOTIFY sendReceiptsChanged)
    Q_PROPERTY(bool acceptCalls READ acceptCalls WRITE setAcceptCalls NOTIFY acceptCallsChanged)
    Q_PROPERTY(bool showPresence READ showPresence WRITE setShowPresence NOTIFY showPresenceChanged)
    Q_PROPERTY(int presenceRevision READ presenceRevision NOTIFY presenceChanged)
    Q_PROPERTY(QVariantList aliasHoldings READ aliasHoldings NOTIFY aliasChanged)
    Q_PROPERTY(QString aliasNote READ aliasNote NOTIFY aliasChanged)
    Q_PROPERTY(bool aliasBusy READ aliasBusy NOTIFY aliasChanged)
    Q_PROPERTY(QString aliasStage READ aliasStage NOTIFY aliasChanged)
    Q_PROPERTY(bool aliasWalletChecking READ aliasWalletChecking NOTIFY aliasChanged)
    Q_PROPERTY(QVariantMap aliasWallet READ aliasWallet NOTIFY aliasWalletChanged)
    Q_PROPERTY(QString aliasDepositChoice READ aliasDepositChoice NOTIFY aliasDepositChoiceChanged)
    Q_PROPERTY(int delegationDays READ delegationDays WRITE setDelegationDays
            NOTIFY delegationDaysChanged)
    Q_PROPERTY(int minDelegationDays READ minDelegationDays CONSTANT)
    Q_PROPERTY(int maxDelegationDays READ maxDelegationDays CONSTANT)
    Q_PROPERTY(bool editing READ editing NOTIFY editingChanged)
    Q_PROPERTY(QObject* pending READ pending CONSTANT)
    Q_PROPERTY(QObject* searchResults READ searchResults CONSTANT)
    Q_PROPERTY(bool searchDone READ searchDone NOTIFY searchProgressed)
    Q_PROPERTY(int textRoom READ textRoom NOTIFY textRoomChanged)
    Q_PROPERTY(QString editingText READ editingText NOTIFY editingChanged)
    Q_PROPERTY(bool replying READ replying NOTIFY replyingChanged)
    Q_PROPERTY(QString replyingText READ replyingText NOTIFY replyingChanged)
    Q_PROPERTY(QString replyingSender READ replyingSender NOTIFY replyingChanged)
    Q_PROPERTY(int contactsRevision READ contactsRevision NOTIFY contactsRevisionChanged)
    Q_PROPERTY(bool i2pHasKey READ i2pHasKey NOTIFY i2pStatusChanged)
    Q_PROPERTY(bool i2pEnabled READ i2pEnabled NOTIFY i2pStatusChanged)
    Q_PROPERTY(QString i2pAddress READ i2pAddress NOTIFY i2pStatusChanged)
    Q_PROPERTY(QString i2pServedAddress READ i2pServedAddress NOTIFY i2pStatusChanged)
    Q_PROPERTY(bool i2pAddressMismatch READ i2pAddressMismatch NOTIFY i2pStatusChanged)
    Q_PROPERTY(QString i2pServerState READ i2pServerState NOTIFY i2pStatusChanged)
    Q_PROPERTY(QString acceptingContact READ acceptingContact NOTIFY acceptingContactChanged)
    Q_PROPERTY(qint64 i2pTransientExpires READ i2pTransientExpires NOTIFY i2pStatusChanged)
    Q_PROPERTY(QVariantMap storageInfo READ storageInfo NOTIFY storageChanged)
    Q_PROPERTY(QVariantMap deviceStorage READ deviceStorage NOTIFY deviceStorageChanged)
    Q_PROPERTY(int keepRecentMessages READ keepRecentMessages CONSTANT)
    Q_PROPERTY(int keepManyMessages READ keepManyMessages CONSTANT)
    Q_PROPERTY(int connectionLogCapacity READ connectionLogCapacity CONSTANT)
    Q_PROPERTY(QString callState READ callState NOTIFY callChanged)
    Q_PROPERTY(QString callStage READ callStage NOTIFY callChanged)
    Q_PROPERTY(qint64 callConnectedAtMs READ callConnectedAtMs NOTIFY callChanged)
    Q_PROPERTY(qreal callInputLevel READ callInputLevel NOTIFY callLevelsChanged)
    Q_PROPERTY(qreal callOutputLevel READ callOutputLevel NOTIFY callLevelsChanged)
    Q_PROPERTY(QString callPeer READ callPeer NOTIFY callChanged)
    Q_PROPERTY(QString callPeerName READ callPeerName NOTIFY callChanged)
    Q_PROPERTY(bool callMuted READ callMuted NOTIFY callChanged)
public:
    explicit SessionController(const QString& accountId, QObject* parent = nullptr);
    ~SessionController() override;

    AccountCommands& commands() { return commands_; }
    AccountEvents& events() { return events_; }

    QString fingerprint() const { return fingerprint_; }
    QString displayName() const { return displayName_; }
    bool connected() const { return connected_; }
    bool online() const { return online_; }
    bool reachable() const { return reachable_; }
    QString gatewayRefusal() const { return gatewayRefusal_; }
    int linkFailure() const { return linkFailure_; }
    bool i2pBusy() const { return i2pBusy_; }
    QVariantList ownDevices() const;
    QVariantList devicesToReview() const;
    QString deviceId() const { return deviceId_; }
    bool primaryDevice() const { return primaryDevice_; }
    bool deviceRevoked() const { return deviceRevoked_; }
    qint64 epochReserveUntil() const { return epochReserveUntil_; }
    QVariantMap publishedCard() const { return publishedCard_; }
    bool epochReserveLow() const { return epochReserveLow_; }
    int contactDevicesRevision() const { return contactDevicesRevision_; }
    bool voiceRecording() const { return voiceRecording_; }
    qint64 voiceElapsedMs() const { return voiceElapsedMs_; }
    qint64 voicePositionMs() const { return voicePositionMs_; }
    qreal voiceLevel() const { return voiceLevel_; }
    bool voiceTakeReady() const { return !voiceTake_.isEmpty(); }
    qint64 voiceTakeMs() const { return voiceTakeMs_; }
    qint64 voiceTakeBytes() const { return voiceTake_.size(); }
    QString voiceTakeWave() const { return voiceTakeWave_; }
    bool voiceTakePlaying() const { return voiceTakePlaying_; }
    QString voiceError() const { return voiceError_; }
    qreal voiceSpeed() const;
    QString voicePlaying() const { return voicePlaying_; }
    QString playingMedia() const { return playingMedia_; }
    void setPlayingMedia(const QString& e2eId);
    QObject* track() const;
    QString trackPlaying() const { return trackPlaying_; }
    QString trackPlayingPeer() const { return trackPlayingPeer_; }
    QString trackPlayingName() const { return trackPlayingName_; }
    QString voicePlayingPeer() const { return voicePlayingPeer_; }
    qint64 voicePlayingDurationMs() const { return voicePlayingDurationMs_; }
    QString voicePlayingWave() const { return voicePlayingWave_; }
    bool voicePaused() const { return voicePaused_; }
    bool awaitingApproval() const { return awaitingApproval_; }
    bool accountHeld() const { return accountHeld_; }
    QString approvalNote() const { return approvalNote_; }
    QString receivingStopped() const { return receivingStopped_; }
    bool approvalRefused() const { return approvalRefused_; }
    bool overviewKnown() const { return overviewKnown_; }
    bool overviewFresh() const { return overviewFresh_; }
    bool overviewFailed() const { return overviewFailed_; }
    bool storageNearlyFull() const;
    bool storageFull() const;
    QString activeFacade() const { return activeFacade_; }
    QStringList configuredFacades() const { return configuredFacades_; }
    bool connecting() const { return connecting_; }
    QString connectPhase() const { return connectPhase_; }
    int connectPercent() const { return connectPercent_; }
    QString connectError() const { return connectError_; }
    bool syncing() const { return syncing_; }
    qreal syncProgress() const { return syncProgress_; }
    QString serverFingerprint() const { return serverFp_; }
    QString serverLink() const;
    QStringList configuredReseeds() const { return configuredReseeds_; }
    QString activePeer() const { return activePeer_; }
    QString activePeerName() const { return peerName(activePeer_); }
    bool atNewest() const;
    bool hasMoreOlder() const;
    QString accountId() const { return accountId_; }
    bool historyIsOpen() const { return store_.isOpen(); }
    int unreadOtherChats() const { return unreadOtherChats_; }
    QObject* contacts() { return &contacts_; }
    QObject* chatList() { return &contactsProxy_; }
    Q_INVOKABLE void setChatFilter(const QString& text);
    Q_INVOKABLE void pinChat(const QString& peer, bool pinned);
    QObject* conversation() { return &conversation_; }
    QObject* operations() { return &operations_; }
    int activeOperations() const { return operations_.runningCount(); }
    Q_INVOKABLE bool operationRunning(const QString& id) const { return operations_.running(id); }
    bool acceptCalls() const { return acceptCalls_; }
    QVariantList aliasHoldings() const { return aliasHoldings_; }
    QString aliasNote() const { return aliasNote_; }
    bool aliasBusy() const;
    QString aliasStage() const { return operations_.runningDetail(kAliasOpKind); }
    bool aliasWalletChecking() const { return aliasBusy_; }
    int delegationDays() const { return delegationDays_; }
    static int minDelegationDays() { return static_cast<int>(bazarish::kMinDelegationDays); }
    static int maxDelegationDays() { return static_cast<int>(bazarish::kMaxDelegationDays); }
    void setDelegationDays(int days);
    void setAcceptCalls(bool on);
    bool sendReceipts() const { return sendReceipts_; }
    void setSendReceipts(bool on);
    bool showPresence() const { return showPresence_; }
    void setShowPresence(bool on);
    int presenceRevision() const { return presenceRevision_; }
    bool editing() const { return editing_; }
    QString editingText() const { return editingText_; }
    bool replying() const { return replying_; }
    QString replyingText() const { return replyingText_; }
    QString replyingSender() const { return replyingSender_; }
    int contactsRevision() const { return contactsRevision_; }
    bool activeIsGroup() const { return activeGroup_.has_value(); }
    qint64 activeChatTimer() const { return activeChatTimer_; }
    QVariantList activePins() const { return activePins_; }
    bool canPin() const;
    QVariantList activeBotMenu() const { return activeBotMenu_; }
    QVariantList downloads() const { return downloads_; }
    QUrl downloadFolder() const;
    bool activeAliasLookup() const;
    bool activeIsChannel() const
    {
        return activeGroup_ && activeGroup_->kind == QStringLiteral("channel");
    }
    qint64 activeGroupMembers() const { return activeGroup_ ? activeGroup_->members : 0; }
    bool activeGroupWrite() const { return !activeGroup_ || activeGroup_->write; }
    qint64 activeHistoryTotal() const { return activeGroup_ ? activeGroup_->historyTotal : 0; }
    qint64 activeHistoryDone() const { return activeGroup_ ? activeGroup_->historyDone : 0; }
    bool activeGroupAdmin() const { return activeGroup_ && activeGroup_->admin; }
    QStringList activeMembers() const { return activeMembers_; }
    QStringList activeContactable() const { return activeContactable_; }
    QString activeOwnName() const { return activeOwnName_; }
    bool activeMemberListHeld() const { return activeMemberListHeld_; }
    Q_INVOKABLE QVariantMap mentionAt(const QString& before) const;
    Q_INVOKABLE QString mentionText(const QString& name) const;
    Q_INVOKABLE QStringList membersInOrder(const QStringList& names, const QString& language) const;
    Q_INVOKABLE QStringList membersMatching(const QStringList& names, const QString& query) const;
    Q_INVOKABLE void openAtFirstMention(const QString& peer);
    Q_INVOKABLE QString linkFailureText(int failure) const;
    Q_INVOKABLE QString letterOf(const QString& name) const;
    Q_INVOKABLE QColor letterFill(const QString& name) const;
    Q_INVOKABLE QColor letterInk(const QString& name) const;
    Q_INVOKABLE QVariantList linkPlatesIn(const QString& text) const;
    Q_INVOKABLE QString withoutLinkPlates(const QString& text) const;
    bool i2pHasKey() const { return i2pHasKey_; }
    bool i2pEnabled() const { return i2pEnabled_; }
    QString i2pAddress() const { return i2pAddress_; }
    QString i2pServedAddress() const { return i2pServedAddress_; }
    bool i2pAddressMismatch() const
    {
        return !i2pServedAddress_.isEmpty() && !i2pAddress_.isEmpty()
            && i2pServedAddress_ != i2pAddress_;
    }
    QString i2pServerState() const { return i2pServerState_; }
    QString acceptingContact() const { return acceptingContact_; }
    QVariantMap storageInfo() const;
    QVariantMap deviceStorage() const { return deviceStorage_; }
    int keepRecentMessages() const { return kKeepRecentMessages; }
    int keepManyMessages() const { return kKeepManyMessages; }
    int connectionLogCapacity() const { return static_cast<int>(bazarish::client::kWireLogCapacity); }
    qint64 i2pTransientExpires() const { return i2pTransientExpires_; }
    QString callState() const { return callState_; }
    QString callStage() const;
    qint64 callConnectedAtMs() const { return callConnectedAtMs_; }
    qreal callInputLevel() const { return callInputLevel_; }
    qreal callOutputLevel() const { return callOutputLevel_; }
    QString callPeer() const { return callPeer_; }
    QString callPeerName() const { return peerName(callPeer_); }
    bool callMuted() const { return callMuted_; }


    Q_INVOKABLE void connectServer(const QStringList& facades, const QString& serverFp,
        const QStringList& reseedUrls = {});
    Q_INVOKABLE QVariantMap parseServerLink(const QString& uri) const;
    void retranslate();
    Q_INVOKABLE void openConversation(const QString& peer);
    Q_INVOKABLE QString neighbourChat(int step) const;
    Q_INVOKABLE void closeConversation();
    Q_INVOKABLE void openConversationAtMessage(const QString& peer, qint64 localId);
    Q_INVOKABLE void openQuotedMessage(qint64 localId);
    Q_INVOKABLE int loadOlderMessages();
    Q_INVOKABLE int loadNewerMessages();
    Q_INVOKABLE void jumpToLatest();
    Q_INVOKABLE void saveScroll(const QString& peer, int anchorRow, bool stick);
    Q_INVOKABLE void markReadThroughRow(int row);
    Q_INVOKABLE void searchMessages(const QString& query, int kind);
    Q_INVOKABLE void searchMore();
    QObject* searchResults() { return &searchResults_; }
    bool searchDone() const;
    Q_INVOKABLE void sendText(const QString& text);
    Q_INVOKABLE void sendOffered(const QString& text);
    Q_INVOKABLE void forwardMessage(const QString& e2eId, const QString& toPeer);
    // Taken in the order the chat shows them.
    Q_INVOKABLE int copyMessages(const QVariantList& localIds) const;
    Q_INVOKABLE void forwardMessages(const QVariantList& localIds, const QString& toPeer);
    Q_INVOKABLE void deleteMessages(const QVariantList& localIds);
    Q_INVOKABLE void resend(qint64 localId);
    Q_INVOKABLE void sendFile(const QString& fileUrl);
    Q_INVOKABLE void attachMediaFiles(const QStringList& fileUrls);
    Q_INVOKABLE void fetchMedia(const QString& e2eId, const QString& peer = QString());
    Q_INVOKABLE QVariantMap mediaState(const QString& e2eId, qint64 size) const;
    Q_INVOKABLE QString posterUrl(const QString& e2eId) const;
    Q_INVOKABLE bool attachMedia(QObject* player, const QString& e2eId, qint64 size, const QString& name);
    // Before the player drops its source: Qt waits for a read that waits for data.
    Q_INVOKABLE void releaseMedia(QObject* player);
    Q_INVOKABLE QString filePictureUrl(const QString& e2eId, const QString& name, qint64 size, bool stored,
        const QString& localPath);
    Q_INVOKABLE QString playableKind(const QString& name) const;
    Q_INVOKABLE bool fileKeyed(const QString& e2eId) const;
    // Fetched, or sent from a document, which is read into the store once.
    Q_INVOKABLE bool fileInStore(
        const QString& e2eId, bool outgoing, const QString& device, const QString& localPath) const;
    Q_INVOKABLE QVariantMap fileStream(const QString& e2eId, qint64 size, const QString& localPath) const;
    Q_INVOKABLE bool attachFile(
        QObject* player, const QString& e2eId, qint64 size, const QString& name, const QString& localPath);
    Q_INVOKABLE void saveMediaAs(const QString& e2eId, qint64 size, const QString& fileUrl);
    QObject* pending() { return &pending_; }
    int textRoom() const;
    Q_INVOKABLE void attachPictureFiles(const QStringList& fileUrls);
    Q_INVOKABLE void attachFile(const QString& fileUrl);
    Q_INVOKABLE bool carriedInMessage(const QString& fileUrl) const;
    Q_INVOKABLE void dropAttachment(int row);
    Q_INVOKABLE void moveAttachment(int from, int to);
    Q_INVOKABLE void sendPending(const QString& text);
    Q_INVOKABLE QVariantMap pictureBeside(const QString& e2eId, int step);
    // Brings back bytes the cache let go; a picture that comes back reloads where it is shown.
    Q_INVOKABLE void refillPicture(const QString& e2eId);
    Q_INVOKABLE bool savePictureToDownloads(const QString& e2eId, const QString& name);
    Q_INVOKABLE void attachClipboardPicture();
    Q_INVOKABLE void attachShot(QObject* shot);
    Q_INVOKABLE void savePictureAs(const QString& e2eId, const QString& fileUrl);
    Q_INVOKABLE void copyPicture(const QString& e2eId);

    Q_INVOKABLE void startVoiceRecording();
    Q_INVOKABLE void stopVoiceRecording();
    Q_INVOKABLE void cancelVoiceRecording();
    Q_INVOKABLE void playVoiceTake();
    void stopVoiceTake();
    Q_INVOKABLE void sendVoiceTake();
    Q_INVOKABLE void discardVoiceTake();
    Q_INVOKABLE void playVoice(const QString& e2eId, qint64 fromMs = -1);
    Q_INVOKABLE void stopVoice();
    Q_INVOKABLE void toggleVoicePause();
    Q_INVOKABLE void openPlayingVoice();
    Q_INVOKABLE bool flowsIn(QObject* player) const;
    // A track that flowed in without seeking is opened anew as the whole file, at the same place.
    Q_INVOKABLE void trackArrived(
        const QString& e2eId, qint64 size, const QString& name, bool stored, const QString& localPath);
    Q_INVOKABLE bool playTrack(const QString& e2eId, qint64 size, const QString& name, bool stored,
        const QString& localPath, const QString& peer = QString());
    Q_INVOKABLE void resumeTrack();
    Q_INVOKABLE void stopTrack();
    Q_INVOKABLE void openPlayingTrack();
    Q_INVOKABLE void cycleVoiceSpeed();
    Q_INVOKABLE QUrl defaultPictureSaveUrl(const QString& e2eId, const QString& name) const;
    Q_INVOKABLE QString peerName(const QString& id) const;
    QString savedPeer() const;
    static QString savedChatName();
    QString chatPreview(const QString& peer) const;
    Q_INVOKABLE bool isSavedChat(const QString& peer) const
    {
        return !peer.isEmpty() && peer == savedPeer();
    }
    Q_INVOKABLE void clearSavedEverywhere();
    Q_INVOKABLE void clearSavedHere();

    Q_INVOKABLE bool isBlocked(const QString& peer) const;
    Q_INVOKABLE void setBlocked(const QString& peer, bool blocked);
    Q_INVOKABLE QVariantList blockedList() const;
    Q_INVOKABLE bool contactNotifications(const QString& peer) const;
    Q_INVOKABLE bool contactCalls(const QString& peer) const;
    Q_INVOKABLE bool contactStories(const QString& peer) const;
    Q_INVOKABLE QString contactKind(const QString& peer) const;
    Q_INVOKABLE bool peerOnline(const QString& peer) const;
    Q_INVOKABLE bool peerTyping(const QString& peer) const;
    Q_INVOKABLE void typed();
    Q_INVOKABLE void stoppedTyping();
    Q_INVOKABLE QString draftFor(const QString& peer) const;
    Q_INVOKABLE void keepDraft(const QString& peer, const QString& text);
    Q_INVOKABLE void setVisibleChats(const QStringList& peers);
    Q_INVOKABLE void setContactNotifications(const QString& peer, bool on);
    Q_INVOKABLE void setContactCalls(const QString& peer, bool allowed);
    Q_INVOKABLE void setContactStories(const QString& peer, bool taken);
    Q_INVOKABLE QString contactName(const QString& fp) const;
    Q_INVOKABLE void setAvatarFromGrab(QObject* grab);
    Q_PROPERTY(bool hasAvatar READ hasAvatar NOTIFY avatarChanged)
    bool hasAvatar() const;
    Q_PROPERTY(bool avatarBusy READ avatarBusy NOTIFY avatarChanged)
    bool avatarBusy() const { return avatarBusy_; }
    Q_INVOKABLE void clearAvatar();
    Q_INVOKABLE void setDisplayName(const QString& name);
    Q_PROPERTY(QString ownStatus READ ownStatus NOTIFY ownStatusChanged)
    QString ownStatus() const { return ownStatus_; }
    Q_INVOKABLE void setStatus(const QString& status);
    Q_PROPERTY(QVariantList stories READ stories NOTIFY storiesChanged)
    QVariantList stories() const { return stories_; }
    Q_PROPERTY(bool canPublishStory READ canPublishStory NOTIFY storiesChanged)
    bool canPublishStory() const { return canPublishStory_; }
    Q_PROPERTY(bool storySeederReady READ storySeederReady NOTIFY storiesChanged)
    bool storySeederReady() const { return storySeederReady_; }
    Q_PROPERTY(QVariantMap lastStoryAudience READ lastStoryAudience NOTIFY storiesChanged)
    QVariantMap lastStoryAudience() const { return lastStoryAudience_; }
    Q_INVOKABLE void publishStory(const QString& fileUrl, const QString& text, int lifeDays, bool only,
        const QStringList& contacts, const QVariantMap& edit);
    Q_INVOKABLE void deleteStory(const QString& id);
    Q_INVOKABLE void openStory(const QString& author, const QString& id);
    Q_INVOKABLE void replyToStory(const QString& author, const QString& id, const QString& text);
    Q_INVOKABLE void reactToStory(const QString& author, const QString& id, const QString& emoji);
    Q_INVOKABLE QString storyThumbUrl(const QString& id);
    Q_INVOKABLE void fetchStory(const QString& author, const QString& id);
    Q_INVOKABLE QString storyPictureUrl(const QString& id);
    Q_INVOKABLE QVariantList storyContacts() const;
    Q_INVOKABLE bool storyIsVideo(const QString& fileUrl) const;
    Q_INVOKABLE QString fileNameOf(const QString& fileUrl) const;
    Q_INVOKABLE bool statusFits(const QString& status) const;
    Q_INVOKABLE QString contactStatus(const QString& peer) const;
    Q_INVOKABLE QVariantMap seederState(const QString& peer) const;
    Q_INVOKABLE void react(const QString& e2eId, const QString& emoji);
    Q_PROPERTY(QStringList standardReactions READ standardReactions CONSTANT)
    QStringList standardReactions() const;
    Q_PROPERTY(QStringList recentReactions READ recentReactions NOTIFY recentReactionsChanged)
    QStringList recentReactions() const { return recentReactions_; }
    Q_PROPERTY(QStringList recentEmoji READ recentEmoji NOTIFY recentEmojiChanged)
    Q_PROPERTY(QVariantList servers READ servers NOTIFY serversChanged)
    QVariantList servers() const { return servers_; }
    QStringList recentEmoji() const { return recentEmoji_; }
    Q_INVOKABLE void rememberEmoji(const QString& emoji);
    Q_INVOKABLE void renameContact(const QString& fp, const QString& name);
    Q_INVOKABLE QString contactInvite(const QString& fp) const;
    Q_INVOKABLE bool canWriteTo(const QString& fp) const;
    Q_PROPERTY(QString ownInvite READ ownInvite NOTIFY ownInviteChanged)
    QString ownInvite() const { return ownInvite_; }
    Q_PROPERTY(QString ownInviteProblem READ ownInviteProblem NOTIFY ownInviteChanged)
    QString ownInviteProblem() const { return ownInviteProblem_; }
    Q_INVOKABLE void clearChat(bool forEveryone);
    // Seconds, each with its name.
    Q_INVOKABLE QVariantList chatTimerChoices() const;
    Q_INVOKABLE QString chatTimerLabel(qint64 seconds) const;
    Q_INVOKABLE void setChatTimer(qint64 seconds);
    Q_INVOKABLE void deleteContact();
    Q_INVOKABLE void retryContactAdd();
    Q_INVOKABLE void sendCallback(
        const QString& data, const QString& refMsgId, const QString& label = {});
    Q_INVOKABLE void sendCommand(const QString& command, const QString& args,
        const QString& label = {}, const QString& keyRef = {});
    Q_INVOKABLE void beginEdit(qint64 localId, const QString& e2eId, const QString& text);
    Q_INVOKABLE void commitEdit(const QString& newText);
    Q_INVOKABLE void cancelEdit();
    Q_INVOKABLE void beginReply(
        const QString& e2eId, const QString& previewText, const QString& sender);
    Q_INVOKABLE void cancelReply();
    Q_INVOKABLE QVariantMap replyPreview(const QString& e2eId) const;
    Q_INVOKABLE QVariantMap pinPreview(qint64 localId) const;
    Q_INVOKABLE void pinMessage(qint64 localId, bool pinned);
    Q_INVOKABLE void deleteMessage(qint64 localId, const QString& e2eId, bool outgoing, bool everyone);
    Q_INVOKABLE QString inviteProblem(const QString& uri) const;
    // The fingerprint an invite names when that account is already a contact, else empty.
    Q_INVOKABLE QString contactFor(const QString& uri) const;
    Q_INVOKABLE QString aliasProblem(const QString& typed) const;
    // Whatever is not an invite link is an alias, with or without its sigil.
    Q_INVOKABLE bool typedAlias(const QString& typed) const;
    Q_INVOKABLE void addByInvite(const QString& uri, const QString& intro);
    Q_INVOKABLE void retryContactRequest(const QString& fingerprint);
    Q_INVOKABLE void addByAlias(const QString& alias, const QString& intro);
    Q_INVOKABLE void acceptContact();
    Q_INVOKABLE bool contactCanAccept(const QString& fp) const;
    Q_INVOKABLE bool contactAgreeing(const QString& fp) const;
    Q_INVOKABLE void forgetReactionFlash();
    Q_INVOKABLE void signLogin(const QString& challenge);
    Q_INVOKABLE void sendLogin(const QString& challenge);
    Q_INVOKABLE void fetchLogin(const QString& link);
    Q_INVOKABLE QString searchCatalog(const QString& query);
    Q_INVOKABLE void cancelCatalogSearch();
    Q_INVOKABLE QString callServer(const QString& host, const QString& method, const QString& target,
        const QJsonValue& json = QJsonValue(QJsonValue::Null));
    Q_INVOKABLE QString downloadFromBotHost(const QString& host, const QString& method, const QString& target,
        const QString& fileUrl, const QJsonValue& json = QJsonValue(QJsonValue::Null));
    Q_INVOKABLE QString readFileBase64(const QString& fileUrl) const;
    Q_INVOKABLE QString uploadToBotHost(const QString& host, const QString& target, const QString& fileUrl);
    Q_INVOKABLE QString avatarToBotHost(const QString& host, const QString& target, QObject* grab);
    Q_INVOKABLE void saveServer(const QString& host, const QString& name, const QString& kind);
    Q_INVOKABLE void forgetServer(const QString& host);
    Q_INVOKABLE QVariantMap readServerLink(const QString& link) const;
    Q_INVOKABLE void cancelLoginFetch(const QString& link);
    Q_INVOKABLE QVariantMap describeLoginChallenge(const QString& challenge) const;
    Q_INVOKABLE void askForContacts();
    Q_INVOKABLE void watchConnectionLog(bool on);
    Q_INVOKABLE void clearConnectionLog();
    Q_INVOKABLE void saveAttachmentToFile(const QString& peer, const QString& e2eId,
        const QString& fileUrl, qint64 token);
    Q_INVOKABLE QUrl defaultSaveUrl(const QString& fileName) const;
    Q_INVOKABLE void saveAttachmentToDownloads(const QString& peer, const QString& e2eId, const QString& name,
        qint64 token);
    Q_INVOKABLE void saveFolderInto(const QString& peer, const QString& e2eId, const QString& name,
        const QString& folderUrl, qint64 token);
    Q_INVOKABLE bool fileExists(const QString& path) const;
    Q_INVOKABLE void showInFolder(const QString& path) const;
    Q_INVOKABLE void exportAccount(const QString& fileUrl, const QString& password, bool primary);
    Q_INVOKABLE void startPairing(bool primary);
    Q_INVOKABLE void stopPairing();
    QString pairUri() const { return pairUri_; }
    QString pairCode() const { return pairCode_; }
    QString pairStatus() const { return pairStatus_; }
    QString loginSendChallenge() const { return loginSendChallenge_; }
    bool loginSending() const { return loginSendPhase_ == eLoginSending; }
    bool loginAccepted() const { return loginSendPhase_ == eLoginAccepted; }
    QString loginSendStatus() const { return loginSendStatus_; }
    qint64 loginSendStartedAt() const { return loginSendStartedAt_; }
    QString loginFetchLink() const { return loginFetchLink_; }
    bool loginFetching() const { return loginFetching_; }
    QString loginFetchStatus() const { return loginFetchStatus_; }
    QString loginFetchedChallenge() const { return loginFetchedChallenge_; }
    double pairProgress() const { return pairProgress_; }
    bool pairing() const { return pairing_; }
    Q_INVOKABLE void changePassphrase(const QString& passphrase);
    Q_INVOKABLE QString shortFingerprint(const QString& fp) const;
    Q_INVOKABLE void generatePersonalKey();
    Q_INVOKABLE void loadPersonalKey(const QString& fileUrl);
    Q_INVOKABLE void replacePersonalKey();
    Q_INVOKABLE void setAliasBinding(const QString& alias, bool on);
    QVariantMap aliasWallet() const { return aliasWallet_; }
    Q_INVOKABLE void refreshAliasWallet();
    Q_INVOKABLE void setAliasesShown(bool shown);
    Q_INVOKABLE void openAliasDeposit();
    Q_INVOKABLE void redeemAliasDeposit(const QString& id);
    Q_INVOKABLE void quoteAliasDeposit(const QString& id);
    Q_INVOKABLE void checkAliasDeposit(const QString& id);
    QString aliasDepositChoice() const { return aliasDepositChoice_; }
    Q_INVOKABLE void chooseAliasDeposit(const QString& id);
    Q_INVOKABLE QString aliasDepositXmr(qint64 microUsdPerXmr, qint64 leftoverMicroUsd, qint64 feeUsd, int usd) const;
    Q_INVOKABLE int aliasPriceUsd(const QString& nameWithWord) const;
    Q_INVOKABLE void buyAlias(const QString& nameWithWord, int years);
    Q_INVOKABLE void renewAlias(const QString& alias);
    Q_INVOKABLE void makeAliasReceivingCode(const QString& nameWithWord);
    Q_INVOKABLE void offerAlias(const QString& alias, const QString& receivingCode);
    Q_INVOKABLE void acceptAlias(const QString& nameWithWord, const QString& offerCode);
    Q_INVOKABLE void giveAliasTokens(int usd);
    Q_INVOKABLE void takeAliasTokens(const QString& code);
    Q_INVOKABLE void showAliasGift(const QString& id);
    Q_INVOKABLE void removeAliasDeposit(const QString& id);
    Q_INVOKABLE void returnAliasGift(const QString& id, int usd);
    Q_INVOKABLE void makeAliasStorage();
    Q_INVOKABLE void forgetExpiredAliasTokens();
    Q_INVOKABLE void retryRoutingTo(const QString& peer);
    Q_INVOKABLE void cancelTransfer(const QString& e2eId);
    Q_INVOKABLE void seedAgain(const QString& e2eId);
    Q_INVOKABLE void pauseDownload(const QString& id);
    Q_INVOKABLE void resumeDownload(const QString& id);
    Q_INVOKABLE void seedForever(const QString& id, bool on);
    Q_INVOKABLE void verifyDownload(const QString& id);
    Q_INVOKABLE void removeDownload(const QString& id, bool withData);
    Q_INVOKABLE void listDownloadFiles(const QString& id);
    Q_INVOKABLE void relocateDownload(const QString& id, const QString& url);
    Q_INVOKABLE void watchDownloads(bool on);
    Q_INVOKABLE void addDownload(const QString& source, const QString& folderUrl);
    Q_INVOKABLE void seedFile(const QString& fileUrl, bool encrypted);
    Q_INVOKABLE void saveTorrentFile(const QString& id, const QString& fileUrl);
    Q_INVOKABLE void shareDownload(const QString& id, const QString& peer);
    Q_INVOKABLE bool takesTorrents(const QString& peer) const
    {
        return !isSavedChat(peer);
    }
    Q_INVOKABLE void publishPersonalDest();
    Q_INVOKABLE void renewPersonalDest();
    Q_INVOKABLE void disablePersonalDest();
    // The Account page is open: the core keeps what it shows current.
    Q_INVOKABLE void watchOverview(bool open);
    Q_INVOKABLE void keepThisDeviceAddress();
    Q_INVOKABLE void useFreshAddress();
    Q_INVOKABLE void measureDeviceStorage();
    Q_INVOKABLE void trimChat(const QString& peer, int keep);
    Q_INVOKABLE void trimEveryChat(int keep);
    Q_INVOKABLE void compactDatabase();
    Q_INVOKABLE void revokeDevice(const QString& deviceId);
    Q_INVOKABLE void clearDeviceQueue(const QString& deviceId);
    Q_INVOKABLE void reviewDevices(const QStringList& revoke);
    Q_INVOKABLE void refreshContactDevices(const QString& peer);
    Q_INVOKABLE QVariantList contactDevices(const QString& peer) const;
    Q_INVOKABLE void startCall(const QString& peer);
    Q_INVOKABLE void acceptCall();
    Q_INVOKABLE void declineCall();
    Q_INVOKABLE void endCall();
    Q_INVOKABLE void setCallMuted(bool muted);

signals:
    void serversChanged();
    void serverStage(const QString& call, const QString& stage, bool routerStarting);
    void serverAnswer(const QString& call, int status, const QVariant& data, const QString& problem);
    void catalogStep(const QString& call, const QString& connectingTo, const QString& waitingFor);
    void catalogPart(const QString& call, const QVariantList& hits);
    void catalogResult(const QString& call, const QVariantList& hits, const QString& problem);
    void botHostUploadProgress(const QString& call, qint64 sent, qint64 total);
    void recentReactionsChanged();
    void recentEmojiChanged();
    void searchProgressed();
    void avatarChanged();
    void identityChanged();
    void ownStatusChanged();
    void storiesChanged();
    void connectedChanged();
    void activePeerChanged();
    void activePeerNameChanged();
    void activeGroupChanged();
    void activeMembersChanged();
    void activeChatTimerChanged();
    void activePinsChanged();
    void activeBotMenuChanged();
    void playingMediaChanged();
    void trackChanged();
    void trackRefused(const QString& e2eId);
    void downloadsChanged();
    void downloadIdsChanged();
    void downloadFilesListed(const QString& id, const QVariantList& files);
    void transferActivityChanged();
    void pagingChanged();
    void scrollToBottom();
    void facadeInfoChanged();
    void connectStateChanged();
    void sendReceiptsChanged();
    void acceptCallsChanged();
    void showPresenceChanged();
    void presenceChanged();
    void delegationDaysChanged();
    void contactRequestBusy(const QString& fingerprint);
    void editingChanged();
    void textRoomChanged();
    void replyingChanged();
    void contactsRevisionChanged();
    void reactionsFlashing();
    void unreadOtherChatsChanged();
    void operationsChanged();
    void onlineChanged();
    void reachableChanged();
    void syncStateChanged();
    void receivingStoppedChanged();
    void approvalChanged();
    void acceptingContactChanged();
    void ownInviteChanged();
    void i2pStatusChanged();
    void devicesChanged();
    void deviceStateChanged();
    void contactDevicesChanged();
    void voiceChanged();
    void storageChanged();
    void deviceStorageChanged();
    void callChanged();
    void callEndFailed();
    void callLevelsChanged();
    void openFailed(const QString& error);
    void historyOpened();
    void actionOk(const QString& info);
    void passphraseChangeAsked(const QString& passphrase);
    void botKeySettled(const QString& messageId, bool delivered);
    void actionFailed(const QString& error);
    void microphoneRefused();
    void loginSigned(const QString& blob);
    void addressNeedsChoice(const QString& servedHost, const QString& ourHost);
    void connectionLogUpdated(const QVariantList& lines);
    void connectionLogLine(const QVariantMap& line);
    void resendFilePickRequested();

signals:
    void pairingChanged();
    void loginSendChanged();
    void loginFetchChanged();
    void pairingFinished(bool ok);
    void aliasChanged();
    void aliasWalletChanged();
    void aliasDepositChoiceChanged();
    void aliasCodeReady(const QString& kind, const QString& code);

private slots:
    void onOpened(const QString& fingerprint, const QString& displayName, bool connected);
    void onConnectionChanged(bool connected, const QString& connectionNote);
    void onAvatarReady(const QString& fingerprint, const QByteArray& data);
    void dropChat(const QString& peer);
    void onContactAccepted(const QString& peer, bool ok, const QString& reason);
    void onServedProgress(const QString& peer, const QString& e2eId, qint64 sent,
        qint64 total, bool fetching);
    void onTransferStage(const QString& peer, const QString& e2eId, const QString& stage);
    void onSeedState(const QString& peer, const QString& e2eId, const QString& state);
    void onServedFinished(const QString& peer, const QString& e2eId, bool ok,
        const QString& error, bool fetching);
    void onDownloadFinished(qint64 token, bool ok, const QString& error);
    void onPairOfferReady(const QString& uri, const QString& code);
    void onPairStage(const QString& status, double progress);
    void onPairFinished(bool ok, const QString& status);
    void onApprovalState(bool pending, bool held, bool refused, const QString& note);
    void onConnectProgress(int percent, const QString& phase);
    void onFacadeInfo(const QString& activeAddress, const QStringList& configured,
        const QString& serverFp, const QStringList& reseeds);
    void onOverviewReady(const QVariantMap& overview, bool fresh);
    void onOverviewFailed();
    void onMailboxUsage(qulonglong usedBytes, qulonglong quotaBytes);
    void onI2pKeyState(bool hasKey, const QString& address);
    void onDeviceState(const QString& deviceId, bool primary, const QVariantList& ownDevices,
        const QVariantMap& card, qint64 epochReserveUntil, bool epochReserveLow, bool revoked);
    void onContactDevices(const QString& peer, const QVariantList& devices);
    void onVoiceLoaded(const QString& e2eId, const QByteArray& bytes);
    void requestPicturesFor(const QList<StoredMessage>& messages);
    QVector<StoredMessage> chosenMessages(const QVariantList& localIds) const;
    QVector<StoredMessage> albumWith(const StoredMessage& message) const;
    void onCallStateChanged(int state, const QString& peer, const QString& callId, bool muted,
        const QString& stage, qint64 connectedAtMs);
    void onCallLevels(float inputLevel, float outputLevel);
    bool speakerPresent();

private:
    void watchOnScreen();
    AccountCommands commands_;
    AccountEvents events_;
    TranscriptReader store_;
    ContactListModel contacts_;
    QSortFilterProxyModel contactsProxy_;
    PendingAttachments pending_;
    SearchResults searchResults_;
    SearchCursor searchCursor_;
    QString searchPeer_;
    QString searchQuery_;
    SearchFilter searchFilter_ = SearchFilter::eAll;
    int pendingSerial_ = 0;
    ConversationModel conversation_;
    OperationListModel operations_;

    void deliverText(const QString& text, const QString& replyTo);
    bool startTrack(const QString& peer, const QString& e2eId, qint64 size, const QString& name, bool stored,
        const QString& localPath);
    void refuseTrack();
    bool attachTrack(const QString& e2eId, qint64 size, const QString& name, bool stored, const QString& localPath);
    std::function<QByteArray()> storedFileReader(const QString& e2eId, qint64 size) const;
    void playNextTrack();
    void unblockBeforeWriting(const QString& peer);

    QString accountId_;
    QString fingerprint_;
    QString displayName_;
    QString ownStatus_;
    QVariantList stories_;
    bool canPublishStory_ = false;
    bool storySeederReady_ = false;
    QVariantMap lastStoryAudience_;
    QStringList downloadIds_;
    bool connected_ = false;
    bool online_ = false;
    bool reachable_ = false;
    QString gatewayRefusal_;
    int linkFailure_ = LinkStatus::None;
    bool i2pBusy_ = false;
    bool awaitingApproval_ = false;
    bool accountHeld_ = false;
    bool approvalRefused_ = false;
    QString approvalNote_;
    QString receivingStopped_;
    bool overviewKnown_ = false;
    bool overviewFresh_ = false;
    bool overviewFailed_ = false;
    QString activePeer_;
    QString activeFacade_;
    bool avatarBusy_ = false;
    QStringList configuredFacades_;
    QStringList configuredReseeds_;
    QString serverFp_;
    bool sendReceipts_ = true;
    bool acceptCalls_ = true;
    bool showPresence_ = true;
    QHash<QString, std::pair<bool, bool>> peerPresence_;
    QStringList visibleChats_;
    QStringList watchedPeers_;
    int presenceRevision_ = 0;
    QElapsedTimer sinceTyped_;
    QString typingTo_;
    QHash<QString, QString> drafts_;
    std::optional<GroupState> activeGroup_;
    // Rows of the open chat whose place is above its last one, shown together.
    QVector<StoredMessage> lateRows_;
    QTimer lateRowsTimer_;
    QStringList activeMembers_;
    QStringList activeContactable_;
    QString activeOwnName_;
    bool activeMemberListHeld_ = false;
    qint64 activeChatTimer_ = 0;
    QVariantList activePins_;
    QVariantList activeBotMenu_;
    QString playingMedia_;
    QMediaPlayer* track_ = nullptr;
    qint64 trackResumesAt_ = 0;
    QString trackPlaying_;
    QString trackPlayingPeer_;
    QString trackPlayingName_;
    QVariantList downloads_;
    bool uploading_ = false;
    bool downloading_ = false;
    bool searching_ = false;
    QVariantList aliasHoldings_;
    QString aliasNote_;
    bool aliasBusy_ = false;
    QVariantMap aliasWallet_;
    QString aliasDepositChoice_;
    int delegationDays_ = static_cast<int>(bazarish::kDefaultDelegationDays);
    bool editing_ = false;
    qint64 editingLocalId_ = 0;
    QString editingE2eId_;
    QString editingText_;
    qint64 editingCarried_ = 0;
    bool editingMedia_ = false;
    bool replying_ = false;
    QString replyingE2eId_;
    QString replyingText_;
    QString replyingSender_;
    QStringList reactionsToFlash_;
    int contactsRevision_ = 0;
    RowReactions reactionsOf(const QString& e2eId) const;
    void putReactionsFor(const QVector<StoredMessage>& messages);
    void onReactionsChanged(const QString& peer, const QString& e2eId);
    void onReactionsToFlash(const QStringList& flashing);
    QString takeReply();
    void attachPicture(const PreparedPicture& picture);
    void sendMedia(const QString& fileUrl);
    void sendAttachments(const QString& peer, const QVector<PendingAttachment>& items, QString replyTo, QString caption);
    QByteArray mediaBytes(const QString& e2eId, qint64 size) const;
    void setAvatarBusy(bool busy);
    bool hasMoreOlder_ = false;
    bool hasMoreNewer_ = false;
    QString scrollPeer_;
    int scrollAnchorRow_ = -1;
    bool scrollStick_ = true;
    void activateConversation(const QString& peer);
    void refreshActiveGroup();
    void refreshActivePins();
    QVariantMap previewOf(const StoredMessage& m) const;
    void refreshActiveMembers();
    void refreshChatRow(const QString& peer);
    void onRowAdded(const QString& peer, qint64 id, bool own);
    void onRowChanged(const QString& peer, qint64 id);
    void onRowRemoved(const QString& peer, qint64 id, const QString& e2eId);
    void onPeerReset(const QString& peer);
    void dropShownMediaOf(const QString& peer);
    void onPeerForgotten(const QString& peer);
    void onDeliveredThrough(const QString& peer, qint64 uptoId);
    void loadLatestWindow();
    void showLateRows();
    void showWindow(const QVector<StoredMessage>& window, ViewLanding landing);
    void showInActiveView(const StoredMessage& m, bool isOwn);
    ContactBook book_;
    QStringList recentReactions_;
    QStringList recentEmoji_;
    QVariantList servers_;
    struct ServerCall {
        QString saveTo;
        QString host;
        QString target;
        QByteArray upload;
        qint64 sent = 0;
    };
    QHash<QString, ServerCall> serverCalls_;
    qint64 serverCallSeq_ = 0;
    void answerServer(const QString& call, int status, const QString& contentType, const QByteArray& body,
        const QString& problem);
    void sendUploadPiece(const QString& call);
    QString ownInvite_;
    QString ownInviteProblem_;
    VoiceNote& voiceNote();
    std::unique_ptr<VoiceNote> voice_;
    QTimer voiceTimer_;
    bool voiceRecording_ = false;
    qint64 voiceElapsedMs_ = 0;
    qint64 voicePositionMs_ = 0;
    qint64 voiceSeekMs_ = 0;
    qreal voiceLevel_ = 0.0;
    QByteArray voiceTake_;
    qint64 voiceTakeMs_ = 0;
    QString voiceTakeWave_;
    bool voiceTakePlaying_ = false;
    QString voiceError_;
    int voiceSpeedStep_ = 0;
    QString voicePlaying_;
    QString voicePlayingPeer_;
    qint64 voicePlayingDurationMs_ = 0;
    QString voicePlayingWave_;
    bool voicePaused_ = false;
    QTimer playbackTimer_;
    bool connecting_ = false;
    QString connectPhase_;
    int connectPercent_ = 0;
    QString connectError_;
    bool syncing_ = false;
    qreal syncProgress_ = 0;
    QString pairUri_;
    QString pairCode_;
    QString pairStatus_;
    QString loginSendChallenge_;
    int loginSendPhase_ = eLoginRefused;
    QString loginSendStatus_;
    qint64 loginSendStartedAt_ = 0;
    QString loginFetchLink_;
    bool loginFetching_ = false;
    QString loginFetchStatus_;
    QString loginFetchedChallenge_;
    double pairProgress_ = kProgressUnknown;
    bool pairing_ = false;
    bool i2pHasKey_ = false;
    bool i2pEnabled_ = false;
    QString i2pAddress_;
    QString i2pServedAddress_;
    QVariantList devices_;
    QVariantList ownDevices_;
    QString deviceId_;
    bool primaryDevice_ = false;
    bool deviceRevoked_ = false;
    qint64 epochReserveUntil_ = 0;
    QVariantMap publishedCard_;
    bool epochReserveLow_ = false;
    QHash<QString, QVariantList> contactDevices_;
    int contactDevicesRevision_ = 0;
    QString i2pServerState_;
    QString acceptingContact_;
    struct TransferProgress {
        QString peer;
        QString stage;
        qint64 sent = 0;
        qint64 total = 0;
        bool finished = false;
        bool ok = false;
        bool fetching = false;
        QString error;
    };
    QHash<QString, TransferProgress> transfers_;
    QHash<QString, std::pair<QString, QString>> seedStates_;
    void replayTransfersForActivePeer();
    qint64 i2pTransientExpires_ = 0;
    bool storageKnown_ = false;
    bool storageFresh_ = false;
    quint64 storageMailboxUsed_ = 0;
    quint64 storageMailboxQuota_ = 0;
    QVariantMap deviceStorage_;
    bool deviceStorageBusy_ = false;
    void runTrim(const QString& peer, int keep);
    void beginStorageWork(const QString& what, const std::function<void()>& work);
    void endStorageWork();
    QString callState_ = QStringLiteral("idle");
    QString callStage_;
    qint64 callConnectedAtMs_ = 0;
    qreal callInputLevel_ = 0.0;
    qreal callOutputLevel_ = 0.0;
    QString callPeer_;
    bool callMuted_ = false;
    void rebuildChatList();
    int unreadOtherChats_ = 0;
    void refreshUnreadOtherChats();
};

}  // namespace bazarish::app
