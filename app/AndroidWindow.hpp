// Bazarish project (c) 2026
#pragma once

#include <QColor>
#include <QObject>

#include <optional>

namespace bazarish::app {

class AppController;

class AndroidWindow : public QObject {
    Q_OBJECT
public:
    explicit AndroidWindow(AppController& app, QObject* parent = nullptr);
    ~AndroidWindow() override;

    static void startCore();
    static bool backgroundRestricted();
    static void openBackgroundSettings();
    static bool fullScreenCallsRestricted();
    static bool clipboardOffers(bool pictures);
    static bool clipboardHasPicture();
    static bool copyPicture(const QByteArray& bytes, const QString& suffix);
    static QString clipboardPicture();
    static void holdFeedback();
    static void tapFeedback();
    static void openFullScreenCallsSettings();
    static bool linksHandled();
    static void openLinkSettings();
    static void askNotifications();
    static bool canPickPictures();
    static void pickPictures(bool several);
    static void pickAvatar();
    static void moveToBackground();
    static void dismissKeyguard();
    static void paintSystemBars(bool light, const QColor& color);
    static void allowScreenCapture(bool on);
    static void hideRecents(bool on);
    static bool fingerprintReady();
    static void askFingerprint(const QString& title, const QString& usePassword);
    static bool confirmOwner(const QString& title);
    static int gestureEdgeLeft();
    static int gestureEdgeRight();

signals:
    void coreListening();
    void coreRefused(const QString& why);

private:
    void followCall();
    void followShownChat();
    void takeHeld();

    AppController& app_;
    std::optional<bool> overLock_;
};

}  // namespace bazarish::app
