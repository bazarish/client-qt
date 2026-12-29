// Bazarish project (c) 2026
#pragma once

#include "AppCommands.hpp"
#include "AppEvents.hpp"
#include "Models.hpp"
#include "SessionController.hpp"
#include "UiLock.hpp"

#include "AccountKey.hpp"

#include <bazarish/Address.hpp>
#include <bazarish/Limits.hpp>
#include <bazarish/Reactions.hpp>

#include <QColor>
#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVector>

#include <filesystem>
#include <utility>

class QQuickItem;
class QQuickWindow;

namespace bazarish::app {

class Relay;
class Translations;

class AppController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool attached READ attached NOTIFY attachedChanged)
    Q_PROPERTY(QObject* operations READ operations CONSTANT)
    Q_PROPERTY(QString pairStatus READ pairStatus NOTIFY pairingChanged)
    Q_PROPERTY(double pairProgress READ pairProgress NOTIFY pairingChanged)
    Q_PROPERTY(bool pairNeedsCode READ pairNeedsCode NOTIFY pairingChanged)
    Q_PROPERTY(bool pairing READ pairing NOTIFY pairingChanged)
    Q_PROPERTY(int activeOperations READ activeOperations NOTIFY operationsChanged)
    Q_PROPERTY(QObject* accountList READ accountList CONSTANT)
    Q_PROPERTY(QObject* accounts READ accounts CONSTANT)
    Q_PROPERTY(QObject* session READ session NOTIFY sessionChanged)
    Q_PROPERTY(bool hasAccounts READ hasAccounts NOTIFY accountListChanged)
    Q_PROPERTY(bool hasOpenAccounts READ hasOpenAccounts NOTIFY accountsChanged)
    Q_PROPERTY(int unreadElsewhere READ unreadElsewhere NOTIFY accountsChanged)
    Q_PROPERTY(bool activeLockable READ activeLockable NOTIFY accountsChanged)
    Q_PROPERTY(int maxGreetingBytes READ maxGreetingBytes CONSTANT)
    Q_PROPERTY(int maxAccountNameBytes READ maxAccountNameBytes CONSTANT)
    Q_PROPERTY(int maxStatusChars READ maxStatusChars CONSTANT)
    Q_PROPERTY(QString reservedPassphrase READ reservedPassphrase CONSTANT)
    Q_PROPERTY(QString aliasSigil READ aliasSigil CONSTANT)
    Q_PROPERTY(int maxReactionChars READ maxReactionChars CONSTANT)
    Q_PROPERTY(bool mobile READ mobile CONSTANT)
    Q_PROPERTY(bool notificationsEnabled READ notificationsEnabled WRITE setNotificationsEnabled
            NOTIFY notificationsEnabledChanged)
    Q_PROPERTY(bool notificationText READ notificationText WRITE setNotificationText
            NOTIFY notificationTextChanged)
    Q_PROPERTY(bool systemNotifications READ systemNotifications WRITE setSystemNotifications
            NOTIFY systemNotificationsChanged)
    Q_PROPERTY(bool backgroundTasksVisible READ backgroundTasksVisible
            WRITE setBackgroundTasksVisible NOTIFY backgroundTasksVisibleChanged)
    Q_PROPERTY(bool lightTheme READ lightTheme WRITE setLightTheme NOTIFY lightThemeChanged)
    Q_PROPERTY(bool storiesInBackground READ storiesInBackground WRITE setStoriesInBackground
            NOTIFY storyFetchingChanged)
    Q_PROPERTY(bool storiesWifiOnly READ storiesWifiOnly WRITE setStoriesWifiOnly NOTIFY storyFetchingChanged)
    Q_PROPERTY(bool updateCheck READ updateCheck WRITE setUpdateCheck NOTIFY updateCheckChanged)
    Q_PROPERTY(QString updateVersion READ updateVersion NOTIFY updateChanged)
    Q_PROPERTY(QVariantMap updateChangelog READ updateChangelog NOTIFY updateChanged)
    Q_PROPERTY(QVariantList updatePackages READ updatePackages NOTIFY updateChanged)
    Q_PROPERTY(QVariantMap updateFile READ updateFile NOTIFY updateChanged)
    Q_PROPERTY(QVariantMap updateDownload READ updateDownload NOTIFY updateDownloadChanged)
    Q_PROPERTY(QString camera READ camera WRITE setCamera NOTIFY cameraChanged)
    Q_PROPERTY(bool cameraSupported READ cameraSupported CONSTANT)
    Q_PROPERTY(bool screenCapture READ screenCapture WRITE setScreenCapture
            NOTIFY screenCaptureChanged)
    Q_PROPERTY(qreal keyboardInset READ keyboardInset NOTIFY keyboardInsetChanged)
    Q_PROPERTY(bool hardwareKeyboard READ hardwareKeyboard NOTIFY hardwareKeyboardChanged)
    Q_PROPERTY(QString i2pdVersion READ i2pdVersion CONSTANT)
    Q_PROPERTY(QString appVersion READ appVersion CONSTANT)

    Q_PROPERTY(bool inFront READ inFront NOTIFY inFrontChanged)
    Q_PROPERTY(bool windowFocused READ windowFocused NOTIFY windowFocusedChanged)
    Q_PROPERTY(bool uiLockEnabled READ uiLockEnabled NOTIFY uiLockChanged)
    Q_PROPERTY(bool uiLocked READ uiLocked NOTIFY uiLockChanged)
    Q_PROPERTY(double uiWaitUntil READ uiWaitUntil NOTIFY uiLockChanged)
    Q_PROPERTY(int uiAutoLockSeconds READ uiAutoLockSeconds NOTIFY uiLockChanged)
    Q_PROPERTY(bool uiLockFingerprint READ uiLockFingerprint NOTIFY uiLockChanged)
    Q_PROPERTY(bool uiLockHidesAll READ uiLockHidesAll NOTIFY uiLockChanged)
    Q_PROPERTY(bool uiLockPhoto READ uiLockPhoto NOTIFY uiLockChanged)
    Q_PROPERTY(QVariantList uiAutoLockChoices READ uiAutoLockChoices CONSTANT)
    Q_PROPERTY(int uiPinMaxDigits READ uiPinMaxDigits CONSTANT)
    Q_PROPERTY(int intruderCount READ intruderCount NOTIFY intruderChanged)
    Q_PROPERTY(double intruderLastMs READ intruderLastMs NOTIFY intruderChanged)
    Q_PROPERTY(QString intruderPhoto READ intruderPhoto NOTIFY intruderChanged)
    Q_PROPERTY(double intruderPhotoMs READ intruderPhotoMs NOTIFY intruderChanged)

    Q_PROPERTY(QString ringingPeer READ ringingPeer NOTIFY ringingChanged)
    Q_PROPERTY(QString ringingPeerFingerprint READ ringingPeerFingerprint NOTIFY ringingChanged)
    Q_PROPERTY(QString ringingAccount READ ringingAccount NOTIFY ringingChanged)
    Q_PROPERTY(QString ringingAccountName READ ringingAccountName NOTIFY ringingChanged)
    Q_PROPERTY(qreal ringLevel READ ringLevel NOTIFY ringLevelChanged)
public:
    AppController(Translations& translations, Relay& relay, QObject* parent = nullptr);

    void detach();
    bool attached() const { return attached_; }
    bool coreClosing() const { return coreClosing_; }

    QObject* accountList() { return &accountList_; }
    QObject* accounts() { return &accounts_; }
    int unreadElsewhere() const;
    bool activeLockable() const;
    static int maxGreetingBytes() { return static_cast<int>(bazarish::kMaxContactGreetingBytes); }
    static int maxAccountNameBytes() { return static_cast<int>(bazarish::kMaxAccountNameBytes); }
    static int maxStatusChars() { return static_cast<int>(bazarish::kStatusMaxChars); }
    static QString reservedPassphrase()
    {
        return QString::fromUtf8(bazarish::client::accountkey::kOpenSecret);
    }
    static QString aliasSigil() { return QString(QChar(bazarish::kAliasSigil)); }
    static int maxReactionChars() { return static_cast<int>(bazarish::kMaxReactionChars); }
    static bool mobile()
    {
#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS)
        return true;
#else
        return false;
#endif
    }
    QObject* session();
    bool hasAccounts() const { return !accountRows_.isEmpty(); }
    bool hasOpenAccounts() const { return !sessions_.isEmpty(); }
    QString i2pdVersion() const;
    QString appVersion() const;
    Q_INVOKABLE QVariantList licenses() const;

    Q_INVOKABLE static QString humanBytes(qint64 bytes);
    Q_INVOKABLE static QString humanUptime(qint64 seconds);
    Q_INVOKABLE void openLink(const QString& link);
    Q_INVOKABLE bool isAppLink(const QString& link) const;

    Q_INVOKABLE void createAccount(const QString& name, const QString& passphrase);
    Q_INVOKABLE void openAccount(const QString& id, const QString& passphrase);
    Q_INVOKABLE void cancelUnlock();
    QObject* operations() { return &operations_; }
    int activeOperations() const { return operations_.runningCount(); }

    Q_INVOKABLE void importAccount(const QString& name, const QString& fileUrl,
        const QString& password, const QString& atRestPassphrase);
    Q_INVOKABLE QString pairLinkProblem(const QString& link) const;
    Q_INVOKABLE void startPairing(const QString& link, const QString& atRestPassphrase);
    Q_INVOKABLE void submitPairCode(const QString& code);
    Q_INVOKABLE void cancelPairing();
    QString pairStatus() const { return pairStatus_; }
    double pairProgress() const { return pairProgress_; }
    bool pairNeedsCode() const { return pairNeedsCode_; }
    bool pairing() const { return pairing_; }
    Q_INVOKABLE void prepareForExit();
    Q_INVOKABLE void closeAllSessions();

    Q_INVOKABLE void deleteAccount(const QString& id);
    Q_PROPERTY(QString deletingId READ deletingId NOTIFY deletingChanged)
    QString deletingId() const { return deletingId_; }
    Q_INVOKABLE void deleteAccountAfterUnlock(const QString& id);
    Q_INVOKABLE void leaveAccount(const QString& id);
    Q_INVOKABLE void forgetAccountLocally(const QString& id);
    Q_INVOKABLE void lockAccount(const QString& id);
    Q_INVOKABLE void switchTo(const QString& id);
    Q_INVOKABLE void switchToNumber(int number);
    void openConversationOf(const QString& accountId, const QString& peer);
    Q_INVOKABLE void setOnline(const QString& id, bool on);

    bool notificationsEnabled() const { return notifications_; }
    void setNotificationsEnabled(bool on);

    bool notificationText() const { return notificationText_; }
    void setNotificationText(bool on);
    bool systemNotifications() const { return systemNotifications_; }
    void setSystemNotifications(bool on);
    bool backgroundTasksVisible() const { return backgroundTasks_; }
    void setBackgroundTasksVisible(bool on);
    bool storiesInBackground() const { return storiesInBackground_; }
    void setStoriesInBackground(bool on);
    bool updateCheck() const { return updateCheck_; }
    void setUpdateCheck(bool on);
    QString updateVersion() const { return updateVersion_; }
    QVariantMap updateChangelog() const { return updateChangelog_; }
    QVariantList updatePackages() const { return updatePackages_; }
    Q_INVOKABLE void dismissUpdate();
    QVariantMap updateFile() const { return updateFile_; }
    QVariantMap updateDownload() const { return updateDownload_; }
    Q_INVOKABLE void fetchUpdate(const QString& fileUrl);
    Q_INVOKABLE void stopUpdate();
    // Android: the system's installer; elsewhere the folder the file is in.
    Q_INVOKABLE void useUpdate() const;
    bool storiesWifiOnly() const { return storiesWifiOnly_; }
    void setStoriesWifiOnly(bool on);

    bool lightTheme() const { return lightTheme_; }
    void setLightTheme(bool on);
    QString camera() const { return camera_; }
    void setCamera(const QString& id);
    // A static Qt carries no media backend, so no camera is ever listed.
    static bool cameraSupported()
    {
#ifdef BAZARISH_STATIC_QT
        return false;
#else
        return true;
#endif
    }
    bool screenCapture() const { return screenCapture_; }
    void setScreenCapture(bool on);
    qreal keyboardInset() const { return keyboardInset_; }
    void setKeyboardInset(qreal inset);
    bool hardwareKeyboard() const { return hardwareKeyboard_; }
    void setHardwareKeyboard(bool on);

    qreal ringLevel() const { return ringLevel_; }
    QString ringingPeer() const { return ringingPeer_; }
    QString ringingPeerFingerprint() const { return ringingPeerFingerprint_; }
    QString ringingAccount() const { return ringingAccount_; }
    QString ringingAccountName() const { return ringingAccountName_; }
    Q_INVOKABLE void answerRinging();
    Q_INVOKABLE void declineRinging();
    static std::filesystem::path accountsFolder();
    QVector<AccountRow> accountStatuses() const { return accountStatuses_; }
    void retranslate();

    Q_PROPERTY(bool portable READ portable NOTIFY portableChanged)
    bool portable() const;
    Q_PROPERTY(bool backgroundRestricted READ backgroundRestricted
            NOTIFY systemPermissionsChanged)
    bool backgroundRestricted() const;
    Q_INVOKABLE void openBackgroundSettings() const;
    Q_PROPERTY(bool fullScreenCallsRestricted READ fullScreenCallsRestricted
            NOTIFY systemPermissionsChanged)
    bool fullScreenCallsRestricted() const;
    Q_INVOKABLE void openFullScreenCallsSettings() const;
    Q_PROPERTY(bool linksHandled READ linksHandled NOTIFY systemPermissionsChanged)
    bool linksHandled() const;
    Q_INVOKABLE void openLinkSettings() const;
    Q_INVOKABLE void askNotifications() const;
    Q_PROPERTY(bool canPickPictures READ canPickPictures CONSTANT)
    bool canPickPictures() const;
    Q_INVOKABLE void pickPictures();
    Q_INVOKABLE void pickStoryMedia();
    void takePicked(const QStringList& uris);
    Q_INVOKABLE void pickAvatar() const;
    Q_INVOKABLE bool closeTopPopup(QQuickWindow* window) const;
    Q_INVOKABLE void forgetFocusOnClose(QQuickItem* overlay) const;
    Q_PROPERTY(bool callLive READ callLive NOTIFY callLiveChanged)
    bool callLive() const { return callLive_; }
    Q_PROPERTY(QObject* callSession READ callSession NOTIFY callSessionChanged)
    QObject* callSession() const { return callSession_; }
    Q_INVOKABLE void requestUnlocked();
    Q_PROPERTY(bool speakerOn READ speakerOn WRITE setSpeakerOn NOTIFY speakerOnChanged)
    bool speakerOn() const { return speakerOn_; }
    void setSpeakerOn(bool on);
    Q_INVOKABLE void setCallScreenShown(bool shown);
    void setWindowShown(bool shown);
    void takeAvatarPick(const QString& uri);
    Q_INVOKABLE void dropAvatarPick();
    Q_INVOKABLE void dropStoryPick();
    Q_INVOKABLE void moveToBackground() const;
    Q_INVOKABLE void paintSystemBars(const QColor& color) const;
    Q_PROPERTY(QString dataLocation READ dataLocation NOTIFY portableChanged)
    QString dataLocation() const;
    Q_INVOKABLE void setPortable(bool on);
    Q_INVOKABLE void requestAddAccount();
    Q_INVOKABLE void copyText(const QString& text) const;
    Q_INVOKABLE void holdSelection(QObject* field) const;

    Q_INVOKABLE bool clipboardHasImage() const;
    Q_INVOKABLE bool clipboardOffersPaste(bool pictures) const;
    Q_INVOKABLE void holdFeedback() const;
    Q_INVOKABLE void tapFeedback() const;
    Q_INVOKABLE bool inBackGestureEdge(qreal x, qreal width) const;

    Q_INVOKABLE QString markupHtml(const QString& text, const QColor& actionColor,
        const QColor& chipColor, const QColor& codeColor, const QColor& codeTextColor,
        const QStringList& mentionNames = {}, const QColor& mentionColor = {},
        bool sendLinks = true) const;
    Q_INVOKABLE QString markupPlain(const QString& text) const;
    Q_INVOKABLE QString linksHtml(const QString& text) const;
    Q_INVOKABLE QString roundPicture(const QString& dataUrl) const;
    Q_INVOKABLE int emojiCount(const QString& text) const;
    Q_INVOKABLE static int utf8Bytes(const QString& text);
    // Whole code points only: a surrogate pair is never split.
    Q_INVOKABLE static QString cutToUtf8Bytes(const QString& text, int bytes);

    bool inFront() const { return inFront_; }
    void setInFront(bool on);
    bool windowFocused() const { return windowFocused_; }
    void setWindowFocused(bool on);
    bool uiLockEnabled() const { return uiLockEnabled_; }
    bool uiLocked() const { return uiLocked_; }
    double uiWaitUntil() const { return static_cast<double>(uiWaitUntilMs_); }
    int uiAutoLockSeconds() const { return uiAutoLockSeconds_; }
    bool uiLockFingerprint() const { return uiLockFingerprint_; }
    bool uiLockHidesAll() const { return uiLockHidesAll_; }
    bool uiLockPhoto() const { return uiLockPhoto_; }
    static QVariantList uiAutoLockChoices();
    static int uiPinMaxDigits() { return static_cast<int>(kUiLockPinMaxDigits); }
    int intruderCount() const { return intruderCount_; }
    double intruderLastMs() const { return static_cast<double>(intruderLastSeconds_) * kMsPerSecond; }
    QString intruderPhoto() const;
    double intruderPhotoMs() const { return static_cast<double>(intruderPhotoSeconds_) * kMsPerSecond; }
    Q_INVOKABLE QString autoLockLabel(int seconds) const;
    Q_INVOKABLE void lockUi();
    Q_INVOKABLE void unlockUi(const QString& pin);
    Q_INVOKABLE void enableUiLock(const QString& pin);
    Q_INVOKABLE void disableUiLock();
    Q_INVOKABLE void setUiAutoLock(int seconds);
    Q_INVOKABLE void setUiLockFingerprint(bool on);
    Q_INVOKABLE void setUiLockHidesAll(bool on);
    Q_INVOKABLE void setUiLockPhoto(bool on);
    // Read each time: a grant made in the system settings shows up only when asked again.
    Q_INVOKABLE bool cameraAllowed() const;
    Q_INVOKABLE void askForCamera();
    Q_INVOKABLE void keepIntruderPhoto(QObject* shot);
    Q_INVOKABLE void intruderSeen();
    Q_INVOKABLE bool fingerprintReady() const;
    Q_INVOKABLE void askFingerprint();
    Q_INVOKABLE void confirmOwner();
    void fingerprintDone(bool ok);
    void ownerDone(bool ok);

signals:
    void attachedChanged();
    void operationsChanged();
    void pairingChanged();
    void pairingFinished(bool ok);
    void portableChanged();
    void systemPermissionsChanged();
    void callLiveChanged();
    void callSessionChanged();
    void unlocked();
    void picturesPicked(const QStringList& uris);
    void storyMediaPicked(const QString& uri, const QString& preview);
    void storyPickFailed(const QString& reason);
    void avatarPicked(const QString& uri);
    void avatarPickFailed(const QString& reason);
    void speakerOnChanged();
    void restartRequired(const QString& message);
    void accountListChanged();
    void accountsChanged();
    void accountClosed(const QString& id);
    void notificationsEnabledChanged();
    void notificationTextChanged();
    void systemNotificationsChanged();
    void backgroundTasksVisibleChanged();
    void storyFetchingChanged();
    void updateCheckChanged();
    void updateChanged();
    void updateDownloadChanged();
    void lightThemeChanged();
    void cameraChanged();
    void screenCaptureChanged();
    void keyboardInsetChanged();
    void hardwareKeyboardChanged();
    void ringingChanged();
    void ringLevelChanged();
    void raiseRequested();
    void sessionChanged();
    void accountOpened();
    void accountOpenFailed(const QString& error);
    void microphoneRefused();
    void createFailed(const QString& error);
    void importRefused(const QString& kind);
    void showPicker();
    void needPassphrase(const QString& id, const QString& name);
    void accountDeleteFailed(const QString& id, const QString& error, bool profileNotOpened, bool leaving);
    void deletingChanged();
    void accountDeleteNeedsUnlock(const QString& id, const QString& name);
    void unlockFailed(const QString& error);
    void accountUnlocked(const QString& id);
    void inviteLinkOpened(const QString& link);
    void serverLinkOpened(const QString& link);
    void signLinkOpened(const QString& link);
    void ownServerLinkOpened(const QString& link);
    void pairLinkOpened(const QString& link);
    void gatewayLinkOpened(const QString& link, const QString& host);
    void linkRefused(const QString& reason);
    void uiLockChanged();
    void inFrontChanged();
    void windowFocusedChanged();
    void uiLockRequestedHere();
    void uiUnlockAnswered(bool unlocked);
    void intruderChanged();
    void intruderPhotoWanted();
    void cameraAnswered(bool granted);
    void fingerprintAnswered(bool ok);
    void ownerConfirmed(bool ok, const QString& problem);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void takeStoryPick(const QString& uri);
    SessionController* sessionFor(const QString& id) const;
    void startSession(const QString& id);
    void endSession(const QString& id);
    void changePassphrase(const QString& id, const QString& passphrase);
    void applyPendingLink();

    AppCommands commands_;
    AppEvents events_;
    Relay& relay_;
    QElapsedTimer inputReported_;
    bool attached_ = false;
    bool coreClosing_ = false;
    bool answerWhenRinging_ = false;
    AccountListModel accountList_;
    QVector<AccountListRow> accountRows_;
    OpenAccountsModel accounts_;
    QVector<AccountRow> accountStatuses_;
    OperationListModel operations_;
    QList<SessionController*> sessions_;
    QString activeId_;
    QString pendingLink_;
    std::pair<QString, QString> pendingConversation_;
    QString deletingId_;
    bool notifications_ = true;
    bool notificationText_ = true;
    bool systemNotifications_ = false;
    bool backgroundTasks_ = false;
    bool pickingStory_ = false;
    bool storiesInBackground_ = true;
    bool storiesWifiOnly_ = true;
    bool updateCheck_ = true;
    QString updateVersion_;
    QVariantMap updateChangelog_;
    QVariantList updatePackages_;
    QVariantMap updateFile_;
    QVariantMap updateDownload_;
    bool lightTheme_ = true;
    QString camera_;
    bool screenCapture_ = false;
    qreal keyboardInset_ = 0;
    bool hardwareKeyboard_ = false;
    QString ringingAccount_;
    QString ringingPeer_;
    QString ringingPeerFingerprint_;
    QString ringingAccountName_;
    qreal ringLevel_ = 0.0;
    bool callLive_ = false;
    QString avatarPickKey_;
    QString storyPickKey_;
    QPointer<SessionController> callSession_;
    void refreshCallSession();
    bool speakerOn_ = false;
    QString pairStatus_;
    double pairProgress_ = kProgressUnknown;
    bool pairNeedsCode_ = false;
    bool pairing_ = false;
    static constexpr double kMsPerSecond = 1000.0;
    bool inFront_ = false;
    bool appActive_ = false;
    bool windowShown_ = false;
    bool windowFocused_ = true;
    bool uiLockEnabled_ = false;
    bool uiLocked_ = false;
    qint64 uiWaitUntilMs_ = 0;
    int uiAutoLockSeconds_ = 0;
    bool uiLockFingerprint_ = true;
    bool uiLockHidesAll_ = false;
    bool uiLockPhoto_ = true;
    int intruderCount_ = 0;
    qint64 intruderLastSeconds_ = 0;
    qint64 intruderPhotoSeconds_ = 0;
    bool intruderHasPhoto_ = false;
};

}  // namespace bazarish::app
