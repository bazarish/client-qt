// Bazarish project (c) 2026
#pragma once

#include <QObject>
#include <QString>

#include <optional>

namespace bazarish::app {

class CoreHost;
class Notifier;
class Translations;

class AndroidShade : public QObject {
    Q_OBJECT
public:
    AndroidShade(CoreHost& core, Notifier& notifier, Translations& translations,
        QObject* parent = nullptr);
    ~AndroidShade() override;

    // Android drops a native process's stderr, which is where the app's log goes.
    static void routeStderrToLogcat();
    static void startRinging();
    static void stopRinging();
    static void listening();
    static void refuse(const QString& why);
    static void windowArrived();
    static void leaveIfAlone();
    static void buzzForMessage();

    void stop();

private:
    void show();
    QString presenceLine() const;
    void notifyMessage(const QString& accountId, const QString& peer, const QString& title,
        const QString& body, bool reaction);
    void clearMessage(const QString& accountId, const QString& peer);
    void followRinging();
    void followAwakeNeed();

    CoreHost& core_;
    QString line_;
    bool callShown_ = false;
    bool talking_ = false;
    std::optional<bool> awakeNeeded_;
};

}  // namespace bazarish::app
