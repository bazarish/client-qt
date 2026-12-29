// Bazarish project (c) 2026
#include "CoreHost.hpp"
#include "VideoConversion.hpp"
#include "Background.hpp"

#include "AccountKey.hpp"
#include "AppSettings.hpp"
#include "AudioRoute.hpp"
#include "CoreAccount.hpp"
#include "DataMove.hpp"
#include "DevicePairing.hpp"
#include "Documents.hpp"
#include "I2pRouter.hpp"
#include "LinkFailureText.hpp"
#include "PathText.hpp"
#include "Wire.hpp"
#ifdef Q_OS_ANDROID
#include "AndroidCallAudio.hpp"
#endif

#include <bazarish/I2p.hpp>
#include <bazarish/Links.hpp>
#include <bazarish/PathText.hpp>
#include <bazarish/PrivateFile.hpp>

#pragma push_macro("emit")
#undef emit
#include <bazarish/Log.hpp>
#pragma pop_macro("emit")

#include <QDateTime>
#include <QMetaType>
#include <QNetworkInformation>
#include <QStringList>

#include <openssl/crypto.h>

#include <algorithm>
#include <chrono>
#include <exception>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

namespace bazarish::app {

namespace {

constexpr qint64 kClockGrainMs = 1;
constexpr char kUpdatesFolder[] = "updates";

const QString kAppScope = QStringLiteral("app");
const QString kRestoreOperation = QStringLiteral("restore");
const QString kPassphraseOperation = QStringLiteral("passphrase");
constexpr qsizetype kNotificationTextChars = 200;
constexpr qsizetype kReactionTargetChars = 100;

class PinDigits {
public:
    explicit PinDigits(const QString& pin)
        : digits_(pin.toStdString())
    {
    }
    PinDigits(const PinDigits&) = delete;
    PinDigits& operator=(const PinDigits&) = delete;
    ~PinDigits() { OPENSSL_cleanse(digits_.data(), digits_.size()); }

    const std::string& text() const { return digits_; }

private:
    std::string digits_;
};

QString shortened(const QString& text, const qsizetype limit)
{
    if (text.size() <= limit) {
        return text;
    }
    qsizetype cut = limit;
    // A cut between the halves of a surrogate pair would leave half a character.
    if (text.at(cut - 1).isHighSurrogate()) {
        --cut;
    }
    return text.left(cut) + QStringLiteral("...");
}

const int kAccountListMetaType
    = qRegisterMetaType<QVector<AccountListRow>>("QVector<AccountListRow>");
const int kAccountRowsMetaType = qRegisterMetaType<QVector<AccountRow>>("QVector<AccountRow>");
const int kOperationRowMetaType = qRegisterMetaType<OperationRow>("OperationRow");

bool underTempDirectory(const std::filesystem::path& path)
{
    std::error_code error;
    const std::filesystem::path temp
        = std::filesystem::weakly_canonical(std::filesystem::temp_directory_path(), error);
    const std::filesystem::path candidate = std::filesystem::weakly_canonical(path, error);
    if (error) {
        return false;
    }
    const auto mismatch = std::mismatch(temp.begin(), temp.end(), candidate.begin(),
        candidate.end());
    return mismatch.first == temp.end();
}

bool directoryIsWritable(const std::filesystem::path& directory)
{
    std::error_code error;
    std::filesystem::create_directories(directory, error);
    const std::filesystem::path probe = directory / ".bazarish-write-test";
    std::ofstream out(probe);
    const bool ok = out.is_open() && (out << "x").good();
    out.close();
    std::filesystem::remove(probe, error);
    return ok;
}

constexpr const char* kPortableMarkerText
    = "bazarish keeps its data in bazarish_data beside this file\n";

void writePortableMarker()
{
    const std::filesystem::path marker = client::AccountManager::portableMarker();
    try {
        writeFileAtomic(marker, kPortableMarkerText);
    } catch (const std::exception&) {
        // The directory sync can fail after the rename put the marker in place.
        if (std::filesystem::remove(marker)) {
            bazarish::log::warn("portable marker written but not synced, removed again");
        }
        throw;
    }
}

QString keptAccountName(const QVector<AccountListRow>& rows, const QString& id)
{
    for (const AccountListRow& row : rows) {
        if (row.id == id && !row.name.isEmpty()) {
            return row.name;
        }
    }
    return id;
}

}  // namespace

CoreHost::CoreHost(QObject* const parent)
    : QObject(parent)
    , manager_(std::make_unique<client::AccountManager>(accountsRoot()))
    , uiLock_(AppSettings::instance().uiLockPin())
    , intruder_(appRoot())
    , updateDownload_(std::make_unique<UpdateDownload>(appRoot() / kUpdatesFolder))
{
    updateDownload_->moveToThread(&updateThread_);
    updateThread_.start();
    autoLock_.setSingleShot(true);
    connect(&autoLock_, &QTimer::timeout, this, [this]() {
        bazarish::log::info("app lock: the window stayed inactive, locking");
        lockUi();
    });
    manager_->discardInterruptedImports();
    clearConvertedCopies();
    connect(&ringtone_, &Ringtone::levelChanged, &events_, &AppEvents::ringLevel);
    connect(&i2p_, &I2pService::tunnelsNeedRebuild, this, &CoreHost::rebuildI2pLinks);
    connect(&log_, &OperationLog::changed, &events_, &AppEvents::opChanged);
    connect(&log_, &OperationLog::removed, &events_, &AppEvents::opRemoved);
    connect(&log_, &OperationLog::changed, this, &CoreHost::followWork);
    connect(&log_, &OperationLog::removed, this, &CoreHost::followWork);
    connect(this, &CoreHost::callLiveChanged, this, &CoreHost::followWork);
    connect(&i2p_, &I2pService::transportChosen, this, &CoreHost::followWork);

    connect(&commands_, &AppCommands::openAccount, this, &CoreHost::openAccount);
    connect(&commands_, &AppCommands::switchTo, this, &CoreHost::switchTo);
    connect(&commands_, &AppCommands::setOnline, this, &CoreHost::setOnline);
    connect(&commands_, &AppCommands::createAccount, this, &CoreHost::createAccount);
    connect(&commands_, &AppCommands::importAccount, this, &CoreHost::importAccount);
    connect(&commands_, &AppCommands::startPairing, this, &CoreHost::startPairing);
    connect(&commands_, &AppCommands::submitPairCode, this, &CoreHost::submitPairCode);
    connect(&commands_, &AppCommands::cancelPairing, this, &CoreHost::cancelPairing);
    connect(&commands_, &AppCommands::deleteAccount, this, &CoreHost::deleteAccount);
    connect(&commands_, &AppCommands::deleteAccountAfterUnlock, this,
        &CoreHost::deleteAccountAfterUnlock);
    connect(&commands_, &AppCommands::leaveAccount, this, &CoreHost::leaveAccount);
    connect(&commands_, &AppCommands::forgetAccountLocally, this, &CoreHost::forgetAccountLocally);
    connect(&commands_, &AppCommands::lockAccount, this, &CoreHost::lockAccount);
    connect(&commands_, &AppCommands::changePassphrase, this, &CoreHost::changePassphrase);
    connect(&commands_, &AppCommands::cancelUnlock, this, &CoreHost::cancelUnlock);
    connect(&commands_, &AppCommands::lockUi, this, &CoreHost::lockUi);
    connect(&commands_, &AppCommands::unlockUi, this, &CoreHost::unlockUi);
    connect(&commands_, &AppCommands::unlockUiByOwner, this, &CoreHost::unlockUiByOwner);
    connect(&commands_, &AppCommands::enableUiLock, this, &CoreHost::enableUiLock);
    connect(&commands_, &AppCommands::disableUiLock, this, &CoreHost::disableUiLock);
    connect(&commands_, &AppCommands::setUiAutoLock, this, &CoreHost::setUiAutoLock);
    connect(&commands_, &AppCommands::setUiLockFingerprint, this, &CoreHost::setUiLockFingerprint);
    connect(&commands_, &AppCommands::setUiLockHidesAll, this, &CoreHost::setUiLockHidesAll);
    connect(&commands_, &AppCommands::setUiLockPhoto, this, &CoreHost::setUiLockPhoto);
    connect(&commands_, &AppCommands::keepIntruderPhoto, this, &CoreHost::keepIntruderPhoto);
    connect(&commands_, &AppCommands::intruderSeen, this, &CoreHost::intruderSeen);
    connect(&commands_, &AppCommands::setNotificationsEnabled, this,
        &CoreHost::setNotificationsEnabled);
    connect(&commands_, &AppCommands::setNotificationText, this, &CoreHost::setNotificationText);
    connect(&commands_, &AppCommands::setSystemNotifications, this,
        &CoreHost::setSystemNotifications);
    connect(&commands_, &AppCommands::setBackgroundTasksVisible, this,
        &CoreHost::setBackgroundTasksVisible);
    connect(&commands_, &AppCommands::setStoryFetching, this, &CoreHost::setStoryFetching);
    connect(&commands_, &AppCommands::setUpdateCheck, this, &CoreHost::setUpdateCheck);
    connect(&commands_, &AppCommands::dismissUpdate, this, [this]() { emit events_.update({}, {}, {}, {}); });
    connect(&updates_, &UpdateCheck::found, this, &CoreHost::offerUpdate);
    connect(&commands_, &AppCommands::fetchUpdate, this, [this](const QString& destination) {
        if (offered_.has_value()) {
            QMetaObject::invokeMethod(updateDownload_.get(),
                [&download = *updateDownload_, file = *offered_, destination]() { download.fetch(file, destination); });
        }
    });
    connect(&commands_, &AppCommands::stopUpdate, updateDownload_.get(), &UpdateDownload::stop);
    connect(updateDownload_.get(), &UpdateDownload::changed, this, &CoreHost::followUpdate);
    connect(&commands_, &AppCommands::setSpeakerOn, this, &CoreHost::setSpeakerOn);
    connect(&commands_, &AppCommands::setPortable, this, &CoreHost::setPortable);
    connect(&commands_, &AppCommands::closeAllSessions, this, &CoreHost::closeAllSessions);
    connect(&commands_, &AppCommands::windowActive, this, &CoreHost::setWindowActive);
    connect(&commands_, &AppCommands::windowShown, this, &CoreHost::setWindowShown);
    connect(&commands_, &AppCommands::userActed, this, []() { bazarish::i2p::userActed(); });
    connect(&commands_, &AppCommands::callScreenShown, this, &CoreHost::setCallScreenShown);
    connect(&commands_, &AppCommands::quit, this, &CoreHost::prepareForExit);
    connect(&commands_, &AppCommands::setLanguage, this, &CoreHost::setLanguage);
    connect(&commands_, &AppCommands::setLightTheme, this, &CoreHost::setLightTheme);
    connect(&commands_, &AppCommands::setCamera, this, &CoreHost::setCamera);
    connect(&commands_, &AppCommands::setScreenCapture, this, &CoreHost::setScreenCapture);
    connect(&commands_, &AppCommands::chooseAudio, this, &CoreHost::chooseAudio);

    connect(&relay_, &Relay::broken, this, &CoreHost::windowBroken);
    relay_.sendFrom(kAppScope, events_, kAppLatches);
    relay_.deliverTo(kAppScope, commands_);
    i2p_.attach(relay_);
}

CoreHost::~CoreHost()
{
    QMetaObject::invokeMethod(updateDownload_.get(), &UpdateDownload::close, Qt::BlockingQueuedConnection);
    updateThread_.quit();
    updateThread_.wait();
}

void CoreHost::attachWindow(ChannelEnd& channel)
{
    windowAttached_ = true;
    emit windowArrived();
    relay_.attach(channel);
    for (const CoreAccount* const account : sessions_) {
        emit events_.sessionStarted(account->accountId());
    }
    relay_.replay();
    for (const OperationRow& row : log_.rows()) {
        emit events_.opChanged(row);
    }
    for (CoreAccount* const account : sessions_) {
        account->replayOperations();
    }
    emit events_.started();
}

void CoreHost::detachWindow()
{
    windowAttached_ = false;
    relay_.detach();
    setWindowActive(false);
    setCallScreenShown(false);
    for (CoreAccount* const account : sessions_) {
        account->windowGone();
    }
}

void CoreHost::setWindowActive(const bool active)
{
    if (windowActive_ == active) {
        return;
    }
    windowActive_ = active;
    bazarish::log::info("window: {}", active ? "active" : "inactive");
    bazarish::i2p::windowActive(active);
    emit windowActiveChanged();
    tellPresence();
    armAutoLock();
}

bool CoreHost::hidesAllText() const
{
    return uiLock_.locked() && AppSettings::instance().uiLockHidesAll();
}

void CoreHost::announceUiLock()
{
    qint64 waitUntilMs = 0;
    if (const std::optional<UiLock::Clock::time_point> until = uiLock_.waitUntil()) {
        const auto left = std::chrono::ceil<std::chrono::milliseconds>(*until - UiLock::Clock::now());
        // The wall clock reads in whole milliseconds, dropping the part of one already gone.
        waitUntilMs = QDateTime::currentMSecsSinceEpoch() + std::max<qint64>(left.count(), 0)
            + kClockGrainMs;
    }
    const AppSettings& settings = AppSettings::instance();
    emit events_.uiLock(uiLock_.enabled(), uiLock_.locked(), waitUntilMs,
        settings.uiAutoLockSeconds(), settings.uiLockFingerprint(), settings.uiLockHidesAll(),
        settings.uiLockPhoto());
}

void CoreHost::announceIntruder()
{
    const Bytes& photo = intruder_.photo();
    emit events_.intruder(intruder_.count(), intruder_.lastSeconds(),
        QByteArray(reinterpret_cast<const char*>(photo.data()), static_cast<qsizetype>(photo.size())),
        intruder_.photoSeconds());
}

void CoreHost::armAutoLock()
{
    const bool wasArmed = autoLock_.isActive();
    autoLock_.stop();
    const int seconds = AppSettings::instance().uiAutoLockSeconds();
    if (!windowActive_ && uiLock_.enabled() && !uiLock_.locked() && seconds > 0) {
        autoLock_.start(std::chrono::seconds(seconds));
        autoLockAt_ = device::SleepProofClock::now() + std::chrono::seconds(seconds);
        device::wakeBy(autoLockAt_);
        bazarish::log::info("app lock: the window is inactive, locking in {} s", seconds);
    } else if (wasArmed) {
        bazarish::log::info("app lock: the window is active again, no lock");
    }
}

void CoreHost::lockUi()
{
    if (!uiLock_.enabled() || uiLock_.locked()) {
        return;
    }
    uiLock_.lock();
    autoLock_.stop();
    announceUiLock();
    tellPresence();
}

void CoreHost::unlockUi(const QString& pin)
{
    const PinDigits digits(pin);
    const UiLock::Answer answer = uiLock_.tryPin(digits.text(), UiLock::Clock::now());
    if (answer == UiLock::Answer::eUnlocked) {
        afterUnlock();
        emit events_.uiUnlockAnswer(true);
        return;
    }
    if (answer == UiLock::Answer::eRefused) {
        const bool started
            = intruder_.noteFailure(uiLock_.failures(), QDateTime::currentSecsSinceEpoch());
        if (!intruder_.empty()) {
            announceIntruder();
        }
        if (started && AppSettings::instance().uiLockPhoto()) {
            emit events_.intruderPhotoWanted();
        }
    }
    announceUiLock();
    emit events_.uiUnlockAnswer(false);
}

void CoreHost::unlockUiByOwner()
{
    if (!uiLock_.locked() || !AppSettings::instance().uiLockFingerprint()) {
        return;
    }
    uiLock_.unlockByOwner();
    afterUnlock();
}

void CoreHost::afterUnlock()
{
    announceUiLock();
    tellPresence();
    armAutoLock();
}

void CoreHost::enableUiLock(const QString& pin)
{
    const PinDigits digits(pin);
    UiLockPin made = uiLockPinOf(digits.text());
    AppSettings::instance().setUiLockPin(made);
    uiLock_.enable(std::move(made));
    announceUiLock();
    armAutoLock();
}

void CoreHost::disableUiLock()
{
    if (uiLock_.locked()) {
        return;
    }
    uiLock_.disable();
    AppSettings::instance().setUiLockPin(std::nullopt);
    intruder_.clear();
    announceIntruder();
    announceUiLock();
    armAutoLock();
}

void CoreHost::setUiAutoLock(const int seconds)
{
    AppSettings::instance().setUiAutoLockSeconds(seconds);
    announceUiLock();
    armAutoLock();
}

void CoreHost::setUiLockFingerprint(const bool on)
{
    AppSettings::instance().setUiLockFingerprint(on);
    announceUiLock();
}

void CoreHost::setUiLockHidesAll(const bool on)
{
    AppSettings::instance().setUiLockHidesAll(on);
    announceUiLock();
}

void CoreHost::setUiLockPhoto(const bool on)
{
    AppSettings::instance().setUiLockPhoto(on);
    announceUiLock();
}

void CoreHost::keepIntruderPhoto(const QByteArray& jpeg)
{
    intruder_.keepPhoto(Bytes(jpeg.cbegin(), jpeg.cend()), QDateTime::currentSecsSinceEpoch());
    announceIntruder();
}

void CoreHost::intruderSeen()
{
    if (uiLock_.locked()) {
        return;
    }
    intruder_.clear();
    announceIntruder();
}

void CoreHost::setWindowShown(const bool shown)
{
    if (windowShown_ == shown) {
        return;
    }
    windowShown_ = shown;
    tellPresence();
}

void CoreHost::tellPresence()
{
    const bool away = !windowShown_ || !screenOn_;
    for (CoreAccount* const account : sessions_) {
        account->setPresenceAway(away);
        account->setPresenceFocused(
            windowActive_ && !uiLock_.locked() && account->accountId() == activeId_);
    }
}

void CoreHost::setCallScreenShown(const bool shown)
{
    if (callScreenShown_ == shown) {
        return;
    }
    callScreenShown_ = shown;
    emit callScreenShownChanged();
}

void CoreHost::declineRinging()
{
    if (CoreAccount* const account = sessionFor(ringingAccount_)) {
        emit account->commands().declineCall();
    }
}

void CoreHost::markChatRead(const QString& accountId, const QString& peer)
{
    if (CoreAccount* const account = sessionFor(accountId)) {
        account->markChatRead(peer);
    }
}

void CoreHost::networkChanged()
{
    bazarish::log::info("a network became the default: reconnecting at once");
    deviceWoke();
    bazarish::i2p::networkChanged();
    followWork();
}

void CoreHost::networkLost()
{
    bazarish::log::info("the network is gone");
    bazarish::i2p::networkLost();
    followWork();
}

void CoreHost::screenChanged(const bool on)
{
    bazarish::i2p::screenOn(on);
    if (screenOn_ == on) {
        return;
    }
    screenOn_ = on;
    if (on) {
        deviceWoke();
    }
    tellPresence();
}

void CoreHost::deviceWoke()
{
    device::woke();
    updates_.deviceWoke();
    if (autoLock_.isActive()) {
        const auto left = std::chrono::ceil<std::chrono::milliseconds>(
            autoLockAt_ - device::SleepProofClock::now());
        autoLock_.start(std::max(left, std::chrono::milliseconds::zero()));
        device::wakeBy(autoLockAt_);
    }
    for (CoreAccount* const account : sessions_) {
        account->deviceWoke();
    }
}

bool CoreHost::needsAwake() const
{
    const bool tunnelsHere = anyOnline_ && !client::usingGatewayTransport() && !i2p::networkDown();
    return tunnelsHere || callLive_ || pairing_ || fetchingUpdate_ || log_.working()
        || std::any_of(sessions_.begin(), sessions_.end(),
            [](const CoreAccount* const account) { return account->working(); });
}

void CoreHost::followWork()
{
    device::stirred();
    emit awakeNeedChanged();
}

void CoreHost::start()
{
    transportWatch_ = std::make_unique<bazarish::i2p::TransportWatch>([this]() {
        QMetaObject::invokeMethod(
            this,
            [this]() {
                for (CoreAccount* const account : sessions_) {
                    account->transportChanged();
                }
            },
            Qt::QueuedConnection);
    });
#ifndef Q_OS_ANDROID
    networkWatch_ = std::make_unique<NetworkWatch>(
        [this]() { networkLost(); }, [this]() { networkChanged(); });
    if (!networkWatch_->follow()) {
        bazarish::log::warn("no network information backend: a new network goes unnoticed");
    }
#endif
    intruder_.load();
    announceUiLock();
    announceIntruder();
    i2p_.announce();
    notifications_ = AppSettings::instance().notifications();
    notificationText_ = AppSettings::instance().notificationText();
    systemNotifications_ = AppSettings::instance().systemNotifications();
    backgroundTasks_ = AppSettings::instance().backgroundTasks();
    emit events_.settings(
        notifications_, notificationText_, systemNotifications_, backgroundTasks_);
    emit events_.storyFetching(
        AppSettings::instance().storiesInBackground(), AppSettings::instance().storiesWifiOnly());
    if (QNetworkInformation::loadBackendByFeatures(QNetworkInformation::Feature::TransportMedium)) {
        connect(QNetworkInformation::instance(), &QNetworkInformation::transportMediumChanged, this,
            &CoreHost::applyStoryFetching);
    } else {
        bazarish::log::warn("no network information backend: stories wait for Wi-Fi until it is set off");
    }
    emit events_.updateCheck(AppSettings::instance().updateCheck());
    updates_.start();
    QMetaObject::invokeMethod(updateDownload_.get(), &UpdateDownload::start);
    refreshAccountList();
    loadOfflineSet();
    openAllAccounts();
    const QString last = QString::fromStdString(AppSettings::instance().activeAccount());
    if (sessionFor(last) != nullptr) {
        setActive(last);
    } else if (!sessions_.isEmpty()) {
        setActive(sessions_.first()->accountId());
    }
    refreshAccounts();
}

CoreAccount* CoreHost::sessionFor(const QString& id) const
{
    for (CoreAccount* const account : sessions_) {
        if (account->accountId() == id) {
            return account;
        }
    }
    return nullptr;
}

QString CoreHost::accountName(const CoreAccount* const account) const
{
    if (!account->displayName().isEmpty()) {
        return account->displayName();
    }
    for (const AccountListRow& info : accountRows_) {
        if (info.id == account->accountId()) {
            return info.name;
        }
    }
    return {};
}

QString CoreHost::soundFolder()
{
    return pathText(appRoot());
}

void CoreHost::setNotificationsEnabled(const bool on)
{
    if (notifications_ == on) {
        return;
    }
    notifications_ = on;
    AppSettings::instance().setNotifications(notifications_);
    emit events_.settings(
        notifications_, notificationText_, systemNotifications_, backgroundTasks_);
    emit notificationsEnabledChanged();
    updateRinging();
}

void CoreHost::setNotificationText(const bool on)
{
    if (notificationText_ == on) {
        return;
    }
    notificationText_ = on;
    AppSettings::instance().setNotificationText(notificationText_);
    emit events_.settings(
        notifications_, notificationText_, systemNotifications_, backgroundTasks_);
}

void CoreHost::setSystemNotifications(const bool on)
{
    if (systemNotifications_ == on) {
        return;
    }
    systemNotifications_ = on;
    AppSettings::instance().setSystemNotifications(systemNotifications_);
    emit events_.settings(
        notifications_, notificationText_, systemNotifications_, backgroundTasks_);
    emit systemNotificationsChanged();
}

void CoreHost::setStoryFetching(const bool inBackground, const bool wifiOnly)
{
    AppSettings::instance().setStoryFetching(inBackground, wifiOnly);
    emit events_.storyFetching(inBackground, wifiOnly);
    applyStoryFetching();
}

void CoreHost::setUpdateCheck(const bool on)
{
    updates_.setEnabled(on);
    emit events_.updateCheck(on);
    if (!on) {
        emit events_.update({}, {}, {}, {});
    }
}

void CoreHost::offerUpdate(const LatestRelease& latest)
{
    offered_ = latest.file;
    QVariantMap file;
    if (offered_.has_value()) {
        file = {{QStringLiteral("name"), QString::fromStdString(offered_->name)},
            {QStringLiteral("size"), static_cast<qint64>(offered_->size)}};
    }
    emit events_.update(QString::fromStdString(latest.version), latest.changelog, latest.packages, file);
}

void CoreHost::followUpdate(const QVariantMap& row)
{
    emit events_.updateDownload(row);
    const QString phase = row.value(QStringLiteral("phase")).toString();
    const bool fetching = phase == QStringLiteral("info") || phase == QStringLiteral("downloading");
    if (fetchingUpdate_ != fetching) {
        fetchingUpdate_ = fetching;
        followWork();
    }
}

void CoreHost::applyStoryFetching()
{
    const AppSettings& settings = AppSettings::instance();
    const QNetworkInformation* const network = QNetworkInformation::instance();
    const bool unmetered = network != nullptr
        && (network->transportMedium() == QNetworkInformation::TransportMedium::WiFi
            || network->transportMedium() == QNetworkInformation::TransportMedium::Ethernet);
    const bool fetching = settings.storiesInBackground() && (!settings.storiesWifiOnly() || unmetered);
    for (CoreAccount* const account : sessions_) {
        emit account->commands().requestSetStoryFetching(fetching);
    }
}

void CoreHost::setBackgroundTasksVisible(const bool on)
{
    if (backgroundTasks_ == on) {
        return;
    }
    backgroundTasks_ = on;
    AppSettings::instance().setBackgroundTasks(backgroundTasks_);
    emit events_.settings(
        notifications_, notificationText_, systemNotifications_, backgroundTasks_);
}

void CoreHost::updateRinging()
{
    const CoreAccount* ringing = nullptr;
    if (notifications_) {
        for (const CoreAccount* const account : sessions_) {
            if (account->callState() == client::Session::CallState::eIncoming
                && !account->callEnding()) {
                ringing = account;
                break;
            }
        }
    }
    const QString account = ringing ? ringing->accountId() : QString();
    const QString peer = ringing ? ringing->callPeerName() : QString();
    const QString fingerprint = ringing ? ringing->callPeer() : QString();
    const QString accountName = ringing ? ringing->displayName() : QString();
    if (account != ringingAccount_ || peer != ringingPeer_
        || fingerprint != ringingPeerFingerprint_ || accountName != ringingAccountName_) {
        ringingAccount_ = account;
        ringingPeer_ = peer;
        ringingPeerFingerprint_ = fingerprint;
        ringingAccountName_ = accountName;
        emit events_.ringing(account, peer, fingerprint, accountName);
        emit ringingChanged();
    }
    if (ringing != nullptr) {
        ringtone_.start();
    } else {
        ringtone_.stop();
    }
    bool live = false;
    bool talking = false;
    for (const CoreAccount* const session : sessions_) {
        const client::Session::CallState state = session->callState();
        live = live || state != client::Session::CallState::eIdle;
        talking = talking || state == client::Session::CallState::eActive
            || state == client::Session::CallState::eOutgoing;
    }
    if (live != callLive_ || talking != callTalking_) {
        if (live && !callLive_) {
            setSpeakerOn(false);
        }
        callLive_ = live;
        callTalking_ = talking;
        emit events_.call(callLive_);
        emit callLiveChanged();
    }
}

void CoreHost::setSpeakerOn(const bool on)
{
    if (speakerOn_ == on) {
        return;
    }
    speakerOn_ = on;
#ifdef Q_OS_ANDROID
    AndroidCallAudio::setSpeaker(speakerOn_);
#endif
    emit events_.speakerOn(speakerOn_);
    emit speakerOnChanged();
}

void CoreHost::loadOfflineSet()
{
    offline_.clear();
    for (const std::string& id : AppSettings::instance().offlineAccounts()) {
        offline_.insert(QString::fromStdString(id));
    }
}

void CoreHost::persistOfflineSet() const
{
    std::vector<std::string> ids;
    ids.reserve(static_cast<std::size_t>(offline_.size()));
    for (const QString& id : offline_) {
        ids.push_back(id.toStdString());
    }
    AppSettings::instance().setOfflineAccounts(std::move(ids));
}

void CoreHost::setAccountOffline(const QString& id, const bool offline)
{
    if (offline_.contains(id) == offline) {
        return;
    }
    if (offline) {
        offline_.insert(id);
    } else {
        offline_.remove(id);
    }
    persistOfflineSet();
}

void CoreHost::refreshAccountList()
{
    QVector<AccountListRow> rows;
    try {
        for (const client::AccountInfo& info : manager_->list()) {
            const QString id = QString::fromStdString(info.id);
            const CoreAccount* const account = sessionFor(id);
            rows.push_back(AccountListRow{id, QString::fromStdString(info.name),
                QString::fromStdString(info.fingerprint), info.encrypted, account != nullptr,
                info.primary, info.otherPrimaries, account != nullptr && account->serverless(),
                rekeying_.contains(id)});
        }
    } catch (const std::exception& error) {
        bazarish::log::warn("account list incomplete: {}", error.what());
    }
    accountRows_ = rows;
    emit events_.accountList(accountRows_);
}

void CoreHost::refreshAccountRows()
{
    bool changed = false;
    for (AccountListRow& row : accountRows_) {
        const CoreAccount* const account = sessionFor(row.id);
        if (row.open != (account != nullptr)) {
            row.open = account != nullptr;
            changed = true;
        }
        const bool serverless = account != nullptr && account->serverless();
        if (row.serverless != serverless) {
            row.serverless = serverless;
            changed = true;
        }
        if (row.rekeying != rekeying_.contains(row.id)) {
            row.rekeying = rekeying_.contains(row.id);
            changed = true;
        }
        if (account == nullptr) {
            continue;
        }
        const QString fingerprint = account->fingerprint();
        const QString name = account->displayName();
        if ((!fingerprint.isEmpty() && row.fingerprint != fingerprint)
            || (!name.isEmpty() && row.name != name)) {
            if (!fingerprint.isEmpty()) {
                row.fingerprint = fingerprint;
            }
            if (!name.isEmpty()) {
                row.name = name;
            }
            changed = true;
        }
    }
    if (changed) {
        emit events_.accountList(accountRows_);
    }
}

void CoreHost::refreshAccounts()
{
    refreshAccountRows();
    QVector<AccountRow> rows;
    for (const AccountListRow& info : accountRows_) {
        AccountRow row;
        row.id = info.id;
        row.encrypted = info.encrypted;
        row.primary = info.primary;
        row.otherPrimaries = info.otherPrimaries;
        if (const CoreAccount* const account = sessionFor(info.id)) {
            row.open = true;
            row.active = info.id == activeId_;
            row.online = account->online();
            row.connected = account->reachable();
            row.unread = account->unreadTotal();
            row.activeFacade = account->activeFacade();
            row.serverless = account->serverless();
            row.name = account->displayName().isEmpty() ? info.name : account->displayName();
            row.fingerprint
                = account->fingerprint().isEmpty() ? info.fingerprint : account->fingerprint();
        } else {
            row.name = info.name;
            row.fingerprint = info.fingerprint;
        }
        rows.push_back(std::move(row));
    }
    accountStatuses_ = rows;
    const bool anyOnline = std::any_of(sessions_.cbegin(), sessions_.cend(),
        [](const CoreAccount* const account) { return account->online(); });
    client::setWarmDestsWanted(anyOnline);
    if (anyOnline_ != anyOnline) {
        anyOnline_ = anyOnline;
        followWork();
    }
    emit events_.accounts(accountStatuses_);
    emit accountsChanged();
}

void CoreHost::setActive(const QString& id)
{
    if (id == activeId_) {
        return;
    }
    AppSettings::instance().setActiveAccount(id.toStdString());
    showActive(id);
}

void CoreHost::showActive(const QString& id)
{
    activeId_ = id;
    emit events_.activeChanged(id);
    refreshAccounts();
    tellPresence();
}

void CoreHost::openSession(const QString& id, const QString& passphrase, const bool makeActive,
    const bool startOnline)
{
    if (rekeying_.contains(id)) {
        return;
    }
    if (closing_.contains(id)) {
        emit events_.accountOpenFailed(tr("This account is closing"));
        return;
    }
    if (sessionFor(id) != nullptr) {
        if (makeActive) {
            setActive(id);
            emit events_.accountReady(id);
        }
        return;
    }

    if (passphrase.isEmpty() && manager_->exists(id.toStdString())) {
        for (const AccountListRow& info : accountRows_) {
            if (info.id == id && info.encrypted) {
                unlockingId_ = id;
                emit events_.needPassphrase(id, info.name);
                return;
            }
        }
    }

    auto* const account = new CoreAccount(id, this);
    sessions_.append(account);
    relay_.sendFrom(id, account->events(), kAccountLatches);
    relay_.deliverTo(id, account->commands());
    applyStoryFetching();
    emit events_.sessionStarted(id);

    connect(&account->events(), &AccountEvents::opened, this, [this, id, makeActive]() {
        refreshAccounts();
        tellPresence();
        if (makeActive && id == activeId_) {
            emit events_.accountReady(id);
        }
    });
    connect(&account->events(), &AccountEvents::openFailed, this,
        [this, account, id](const QString& error) {
            removeSession(account);
            if (unlockingId_ == id) {
                emit events_.unlockFailed(error);
                return;
            }
            if (pendingDeleteId_ == id) {
                pendingDeleteId_.clear();
                bazarish::log::warn("account {} could not be opened to delete it: {}",
                    id.toStdString(), error.toStdString());
                emit events_.accountDeleteFailed(id, error, /*profileNotOpened=*/true, /*leaving=*/false);
                return;
            }
            emit events_.accountOpenFailed(error);
        });
    connect(account, &CoreAccount::messageNotification, this,
        [this, account](const QString& peer, const QString& fromName, const QString& preview) {
            if (hidesAllText()) {
                emit notificationRequested(account->accountId(), peer, tr("New message"), {});
                return;
            }
            QString body;
            if (notificationText_ && !preview.isEmpty()) {
                body = shortened(preview, kNotificationTextChars);
            } else {
                body = sessions_.size() > 1 ? tr("New message for %1").arg(accountName(account))
                                            : tr("New message");
            }
            emit notificationRequested(account->accountId(), peer, fromName, body);
        });
    connect(account, &CoreAccount::reactionNotification, this,
        [this, account](const QString& peer, const QString& fromName, const QString& emoji,
            const QString& targetPreview) {
            if (hidesAllText()) {
                emit reactionNotificationRequested(
                    account->accountId(), peer, tr("New reaction"), {});
                return;
            }
            QString body;
            if (!notificationText_) {
                body = sessions_.size() > 1 ? tr("New reaction for %1").arg(accountName(account))
                                            : tr("New reaction");
            } else if (targetPreview.isEmpty()) {
                body = tr("Reaction %1").arg(emoji);
            } else {
                body = tr("Reaction %1: %2")
                           .arg(emoji, shortened(targetPreview, kReactionTargetChars));
            }
            emit reactionNotificationRequested(account->accountId(), peer, fromName, body);
        });
    connect(account, &CoreAccount::backlogNotification, this,
        [this, account](const QString& peer, const QString& fromName, const int messages, const int reactions,
            const QString& preview) {
            const bool onlyReactions = messages == 0;
            const int count = onlyReactions ? reactions : messages;
            QString counted;
            if (onlyReactions) {
                counted = count == 1 ? tr("New reaction") : tr("New reactions: %1").arg(count);
            } else {
                counted = count == 1 ? tr("New message") : tr("New messages: %1").arg(count);
            }
            QString title = fromName;
            QString body;
            if (hidesAllText()) {
                title = counted;
            } else if (!notificationText_ || preview.isEmpty()) {
                body = sessions_.size() > 1 ? tr("%1, account %2").arg(counted, accountName(account)) : counted;
            } else if (count == 1 && !onlyReactions) {
                body = shortened(preview, kNotificationTextChars);
            } else {
                body = tr("%1, the last: %2").arg(counted, shortened(preview, kNotificationTextChars));
            }
            if (onlyReactions) {
                emit reactionNotificationRequested(account->accountId(), peer, title, body);
            } else {
                emit notificationRequested(account->accountId(), peer, title, body);
            }
        });
    connect(account, &CoreAccount::backlogSummary, this, [this, account](const int messages, const int chats) {
        const QString title
            = sessions_.size() > 1 ? tr("New messages for %1").arg(accountName(account)) : tr("New messages");
        emit notificationRequested(account->accountId(), {}, title,
            hidesAllText() ? QString() : tr("New messages: %1, chats: %2").arg(messages).arg(chats));
    });
    connect(account, &CoreAccount::chatAllRead, this, [this, account](const QString& peer) {
        emit chatAllRead(account->accountId(), peer);
    });
    connect(account, &CoreAccount::callChanged, this, &CoreHost::updateRinging);
    connect(account, &CoreAccount::workMoved, this, &CoreHost::followWork);
    connect(account, &CoreAccount::changed, this, &CoreHost::refreshAccounts);

    QString file;
    try {
        file = pathText(manager_->fileFor(id.toStdString()));
    } catch (const std::exception& error) {
        removeSession(account);
        if (unlockingId_ == id) {
            emit events_.unlockFailed(QString::fromUtf8(error.what()));
            return;
        }
        emit events_.accountOpenFailed(QString::fromUtf8(error.what()));
        return;
    }
    account->open(file, passphrase, startOnline);
    if (sessionFor(id) == nullptr) {
        return;
    }
    if (makeActive) {
        setActive(id);
    }
    refreshAccounts();
}

void CoreHost::openAllAccounts()
{
    const QVector<AccountListRow> rows = accountRows_;
    for (const AccountListRow& info : rows) {
        if (!info.encrypted && !offline_.contains(info.id)) {
            openSession(info.id, {}, /*makeActive=*/false);
        }
    }
}

void CoreHost::removeSession(CoreAccount* const account)
{
    const QString id = account->accountId();
    sessions_.removeAll(account);
    followWork();
    if (activeId_ == id) {
        setActive(sessions_.isEmpty() ? QString() : sessions_.first()->accountId());
    }
    updateRinging();
    refreshAccounts();
    relay_.forget(id);
    emit events_.sessionEnded(id);
    ++closingSessions_;
    closing_.insert(id);
    connect(&account->events(), &AccountEvents::closed, this, [this, account, id]() {
        account->deleteLater();
        --closingSessions_;
        onSessionClosed(id);
    });
    account->beginShutdown();
}

bool CoreHost::idle() const
{
    return !exiting_ && !windowAttached_ && sessions_.isEmpty() && closingSessions_ == 0;
}

void CoreHost::checkIdle()
{
    if (idle()) {
        emit becameIdle();
    }
}

void CoreHost::onSessionClosed(const QString& id)
{
    closing_.remove(id);
    client::accountkey::forget(manager_->fileFor(id.toStdString()));
    if (portableWanted_.has_value() && closingSessions_ == 0) {
        const bool on = *portableWanted_;
        portableWanted_.reset();
        movePortable(on);
    }
    std::function<void()> open = openAfterClose_.take(id);
    if (pendingRemovals_.remove(id)) {
        removeAccountFiles(id);
        open = nullptr;
    }
    if (deletingId_ == id) {
        setDeleting({});
    }
    if (open) {
        open();
    }
    checkIdle();
}

void CoreHost::setDeleting(const QString& id)
{
    deletingId_ = id;
    emit events_.deleting(id);
}

void CoreHost::removeAccountFiles(const QString& id)
{
    try {
        manager_->remove(id.toStdString());
    } catch (const std::exception& error) {
        bazarish::log::warn("account directory not removed: {}", error.what());
    }
    refreshAccountList();
    refreshAccounts();
}

void CoreHost::createAccount(const QString& name, const QString& passphrase)
{
    std::string id;
    try {
        id = manager_->create(
            name.toStdString(), bazarish::AccountKind::eUser, passphrase.toStdString()).id;
    } catch (const std::exception& error) {
        emit events_.createFailed(QString::fromUtf8(error.what()));
        return;
    }
    refreshAccountList();
    openSession(QString::fromStdString(id), passphrase, /*makeActive=*/true);
}

void CoreHost::openAccount(const QString& id, const QString& passphrase)
{
    if (rekeying_.contains(id)) {
        return;
    }
    if (closing_.contains(id)) {
        openAfterClose_.insert(id, [this, id, passphrase]() { openAccount(id, passphrase); });
        return;
    }
    const bool wasOff = offline_.contains(id);
    const bool bringOnline = !wasOff || (unlockingId_ == id && unlockToBringOnline_);
    unlockingId_ = id;
    openSession(id, passphrase, /*makeActive=*/true, /*startOnline=*/bringOnline);
    CoreAccount* const account = sessionFor(id);
    if (account == nullptr) {
        return;
    }
    unlockingId_.clear();
    unlockToBringOnline_ = false;
    emit events_.accountUnlocked(id);
    if (pendingDeleteId_ == id) {
        deleteAccount(id);
        return;
    }
    if (bringOnline) {
        setAccountOffline(id, false);
        return;
    }
    account->goOffline();
}

void CoreHost::cancelUnlock()
{
    unlockingId_.clear();
    unlockToBringOnline_ = false;
    pendingDeleteId_.clear();
    refreshAccounts();
}

void CoreHost::announcePairing()
{
    emit events_.pairing(pairStatus_, pairProgress_, pairNeedsCode_, pairing_);
    followWork();
}

void CoreHost::failPairing(const QString& reason)
{
    pairing_ = false;
    pairNeedsCode_ = false;
    pairCancel_.reset();
    pairEndpoint_.reset();
    pairStatus_ = reason;
    pairProgress_ = kProgressUnknown;
    announcePairing();
    emit events_.pairingFinished(false);
}

void CoreHost::startPairing(const QString& link, const QString& atRestPassphrase)
{
    if (pairing_) {
        return;
    }
    bazarish::PairLink parsed;
    try {
        parsed = bazarish::parsePairLink(link.trimmed().toStdString());
    } catch (const std::exception& error) {
        bazarish::log::info("pairing link refused: {}", error.what());
        failPairing(localFailureText(client::LocalFailure::eInvalidPairLink));
        return;
    }

    pairDest_ = QString::fromStdString(parsed.dest);
    pairKey_ = parsed.key;
    pairAtRest_ = atRestPassphrase;
    pairCancel_ = std::make_shared<std::atomic<bool>>(false);
    pairing_ = true;
    pairNeedsCode_ = false;
    pairProgress_ = kProgressUnknown;
    pairStatus_ = !client::sharedI2pRouterIfRunning().has_value()
        ? tr("Starting the I2P router")
        : tr("Building your I2P tunnels");
    announcePairing();

    const std::vector<std::string> reseeds = parsed.reseeds;
    const std::string dest = pairDest_.toStdString();
    const std::shared_ptr<std::atomic<bool>> cancel = pairCancel_;
    inBackground([this, reseeds, dest, cancel]() {
        QString failure;
        std::shared_ptr<bazarish::i2p::Endpoint> endpoint;
        const auto say = [this, cancel](const QString& stage) {
            QMetaObject::invokeMethod(
                this,
                [this, cancel, stage]() {
                    if (pairCancel_ != cancel) {
                        return;
                    }
                    pairStatus_ = stage;
                    announcePairing();
                },
                Qt::QueuedConnection);
        };
        try {
            if (client::applyLinkReseed(i2pRoot(), reseeds)) {
                say(tr("Reseeding from the link"));
            }
            if (client::bootstrapI2pRouter(i2pRoot()) == client::I2pBootstrap::eEmpty) {
                failure = tr("No reseed answered. This device has no network database.");
            } else {
                say(tr("Building your I2P tunnels"));
                endpoint = client::openPairLink(client::sharedI2pRouter(i2pRoot()),
                    client::tunnelPrivacy(), client::kPairingAccountLabel);
                if (!endpoint->waitReady(
                        std::chrono::seconds(client::kOwnTunnelsSeconds))) {
                    endpoint.reset();
                    failure = tr("This device could not build I2P tunnels");
                }
            }
            if (endpoint) {
                say(tr("Reaching the other device"));
                const std::unique_ptr<bazarish::i2p::Stream> reached
                    = endpoint->connect(dest, std::chrono::seconds(client::kDialSeconds));
                if (!reached) {
                    endpoint.reset();
                    failure = tr("Cannot reach the other device");
                } else {
                    reached->close();
                }
            }
        } catch (const std::exception& error) {
            bazarish::log::warn("pairing: the other device was not reached: {}", error.what());
            failure = failureText(error, FarSide::eDevice);
        }
        QMetaObject::invokeMethod(
            this,
            [this, cancel, endpoint, failure]() {
                if (pairCancel_ != cancel) {
                    return;
                }
                if (!failure.isEmpty()) {
                    failPairing(failure);
                    return;
                }
                pairEndpoint_ = endpoint;
                pairNeedsCode_ = true;
                pairStatus_ = tr("Enter the code shown on the other device");
                announcePairing();
            },
            Qt::QueuedConnection);
    });
}

void CoreHost::submitPairCode(const QString& code)
{
    if (!pairNeedsCode_ || !pairEndpoint_ || !client::isPairCode(code.toStdString())) {
        return;
    }
    pairNeedsCode_ = false;
    pairProgress_ = kProgressUnknown;
    pairStatus_ = tr("Receiving the account");
    announcePairing();

    const std::shared_ptr<bazarish::i2p::Endpoint> endpoint = pairEndpoint_;
    const std::shared_ptr<std::atomic<bool>> cancel = pairCancel_;
    const std::string dest = pairDest_.toStdString();
    const bazarish::SecretBytes key = pairKey_;
    const std::string want = code.toStdString();
    const QString atRest = pairAtRest_;
    inBackground([this, endpoint, cancel, dest, key, want, atRest]() {
        QString failure;
        QString refusedKind;
        bool wrongCode = false;
        int triesLeft = 0;
        std::string id;
        try {
            const client::PairProgressFn onProgress
                = [this, cancel](const std::uint64_t done, const std::uint64_t total) {
                      QMetaObject::invokeMethod(
                          this,
                          [this, cancel, done, total]() {
                              if (pairCancel_ != cancel) {
                                  return;
                              }
                              pairProgress_ = total > 0 ? static_cast<double>(done)
                                      / static_cast<double>(total)
                                                        : kProgressUnknown;
                              announcePairing();
                          },
                          Qt::QueuedConnection);
                  };
            const client::PairFetchResult got
                = client::fetchPairBundle(*endpoint, dest, want, key.bytes(), onProgress, *cancel);
            if (got.wrongCode) {
                wrongCode = true;
                triesLeft = got.triesLeft;
            } else {
                const bazarish::SecretBytes bundle = client::openPairBundle(key.bytes(), got.bundle);
                if (const bazarish::AccountKind kind = client::Session::bundleKindOf(bundle.bytes());
                    kind != bazarish::AccountKind::eUser) {
                    refusedKind = QString::fromUtf8(bazarish::accountKindName(kind));
                } else {
                    id = manager_->importBundle(std::string{}, bundle.bytes(), atRest.toStdString()).id;
                }
            }
        } catch (const std::exception& error) {
            bazarish::log::warn("pairing: the account was not received: {}", error.what());
            failure = failureText(error, FarSide::eDevice);
        }
        QMetaObject::invokeMethod(
            this,
            [this, cancel, failure, refusedKind, wrongCode, triesLeft, id, atRest]() {
                if (pairCancel_ != cancel) {
                    return;
                }
                if (!refusedKind.isEmpty()) {
                    failPairing(tr("This account was created as a bot or a group"));
                    emit events_.importRefused(refusedKind);
                    return;
                }
                if (wrongCode) {
                    pairNeedsCode_ = true;
                    pairStatus_ = tr("Wrong code. %1 tries left").arg(triesLeft);
                    announcePairing();
                    return;
                }
                if (!failure.isEmpty()) {
                    failPairing(failure);
                    return;
                }
                pairing_ = false;
                pairCancel_.reset();
                pairEndpoint_.reset();
                pairProgress_ = 1.0;
                pairStatus_ = tr("The account is on this device");
                announcePairing();
                emit events_.pairingFinished(true);
                refreshAccountList();
                openSession(QString::fromStdString(id), atRest, /*makeActive=*/true);
            },
            Qt::QueuedConnection);
    });
}

void CoreHost::cancelPairing()
{
    if (!pairing_) {
        return;
    }
    if (pairCancel_) {
        pairCancel_->store(true);
    }
    pairCancel_.reset();
    pairEndpoint_.reset();
    pairing_ = false;
    pairNeedsCode_ = false;
    pairStatus_.clear();
    pairProgress_ = kProgressUnknown;
    announcePairing();
}

void CoreHost::importAccount(const QString& name, const QString& path, const QString& password,
    const QString& atRestPassphrase)
{
    log_.begin(kRestoreOperation, QStringLiteral("account"), tr("Restoring your account"),
        tr("Opening the backup..."));
    inBackground([this, name, path, password, atRestPassphrase]() {
        std::string id;
        QString failure;
        QString refusedKind;
        try {
            const auto sealed = readWhole(path);
            const bazarish::AccountKind kind
                = client::Session::bundleKind(sealed, password.toStdString());
            if (kind != bazarish::AccountKind::eUser) {
                refusedKind = QString::fromUtf8(bazarish::accountKindName(kind));
            } else {
                id = manager_
                         ->import(name.toStdString(), sealed, password.toStdString(),
                             atRestPassphrase.toStdString())
                         .id;
            }
        } catch (const std::exception& error) {
            failure = QString::fromUtf8(error.what());
        }
        QMetaObject::invokeMethod(
            this,
            [this, id, failure, refusedKind, atRestPassphrase]() {
                if (!refusedKind.isEmpty()) {
                    log_.finish(kRestoreOperation, false, tr("Not restored"));
                    emit events_.importRefused(refusedKind);
                    return;
                }
                log_.finish(kRestoreOperation, failure.isEmpty(),
                    failure.isEmpty() ? tr("Restored") : failure);
                if (!failure.isEmpty()) {
                    emit events_.createFailed(failure);
                    return;
                }
                refreshAccountList();
                openSession(QString::fromStdString(id), atRestPassphrase, /*makeActive=*/true);
            },
            Qt::QueuedConnection);
    });
}

void CoreHost::deleteAccount(const QString& id)
{
    if (!deletingId_.isEmpty()) {
        return;
    }
    setDeleting(id);
    CoreAccount* account = sessionFor(id);
    if (account == nullptr) {
        for (const AccountListRow& info : accountRows_) {
            if (info.id == id && info.encrypted) {
                setDeleting({});
                emit events_.accountDeleteNeedsUnlock(id, info.name);
                return;
            }
        }
        pendingDeleteId_ = id;
        openSession(id, {}, /*makeActive=*/false);
        account = sessionFor(id);
        if (account == nullptr) {
            setDeleting({});
            return;
        }
    }
    pendingDeleteId_.clear();
    if (!account->hasServer()) {
        forgetAccountLocally(id);
        return;
    }
    const auto connection = std::make_shared<QMetaObject::Connection>();
    *connection = connect(&account->events(), &AccountEvents::accountClosed, this,
        [this, id, connection](const bool ok, const QString& error) {
            disconnect(*connection);
            if (!ok) {
                setDeleting({});
                emit events_.accountDeleteFailed(id, error, /*profileNotOpened=*/false, /*leaving=*/false);
                return;
            }
            forgetAccountLocally(id);
        });
    emit account->commands().requestCloseAccountOnServer();
}

void CoreHost::deleteAccountAfterUnlock(const QString& id)
{
    pendingDeleteId_ = id;
    openSession(id, {}, /*makeActive=*/false);
    if (sessionFor(id) != nullptr) {
        deleteAccount(id);
    }
}

void CoreHost::leaveAccount(const QString& id)
{
    if (!deletingId_.isEmpty()) {
        return;
    }
    CoreAccount* const account = sessionFor(id);
    if (account == nullptr || !account->hasServer()) {
        forgetAccountLocally(id);
        return;
    }
    setDeleting(id);
    const auto connection = std::make_shared<QMetaObject::Connection>();
    *connection = connect(&account->events(), &AccountEvents::accountLeft, this,
        [this, id, connection](const bool ok, const QString& error) {
            disconnect(*connection);
            if (!ok) {
                setDeleting({});
                emit events_.accountDeleteFailed(id, error, /*profileNotOpened=*/false, /*leaving=*/true);
                return;
            }
            forgetAccountLocally(id);
        });
    emit account->commands().requestLeaveAccount();
}

void CoreHost::forgetAccountLocally(const QString& id)
{
    if (CoreAccount* const account = sessionFor(id)) {
        setDeleting(id);
        pendingRemovals_.insert(id);
        removeSession(account);
        return;
    }
    removeAccountFiles(id);
}

void CoreHost::lockAccount(const QString& id)
{
    CoreAccount* const account = sessionFor(id);
    if (account == nullptr) {
        return;
    }
    for (AccountListRow& row : accountRows_) {
        if (row.id == id && row.encrypted) {
            row.name.clear();
            row.fingerprint.clear();
        }
    }
    emit events_.accountList(accountRows_);
    removeSession(account);
}

void CoreHost::changePassphrase(const QString& id, const QString& passphrase)
{
    CoreAccount* const account = sessionFor(id);
    if (account == nullptr) {
        return;
    }
    const QString oldPassphrase = account->passphrase();
    const bool makeActive = activeId_ == id;
    const bool startOnline = !offline_.contains(id);
    const QString file = pathText(manager_->fileFor(id.toStdString()));
    log_.begin(kPassphraseOperation, QStringLiteral("account"),
        tr("Changing the database password"), tr("Waiting for this account..."));
    rekeying_.insert(id);
    connect(account, &QObject::destroyed, this,
        [this, id, file, oldPassphrase, passphrase, makeActive, startOnline]() {
            inBackground([this, id, file, oldPassphrase, passphrase, makeActive, startOnline]() {
                QString failure;
                try {
                    client::Session::changePassphrase(
                        toPath(file), oldPassphrase.toStdString(), passphrase.toStdString());
                } catch (const std::exception& error) {
                    failure = QString::fromUtf8(error.what());
                }
                QMetaObject::invokeMethod(
                    this,
                    [this, id, oldPassphrase, passphrase, makeActive, startOnline, failure]() {
                        const bool changed = failure.isEmpty();
                        const QString note = !changed ? failure
                            : passphrase.isEmpty()
                            ? tr("This account is no longer password-protected")
                            : tr("Password changed");
                        log_.finish(kPassphraseOperation, changed, note);
                        rekeying_.remove(id);
                        reopenAfterPassphrase(id, changed ? passphrase : oldPassphrase,
                            makeActive, startOnline, note, changed);
                    },
                    Qt::QueuedConnection);
            });
        });
    removeSession(account);
}

void CoreHost::reopenAfterPassphrase(const QString& id, const QString& passphrase,
    const bool makeActive, const bool startOnline, const QString& note, const bool changed)
{
    refreshAccountList();
    openSession(id, passphrase, makeActive, startOnline);
    CoreAccount* const account = sessionFor(id);
    if (account == nullptr) {
        return;
    }
    const auto connection = std::make_shared<QMetaObject::Connection>();
    *connection = connect(&account->events(), &AccountEvents::opened, this,
        [account, connection, note, changed]() {
            disconnect(*connection);
            if (changed) {
                emit account->events().actionOk(note);
            } else {
                emit account->events().actionFailed(note);
            }
        });
}

void CoreHost::switchTo(const QString& id)
{
    if (sessionFor(id) != nullptr) {
        setActive(id);
        return;
    }
    openSession(id, {}, /*makeActive=*/true, /*startOnline=*/!offline_.contains(id));
}

QByteArray CoreHost::ringingAvatar() const
{
    const CoreAccount* const account = sessionFor(ringingAccount_);
    return account != nullptr ? account->avatarOf(ringingPeerFingerprint_) : QByteArray();
}

bool CoreHost::showsAvatar(
    const QString& accountId, const QString& peer, QByteArray& avatar, QString& ownName) const
{
    const CoreAccount* const account = sessionFor(accountId);
    if (account == nullptr || peer.isEmpty() || hidesAllText()) {
        return false;
    }
    avatar = account->avatarOf(peer);
    ownName = accountName(account);
    return true;
}

void CoreHost::setOnline(const QString& id, const bool on)
{
    CoreAccount* const account = sessionFor(id);
    if (!on) {
        setAccountOffline(id, true);
        if (account != nullptr) {
            account->goOffline();
        }
        refreshAccounts();
        return;
    }
    if (account != nullptr) {
        setAccountOffline(id, false);
        account->goOnline();
        return;
    }
    unlockToBringOnline_ = true;
    openSession(id, {}, /*makeActive=*/false);
    if (unlockingId_.isEmpty()) {
        unlockToBringOnline_ = false;
        setAccountOffline(id, false);
        refreshAccounts();
    }
}

void CoreHost::setPortable(const bool on)
{
    if (on == client::AccountManager::portable()) {
        return;
    }
    if (on && underTempDirectory(client::AccountManager::portableRoot())) {
        emit events_.createFailed(tr("The application is running from a temporary directory (%1), which is cleared on reboot. Move it to a folder of its own first.")
                .arg(pathText(client::AccountManager::portableRoot().parent_path())));
        return;
    }
    if (on && !directoryIsWritable(client::AccountManager::portableRoot().parent_path())) {
        emit events_.createFailed(tr("Cannot write beside the application (%1). Move it somewhere writable and try again.")
                .arg(pathText(client::AccountManager::portableRoot().parent_path())));
        return;
    }
    portableWanted_ = on;
    closeAllSessions();
    if (closingSessions_ == 0) {
        portableWanted_.reset();
        movePortable(on);
    }
}

void CoreHost::movePortable(const bool on)
{
    updates_.stop();
    QMetaObject::invokeMethod(updateDownload_.get(), &UpdateDownload::close, Qt::BlockingQueuedConnection);
    const std::filesystem::path from = on ? client::AccountManager::globalRoot()
                                          : client::AccountManager::portableRoot();
    const std::filesystem::path to = on ? client::AccountManager::portableRoot()
                                        : client::AccountManager::globalRoot();
    bool routerRetired = false;
    DataMoveSteps steps;
    // The router keeps files under the root it was started with: it stops for good before they move.
    steps.beforeRouterMoves = [&routerRetired]() {
        client::retireI2pRouter();
        routerRetired = true;
    };
    steps.commit = [on]() {
        if (on) {
            writePortableMarker();
        } else {
            const std::filesystem::path marker = client::AccountManager::portableMarker();
            if (!std::filesystem::remove(marker)) {
                bazarish::log::info("portable move: {} was already gone", utf8OfPath(marker));
            }
        }
    };
    DataMoveResult moved;
    try {
        moved = moveDataRoot(from, to, steps);
    } catch (const std::exception& error) {
        const QString reason = QString::fromUtf8(error.what());
        if (routerRetired) {
            emit events_.restartRequired(tr("The data was not moved: %1. Bazarish has to be "
                                            "started again to go online.")
                    .arg(reason));
        } else {
            emit events_.createFailed(tr("Could not move the data: %1").arg(reason));
        }
        return;
    }
    for (const std::filesystem::path& entry : moved.keptEntries) {
        bazarish::log::info("portable move: {} is already at the destination, left in place",
            utf8OfPath(entry));
    }
    for (const std::filesystem::path& entry : moved.leftBehind) {
        bazarish::log::warn("portable move: {} was not removed after the move", utf8OfPath(entry));
    }
    QString message = on
            ? tr("Your data now lives beside the app. Bazarish has to be started "
                             "again to use it.")
            : tr("Your data moved back to your user folder. Bazarish has to be "
                             "started again to use it.");
    if (!moved.keptAccounts.empty()) {
        QStringList names;
        for (const std::string& id : moved.keptAccounts) {
            names.push_back(keptAccountName(accountRows_, QString::fromStdString(id)));
        }
        message += QStringLiteral("\n\n")
            + tr("Accounts already present there stay where they were: %1")
                  .arg(names.join(QStringLiteral(", ")));
    }
    emit events_.portableChanged();
    emit events_.restartRequired(message);
}

void CoreHost::rebuildI2pLinks()
{
    client::flushWarmDests();
    for (CoreAccount* const account : sessions_) {
        account->rebuildI2pLinks();
    }
}

void CoreHost::setLanguage(const QString& code)
{
    AppSettings::instance().setLanguage(code.toStdString());
    emit languageChosen(code);
}

void CoreHost::setCamera(const QString& id)
{
    AppSettings::instance().setCamera(id.toStdString());
}

void CoreHost::setLightTheme(const bool on)
{
    AppSettings::instance().setLightTheme(on);
}

void CoreHost::setScreenCapture(const bool on)
{
    AppSettings::instance().setScreenCapture(on);
}

void CoreHost::chooseAudio(const QString& input, const QString& output)
{
    AppSettings::instance().setAudioInput(input.toStdString());
    AppSettings::instance().setAudioOutput(output.toStdString());
    AudioRoute::instance().chooseInput(input);
    AudioRoute::instance().chooseOutput(output);
}

void CoreHost::prepareForExit()
{
    if (exiting_) {
        return;
    }
    exiting_ = true;
    updates_.stop();
    for (CoreAccount* const account : sessions_) {
        account->leavePresenceNow();
    }
    emit events_.closing();
    emit readyToExit();
}

void CoreHost::closeAllSessions()
{
    showActive({});
    const QList<CoreAccount*> open = sessions_;
    for (CoreAccount* const account : open) {
        removeSession(account);
    }
    refreshAccounts();
}

CoreListener::CoreListener(CoreHost& core, const QString& name, QObject* const parent)
    : QObject(parent)
    , core_(core)
{
    server_.setSocketOptions(QLocalServer::UserAccessOption);
    if (!QLocalServer::removeServer(name)) {
        throw std::runtime_error("a stale core socket could not be removed: " + name.toStdString());
    }
    if (!server_.listen(name)) {
        throw std::runtime_error("the core cannot listen as " + name.toStdString() + ": "
            + server_.errorString().toStdString());
    }
    connect(&server_, &QLocalServer::newConnection, this, &CoreListener::accept);
    bazarish::log::info("wire: the core listens");
}

void CoreListener::dropWindow()
{
    if (SocketChannelEnd* const old = std::exchange(window_, nullptr)) {
        core_.detachWindow();
        old->close();
        old->deleteLater();
    }
}

void CoreListener::flushWindow()
{
    if (window_ != nullptr && !window_->flush()) {
        bazarish::log::warn("wire: the window did not take everything before the exit");
    }
}

void CoreListener::accept()
{
    while (QLocalSocket* const socket = server_.nextPendingConnection()) {
        if (window_ != nullptr) {
            bazarish::log::info("wire: a new window replaces the attached one");
            dropWindow();
        }
        auto* const channel = new SocketChannelEnd(socket, this);
        window_ = channel;
        connect(channel, &SocketChannelEnd::closed, this, [this, channel]() {
            if (window_ != channel) {
                return;
            }
            bazarish::log::info("wire: the window went away");
            core_.detachWindow();
            window_ = nullptr;
            channel->deleteLater();
            core_.checkIdle();
        });
        core_.attachWindow(*channel);
    }
}

}  // namespace bazarish::app
