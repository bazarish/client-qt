// Bazarish project (c) 2026
#pragma once

#include "AccountEvents.hpp"

#include <QDataStream>
#include <QObject>
#include <QString>
#include <QVector>

namespace bazarish::app {

struct AccountListRow {
    QString id;
    QString name;
    QString fingerprint;
    bool encrypted = false;
    bool open = false;
    bool primary = false;
    bool otherPrimaries = false;
    bool serverless = false;
    bool rekeying = false;
};

struct AccountRow {
    QString id;
    QString name;
    QString fingerprint;
    bool open = false;
    bool active = false;
    bool online = false;
    bool connected = false;
    bool encrypted = false;
    bool primary = false;
    bool otherPrimaries = false;
    int unread = 0;
    QString activeFacade;
    bool serverless = false;
};

inline QDataStream& operator<<(QDataStream& out, const AccountListRow& row)
{
    return out << row.id << row.name << row.fingerprint << row.encrypted << row.open << row.primary
               << row.otherPrimaries << row.serverless << row.rekeying;
}

inline QDataStream& operator>>(QDataStream& in, AccountListRow& row)
{
    return in >> row.id >> row.name >> row.fingerprint >> row.encrypted >> row.open >> row.primary
        >> row.otherPrimaries >> row.serverless >> row.rekeying;
}

inline QDataStream& operator<<(QDataStream& out, const AccountRow& row)
{
    return out << row.id << row.name << row.fingerprint << row.open << row.active << row.online
               << row.connected << row.encrypted << row.primary << row.otherPrimaries
               << static_cast<qint32>(row.unread) << row.activeFacade << row.serverless;
}

inline QDataStream& operator>>(QDataStream& in, AccountRow& row)
{
    qint32 unread = 0;
    in >> row.id >> row.name >> row.fingerprint >> row.open >> row.active >> row.online
        >> row.connected >> row.encrypted >> row.primary >> row.otherPrimaries >> unread
        >> row.activeFacade >> row.serverless;
    row.unread = unread;
    return in;
}

inline constexpr Latch kAppLatches[] = {
    {"uiLock"},
    {"intruder"},
    {"settings"},
    {"storyFetching"},
    {"updateCheck"},
    {"update"},
    {"updateDownload"},
    {"accountList"},
    {"accounts"},
    {"activeChanged"},
    {"ringing"},
    {"call"},
    {"speakerOn"},
    {"pairing"},
    {"deleting"},
};

class AppEvents : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;

signals:
    void started();
    void closing();
    void accountList(const QVector<AccountListRow>& rows);
    void accounts(const QVector<AccountRow>& rows);
    void sessionStarted(const QString& id);
    void sessionEnded(const QString& id);
    void accountReady(const QString& id);
    void activeChanged(const QString& id);
    void needPassphrase(const QString& id, const QString& name);
    void unlockFailed(const QString& error);
    void accountUnlocked(const QString& id);
    void accountOpenFailed(const QString& error);
    void createFailed(const QString& error);
    void importRefused(const QString& kind);
    void accountDeleteFailed(const QString& id, const QString& error, bool profileNotOpened, bool leaving);
    void accountDeleteNeedsUnlock(const QString& id, const QString& name);
    void deleting(const QString& id);
    void pairing(const QString& status, double progress, bool needsCode, bool active);
    void pairingFinished(bool ok);
    void settings(bool notifications, bool notificationText, bool systemNotifications,
        bool backgroundTasks);
    void storyFetching(bool inBackground, bool wifiOnly);
    void updateCheck(bool on);
    // An empty version takes the notice away.
    void update(const QString& version, const QVariantMap& changelog, const QVariantList& packages,
        const QVariantMap& file);
    void updateDownload(const QVariantMap& row);
    void uiLock(bool enabled, bool locked, qint64 waitUntilMs, int autoLockSeconds,
        bool fingerprint, bool hidesAll, bool photo);
    void uiUnlockAnswer(bool unlocked);
    void intruderPhotoWanted();
    void intruder(int count, qint64 lastSeconds, const QByteArray& photo, qint64 photoSeconds);
    void ringing(const QString& account, const QString& peer, const QString& fingerprint,
        const QString& accountName);
    void ringLevel(double level);
    void call(bool live);
    void speakerOn(bool on);
    void portableChanged();
    void restartRequired(const QString& message);
    void opChanged(const OperationRow& row);
    void opRemoved(const QString& id);
};

}  // namespace bazarish::app
