// Bazarish project (c) 2026
#include "AppController.hpp"

#include "AccountManager.hpp"
#include "AppSettings.hpp"
#include "AudioRoute.hpp"
#include "AvatarStore.hpp"
#include "Documents.hpp"
#include "ShowInFolder.hpp"
#include "EmojiText.hpp"
#include "GatewayAddress.hpp"
#include "Identicon.hpp"
#include "Licenses.hpp"
#include "Markup.hpp"
#include "Picture.hpp"
#include "PictureStore.hpp"
#include "PathText.hpp"
#include "PhotoShot.hpp"
#include "PopupStack.hpp"
#include "SelectionHold.hpp"
#include "SessionShared.hpp"
#include "Translations.hpp"
#include "Wire.hpp"
#ifdef Q_OS_ANDROID
#include "AndroidWindow.hpp"
#endif

#include <BuildVersion.hpp>
#include <bazarish/I2p.hpp>
#include <bazarish/Links.hpp>
#include <bazarish/PairLink.hpp>

#pragma push_macro("emit")
#undef emit
#include <bazarish/Log.hpp>
#pragma pop_macro("emit")

#include <QBuffer>
#include <QClipboard>
#include <QFile>
#include <QEvent>
#include <QMimeData>
#include <QColor>
#include <QGuiApplication>
#include <QScreen>
#include <QImage>
#include <QPermissions>

#include <algorithm>
#include <exception>
#include <utility>

namespace bazarish::app {

namespace {

const QString kIntruderPhotoKey = QStringLiteral("app-lock-intruder");
constexpr int kSecondsPerMinute = 60;
constexpr int kMinutesPerHour = 60;
constexpr int kHoursPerDay = 24;
constexpr int kRoundPictureSide = 192;
constexpr std::size_t kLoggedKindChars = 16;

const QString kAppScope = QStringLiteral("app");
// The core judges input over minutes; one report in this span is all it needs.
constexpr qint64 kInputReportEveryMs = 10 * 1000;

bool isUserInput(const QEvent::Type type)
{
    switch (type) {
        case QEvent::KeyPress:
        case QEvent::MouseButtonPress:
        case QEvent::TouchBegin:
        case QEvent::Wheel:
            return true;
        default:
            return false;
    }
}

}  // namespace

AppController::AppController(Translations& translations, Relay& relay, QObject* parent)
    : QObject(parent)
    , relay_(relay)
    , lightTheme_(AppSettings::instance().lightTheme())
    , camera_(QString::fromStdString(AppSettings::instance().camera()))
    , screenCapture_(AppSettings::instance().screenCapture())
{
#ifdef Q_OS_ANDROID
    AndroidWindow::allowScreenCapture(screenCapture_);
    AndroidWindow::hideRecents(AppSettings::instance().uiLockPin().has_value());
#endif
    connect(&translations, &Translations::languageChanged, this, [this, &translations]() {
        emit commands_.setLanguage(translations.language());
    });
    for (const auto changed : {&AudioRoute::inputChanged, &AudioRoute::outputChanged}) {
        connect(&AudioRoute::instance(), changed, this, [this]() {
            emit commands_.chooseAudio(
                AudioRoute::instance().inputId(), AudioRoute::instance().outputId());
        });
    }
    // Coming back from the system settings is when the answer may have changed.
    connect(qApp, &QGuiApplication::applicationStateChanged, this,
        &AppController::systemPermissionsChanged);
#ifndef Q_OS_ANDROID
    // A window hidden to the tray may keep the application active: being in front takes both.
    appActive_ = QGuiApplication::applicationState() == Qt::ApplicationActive;
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](const Qt::ApplicationState state) {
        appActive_ = state == Qt::ApplicationActive;
        setInFront(appActive_ && windowShown_);
    });
#endif
    qApp->installEventFilter(this);

    connect(&events_, &AppEvents::started, this, [this]() {
        attached_ = true;
        // The snapshot names the call that rang when the notice was tapped; a later one is not it.
        answerWhenRinging_ = false;
        emit commands_.windowActive(inFront_);
        emit attachedChanged();
    });
    connect(&events_, &AppEvents::closing, this, [this]() { coreClosing_ = true; });
    connect(&events_, &AppEvents::accountList, this, [this](const QVector<AccountListRow>& rows) {
        accountRows_ = rows;
        accountList_.setAccounts(rows);
        emit accountListChanged();
    });
    connect(&events_, &AppEvents::accounts, this, [this](const QVector<AccountRow>& rows) {
        accountStatuses_ = rows;
        accounts_.setAccounts(rows);
        emit accountsChanged();
    });
    connect(&events_, &AppEvents::sessionStarted, this, &AppController::startSession);
    connect(&events_, &AppEvents::sessionEnded, this, &AppController::endSession);
    connect(&events_, &AppEvents::accountReady, this, [this]() {
        emit accountOpened();
        applyPendingLink();
    });
    connect(&events_, &AppEvents::activeChanged, this, [this](const QString& id) {
        activeId_ = id;
        emit sessionChanged();
        emit accountsChanged();
        if (!id.isEmpty()) {
            applyPendingLink();
        }
    });
    connect(&events_, &AppEvents::needPassphrase, this, &AppController::needPassphrase);
    connect(&events_, &AppEvents::unlockFailed, this, &AppController::unlockFailed);
    connect(&events_, &AppEvents::accountUnlocked, this, &AppController::accountUnlocked);
    connect(&events_, &AppEvents::accountOpenFailed, this, &AppController::accountOpenFailed);
    connect(&events_, &AppEvents::createFailed, this, &AppController::createFailed);
    connect(&events_, &AppEvents::importRefused, this, &AppController::importRefused);
    connect(&events_, &AppEvents::accountDeleteFailed, this, &AppController::accountDeleteFailed);
    connect(&events_, &AppEvents::accountDeleteNeedsUnlock, this,
        &AppController::accountDeleteNeedsUnlock);
    connect(&events_, &AppEvents::deleting, this, [this](const QString& id) {
        deletingId_ = id;
        emit deletingChanged();
    });
    connect(&events_, &AppEvents::pairing, this,
        [this](const QString& status, const double progress, const bool needsCode,
            const bool active) {
            pairStatus_ = status;
            pairProgress_ = progress;
            pairNeedsCode_ = needsCode;
            pairing_ = active;
            emit pairingChanged();
        });
    connect(&events_, &AppEvents::pairingFinished, this, &AppController::pairingFinished);
    connect(&events_, &AppEvents::uiLock, this,
        [this](const bool enabled, const bool locked, const qint64 waitUntilMs,
            const int autoLockSeconds, const bool fingerprint, const bool hidesAll,
            const bool photo) {
            uiLockEnabled_ = enabled;
            if (locked && !uiLocked_) {
                for (SessionController* const session : std::as_const(sessions_)) {
                    session->stopVoice();
                    session->stopTrack();
                    session->stopVoiceTake();
                    session->stopVoiceRecording();
                }
            }
            uiLocked_ = locked;
            uiWaitUntilMs_ = waitUntilMs;
            uiAutoLockSeconds_ = autoLockSeconds;
            uiLockFingerprint_ = fingerprint;
            uiLockHidesAll_ = hidesAll;
            uiLockPhoto_ = photo;
            emit uiLockChanged();
        });
    connect(&events_, &AppEvents::uiUnlockAnswer, this, &AppController::uiUnlockAnswered);
    connect(&events_, &AppEvents::intruderPhotoWanted, this, &AppController::intruderPhotoWanted);
    connect(&events_, &AppEvents::intruder, this,
        [this](const int count, const qint64 lastSeconds, const QByteArray& photo,
            const qint64 photoSeconds) {
            intruderCount_ = count;
            intruderLastSeconds_ = lastSeconds;
            intruderPhotoSeconds_ = photoSeconds;
            PictureStore::instance().remove(kAppPictures, kIntruderPhotoKey);
            intruderHasPhoto_ = !photo.isEmpty() && PictureStore::instance().hold(kAppPictures, kIntruderPhotoKey, photo);
            emit intruderChanged();
        });
    connect(&events_, &AppEvents::settings, this,
        [this](const bool notifications, const bool notificationText,
            const bool systemNotifications, const bool backgroundTasks) {
            if (notifications_ != notifications) {
                notifications_ = notifications;
                emit notificationsEnabledChanged();
            }
            if (notificationText_ != notificationText) {
                notificationText_ = notificationText;
                emit notificationTextChanged();
            }
            if (systemNotifications_ != systemNotifications) {
                systemNotifications_ = systemNotifications;
                emit systemNotificationsChanged();
            }
            if (backgroundTasks_ != backgroundTasks) {
                backgroundTasks_ = backgroundTasks;
                emit backgroundTasksVisibleChanged();
            }
        });
    connect(&events_, &AppEvents::storyFetching, this, [this](const bool inBackground, const bool wifiOnly) {
        storiesInBackground_ = inBackground;
        storiesWifiOnly_ = wifiOnly;
        emit storyFetchingChanged();
    });
    connect(&events_, &AppEvents::updateCheck, this, [this](const bool on) {
        updateCheck_ = on;
        emit updateCheckChanged();
    });
    connect(&events_, &AppEvents::update, this,
        [this](const QString& version, const QVariantMap& changelog, const QVariantList& packages,
            const QVariantMap& file) {
            updateVersion_ = version;
            updateChangelog_ = changelog;
            updatePackages_ = packages;
            updateFile_ = file;
            emit updateChanged();
        });
    connect(&events_, &AppEvents::updateDownload, this, [this](const QVariantMap& row) {
        updateDownload_ = row;
        emit updateDownloadChanged();
    });
    connect(&events_, &AppEvents::ringing, this,
        [this](const QString& account, const QString& peer, const QString& fingerprint,
            const QString& accountName) {
            ringingAccount_ = account;
            ringingPeer_ = peer;
            ringingPeerFingerprint_ = fingerprint;
            ringingAccountName_ = accountName;
            emit ringingChanged();
            if (answerWhenRinging_ && !account.isEmpty()) {
                answerWhenRinging_ = false;
                answerRinging();
            }
        });
    connect(&events_, &AppEvents::ringLevel, this, [this](const double level) {
        ringLevel_ = level;
        emit ringLevelChanged();
    });
    connect(&events_, &AppEvents::call, this, [this](const bool live) {
        callLive_ = live;
        emit callLiveChanged();
    });
    connect(&events_, &AppEvents::speakerOn, this, [this](const bool on) {
        if (speakerOn_ != on) {
            speakerOn_ = on;
            emit speakerOnChanged();
        }
    });
    connect(&events_, &AppEvents::portableChanged, this, &AppController::portableChanged);
    connect(&events_, &AppEvents::restartRequired, this, &AppController::restartRequired);
    connect(&events_, &AppEvents::opChanged, this, [this](const OperationRow& row) {
        operations_.upsert(row);
        emit operationsChanged();
    });
    connect(&events_, &AppEvents::opRemoved, this, [this](const QString& id) {
        operations_.remove(id);
        emit operationsChanged();
    });
    relay_.sendFrom(kAppScope, commands_);
    relay_.deliverTo(kAppScope, events_);
}

void AppController::detach()
{
    const QList<SessionController*> open = sessions_;
    for (SessionController* const ctrl : open) {
        endSession(ctrl->accountId());
    }
    emit events_.ringing({}, {}, {}, {});
    emit events_.call(false);
    emit events_.speakerOn(false);
    emit events_.deleting({});
    emit events_.pairing({}, kProgressUnknown, false, false);
    operations_.clear();
    emit operationsChanged();
    attached_ = false;
    emit attachedChanged();
}

void AppController::startSession(const QString& id)
{
    auto* const ctrl = new SessionController(id, this);
    sessions_.append(ctrl);
    relay_.sendFrom(id, ctrl->commands());
    relay_.deliverTo(id, ctrl->events());
    connect(ctrl, &SessionController::openFailed, this, &AppController::accountOpenFailed);
    connect(ctrl, &SessionController::microphoneRefused, this, &AppController::microphoneRefused);
    connect(ctrl, &SessionController::callChanged, this, &AppController::refreshCallSession);
    connect(ctrl, &SessionController::passphraseChangeAsked, this,
        [this, id](const QString& passphrase) { changePassphrase(id, passphrase); });
    connect(ctrl, &SessionController::historyOpened, this, [this, id]() {
        if (pendingConversation_.first == id) {
            const auto [account, peer] = std::exchange(pendingConversation_, {});
            openConversationOf(account, peer);
        }
    });
    emit accountsChanged();
    if (id == activeId_) {
        emit sessionChanged();
    }
}

void AppController::changePassphrase(const QString& id, const QString& passphrase)
{
    SessionController* const ctrl = sessionFor(id);
    if (ctrl == nullptr) {
        return;
    }
    // The core re-encrypts the database only once this window has let go of it.
    connect(ctrl, &QObject::destroyed, this,
        [this, id, held = passphrase]() mutable {
            emit commands_.changePassphrase(id, std::exchange(held, QString()));
        });
    endSession(id);
}

void AppController::endSession(const QString& id)
{
    SessionController* const ctrl = sessionFor(id);
    if (ctrl == nullptr) {
        return;
    }
    ctrl->stopVoice();
    ctrl->stopTrack();
    ctrl->stopVoiceTake();
    relay_.forget(id);
    sessions_.removeAll(ctrl);
    PictureStore::instance().forget(id);
    if (activeId_ == id) {
        activeId_.clear();
        emit sessionChanged();
    }
    refreshCallSession();
    ctrl->deleteLater();
    emit accountsChanged();
    emit accountClosed(id);
}

bool AppController::eventFilter(QObject* const watched, QEvent* const event)
{
    if (isUserInput(event->type())
        && (!inputReported_.isValid() || inputReported_.elapsed() >= kInputReportEveryMs)) {
        inputReported_.start();
        emit commands_.userActed();
    }
    return QObject::eventFilter(watched, event);
}

SessionController* AppController::sessionFor(const QString& id) const
{
    for (SessionController* const ctrl : sessions_) {
        if (ctrl->accountId() == id) {
            return ctrl;
        }
    }
    return nullptr;
}

QObject* AppController::session()
{
    return sessionFor(activeId_);
}

std::filesystem::path AppController::accountsFolder()
{
    return accountsRoot();
}

void AppController::setNotificationsEnabled(const bool on)
{
    if (notifications_ == on) {
        return;
    }
    notifications_ = on;
    emit notificationsEnabledChanged();
    emit commands_.setNotificationsEnabled(on);
}

void AppController::setNotificationText(const bool on)
{
    if (notificationText_ == on) {
        return;
    }
    notificationText_ = on;
    emit notificationTextChanged();
    emit commands_.setNotificationText(on);
}

void AppController::setSystemNotifications(const bool on)
{
    if (systemNotifications_ == on) {
        return;
    }
    systemNotifications_ = on;
    emit systemNotificationsChanged();
    emit commands_.setSystemNotifications(on);
}

void AppController::setStoriesInBackground(const bool on)
{
    if (storiesInBackground_ != on) {
        emit commands_.setStoryFetching(on, storiesWifiOnly_);
    }
}

void AppController::setStoriesWifiOnly(const bool on)
{
    if (storiesWifiOnly_ != on) {
        emit commands_.setStoryFetching(storiesInBackground_, on);
    }
}

void AppController::setUpdateCheck(const bool on)
{
    if (updateCheck_ != on) {
        emit commands_.setUpdateCheck(on);
    }
}

void AppController::dismissUpdate()
{
    emit commands_.dismissUpdate();
}

void AppController::fetchUpdate(const QString& fileUrl)
{
    emit commands_.fetchUpdate(dialogTarget(fileUrl));
}

void AppController::stopUpdate()
{
    emit commands_.stopUpdate();
}

void AppController::useUpdate() const
{
    if (!updateDownload_.value(QStringLiteral("ready")).toBool()) {
        return;
    }
    const QString path = updateDownload_.value(QStringLiteral("path")).toString();
#ifdef Q_OS_ANDROID
    if (!installPackage(path)) {
        bazarish::log::warn("update: nothing on the phone took the package");
    }
#else
    showInFolder(path);
#endif
}

void AppController::setBackgroundTasksVisible(const bool on)
{
    if (backgroundTasks_ == on) {
        return;
    }
    backgroundTasks_ = on;
    emit backgroundTasksVisibleChanged();
    emit commands_.setBackgroundTasksVisible(on);
}

void AppController::setCamera(const QString& id)
{
    if (camera_ == id) {
        return;
    }
    camera_ = id;
    emit cameraChanged();
    emit commands_.setCamera(id);
}

void AppController::setLightTheme(const bool on)
{
    if (lightTheme_ == on) {
        return;
    }
    lightTheme_ = on;
    emit lightThemeChanged();
    emit commands_.setLightTheme(on);
}

void AppController::setScreenCapture(const bool on)
{
    if (screenCapture_ == on) {
        return;
    }
    screenCapture_ = on;
#ifdef Q_OS_ANDROID
    AndroidWindow::allowScreenCapture(on);
#endif
    emit screenCaptureChanged();
    emit commands_.setScreenCapture(on);
}

void AppController::setKeyboardInset(const qreal inset)
{
    if (qFuzzyCompare(keyboardInset_ + 1, inset + 1)) {
        return;
    }
    keyboardInset_ = inset;
    emit keyboardInsetChanged();
}

void AppController::setHardwareKeyboard(const bool on)
{
    if (hardwareKeyboard_ == on) {
        return;
    }
    hardwareKeyboard_ = on;
    emit hardwareKeyboardChanged();
}

void AppController::refreshCallSession()
{
    SessionController* calling = nullptr;
    for (SessionController* const ctrl : std::as_const(sessions_)) {
        if (ctrl->callState() != QLatin1String("idle")) {
            calling = ctrl;
            break;
        }
    }
    if (callSession_ != calling) {
        callSession_ = calling;
        emit callSessionChanged();
    }
}

namespace {

const QString kAvatarPickPrefix = QStringLiteral("avatar-pick:");
const QString kStoryPickPrefix = QStringLiteral("story-pick:");

// QML reads a content address only from the document providers; the picker's is not one.
QString keepPickedPicture(const QString& uri, const QString& prefix)
{
    const PreparedPicture picture = preparePictureFile(uri);
    const QString key = prefix + newE2eId();
    if (picture.isEmpty() || !PictureStore::instance().hold(kAppPictures, key, picture.bytes)) {
        return {};
    }
    return key;
}

}  // namespace

void AppController::takeAvatarPick(const QString& uri)
{
    dropAvatarPick();
    if (uri.isEmpty()) {
        emit avatarPicked({});
        return;
    }
    const QString key = keepPickedPicture(uri, kAvatarPickPrefix);
    if (key.isEmpty()) {
        emit avatarPickFailed(tr("This picture cannot be read"));
        return;
    }
    avatarPickKey_ = key;
    emit avatarPicked(PictureStore::url(kAppPictures, key));
}

void AppController::dropAvatarPick()
{
    if (!avatarPickKey_.isEmpty()) {
        PictureStore::instance().remove(kAppPictures, std::exchange(avatarPickKey_, {}));
    }
}

void AppController::setCallScreenShown(const bool shown)
{
    emit commands_.callScreenShown(shown);
}

void AppController::setWindowShown(const bool shown)
{
    emit commands_.windowShown(shown);
#ifndef Q_OS_ANDROID
    windowShown_ = shown;
    setInFront(appActive_ && windowShown_);
#endif
}

void AppController::setSpeakerOn(const bool on)
{
    if (speakerOn_ == on) {
        return;
    }
    speakerOn_ = on;
    emit speakerOnChanged();
    emit commands_.setSpeakerOn(on);
}

void AppController::answerRinging()
{
    SessionController* const ctrl = sessionFor(ringingAccount_);
    if (ctrl == nullptr) {
        answerWhenRinging_ = !attached_;
        return;
    }
    if (ctrl->accountId() != activeId_) {
        switchTo(ctrl->accountId());
    }
    emit raiseRequested();
    ctrl->acceptCall();
}

void AppController::declineRinging()
{
    if (SessionController* const ctrl = sessionFor(ringingAccount_)) {
        ctrl->declineCall();
    }
}

int AppController::unreadElsewhere() const
{
    int total = 0;
    for (const AccountRow& row : accountStatuses_) {
        if (row.open && row.id != activeId_) {
            total += row.unread;
        }
    }
    return total;
}

bool AppController::activeLockable() const
{
    return std::any_of(accountStatuses_.cbegin(), accountStatuses_.cend(),
        [this](const AccountRow& row) { return row.id == activeId_ && row.open && row.encrypted; });
}

void AppController::createAccount(const QString& name, const QString& passphrase)
{
    emit commands_.createAccount(name, passphrase);
}

void AppController::openAccount(const QString& id, const QString& passphrase)
{
    emit commands_.openAccount(id, passphrase);
}

void AppController::cancelUnlock()
{
    emit commands_.cancelUnlock();
}

void AppController::importAccount(const QString& name, const QString& fileUrl,
    const QString& password, const QString& atRestPassphrase)
{
    emit commands_.importAccount(name, dialogTarget(fileUrl), password, atRestPassphrase);
}

void AppController::startPairing(const QString& link, const QString& atRestPassphrase)
{
    emit commands_.startPairing(link, atRestPassphrase);
}

void AppController::submitPairCode(const QString& code)
{
    emit commands_.submitPairCode(code);
}

void AppController::cancelPairing()
{
    emit commands_.cancelPairing();
}

void AppController::prepareForExit()
{
    emit commands_.quit();
}

void AppController::closeAllSessions()
{
    emit commands_.closeAllSessions();
}

void AppController::deleteAccount(const QString& id)
{
    emit commands_.deleteAccount(id);
}

void AppController::deleteAccountAfterUnlock(const QString& id)
{
    emit commands_.deleteAccountAfterUnlock(id);
}

void AppController::leaveAccount(const QString& id)
{
    emit commands_.leaveAccount(id);
}

void AppController::forgetAccountLocally(const QString& id)
{
    emit commands_.forgetAccountLocally(id);
}

void AppController::lockAccount(const QString& id)
{
    emit commands_.lockAccount(id);
}

void AppController::switchToNumber(const int number)
{
    if (number < 1 || number > accountStatuses_.size()) {
        return;
    }
    switchTo(accountStatuses_.at(number - 1).id);
}

void AppController::switchTo(const QString& id)
{
    emit commands_.switchTo(id);
}

void AppController::openConversationOf(const QString& accountId, const QString& peer)
{
    SessionController* const ctrl = sessionFor(accountId);
    if (ctrl == nullptr || !ctrl->historyIsOpen()) {
        pendingConversation_ = {accountId, peer};
        return;
    }
    pendingConversation_ = {};
    switchTo(accountId);
    ctrl->openConversation(peer);
}

void AppController::setOnline(const QString& id, const bool on)
{
    emit commands_.setOnline(id, on);
}

void AppController::setPortable(const bool on)
{
    emit commands_.setPortable(on);
}

QString AppController::i2pdVersion() const
{
    return QString::fromStdString(bazarish::i2p::routerVersion());
}

QString AppController::appVersion() const
{
    return QString::fromLatin1(bazarish::kBuildVersion);
}

QVariantList AppController::licenses() const
{
    QFile file(QStringLiteral(":/licenses/licenses.json"));
    if (!file.open(QIODevice::ReadOnly)) {
        throw std::runtime_error("the licence list is not in the build");
    }
    return licenseEntries(file.readAll());
}

void AppController::applyPendingLink()
{
    if (pendingLink_.isEmpty()) {
        return;
    }
    const QString link = pendingLink_;
    pendingLink_.clear();
    openLink(link);
}

bool AppController::isAppLink(const QString& link) const
{
    return !bazarish::linkTail(link.trimmed().toStdString()).empty();
}

QString AppController::humanBytes(const qint64 bytes)
{
    return app::humanBytes(bytes);
}

QString AppController::humanUptime(const qint64 seconds)
{
    const qint64 minutes = seconds / kSecondsPerMinute;
    const qint64 hours = minutes / kMinutesPerHour;
    if (hours >= kHoursPerDay) {
        return tr("%1 d %2 h").arg(hours / kHoursPerDay).arg(hours % kHoursPerDay);
    }
    if (hours > 0) {
        return tr("%1 h %2 min").arg(hours).arg(minutes % kMinutesPerHour);
    }
    return tr("%1 min").arg(minutes);
}

void AppController::openLink(const QString& link)
{
    const std::string tail = bazarish::linkTail(link.trimmed().toStdString());
    const auto kindIs = [&tail](const char* const kind) { return tail.starts_with(kind); };
    const bool sign = kindIs(bazarish::kSignKind);
    const QString uri
        = QString::fromStdString(sign ? bazarish::schemeLink(tail) : bazarish::webLink(tail));
    if (kindIs(bazarish::kPairKind)) {
        emit raiseRequested();
        emit pairLinkOpened(uri);
        return;
    }
    if (kindIs(bazarish::kGatewayKind)) {
        const std::optional<client::GatewayAddress> gateway
            = client::GatewayAddress::fromLink(uri.toStdString());
        if (!gateway.has_value()) {
            emit linkRefused(tr("This gateway link is damaged"));
            return;
        }
        emit raiseRequested();
        emit gatewayLinkOpened(uri, QString::fromStdString(gateway->host));
        return;
    }
    const bool invite = kindIs(bazarish::kInviteKind);
    const bool ownServer = kindIs(bazarish::kBotHostKind) || kindIs(bazarish::kGatewayAdminKind)
        || kindIs(bazarish::kServerAdminKind);
    if (!invite && !sign && !ownServer && !kindIs(bazarish::kServerKind)) {
        bazarish::log::warn("asked to open a link this client does not know: {}",
            tail.substr(0, std::min(tail.find('?'), kLoggedKindChars)));
        emit linkRefused(tr("This link is not one Bazarish knows"));
        return;
    }
    emit raiseRequested();
    if (sessions_.isEmpty()) {
        pendingLink_ = uri;
        return;
    }
    if (invite) {
        emit inviteLinkOpened(uri);
        return;
    }
    if (sign) {
        emit signLinkOpened(uri);
        return;
    }
    if (ownServer) {
        emit ownServerLinkOpened(uri);
        return;
    }
    emit serverLinkOpened(uri);
}

QString AppController::pairLinkProblem(const QString& link) const
{
    const QString typed = link.trimmed();
    if (typed.isEmpty()) {
        return {};
    }
    try {
        (void)bazarish::parsePairLink(typed.toStdString());
    } catch (const std::exception&) {
        return tr("This is not a pairing link");
    }
    return {};
}

bool AppController::portable() const
{
    return client::AccountManager::portable();
}

bool AppController::inBackGestureEdge(const qreal x, const qreal width) const
{
#ifdef Q_OS_ANDROID
    const qreal ratio = QGuiApplication::primaryScreen()->devicePixelRatio();
    return x < AndroidWindow::gestureEdgeLeft() / ratio
        || x > width - AndroidWindow::gestureEdgeRight() / ratio;
#else
    Q_UNUSED(x);
    Q_UNUSED(width);
    return false;
#endif
}

bool AppController::backgroundRestricted() const
{
#ifdef Q_OS_ANDROID
    return AndroidWindow::backgroundRestricted();
#else
    return false;
#endif
}

void AppController::openBackgroundSettings() const
{
#ifdef Q_OS_ANDROID
    AndroidWindow::openBackgroundSettings();
#endif
}

bool AppController::fullScreenCallsRestricted() const
{
#ifdef Q_OS_ANDROID
    return AndroidWindow::fullScreenCallsRestricted();
#else
    return false;
#endif
}

void AppController::openFullScreenCallsSettings() const
{
#ifdef Q_OS_ANDROID
    AndroidWindow::openFullScreenCallsSettings();
#endif
}

bool AppController::linksHandled() const
{
#ifdef Q_OS_ANDROID
    return AndroidWindow::linksHandled();
#else
    return true;
#endif
}

void AppController::askNotifications() const
{
#ifdef Q_OS_ANDROID
    AndroidWindow::askNotifications();
#endif
}

void AppController::openLinkSettings() const
{
#ifdef Q_OS_ANDROID
    AndroidWindow::openLinkSettings();
#endif
}

bool AppController::canPickPictures() const
{
#ifdef Q_OS_ANDROID
    return AndroidWindow::canPickPictures();
#else
    return true;
#endif
}

void AppController::pickPictures()
{
    pickingStory_ = false;
#ifdef Q_OS_ANDROID
    AndroidWindow::pickPictures(true);
#endif
}

void AppController::pickStoryMedia()
{
    pickingStory_ = true;
#ifdef Q_OS_ANDROID
    AndroidWindow::pickPictures(false);
#endif
}

void AppController::takePicked(const QStringList& uris)
{
    if (!pickingStory_) {
        emit picturesPicked(uris);
        return;
    }
    pickingStory_ = false;
    if (!uris.isEmpty()) {
        takeStoryPick(uris.first());
    }
}

void AppController::dropStoryPick()
{
    if (!storyPickKey_.isEmpty()) {
        PictureStore::instance().remove(kAppPictures, std::exchange(storyPickKey_, {}));
    }
}

void AppController::takeStoryPick(const QString& uri)
{
    dropStoryPick();
    if (!isDocumentUri(uri) || mimeOf(uri).startsWith(QStringLiteral("video/"))) {
        emit storyMediaPicked(uri, uri);
        return;
    }
    const QString key = keepPickedPicture(uri, kStoryPickPrefix);
    if (key.isEmpty()) {
        emit storyPickFailed(tr("This picture cannot be read"));
        return;
    }
    storyPickKey_ = key;
    emit storyMediaPicked(uri, PictureStore::url(kAppPictures, key));
}

void AppController::pickAvatar() const
{
#ifdef Q_OS_ANDROID
    AndroidWindow::pickAvatar();
#endif
}

void AppController::requestUnlocked()
{
#ifdef Q_OS_ANDROID
    AndroidWindow::dismissKeyguard();
#else
    emit unlocked();
#endif
}

bool AppController::closeTopPopup(QQuickWindow* const window) const
{
    return bazarish::app::closeTopPopup(window);
}

void AppController::forgetFocusOnClose(QQuickItem* const overlay) const
{
    bazarish::app::forgetFocusOnClose(overlay);
}

void AppController::paintSystemBars(const QColor& color) const
{
#ifdef Q_OS_ANDROID
    AndroidWindow::paintSystemBars(lightTheme_, color);
#else
    Q_UNUSED(color);
#endif
}

QVariantList AppController::uiAutoLockChoices()
{
    QVariantList choices;
    for (const int seconds : kUiAutoLockChoices) {
        choices.push_back(seconds);
    }
    return choices;
}

QString AppController::autoLockLabel(const int seconds) const
{
    if (seconds == 0) {
        return tr("Off");
    }
    if (seconds < kSecondsPerMinute) {
        return tr("%1 seconds").arg(seconds);
    }
    const int minutes = seconds / kSecondsPerMinute;
    if (minutes < kMinutesPerHour) {
        return minutes == 1 ? tr("1 minute") : tr("%1 minutes").arg(minutes);
    }
    const int hours = minutes / kMinutesPerHour;
    return hours == 1 ? tr("1 hour") : tr("%1 hours").arg(hours);
}

QString AppController::intruderPhoto() const
{
    return intruderHasPhoto_ ? PictureStore::url(kAppPictures, kIntruderPhotoKey) : QString();
}

void AppController::lockUi()
{
    emit uiLockRequestedHere();
    emit commands_.lockUi();
}

void AppController::unlockUi(const QString& pin)
{
    emit commands_.unlockUi(pin);
}

void AppController::enableUiLock(const QString& pin)
{
    emit commands_.enableUiLock(pin);
}

void AppController::disableUiLock()
{
    emit commands_.disableUiLock();
}

void AppController::setUiAutoLock(const int seconds)
{
    emit commands_.setUiAutoLock(seconds);
}

void AppController::setUiLockFingerprint(const bool on)
{
    emit commands_.setUiLockFingerprint(on);
}

void AppController::setUiLockHidesAll(const bool on)
{
    emit commands_.setUiLockHidesAll(on);
}

bool AppController::cameraAllowed() const
{
    return qApp->checkPermission(QCameraPermission{}) == Qt::PermissionStatus::Granted;
}

void AppController::askForCamera()
{
    qApp->requestPermission(QCameraPermission{}, this, [this](const QPermission& asked) {
        emit cameraAnswered(asked.status() == Qt::PermissionStatus::Granted);
    });
}

void AppController::setUiLockPhoto(const bool on)
{
    emit commands_.setUiLockPhoto(on);
}

void AppController::keepIntruderPhoto(QObject* const shot)
{
    const auto* const photo = qobject_cast<const PhotoShot*>(shot);
    if (photo == nullptr || photo->picture().isEmpty()) {
        bazarish::log::warn("app lock: the front camera gave no photograph");
        return;
    }
    emit commands_.keepIntruderPhoto(photo->picture().bytes);
}

void AppController::intruderSeen()
{
    emit commands_.intruderSeen();
}

bool AppController::fingerprintReady() const
{
#ifdef Q_OS_ANDROID
    return AndroidWindow::fingerprintReady();
#else
    return false;
#endif
}

void AppController::askFingerprint()
{
#ifdef Q_OS_ANDROID
    AndroidWindow::askFingerprint(tr("Unlock Bazarish"), tr("Enter the password"));
#endif
}

void AppController::confirmOwner()
{
#ifdef Q_OS_ANDROID
    if (!AndroidWindow::confirmOwner(tr("Confirm it is you"))) {
        emit ownerConfirmed(false, tr("The phone needs a screen lock"));
    }
#else
    QMetaObject::invokeMethod(
        this, [this]() { emit ownerConfirmed(true, {}); }, Qt::QueuedConnection);
#endif
}

void AppController::fingerprintDone(const bool ok)
{
    if (ok) {
        emit commands_.unlockUiByOwner();
    }
    emit fingerprintAnswered(ok);
}

void AppController::ownerDone(const bool ok)
{
    emit ownerConfirmed(ok, {});
}

void AppController::setInFront(const bool on)
{
    if (inFront_ == on) {
        return;
    }
    inFront_ = on;
    emit inFrontChanged();
    emit commands_.windowActive(on);
}

void AppController::setWindowFocused(const bool on)
{
    if (windowFocused_ == on) {
        return;
    }
    windowFocused_ = on;
    emit windowFocusedChanged();
}

void AppController::moveToBackground() const
{
#ifdef Q_OS_ANDROID
    AndroidWindow::moveToBackground();
#endif
}

QString AppController::dataLocation() const
{
    return pathText(client::AccountManager::dataRoot());
}

bool AppController::clipboardHasImage() const
{
#ifdef Q_OS_ANDROID
    return AndroidWindow::clipboardHasPicture();
#else
    const QClipboard* const clipboard = QGuiApplication::clipboard();
    return clipboard != nullptr && !clipboard->image().isNull();
#endif
}

void AppController::holdFeedback() const
{
#ifdef Q_OS_ANDROID
    AndroidWindow::holdFeedback();
#endif
}

void AppController::tapFeedback() const
{
#ifdef Q_OS_ANDROID
    AndroidWindow::tapFeedback();
#endif
}

bool AppController::clipboardOffersPaste(const bool pictures) const
{
#ifdef Q_OS_ANDROID
    return AndroidWindow::clipboardOffers(pictures);
#else
    const QClipboard* const clipboard = QGuiApplication::clipboard();
    const QMimeData* const data = clipboard == nullptr ? nullptr : clipboard->mimeData();
    return data != nullptr && (data->hasText() || (pictures && data->hasImage()));
#endif
}

QString AppController::markupHtml(const QString& text, const QColor& actionColor,
    const QColor& chipColor, const QColor& codeColor, const QColor& codeTextColor,
    const QStringList& mentionNames, const QColor& mentionColor, const bool sendLinks) const
{
    return markup::toHtml(text,
        markup::Colors{actionColor.name(), chipColor.name(), codeColor.name(),
            codeTextColor.name(), mentionColor.name()},
        mentionNames, sendLinks ? markup::SendRuns::eLinks : markup::SendRuns::eText);
}

QString AppController::markupPlain(const QString& text) const
{
    return markup::toPlain(text);
}

QString AppController::roundPicture(const QString& dataUrl) const
{
    const QImage picture = AvatarStore::decode(
        QByteArray::fromBase64(dataUrl.section(QLatin1Char(','), 1).toLatin1()));
    if (picture.isNull()) {
        return {};
    }
    QByteArray png;
    QBuffer buffer(&png);
    if (!buffer.open(QIODevice::WriteOnly)
        || !circled(avatarImage({}, picture, kRoundPictureSide)).save(&buffer, "PNG")) {
        throw std::runtime_error("a round picture could not be encoded");
    }
    return QStringLiteral("data:image/png;base64,") + QString::fromLatin1(png.toBase64());
}

QString AppController::linksHtml(const QString& text) const
{
    return markup::linksHtml(text);
}

int AppController::utf8Bytes(const QString& text)
{
    return static_cast<int>(text.toUtf8().size());
}

QString AppController::cutToUtf8Bytes(const QString& text, const int bytes)
{
    int used = 0;
    qsizetype end = 0;
    while (end < text.size()) {
        const qsizetype step = text.at(end).isHighSurrogate() && end + 1 < text.size() ? 2 : 1;
        const int width = static_cast<int>(text.mid(end, step).toUtf8().size());
        if (used + width > bytes) {
            break;
        }
        used += width;
        end += step;
    }
    return text.left(end);
}

int AppController::emojiCount(const QString& text) const
{
    return emojiOnlyCount(text);
}

void AppController::copyText(const QString& text) const
{
    if (QClipboard* const clipboard = QGuiApplication::clipboard()) {
        clipboard->setText(text);
    }
}

void AppController::holdSelection(QObject* const field) const
{
    bazarish::app::holdSelection(field);
}

void AppController::retranslate()
{
    for (SessionController* const session : sessions_) {
        session->retranslate();
    }
}

void AppController::requestAddAccount()
{
    emit showPicker();
}

}  // namespace bazarish::app
