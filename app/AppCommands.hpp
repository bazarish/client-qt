// Bazarish project (c) 2026
#pragma once

#include <QObject>
#include <QString>

namespace bazarish::app {

class AppCommands : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;

signals:
    void openAccount(const QString& id, const QString& passphrase);
    void switchTo(const QString& id);
    void setOnline(const QString& id, bool on);
    void createAccount(const QString& name, const QString& passphrase);
    void importAccount(const QString& name, const QString& path, const QString& password,
        const QString& atRestPassphrase);
    void startPairing(const QString& link, const QString& atRestPassphrase);
    void submitPairCode(const QString& code);
    void cancelPairing();
    void deleteAccount(const QString& id);
    void deleteAccountAfterUnlock(const QString& id);
    void leaveAccount(const QString& id);
    void forgetAccountLocally(const QString& id);
    void lockAccount(const QString& id);
    void changePassphrase(const QString& id, const QString& passphrase);
    void lockUi();
    void unlockUi(const QString& pin);
    void unlockUiByOwner();
    void enableUiLock(const QString& pin);
    void disableUiLock();
    void setUiAutoLock(int seconds);
    void setUiLockFingerprint(bool on);
    void setUiLockHidesAll(bool on);
    void setUiLockPhoto(bool on);
    void keepIntruderPhoto(const QByteArray& jpeg);
    void intruderSeen();
    void cancelUnlock();
    void setNotificationsEnabled(bool on);
    void setNotificationText(bool on);
    void setSystemNotifications(bool on);
    void setBackgroundTasksVisible(bool on);
    void setStoryFetching(bool inBackground, bool wifiOnly);
    void setUpdateCheck(bool on);
    void dismissUpdate();
    void fetchUpdate(const QString& destination);
    void stopUpdate();
    void setSpeakerOn(bool on);
    void setPortable(bool on);
    void closeAllSessions();
    void windowActive(bool active);
    void windowShown(bool shown);
    void userActed();
    void callScreenShown(bool shown);
    void setLanguage(const QString& code);
    void setLightTheme(bool on);
    void setCamera(const QString& id);
    void setScreenCapture(bool on);
    void chooseAudio(const QString& input, const QString& output);
    void quit();
};

}  // namespace bazarish::app
