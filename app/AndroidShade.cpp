// Bazarish project (c) 2026
#include "AndroidShade.hpp"

#include "AndroidCallAudio.hpp"
#include "AvatarStore.hpp"
#include "CoreHost.hpp"
#include "Identicon.hpp"
#include "Notifier.hpp"
#include "PostIfHeld.hpp"
#include "Translations.hpp"

#include <QBuffer>
#include <QImage>
#include <QJniEnvironment>
#include <QJniObject>
#include <QtCore/qcoreapplication_platform.h>

#pragma push_macro("emit")
#undef emit
#include <bazarish/DeviceSleep.hpp>
#include <bazarish/I2p.hpp>
#include <bazarish/Log.hpp>
#pragma pop_macro("emit")

#include <android/log.h>
#include <unistd.h>

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <iterator>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>

namespace bazarish::app {
namespace {

constexpr int kAvatarSide = 192;

QByteArray avatarPng(const QString& fingerprint, const QByteArray& stored)
{
    const QImage picture = circled(avatarImage(fingerprint, AvatarStore::decode(stored), kAvatarSide));
    QByteArray png;
    QBuffer buffer(&png);
    if (!buffer.open(QIODevice::WriteOnly)) {
        throw std::runtime_error("the avatar buffer could not be opened");
    }
    if (!picture.save(&buffer, "PNG")) {
        throw std::runtime_error("the avatar could not be encoded");
    }
    return png;
}

const char* const kShade = "org/bazarish/client/Shade";
const char* const kSlumber = "org/bazarish/client/Slumber";
const char* const kLogTag = "bazarish";
constexpr int kLogChunkBytes = 1024;
constexpr std::chrono::seconds kStirAtMostEvery{1};

std::atomic<CoreHost*> gCore{nullptr};
// Held from reading gCore to posting to it, and while it is cleared.
std::mutex gCoreMutex;

QJniObject javaString(const QString& text)
{
    return QJniObject::fromString(text);
}

void inCoreThread(std::function<void(CoreHost&)> action)
{
    if (!postIfHeld(gCoreMutex, gCore, std::move(action))) {
        bazarish::log::warn("android: a button pressed in the shade did not reach the core");
    }
}

void callDeclined(JNIEnv*, jclass)
{
    inCoreThread([](CoreHost& core) { core.declineRinging(); });
}

void markRead(JNIEnv*, jclass, const jstring account, const jstring peer)
{
    const QString accountId = QJniObject(account).toString();
    const QString fingerprint = QJniObject(peer).toString();
    inCoreThread([accountId, fingerprint](CoreHost& core) {
        core.markChatRead(accountId, fingerprint);
    });
}

void networkChanged(JNIEnv*, jclass)
{
    inCoreThread([](CoreHost& core) { core.networkChanged(); });
}

void networkLost(JNIEnv*, jclass)
{
    inCoreThread([](CoreHost& core) { core.networkLost(); });
}

void screenChanged(JNIEnv*, jclass, const jboolean on)
{
    inCoreThread([on](CoreHost& core) { core.screenChanged(on == JNI_TRUE); });
}

void deviceWoke(JNIEnv*, jclass)
{
    inCoreThread([](CoreHost& core) { core.deviceWoke(); });
}

void stirDevice()
{
    using Clock = device::SleepProofClock;
    static std::atomic<Clock::rep> last{0};
    const Clock::rep now = Clock::now().time_since_epoch().count();
    Clock::rep before = last.load();
    if (now - before < Clock::duration(kStirAtMostEvery).count()
        || !last.compare_exchange_strong(before, now)) {
        return;
    }
    QJniObject::callStaticMethod<void>(kSlumber, "stir", "()V");
}

void wakeDeviceAt(const device::SleepProofClock::time_point at)
{
    const auto elapsed = std::chrono::ceil<std::chrono::milliseconds>(at.time_since_epoch());
    QJniObject::callStaticMethod<void>(kSlumber, "wakeAt", "(J)V", static_cast<jlong>(elapsed.count()));
}

void startedAlone(JNIEnv*, jclass)
{
    inCoreThread([](CoreHost& core) { core.checkIdle(); });
}

}  // namespace

AndroidShade::AndroidShade(CoreHost& core, Notifier& notifier, Translations& translations,
    QObject* const parent)
    : QObject(parent)
    , core_(core)
{
    const JNINativeMethod natives[] = {
        {"callDeclined", "()V", reinterpret_cast<void*>(callDeclined)},
        {"markRead", "(Ljava/lang/String;Ljava/lang/String;)V", reinterpret_cast<void*>(markRead)},
        {"networkChanged", "()V", reinterpret_cast<void*>(networkChanged)},
        {"networkLost", "()V", reinterpret_cast<void*>(networkLost)},
        {"screenChanged", "(Z)V", reinterpret_cast<void*>(screenChanged)},
        {"startedAlone", "()V", reinterpret_cast<void*>(startedAlone)},
    };
    QJniEnvironment env;
    if (!env.registerNativeMethods(kShade, natives, static_cast<int>(std::size(natives)))) {
        throw std::runtime_error("the Android shade did not take its native methods");
    }
    const JNINativeMethod slumber[] = {{"woke", "()V", reinterpret_cast<void*>(deviceWoke)}};
    if (!env.registerNativeMethods(kSlumber, slumber, static_cast<int>(std::size(slumber)))) {
        throw std::runtime_error("the Android alarm did not take its native method");
    }
    {
        const std::lock_guard<std::mutex> lock(gCoreMutex);
        gCore.store(&core);
    }
    QJniObject::callStaticMethod<void>(kShade, "nativesRegistered", "()V");

    device::setSleepHooks({stirDevice, wakeDeviceAt});
    // Whatever began to wait before there were hooks asks for its alarm now.
    core_.deviceWoke();
    connect(&core_, &CoreHost::awakeNeedChanged, this, &AndroidShade::followAwakeNeed);
    followAwakeNeed();

    line_ = presenceLine();
    show();
    // A call notice left by a process that is gone belongs to a call that is gone.
    QJniObject::callStaticMethod<void>(kShade, "cancelCall", "()V");

    connect(&notifier, &Notifier::announced, this, &AndroidShade::notifyMessage);
    connect(&notifier, &Notifier::arrivedInSight, this, &AndroidShade::buzzForMessage);
    connect(&core_, &CoreHost::chatAllRead, this, &AndroidShade::clearMessage);
    connect(&core_, &CoreHost::accountsChanged, this, [this]() {
        const QString line = presenceLine();
        if (line != line_) {
            line_ = line;
            show();
        }
    });
    connect(&translations, &Translations::languageChanged, this, &AndroidShade::show);
    connect(&core_, &CoreHost::systemNotificationsChanged, this, &AndroidShade::show);
    connect(&core_, &CoreHost::ringingChanged, this, &AndroidShade::followRinging);
    connect(&core_, &CoreHost::callLiveChanged, this, &AndroidShade::followRinging);
    connect(&core_, &CoreHost::speakerOnChanged, this, &AndroidShade::followRinging);
    connect(&core_, &CoreHost::windowActiveChanged, this, &AndroidShade::followRinging);
}

AndroidShade::~AndroidShade()
{
    const std::lock_guard<std::mutex> lock(gCoreMutex);
    gCore.store(nullptr);
}

void AndroidShade::routeStderrToLogcat()
{
    std::array<int, 2> ends{-1, -1};
    if (pipe(ends.data()) != 0 || dup2(ends[1], STDERR_FILENO) < 0) {
        throw std::runtime_error("stderr could not be turned towards logcat");
    }
    close(ends[1]);
    std::setvbuf(stderr, nullptr, _IOLBF, 0);
    // Not a FILE: fgets holds its lock while it waits, and fflush(nullptr) at exit waits for it.
    std::thread([reading = ends[0]]() {
        std::string pending;
        std::array<char, kLogChunkBytes> chunk{};
        ssize_t got = 0;
        while ((got = read(reading, chunk.data(), chunk.size())) > 0) {
            pending.append(chunk.data(), static_cast<std::size_t>(got));
            std::size_t end = 0;
            while ((end = pending.find('\n')) != std::string::npos) {
                __android_log_write(ANDROID_LOG_INFO, kLogTag, pending.substr(0, end).c_str());
                pending.erase(0, end + 1);
            }
        }
    }).detach();
}

void AndroidShade::followAwakeNeed()
{
    const bool needed = core_.needsAwake();
    if (awakeNeeded_ == needed) {
        return;
    }
    awakeNeeded_ = needed;
    bazarish::log::info("android: the device {}", needed ? "stays awake" : "may sleep");
    QJniObject::callStaticMethod<void>(kSlumber, "stayAwake", "(Z)V", static_cast<jboolean>(needed));
}

void AndroidShade::startRinging()
{
    QJniObject::callStaticMethod<void>(kShade, "startRinging", "()V");
}

void AndroidShade::stopRinging()
{
    QJniObject::callStaticMethod<void>(kShade, "stopRinging", "()V");
}

void AndroidShade::buzzForMessage()
{
    QJniObject::callStaticMethod<void>(kShade, "buzzForMessage", "()V");
}

void AndroidShade::listening()
{
    QJniObject::callStaticMethod<void>(kShade, "listening", "()V");
}

void AndroidShade::refuse(const QString& why)
{
    QJniObject::callStaticMethod<void>(
        kShade, "refuse", "(Ljava/lang/String;)V", javaString(why).object<jstring>());
}

void AndroidShade::windowArrived()
{
    QJniObject::callStaticMethod<void>(kShade, "windowArrived", "()V");
}

void AndroidShade::leaveIfAlone()
{
    QJniObject::callStaticMethod<void>(kShade, "leaveIfAlone", "()V");
}

void AndroidShade::stop()
{
    QJniObject::callStaticMethod<void>(kShade, "stop", "()V");
}

QString AndroidShade::presenceLine() const
{
    int unread = 0;
    int connected = 0;
    bool connecting = false;
    const QVector<AccountRow> accounts = core_.accountStatuses();
    for (const AccountRow& account : accounts) {
        unread += account.unread;
        const bool on = account.open && account.online;
        connected += on && account.connected ? 1 : 0;
        connecting = connecting || (on && !account.connected);
    }
    if (unread > 0) {
        return tr("Unread: %1").arg(unread);
    }
    if (connected > 0 && connected == accounts.size()) {
        return tr("Connected");
    }
    if (connected > 0) {
        return tr("Connected (%1 of %2)").arg(connected).arg(accounts.size());
    }
    if (!connecting) {
        return tr("Disconnected");
    }
    return i2p::transportState() == i2p::TransportState::eNoNetwork ? tr("No network")
                                                                    : tr("Connecting...");
}

void AndroidShade::show()
{
    const QJniObject presence = javaString(tr("Background work"));
    const QJniObject messages = javaString(tr("Messages"));
    const QJniObject reactions = javaString(tr("Reactions"));
    const QJniObject calls = javaString(tr("Calls"));
    const QJniObject line = javaString(line_);
    QJniObject::callStaticMethod<void>(kShade, "show",
        "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;"
        "Ljava/lang/String;Z)V",
        presence.object<jstring>(), messages.object<jstring>(), reactions.object<jstring>(),
        calls.object<jstring>(), line.object<jstring>(),
        static_cast<jboolean>(core_.systemNotifications()));
}

void AndroidShade::notifyMessage(const QString& accountId, const QString& peer,
    const QString& title, const QString& body, const bool reaction)
{
    const QJniObject account = javaString(accountId);
    const QJniObject fingerprint = javaString(peer);
    const QJniObject heading = javaString(title);
    const QJniObject text = javaString(body);
    const QJniObject markRead = javaString(tr("Mark as read"));
    const QJniObject onLockScreen = javaString(reaction ? tr("New reaction") : tr("New message"));
    QByteArray stored;
    QString ownName;
    const QByteArray png
        = core_.showsAvatar(accountId, peer, stored, ownName) ? avatarPng(peer, stored) : QByteArray();
    const QJniObject self = javaString(ownName);
    QJniEnvironment env;
    const jbyteArray picture = env->NewByteArray(static_cast<jsize>(png.size()));
    env->SetByteArrayRegion(
        picture, 0, static_cast<jsize>(png.size()), reinterpret_cast<const jbyte*>(png.constData()));
    QJniObject::callStaticMethod<void>(kShade, "notifyMessage",
        "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Z"
        "Ljava/lang/String;Ljava/lang/String;[BLjava/lang/String;)V",
        account.object<jstring>(), fingerprint.object<jstring>(), heading.object<jstring>(),
        text.object<jstring>(), static_cast<jboolean>(reaction), markRead.object<jstring>(),
        onLockScreen.object<jstring>(), picture, self.object<jstring>());
    env->DeleteLocalRef(picture);
}

void AndroidShade::clearMessage(const QString& accountId, const QString& peer)
{
    const QJniObject account = javaString(accountId);
    const QJniObject fingerprint = javaString(peer);
    QJniObject::callStaticMethod<void>(kShade, "clearMessage",
        "(Ljava/lang/String;Ljava/lang/String;)V", account.object<jstring>(),
        fingerprint.object<jstring>());
}

void AndroidShade::followRinging()
{
    const bool ringing = !core_.ringingPeer().isEmpty();
    if (core_.callTalking() != talking_) {
        talking_ = core_.callTalking();
        QJniObject::callStaticMethod<void>(kShade, "callTalking", "(Z)V", jboolean(talking_));
    }
    AndroidCallAudio::holdNearEar(talking_ && !core_.speakerOn());
    AndroidCallAudio::holdRadioAwake(core_.callLive());
    if (ringing && !callShown_ && !core_.windowActive()) {
        const QJniObject account = javaString(core_.ringingAccount());
        const QJniObject fingerprint = javaString(core_.ringingPeerFingerprint());
        const QJniObject heading = javaString(core_.ringingPeer());
        const QJniObject text = javaString(tr("Incoming audio call"));
        const QByteArray png = avatarPng(core_.ringingPeerFingerprint(), core_.ringingAvatar());
        QJniEnvironment env;
        const jbyteArray picture = env->NewByteArray(static_cast<jsize>(png.size()));
        env->SetByteArrayRegion(picture, 0, static_cast<jsize>(png.size()),
            reinterpret_cast<const jbyte*>(png.constData()));
        QJniObject::callStaticMethod<void>(kShade, "notifyCall",
            "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;[B)V",
            account.object<jstring>(), fingerprint.object<jstring>(), heading.object<jstring>(),
            text.object<jstring>(), picture);
        env->DeleteLocalRef(picture);
        callShown_ = true;
    } else if (!ringing && callShown_) {
        QJniObject::callStaticMethod<void>(kShade, "cancelCall", "()V");
        callShown_ = false;
    }
}

}  // namespace bazarish::app
