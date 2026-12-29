// Bazarish project (c) 2026
#pragma once

#include "AccountManager.hpp"
#include "AppCommands.hpp"
#include "AppEvents.hpp"
#include "I2pService.hpp"
#include "NetworkWatch.hpp"
#include "OperationLog.hpp"
#include "Ringtone.hpp"
#include "CoreSocket.hpp"
#include "UiLock.hpp"
#include "UpdateCheck.hpp"
#include "UpdateDownload.hpp"
#include "Wire.hpp"

#include <bazarish/DeviceSleep.hpp>
#include <bazarish/SecretBytes.hpp>

#include <QHash>
#include <QList>
#include <QLocalServer>
#include <QObject>
#include <QSet>
#include <QString>
#include <QThread>
#include <QTimer>
#include <QVector>

#include <atomic>
#include <functional>
#include <memory>
#include <optional>

namespace bazarish::i2p {
class Endpoint;
class TransportWatch;
}

namespace bazarish::app {

class ChannelEnd;
class CoreAccount;

class CoreHost : public QObject {
    Q_OBJECT
public:
    explicit CoreHost(QObject* parent = nullptr);
    ~CoreHost() override;

    void start();
    void attachWindow(ChannelEnd& channel);
    void detachWindow();
    bool idle() const;
    void checkIdle();

    QVector<AccountRow> accountStatuses() const { return accountStatuses_; }
    bool notificationsEnabled() const { return notifications_; }
    void setNotificationsEnabled(bool on);
    void setNotificationText(bool on);
    bool systemNotifications() const { return systemNotifications_; }
    void setSystemNotifications(bool on);
    QString ringingAccount() const { return ringingAccount_; }
    QString ringingPeer() const { return ringingPeer_; }
    QString ringingPeerFingerprint() const { return ringingPeerFingerprint_; }
    QByteArray ringingAvatar() const;
    bool showsAvatar(const QString& accountId, const QString& peer, QByteArray& avatar, QString& ownName) const;
    bool callLive() const { return callLive_; }
    bool callTalking() const { return callTalking_; }
    bool speakerOn() const { return speakerOn_; }
    bool windowActive() const { return windowActive_; }
    bool uiLocked() const { return uiLock_.locked(); }
    bool callScreenShown() const { return callScreenShown_; }
    void declineRinging();
    void markChatRead(const QString& accountId, const QString& peer);
    void prepareForExit();
    void networkChanged();
    void networkLost();
    void screenChanged(bool on);
    void deviceWoke();
    bool needsAwake() const;
    static QString soundFolder();

signals:
    void accountsChanged();
    void notificationsEnabledChanged();
    void systemNotificationsChanged();
    void ringingChanged();
    void callLiveChanged();
    void awakeNeedChanged();
    void speakerOnChanged();
    void windowActiveChanged();
    void callScreenShownChanged();
    void notificationRequested(const QString& accountId, const QString& peer,
        const QString& title, const QString& body);
    void reactionNotificationRequested(const QString& accountId, const QString& peer,
        const QString& title, const QString& body);
    void chatAllRead(const QString& accountId, const QString& peer);
    void readyToExit();
    void becameIdle();
    void windowArrived();
    void windowBroken(const QString& reason);
    void languageChosen(const QString& code);

private:
    CoreAccount* sessionFor(const QString& id) const;
    void openSession(const QString& id, const QString& passphrase, bool makeActive,
        bool startOnline = true);
    void openAllAccounts();
    void removeSession(CoreAccount* account);
    void onSessionClosed(const QString& id);
    // Moves the data root once every session has closed and the router is down.
    void movePortable(bool on);
    void removeAccountFiles(const QString& id);
    void refreshAccountList();
    void refreshAccountRows();
    void refreshAccounts();
    void setActive(const QString& id);
    void showActive(const QString& id);
    void loadOfflineSet();
    void persistOfflineSet() const;
    void setAccountOffline(const QString& id, bool offline);
    QString accountName(const CoreAccount* account) const;
    void updateRinging();
    void followWork();
    void setSpeakerOn(bool on);
    void setWindowActive(bool active);
    void setWindowShown(bool shown);
    void setCallScreenShown(bool shown);
    void setBackgroundTasksVisible(bool on);
    void setStoryFetching(bool inBackground, bool wifiOnly);
    void applyStoryFetching();
    void setUpdateCheck(bool on);
    void offerUpdate(const LatestRelease& latest);
    void followUpdate(const QVariantMap& row);
    void createAccount(const QString& name, const QString& passphrase);
    void openAccount(const QString& id, const QString& passphrase);
    void switchTo(const QString& id);
    void setOnline(const QString& id, bool on);
    void importAccount(const QString& name, const QString& path, const QString& password,
        const QString& atRestPassphrase);
    void startPairing(const QString& link, const QString& atRestPassphrase);
    void submitPairCode(const QString& code);
    void cancelPairing();
    void failPairing(const QString& reason);
    void announcePairing();
    void deleteAccount(const QString& id);
    void deleteAccountAfterUnlock(const QString& id);
    // Leaves the account on the server first when it is open there, then removes the files.
    void leaveAccount(const QString& id);
    void forgetAccountLocally(const QString& id);
    void lockAccount(const QString& id);
    void changePassphrase(const QString& id, const QString& passphrase);
    void reopenAfterPassphrase(const QString& id, const QString& passphrase, bool makeActive,
        bool startOnline, const QString& note, bool changed);
    void cancelUnlock();
    void setDeleting(const QString& id);
    void setPortable(bool on);
    void closeAllSessions();
    void rebuildI2pLinks();
    void tellPresence();
    void setLanguage(const QString& code);
    void setLightTheme(bool on);
    void setCamera(const QString& id);
    void setScreenCapture(bool on);
    void chooseAudio(const QString& input, const QString& output);
    bool hidesAllText() const;
    void announceUiLock();
    void announceIntruder();
    void armAutoLock();
    void lockUi();
    void unlockUi(const QString& pin);
    void unlockUiByOwner();
    void afterUnlock();
    void enableUiLock(const QString& pin);
    void disableUiLock();
    void setUiAutoLock(int seconds);
    void setUiLockFingerprint(bool on);
    void setUiLockHidesAll(bool on);
    void setUiLockPhoto(bool on);
    void keepIntruderPhoto(const QByteArray& jpeg);
    void intruderSeen();

    AppCommands commands_;
    AppEvents events_;
    I2pService i2p_;
    Relay relay_;
    std::unique_ptr<client::AccountManager> manager_;
    QVector<AccountListRow> accountRows_;
    QVector<AccountRow> accountStatuses_;
    QList<CoreAccount*> sessions_;
    QString activeId_;
    QSet<QString> offline_;
    bool anyOnline_ = false;
    QString unlockingId_;
    bool unlockToBringOnline_ = false;
    QString pendingDeleteId_;
    QString deletingId_;
    QSet<QString> pendingRemovals_;
    QSet<QString> rekeying_;
    QSet<QString> closing_;
    QHash<QString, std::function<void()>> openAfterClose_;
    UiLock uiLock_;
    IntruderNote intruder_;
    QTimer autoLock_;
    device::SleepProofClock::time_point autoLockAt_;
    int closingSessions_ = 0;
    std::optional<bool> portableWanted_;
    bool exiting_ = false;
    bool windowActive_ = false;
    bool windowAttached_ = false;
    bool windowShown_ = true;
    bool screenOn_ = true;
    bool callScreenShown_ = false;
    bool notifications_ = true;
    bool notificationText_ = true;
    bool systemNotifications_ = false;
    bool backgroundTasks_ = false;
    Ringtone ringtone_;
    QString ringingAccount_;
    QString ringingPeer_;
    QString ringingPeerFingerprint_;
    QString ringingAccountName_;
    bool callLive_ = false;
    bool callTalking_ = false;
    bool speakerOn_ = false;
    QString pairStatus_;
    double pairProgress_ = kProgressUnknown;
    bool pairNeedsCode_ = false;
    bool pairing_ = false;
    QString pairDest_;
    bazarish::SecretBytes pairKey_;
    QString pairAtRest_;
    std::shared_ptr<std::atomic<bool>> pairCancel_;
    std::shared_ptr<bazarish::i2p::Endpoint> pairEndpoint_;
    OperationLog log_;
    UpdateCheck updates_;
    std::optional<ReleaseFile> offered_;
    bool fetchingUpdate_ = false;
    const std::unique_ptr<UpdateDownload> updateDownload_;
    QThread updateThread_;
    std::unique_ptr<NetworkWatch> networkWatch_;
    std::unique_ptr<bazarish::i2p::TransportWatch> transportWatch_;
};

class CoreListener : public QObject {
    Q_OBJECT
public:
    CoreListener(CoreHost& core, const QString& name, QObject* parent = nullptr);

    void dropWindow();
    void flushWindow();

private:
    void accept();

    CoreHost& core_;
    QLocalServer server_;
    SocketChannelEnd* window_ = nullptr;
};

}  // namespace bazarish::app
