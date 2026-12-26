// Bazarish project (c) 2026
#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QIcon>
#include <QImage>
#include <QMenu>
#include <QObject>
#include <QPointer>
#include <QSystemTrayIcon>

#include <optional>
#include <utility>

class QWindow;

namespace bazarish::app {

class AppController;

class TrayIcon : public QObject {
    Q_OBJECT
public:
    explicit TrayIcon(AppController& app, QObject* parent = nullptr);

    static bool available();

    void attachWindow(QWindow* window);
    void showNotice(const QString& accountId, const QString& peer, const QString& title,
        const QString& body);

signals:
    void quitRequested();

private slots:
    void noticeInvoked(uint id, const QString& action);
    void noticeClosed(uint id, uint reason);

private:
    void buildMenu();
    void refreshMenu();
    void refreshIcon();
    void openNotified();
    void showWindow();
    void toggleWindow();
    bool bodyReadsMarkup();
    QImage noticeImage(const QString& accountId, const QString& peer) const;

    AppController& app_;
    QSystemTrayIcon tray_;
    QMenu menu_;
    QList<QAction*> accountActions_;
    QAction* accountsEnd_ = nullptr;
    QAction* notificationsAction_ = nullptr;
    QString notifiedAccount_;
    QString notifiedPeer_;
    QIcon idleIcon_;
    QIcon unreadIcon_;
    bool showingUnread_ = false;
    QPointer<QWindow> window_;
    QElapsedTimer sinceInactive_;
    std::optional<bool> bodyReadsMarkup_;
    QHash<QString, uint> noticeOfChat_;
    QHash<uint, std::pair<QString, QString>> chatOfNotice_;
};

}  // namespace bazarish::app
