// Bazarish project (c) 2026
#include "AndroidWindow.hpp"

#include "AppController.hpp"
#include "PostIfHeld.hpp"
#include "SessionController.hpp"

#include <QGuiApplication>
#include <QInputDevice>
#include <QJniEnvironment>
#include <QJniObject>
#include <QPointingDevice>
#include <QQuickItem>
#include <QStyleHints>
#include <QtCore/qcoreapplication_platform.h>

#pragma push_macro("emit")
#undef emit
#include <bazarish/Log.hpp>
#pragma pop_macro("emit")

#include <atomic>
#include <functional>
#include <iterator>
#include <mutex>
#include <stdexcept>

namespace bazarish::app {
namespace {

const char* const kWindow = "org/bazarish/client/Window";

std::atomic<AndroidWindow*> gWindow{nullptr};
std::atomic<AppController*> gApp{nullptr};
// Held from reading a target to posting to it, and while they are cleared.
std::mutex gHeldMutex;

template <typename Target>
void inWindowThread(const std::atomic<Target*>& held, std::function<void(Target&)> action)
{
    if (!postIfHeld(gHeldMutex, held, std::move(action))) {
        bazarish::log::warn("android: a call from Android did not reach the window");
    }
}

void conversationOpened(JNIEnv*, jclass, jstring account, jstring peer)
{
    const QString accountId = QJniObject(account).toString();
    const QString fingerprint = QJniObject(peer).toString();
    inWindowThread<AppController>(gApp, [accountId, fingerprint](AppController& app) {
        app.openConversationOf(accountId, fingerprint);
    });
}

void linkOpened(JNIEnv*, jclass, jstring link)
{
    const QString uri = QJniObject(link).toString();
    inWindowThread<AppController>(gApp, [uri](AppController& app) { app.openLink(uri); });
}

void callAnswered(JNIEnv*, jclass)
{
    inWindowThread<AppController>(gApp, [](AppController& app) { app.answerRinging(); });
}

void unlocked(JNIEnv*, jclass)
{
    inWindowThread<AppController>(gApp, [](AppController& app) { emit app.unlocked(); });
}

// A long press acts on the focused field, and Qt focuses one only on release.
void focusFieldsOnPress()
{
    for (const QInputDevice* const device : QInputDevice::devices()) {
        if (device->type() != QInputDevice::DeviceType::TouchScreen) {
            continue;
        }
        QObject::connect(static_cast<const QPointingDevice*>(device), &QPointingDevice::grabChanged,
            qApp, [](QObject* const grabber, const QPointingDevice::GrabTransition transition,
                      const QPointerEvent*, const QEventPoint& point) {
                auto* const item = qobject_cast<QQuickItem*>(grabber);
                if (transition != QPointingDevice::GrabExclusive
                    || point.state() != QEventPoint::State::Pressed || item == nullptr
                    || item->hasActiveFocus()
                    || !item->flags().testFlag(QQuickItem::ItemAcceptsInputMethod)
                    || item->property("readOnly").toBool()) {
                    return;
                }
                item->forceActiveFocus(Qt::MouseFocusReason);
            });
    }
}

void picturesPicked(JNIEnv* env, jclass, jobjectArray picked)
{
    QStringList uris;
    const jsize count = env->GetArrayLength(picked);
    for (jsize i = 0; i < count; ++i) {
        uris << QJniObject::fromLocalRef(env->GetObjectArrayElement(picked, i)).toString();
    }
    inWindowThread<AppController>(gApp, [uris](AppController& app) {
        app.takePicked(uris);
    });
}

void avatarPicked(JNIEnv*, jclass, jstring uri)
{
    const QString picked = QJniObject(uri).toString();
    inWindowThread<AppController>(gApp, [picked](AppController& app) {
        app.takeAvatarPick(picked);
    });
}

void fingerprintAnswered(JNIEnv*, jclass, jboolean ok)
{
    inWindowThread<AppController>(gApp, [ok](AppController& app) { app.fingerprintDone(ok); });
}

void ownerConfirmed(JNIEnv*, jclass, jboolean ok)
{
    inWindowThread<AppController>(gApp, [ok](AppController& app) { app.ownerDone(ok); });
}

void resumedChanged(JNIEnv*, jclass, jboolean on)
{
    inWindowThread<AppController>(gApp, [on](AppController& app) { app.setInFront(on); });
}

void focusChanged(JNIEnv*, jclass, jboolean on)
{
    inWindowThread<AppController>(gApp, [on](AppController& app) { app.setWindowFocused(on); });
}

void keyboardCovers(JNIEnv*, jclass, jint pixels)
{
    inWindowThread<AppController>(gApp, [pixels](AppController& app) {
        app.setKeyboardInset(pixels / qGuiApp->devicePixelRatio());
    });
}

void hardwareKeyboardChanged(JNIEnv*, jclass, jboolean on)
{
    inWindowThread<AppController>(gApp, [on](AppController& app) { app.setHardwareKeyboard(on); });
}

void coreAnswered(JNIEnv*, jclass)
{
    inWindowThread<AndroidWindow>(gWindow, [](AndroidWindow& window) {
        emit window.coreListening();
    });
}

void coreGaveUp(JNIEnv*, jclass, const jstring why)
{
    const QString text = QJniObject(why).toString();
    inWindowThread<AndroidWindow>(gWindow, [text](AndroidWindow& window) { emit window.coreRefused(text); });
}

}  // namespace

AndroidWindow::AndroidWindow(AppController& app, QObject* const parent)
    : QObject(parent)
    , app_(app)
{
    const JNINativeMethod natives[] = {
        {"conversationOpened", "(Ljava/lang/String;Ljava/lang/String;)V",
            reinterpret_cast<void*>(conversationOpened)},
        {"callAnswered", "()V", reinterpret_cast<void*>(callAnswered)},
        {"linkOpened", "(Ljava/lang/String;)V", reinterpret_cast<void*>(linkOpened)},
        {"unlocked", "()V", reinterpret_cast<void*>(unlocked)},
        {"coreListening", "()V", reinterpret_cast<void*>(coreAnswered)},
        {"coreRefused", "(Ljava/lang/String;)V", reinterpret_cast<void*>(coreGaveUp)},
        {"keyboardCovers", "(I)V", reinterpret_cast<void*>(keyboardCovers)},
        {"picturesPicked", "([Ljava/lang/String;)V", reinterpret_cast<void*>(picturesPicked)},
        {"avatarPicked", "(Ljava/lang/String;)V", reinterpret_cast<void*>(avatarPicked)},
        {"fingerprintAnswered", "(Z)V", reinterpret_cast<void*>(fingerprintAnswered)},
        {"ownerConfirmed", "(Z)V", reinterpret_cast<void*>(ownerConfirmed)},
        {"resumedChanged", "(Z)V", reinterpret_cast<void*>(resumedChanged)},
        {"focusChanged", "(Z)V", reinterpret_cast<void*>(focusChanged)},
        {"hardwareKeyboardChanged", "(Z)V", reinterpret_cast<void*>(hardwareKeyboardChanged)},
    };
    QJniEnvironment env;
    if (!env.registerNativeMethods(kWindow, natives, static_cast<int>(std::size(natives)))) {
        throw std::runtime_error("the Android window did not take its native methods");
    }
    {
        const std::lock_guard<std::mutex> lock(gHeldMutex);
        gApp.store(&app);
        gWindow.store(this);
    }
    QJniObject::callStaticMethod<void>(kWindow, "nativesRegistered", "()V");
    app_.setInFront(QJniObject::callStaticMethod<jboolean>(kWindow, "resumed", "()Z"));
    app_.setWindowFocused(QJniObject::callStaticMethod<jboolean>(kWindow, "focused", "()Z"));

    QJniObject::callStaticMethod<void>(kWindow, "followKeyboard", "()V");
    // Android's touch-and-hold delay, which its accessibility settings change; Qt keeps 800 ms.
    const jint longPressMs = QJniObject::callStaticMethod<jint>(
        "android/view/ViewConfiguration", "getLongPressTimeout", "()I");
    if (longPressMs <= 0) {
        throw std::runtime_error("Android gave no long-press delay");
    }
    QGuiApplication::styleHints()->setMousePressAndHoldInterval(longPressMs);
    focusFieldsOnPress();
    takeHeld();

    connect(&app_, &AppController::ringingChanged, this, &AndroidWindow::followCall);
    connect(&app_, &AppController::callLiveChanged, this, &AndroidWindow::followCall);
    const auto clearSeen = [this]() {
        if (app_.inFront() && !app_.uiLocked()) {
            QJniObject::callStaticMethod<void>(kWindow, "clearMessages", "()V");
        }
    };
    connect(&app_, &AppController::inFrontChanged, this, clearSeen);
    connect(&app_, &AppController::uiLockChanged, this, clearSeen);
    connect(&app_, &AppController::uiLockChanged, this,
        [this]() { hideRecents(app_.uiLockEnabled()); });
    connect(&app_, &AppController::sessionChanged, this, &AndroidWindow::followShownChat);
    connect(&app_, &AppController::sessionChanged, this, [this]() {
        if (app_.session() == nullptr
            && !QJniObject::callStaticMethod<jboolean>(kWindow, "forgetCopiedPictures", "()Z")) {
            bazarish::log::warn("android: a copied picture was not removed");
        }
    });
}

AndroidWindow::~AndroidWindow()
{
    const std::lock_guard<std::mutex> lock(gHeldMutex);
    gApp.store(nullptr);
    gWindow.store(nullptr);
}

void AndroidWindow::startCore()
{
    QJniObject::callStaticMethod<void>(kWindow, "startCore", "()V");
}

bool AndroidWindow::backgroundRestricted()
{
    return QJniObject::callStaticMethod<jboolean>(kWindow, "backgroundRestricted", "()Z");
}

bool AndroidWindow::clipboardOffers(const bool pictures)
{
    return QJniObject::callStaticMethod<jboolean>(
        kWindow, "clipboardOffers", "(Z)Z", static_cast<jboolean>(pictures));
}

bool AndroidWindow::clipboardHasPicture()
{
    return QJniObject::callStaticMethod<jboolean>(kWindow, "clipboardHasPicture", "()Z");
}

bool AndroidWindow::copyPicture(const QByteArray& bytes, const QString& suffix)
{
    QJniEnvironment env;
    const jbyteArray array = env->NewByteArray(static_cast<jsize>(bytes.size()));
    if (array == nullptr) {
        return false;
    }
    env->SetByteArrayRegion(array, 0, static_cast<jsize>(bytes.size()),
        reinterpret_cast<const jbyte*>(bytes.constData()));
    const QJniObject held = QJniObject::fromLocalRef(array);
    return QJniObject::callStaticMethod<jboolean>(kWindow, "copyPicture",
        "([BLjava/lang/String;)Z", held.object<jbyteArray>(),
        QJniObject::fromString(suffix).object<jstring>());
}

QString AndroidWindow::clipboardPicture()
{
    return QJniObject::callStaticObjectMethod<jstring>(kWindow, "clipboardPicture").toString();
}

void AndroidWindow::holdFeedback()
{
    QJniObject::callStaticMethod<void>(kWindow, "holdFeedback", "()V");
}

void AndroidWindow::tapFeedback()
{
    QJniObject::callStaticMethod<void>(kWindow, "tapFeedback", "()V");
}

bool AndroidWindow::fullScreenCallsRestricted()
{
    return QJniObject::callStaticMethod<jboolean>(kWindow, "fullScreenCallsRestricted", "()Z");
}

void AndroidWindow::openFullScreenCallsSettings()
{
    QJniObject::callStaticMethod<void>(kWindow, "openFullScreenCallsSettings", "()V");
}

bool AndroidWindow::linksHandled()
{
    return QJniObject::callStaticMethod<jboolean>(kWindow, "linksHandled", "()Z");
}

void AndroidWindow::askNotifications()
{
    QJniObject::callStaticMethod<void>(kWindow, "askNotifications", "()V");
}

void AndroidWindow::openLinkSettings()
{
    QJniObject::callStaticMethod<void>(kWindow, "openLinkSettings", "()V");
}

void AndroidWindow::openBackgroundSettings()
{
    QJniObject::callStaticMethod<void>(kWindow, "openBackgroundSettings", "()V");
}

bool AndroidWindow::canPickPictures()
{
    return QJniObject::callStaticMethod<jboolean>(kWindow, "canPickPictures", "()Z");
}

void AndroidWindow::pickPictures(const bool several)
{
    QJniObject::callStaticMethod<void>(kWindow, "pickPictures", "(Z)V", static_cast<jboolean>(several));
}

void AndroidWindow::pickAvatar()
{
    QJniObject::callStaticMethod<void>(kWindow, "pickAvatar", "()V");
}

void AndroidWindow::moveToBackground()
{
    QJniObject activity = QNativeInterface::QAndroidApplication::context();
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([activity]() {
        if (!activity.callMethod<jboolean>("moveTaskToBack", "(Z)Z", jboolean(true))) {
            bazarish::log::warn("android: the task did not move to the background");
        }
    });
}

void AndroidWindow::dismissKeyguard()
{
    QJniObject::callStaticMethod<void>(kWindow, "dismissKeyguard", "()V");
}

void AndroidWindow::paintSystemBars(const bool light, const QColor& color)
{
    QJniObject::callStaticMethod<void>(kWindow, "paintSystemBars", "(ZI)V", jboolean(light),
        static_cast<jint>(color.rgba()));
}

void AndroidWindow::allowScreenCapture(const bool on)
{
    QJniObject::callStaticMethod<void>(kWindow, "allowScreenCapture", "(Z)V", jboolean(on));
}

void AndroidWindow::hideRecents(const bool on)
{
    QJniObject::callStaticMethod<void>(kWindow, "hideRecents", "(Z)V", jboolean(on));
}

bool AndroidWindow::fingerprintReady()
{
    return QJniObject::callStaticMethod<jboolean>(kWindow, "fingerprintReady", "()Z");
}

void AndroidWindow::askFingerprint(const QString& title, const QString& usePassword)
{
    QJniObject::callStaticMethod<void>(kWindow, "askFingerprint",
        "(Ljava/lang/String;Ljava/lang/String;)V", QJniObject::fromString(title).object<jstring>(),
        QJniObject::fromString(usePassword).object<jstring>());
}

bool AndroidWindow::confirmOwner(const QString& title)
{
    return QJniObject::callStaticMethod<jboolean>(kWindow, "confirmOwner",
        "(Ljava/lang/String;)Z", QJniObject::fromString(title).object<jstring>());
}

int AndroidWindow::gestureEdgeLeft()
{
    return QJniObject::callStaticMethod<jint>(kWindow, "gestureEdgeLeft", "()I");
}

int AndroidWindow::gestureEdgeRight()
{
    return QJniObject::callStaticMethod<jint>(kWindow, "gestureEdgeRight", "()I");
}

void AndroidWindow::followCall()
{
    const bool overLock = !app_.ringingPeer().isEmpty() || app_.callLive();
    if (overLock_ == overLock) {
        return;
    }
    overLock_ = overLock;
    QJniObject::callStaticMethod<void>(kWindow, "overLockScreen", "(Z)V", jboolean(overLock));
}

void AndroidWindow::followShownChat()
{
    const auto* const session = qobject_cast<SessionController*>(app_.session());
    if (session != nullptr) {
        connect(session, &SessionController::activePeerChanged, this, &AndroidWindow::followShownChat,
            Qt::UniqueConnection);
    }
    const QJniObject account = QJniObject::fromString(session != nullptr ? session->accountId() : QString());
    const QJniObject peer = QJniObject::fromString(session != nullptr ? session->activePeer() : QString());
    QJniObject::callStaticMethod<void>(kWindow, "conversationShown", "(Ljava/lang/String;Ljava/lang/String;)V",
        account.object<jstring>(), peer.object<jstring>());
}

void AndroidWindow::takeHeld()
{
    const QJniObject held = QJniObject::callStaticObjectMethod(
        kWindow, "takeHeldConversation", "()[Ljava/lang/String;");
    QJniEnvironment env;
    const auto list = static_cast<jobjectArray>(held.object());
    constexpr jsize kAccountAndPeer = 2;
    if (env->GetArrayLength(list) == kAccountAndPeer) {
        const QString accountId
            = QJniObject::fromLocalRef(env->GetObjectArrayElement(list, 0)).toString();
        const QString peer
            = QJniObject::fromLocalRef(env->GetObjectArrayElement(list, 1)).toString();
        app_.openConversationOf(accountId, peer);
    }
    const QString link = QJniObject::callStaticObjectMethod(
        kWindow, "takeHeldLink", "()Ljava/lang/String;").toString();
    if (!link.isEmpty()) {
        app_.openLink(link);
    }
    if (QJniObject::callStaticMethod<jboolean>(kWindow, "takeHeldAnswer", "()Z")) {
        app_.answerRinging();
    }
}

}  // namespace bazarish::app
