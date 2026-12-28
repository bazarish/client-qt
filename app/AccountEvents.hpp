// Bazarish project (c) 2026
#pragma once

#include "Wire.hpp"

#include <QByteArray>
#include <QDataStream>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

namespace bazarish::app {

inline constexpr double kProgressUnknown = -1.0;
// Outside client::LinkFailure: the links this client is taking down and building again.
inline constexpr int kLinkRebuilding = -1;
// Outside client::LinkFailure: the first attempt is dialling the server and has not failed yet.
inline constexpr int kLinkReachingServer = -2;

struct ContactState {
    enum Request { eAnswered, eWaiting, eAccepting };

    QString fingerprint;
    QString name;
    QString invite;
    bool writable = false;
    bool notifications = true;
    bool calls = true;
    bool stories = true;
    QString kind;
    QString status;
    Request request = eAnswered;
    QString seederService;
    qint64 seederUsed = 0;
    qint64 seederQuota = 0;

    friend bool operator==(const ContactState&, const ContactState&) = default;
};

inline const QString kAliasOpKind = QStringLiteral("alias");

struct OperationRow {
    QString id;
    QString kind;
    QString title;
    QString status;
    QString detail;
    double progress = kProgressUnknown;
    int state = 0;
    qint64 startedAt = 0;
    QString peer;
    QString cancelId;
};

inline QDataStream& operator<<(QDataStream& out, const ContactState& contact)
{
    return out << contact.fingerprint << contact.name << contact.invite << contact.writable
               << contact.notifications << contact.calls << contact.stories << contact.kind << contact.status
               << static_cast<qint32>(contact.request) << contact.seederService << contact.seederUsed
               << contact.seederQuota;
}

inline QDataStream& operator>>(QDataStream& in, ContactState& contact)
{
    qint32 request = 0;
    in >> contact.fingerprint >> contact.name >> contact.invite >> contact.writable
        >> contact.notifications >> contact.calls >> contact.stories >> contact.kind >> contact.status >> request
        >> contact.seederService >> contact.seederUsed >> contact.seederQuota;
    contact.request = static_cast<ContactState::Request>(request);
    return in;
}

inline QDataStream& operator<<(QDataStream& out, const OperationRow& row)
{
    return out << row.id << row.kind << row.title << row.status << row.detail << row.progress
               << static_cast<qint32>(row.state) << row.startedAt << row.peer << row.cancelId;
}

inline QDataStream& operator>>(QDataStream& in, OperationRow& row)
{
    qint32 state = 0;
    in >> row.id >> row.kind >> row.title >> row.status >> row.detail >> row.progress >> state
        >> row.startedAt >> row.peer >> row.cancelId;
    row.state = state;
    return in;
}

enum OperationState { eOpRunning = 0, eOpDone = 1, eOpFailed = 2 };
enum LoginSendPhase { eLoginSending = 0, eLoginAccepted = 1, eLoginRefused = 2 };

inline constexpr Latch kAccountLatches[] = {
    {"inviteState"},
    {"transcriptOpened"},
    {"opened"},
    {"renamed"},
    {"accountRenamed"},
    {"ownStatus"},
    {"stories"},
    {"presence"},
    {"connectionChanged"},
    {"connectProgress"},
    {"syncProgress"},
    {"facadeInfo"},
    {"contactsRefreshed"},
    {"accountSettings"},
    {"approvalState"},
    {"receivingStopped"},
    {"overviewReady"},
    {"mailboxUsage"},
    {"i2pKeyState"},
    {"callStateChanged"},
    {"reactionsToFlash"},
    {"recentReactions"},
    {"recentEmoji"},
    {"aliasDepositChoice"},
    {"servers"},
    {"aliasHoldings"},
    {"aliasWallet"},
    {"aliasWalletSettled"},
    {"deviceState"},
    {"avatarReady", 1},
    {"peerPresence", 1},
    {"loginSendState"},
};

class AccountEvents : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;

signals:
    void addressMismatch(const QString& servedHost, const QString& ourHost);
    void pairOfferReady(const QString& uri, const QString& code);
    void pairStage(const QString& status, double progress);
    void pairFinished(bool ok, const QString& status);
    void accountClosed(bool ok, const QString& error);
    void accountLeft(bool ok, const QString& error);
    void accountSettings(bool acceptCalls, bool sendReceipts, bool showPresence);
    void peerPresence(const QString& peer, bool online, bool typing);
    void aliasHoldings(const QVariantList& rows, const QString& note);
    void aliasWallet(const QVariantMap& wallet);
    void aliasWalletSettled();
    void aliasCode(const QString& kind, const QString& code);
    void opened(const QString& fingerprint, const QString& displayName, bool connected);
    void renamed(const QString& newName);
    void ownStatus(const QString& status);
    void stories(const QVariantList& rows, bool canPublish, bool seederReady, const QVariantMap& lastAudience);
    void openFailed(const QString& error);
    void connectionChanged(bool connected, const QString& connectionNote);
    void connectProgress(int percent, const QString& phase);
    void syncProgress(bool syncing, bool shown, qint64 takenBytes, qint64 totalBytes);
    void contactsRefreshed(const QVector<ContactState>& contacts, const QStringList& blocked);
    void avatarReady(const QString& fingerprint, const QByteArray& data);
    void servedProgress(const QString& peer, const QString& e2eId, qint64 sent, qint64 total, bool fetching);
    void transferStage(const QString& peer, const QString& e2eId, const QString& stage);
    void seedState(const QString& peer, const QString& e2eId, const QString& state);
    void servedFinished(const QString& peer, const QString& e2eId, bool ok, const QString& error, bool fetching);
    void downloadFinished(qint64 token, bool ok, const QString& error);
    void actionOk(const QString& info);
    void botKeySettled(const QString& messageId, bool delivered);
    void actionFailed(const QString& error);
    void callEndFailed();
    void contactAccepted(const QString& peer, bool ok, const QString& reason);
    void inviteState(const QString& uri, const QString& problem);
    void loginSigned(const QString& blob);
    void loginSendState(
        const QString& challenge, int phase, const QString& status, qint64 startedAtMs);
    void servers(const QVariantList& hosts);
    void catalogStep(const QString& call, const QString& connectingTo, const QString& waitingFor);
    void catalogPart(const QString& call, const QVariantList& hits);
    void catalogFound(const QString& call, const QVariantList& hits, const QString& problem);
    void serverStage(const QString& call, const QString& stage, bool routerStarting);
    void serverAnswered(const QString& call, int status, const QString& contentType, const QByteArray& body,
        const QString& problem);
    void loginFetchState(
        const QString& link, bool fetching, const QString& status, const QString& challenge);
    void connectionLogReady(const QVariantList& lines);
    void connectionLogLine(const QVariantMap& line);
    void downloadsListed(const QVariantList& items);
    void downloadIdsListed(const QStringList& ids);
    void downloadFilesListed(const QString& id, const QVariantList& files);
    void transferActivity(bool uploading, bool downloading, bool searching);
    void approvalState(bool pending, bool held, bool refused, const QString& note);
    void receivingStopped(const QString& reason);
    void facadeInfo(const QString& activeAddress, const QStringList& configured,
        const QString& serverFp, const QStringList& reseeds);
    void i2pKeyState(bool hasKey, const QString& address);
    void destChangeSettled();
    void overviewReady(const QVariantMap& overview, bool fresh);
    void overviewFailed();
    void mailboxUsage(qulonglong usedBytes, qulonglong quotaBytes);
    void deviceState(const QString& deviceId, bool primary, const QVariantList& ownDevices,
        const QVariantMap& card,
        qint64 epochReserveUntil, bool epochReserveLow, bool revoked);
    void contactDevices(const QString& peer, const QVariantList& devices);
    void callStateChanged(int state, const QString& peer, const QString& callId, bool muted,
        const QString& stage, qint64 connectedAtMs);
    void callLevels(float inputLevel, float outputLevel);
    void closed();
    void rowAdded(const QString& peer, qint64 id, bool own);
    void rowChanged(const QString& peer, qint64 id);
    void rowRemoved(const QString& peer, qint64 id, const QString& e2eId);
    void peerReset(const QString& peer);
    void chatTimerChanged(const QString& peer, qint64 seconds);
    void botMenuChanged(const QString& peer);
    void peerForgotten(const QString& peer);
    void chatChanged(const QString& peer);
    void chatsChanged();
    void deliveredThrough(const QString& peer, qint64 uptoId);
    // An empty e2eId: any message of that chat.
    void reactionsChanged(const QString& peer, const QString& e2eId);
    void pinsChanged(const QString& peer);
    void reactionsToFlash(const QStringList& flashing);
    void recentReactions(const QStringList& recent);
    void recentEmoji(const QStringList& recent);
    void aliasDepositChoice(const QString& id);
    void groupChanged(const QString& peer);
    void memberListChanged(const QString& peer);
    void accountRenamed(const QString& name);
    void contactsRevised();
    void opChanged(const OperationRow& row);
    void opRemoved(const QString& id);
    void messageError(qint64 localId, const QString& error);
    void resendFilePickRequested();
    void showConversation(const QString& peer);
    void contactRequestBusy(const QString& fingerprint);
    void contactNamed(const QString& peer, const QString& name);
    void storageWorkDone();
    void transcriptOpened(const QString& path, const QByteArray& key);
    void presence(bool online, bool reachable, const QString& gatewayRefusal, int linkFailure);
};

}  // namespace bazarish::app
