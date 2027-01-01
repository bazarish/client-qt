// Bazarish project (c) 2026
#include "SessionWorker.hpp"

#include "DownloadRow.hpp"
#include "DelegationRenewal.hpp"
#include "VideoConversion.hpp"
#include "Background.hpp"

#include "PathText.hpp"
#include "LinkFailureText.hpp"
#include "SessionShared.hpp"

#include "Documents.hpp"

#include "QtAudioIo.hpp"
#ifdef Q_OS_ANDROID
#include "AndroidCallAudio.hpp"
#endif
#include "I2pRouter.hpp"
#include "FederationFetch.hpp"

#include "DeliveryStatus.hpp"
#include "SystemNotes.hpp"
#include "DevicePairing.hpp"
#include "ServiceSchedule.hpp"
#include "MessageTypes.hpp"
#include "Session.hpp"
#include "PostIfHeld.hpp"

#include <bazarish/Bytes.hpp>
#include <bazarish/Clock.hpp>
#include <bazarish/Crypto.hpp>
#include <bazarish/Descriptor.hpp>
#include <bazarish/Devices.hpp>
#include <bazarish/Errors.hpp>
#include <bazarish/RegistryCbor.hpp>
#include <bazarish/RegistryChannel.hpp>
#include <bazarish/RegistryRules.hpp>
#include <bazarish/RegistryWallet.hpp>
#include <bazarish/I2p.hpp>
#include <bazarish/I2pAddress.hpp>
#include <bazarish/Limits.hpp>
#include <bazarish/Portal.hpp>

#pragma push_macro("emit")
#undef emit
#include <bazarish/Log.hpp>
#pragma pop_macro("emit")

#include <QByteArray>
#include <QDateTime>
#include <QEvent>
#include <QSet>
#include <chrono>
#include <QTimer>
#include <cstring>

#include <algorithm>
#include <array>
#include <ctime>
#include <exception>
#include <stdexcept>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

namespace bazarish::app {

struct ResolvedContactAddQueue {
    std::mutex mutex;
    struct Entry {
        QString opId;
        bazarish::client::Session::ContactCardResolved resolved;
    };
    std::vector<Entry> results;
    std::vector<std::pair<QString, QString>> stages;
};

struct AliasErrandQueue {
    std::mutex mutex;
    std::vector<bazarish::client::Session::AliasErrandResult> results;
};

using bazarish::client::IncomingMessage;
using bazarish::client::ServerEndpoint;
using bazarish::client::Session;

namespace {
constexpr std::size_t kContactRequestIdBytes = 8;
constexpr int kDownloadsEveryMs = 2000;
constexpr char kMagnetScheme[] = "magnet:";

bool codeIsWhole(const QString& code)
{
    try {
        (void)bazarish::registry::parseCanonicalCbor(bazarish::fromBase64Url(code.trimmed().toStdString()));
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

QString registryStageText(const bazarish::client::FetchStage stage)
{
    switch (stage) {
    case bazarish::client::FetchStage::eTakingDest:
        return SessionWorker::tr("Taking an address");
    case bazarish::client::FetchStage::eBuildingDest:
        return SessionWorker::tr("Building tunnels");
    case bazarish::client::FetchStage::eReaching:
        return SessionWorker::tr("Opening a connection");
    case bazarish::client::FetchStage::eSending:
        return SessionWorker::tr("Sending the request");
    case bazarish::client::FetchStage::eWaiting:
        return SessionWorker::tr("Waiting for the answer");
    }
    throw std::logic_error("no words for this registry stage");
}

QString noteForFetchStage(const bazarish::client::FetchStage stage)
{
    switch (stage) {
    case bazarish::client::FetchStage::eTakingDest:
        return encodeSystemNote(QT_TR_NOOP("choosing an address..."));
    case bazarish::client::FetchStage::eBuildingDest:
        return encodeSystemNote(QT_TR_NOOP("preparing an address..."));
    case bazarish::client::FetchStage::eReaching:
        return encodeSystemNote(QT_TR_NOOP("connecting over I2P..."));
    case bazarish::client::FetchStage::eSending:
        return encodeSystemNote(QT_TR_NOOP("sending the request..."));
    case bazarish::client::FetchStage::eWaiting:
        return encodeSystemNote(QT_TR_NOOP("waiting for an answer..."));
    }
    throw std::logic_error("no note for this contact-card fetch stage");
}

QString noteForCardStep(const bazarish::client::Session::CardStep step, const QString& alias,
    const QString& fetchStage)
{
    using Step = bazarish::client::Session::CardStep;
    switch (step) {
    case Step::eLookingUpAlias:
        return fetchStage.isEmpty()
            ? encodeSystemNote(QT_TR_NOOP("Looking up %1 in the alias registry..."), {alias})
            : encodeSystemNote(QT_TR_NOOP("Looking up %1 in the alias registry: %2"),
                {alias, fetchStage});
    case Step::eFetchingCard:
        return fetchStage.isEmpty()
            ? encodeSystemNote(QT_TR_NOOP("Fetching the contact card..."))
            : encodeSystemNote(QT_TR_NOOP("Fetching the contact card: %1"), {fetchStage});
    }
    throw std::logic_error("no note for this contact-add step");
}

QString noteForCallStage(const bazarish::client::Session::CallStage stage)
{
    using bazarish::client::Session;
    switch (stage) {
    case Session::CallStage::eNone:
        return QString();
    case Session::CallStage::ePreparing:
        return encodeSystemNote(QT_TR_NOOP("Preparing your call address"));
    case Session::CallStage::eDelivering:
        return encodeSystemNote(QT_TR_NOOP("Delivering the invitation"));
    case Session::CallStage::eDelivered:
        return encodeSystemNote(QT_TR_NOOP("Invitation delivered"));
    case Session::CallStage::eRinging:
        return encodeSystemNote(QT_TR_NOOP("Their device is ringing"));
    case Session::CallStage::eOpening:
        return encodeSystemNote(QT_TR_NOOP("Opening the audio path"));
    }
    throw std::logic_error("no note for this call stage");
}

QString textForTransferStage(const bazarish::client::TransferStage stage)
{
    using bazarish::client::TransferStage;
    switch (stage) {
    case TransferStage::eNone:
    case TransferStage::eSeeding:
    case TransferStage::eNotSeeded:
    case TransferStage::eFileMissing:
    case TransferStage::eFileChanged:
        return QString();
    case TransferStage::eAsking:
        return QObject::tr("Sending the request...");
    case TransferStage::eAwaitingAnswer:
        return QObject::tr("Waiting for an answer...");
    case TransferStage::eEncrypting:
        return QObject::tr("Encrypting...");
    case TransferStage::eMakingAddress:
        return QObject::tr("Making an address");
    case TransferStage::ePublishing:
        return QObject::tr("Publishing the address");
    case TransferStage::eSending:
        return QObject::tr("Sending...");
    case TransferStage::eConnecting:
        return QObject::tr("Connecting...");
    case TransferStage::eReceiving:
        return QObject::tr("Receiving...");
    case TransferStage::ePaused:
        return QObject::tr("Stopped");
    }
    throw std::logic_error("no text for this transfer stage");
}

QString seedStateOf(const bazarish::client::TransferStage stage, const int peers, const std::uint64_t rate)
{
    using bazarish::client::TransferStage;
    switch (stage) {
    case TransferStage::eSeeding:
        return QStringLiteral("seeding:%1:%2").arg(peers).arg(rate);
    case TransferStage::eNotSeeded:
        return QStringLiteral("stopped");
    case TransferStage::eFileMissing:
        return QStringLiteral("missing");
    case TransferStage::eFileChanged:
        return QStringLiteral("changed");
    default:
        return QString();
    }
}

class WorkerOp {
public:
    WorkerOp(SessionWorker& worker, const QString& id, const QString& kind,
        const QString& title, const QString& status)
        : worker_(worker)
        , id_(id)
    {
        emit worker_.opBegin(id_, kind, title, status);
    }
    WorkerOp(const WorkerOp&) = delete;
    WorkerOp& operator=(const WorkerOp&) = delete;
    ~WorkerOp() { emit worker_.opDone(id_, ok_, status_); }

    void succeed(const QString& status)
    {
        ok_ = true;
        status_ = status;
    }
    void fail(const QString& status)
    {
        ok_ = false;
        status_ = status;
    }

private:
    SessionWorker& worker_;
    const QString id_;
    bool ok_ = false;
    QString status_ = SessionWorker::tr("Failed");
};

bazarish::client::Task<> toldAsDone(
    bazarish::client::Task<QString> work, const std::shared_ptr<WorkerOp> op)
{
    const QString done = co_await work;
    op->succeed(done);
}

bool wasDropped(const std::exception_ptr& failure)
{
    try {
        if (failure) {
            std::rethrow_exception(failure);
        }
    } catch (const bazarish::client::TaskDropped&) {
        return true;
    } catch (const std::exception&) {
        // error-hiding: allowed - the caller tells every other failure
        return false;
    }
    return false;
}

void withFailure(
    const std::exception_ptr& failure, const std::function<void(const std::exception&)>& tell)
{
    try {
        std::rethrow_exception(failure);
    } catch (const std::exception& error) {
        // error-hiding: allowed - handed to the caller, who reports it
        tell(error);
    }
}

constexpr std::chrono::milliseconds kSlowPass{400};

constexpr std::chrono::milliseconds kSlowStretch{200};

constexpr int kFirstClientError = 400;
constexpr int kFirstServerError = 500;

constexpr double kLargestByte = 255.0;
constexpr qint64 kAliasRenewNoticeSeconds = 30 * 24 * 3600;
constexpr std::uint64_t kAliasRenewYears = 1;
constexpr int kUsdShownDecimals = 2;
using bazarish::registry::kMicroUsdPerUsd;

constexpr int kCallWatchIntervalMs = 100;
// A router that has just started cannot find the server yet; it is asked again quietly.
constexpr std::chrono::seconds kAddressLookupRetry{5};
constexpr std::chrono::minutes kAddressLookupPatience{3};

QVariantMap wireLine(const bazarish::client::WireEvent& event)
{
    return {
        {QStringLiteral("at"), QVariant::fromValue(event.atMillis)},
        {QStringLiteral("outgoing"), event.outgoing},
        {QStringLiteral("what"), QString::fromStdString(event.what)},
        {QStringLiteral("status"), QString::fromStdString(event.status)},
        {QStringLiteral("detail"), QString::fromStdString(event.detail)},
    };
}

bazarish::DeviceRole roleOf(const bool primary)
{
    return primary ? bazarish::DeviceRole::ePrimary : bazarish::DeviceRole::eSecondary;
}

QVariantList aliasHoldingRows(const std::vector<bazarish::client::Session::AliasHolding>& held)
{
    QVariantList rows;
    for (const bazarish::client::Session::AliasHolding& holding : held) {
        QVariantMap row;
        row[QStringLiteral("alias")] = QString::fromStdString(holding.alias);
        row[QStringLiteral("word")] = QString::fromStdString(holding.word);
        row[QStringLiteral("resolving")] = holding.bound;
        row[QStringLiteral("live")] = holding.bound && holding.live;
        const QString until
            = QDateTime::fromSecsSinceEpoch(holding.notAfter).date().toString(QStringLiteral("yyyy-MM-dd"));
        row[QStringLiteral("term")] = SessionWorker::tr("until %1").arg(until);
        row[QStringLiteral("paidUntil")] = SessionWorker::tr("Paid until %1").arg(until);
        const bool renewable = bazarish::registry::prepaidWithin(
            static_cast<std::uint64_t>(holding.notAfter) + kAliasRenewYears * bazarish::registry::kYearSeconds,
            static_cast<std::uint64_t>(QDateTime::currentSecsSinceEpoch()));
        row[QStringLiteral("renewRefusal")] = renewable ? QString()
            : SessionWorker::tr("An alias is paid for at most %1 years ahead")
                  .arg(bazarish::registry::kMaxPrepaidYears);
        rows << row;
    }
    return rows;
}

QString aliasHoldingsNote(const std::vector<bazarish::client::Session::AliasHolding>& held,
    const std::optional<std::uint64_t>& balanceUsd)
{
    if (!balanceUsd.has_value()) {
        return QString();
    }
    const qint64 renewingBy = QDateTime::currentSecsSinceEpoch() + kAliasRenewNoticeSeconds;
    std::uint64_t due = 0;
    for (const bazarish::client::Session::AliasHolding& holding : held) {
        if (holding.notAfter <= renewingBy) {
            due += bazarish::client::Session::aliasPriceUsd(holding.alias);
        }
    }
    if (due <= *balanceUsd) {
        return QString();
    }
    return SessionWorker::tr("The wallet does not cover the next renewal");
}

QString usdText(const std::uint64_t microUsd)
{
    return QString::number(static_cast<double>(microUsd) / kMicroUsdPerUsd, 'f', kUsdShownDecimals);
}

// The recipient's server answers in its own English; what it means is said in the app's language.
QString refusalText(const bazarish::client::OutboundCourier::Outcome& outcome)
{
    if (outcome.reason != bazarish::client::NotStored::eRefused) {
        return notStoredText(outcome.reason);
    }
    const std::optional<bazarish::ErrorCode> code
        = bazarish::errorCodeFromString(outcome.errorCode);
    if (code == bazarish::ErrorCode::eStorageFull) {
        return SessionWorker::tr("The recipient's mailbox is full");
    }
    if (code == bazarish::ErrorCode::eMessageTooLarge) {
        return SessionWorker::tr("The message is too large for the recipient's server");
    }
    if (code == bazarish::ErrorCode::eContactRateLimited) {
        return SessionWorker::tr("Too many messages to this contact this minute");
    }
    return SessionWorker::tr("The recipient's server refused this message");
}

QString contactRefusalText(const bazarish::client::OutboundCourier::Outcome& outcome)
{
    if (outcome.reason != bazarish::client::NotStored::eRefused) {
        return notStoredText(outcome.reason);
    }
    if (bazarish::errorCodeFromString(outcome.errorCode)
        == bazarish::ErrorCode::eContactRequestTooLarge) {
        return SessionWorker::tr("The contact request is too long");
    }
    return SessionWorker::tr("The contact's server refused the request");
}

FarSide cardStepSide(const bazarish::client::Session::CardStep step)
{
    using Step = bazarish::client::Session::CardStep;
    switch (step) {
    case Step::eLookingUpAlias:
        return FarSide::eRegistry;
    case Step::eFetchingCard:
        return FarSide::eContactServer;
    }
    throw std::logic_error("no far side for this card step");
}

void postToWorker(SessionPostHold& hold, std::function<void(SessionWorker&)> action)
{
    if (!postIfHeld(hold.guard, hold.target, std::move(action))) {
        bazarish::log::warn("a background result did not reach the session worker");
    }
}

// Emits from the calling thread, as a watch reports in step with the send it belongs to.
void withHeldWorker(SessionPostHold& hold, const std::function<void(SessionWorker&)>& action)
{
    const std::lock_guard<std::mutex> lock(hold.guard);
    // ownership: allowed - read under the guard its holder clears it with
    SessionWorker* const worker = hold.target.load();
    if (worker != nullptr) {
        action(*worker);
    }
}

bazarish::client::DeliveryWatch watchFor(
    const std::shared_ptr<SessionPostHold>& hold, const qint64 localId)
{
    bazarish::client::DeliveryWatch watch;
    watch.onPhase = [hold, localId](const std::string& phase) {
        withHeldWorker(*hold, [localId, &phase](SessionWorker& worker) {
            if (phase == bazarish::client::kPhaseOffline) {
                emit worker.sendProgress(localId, DeliveryStatus::Queued);
            } else if (phase == bazarish::client::kPhasePreparing
                || phase == bazarish::client::kPhaseDialing
                || phase == bazarish::client::kPhaseWaiting) {
                emit worker.sendProgress(localId, DeliveryStatus::Delivering);
            }
            emit worker.sendPhase(localId, QString::fromStdString(phase));
        });
    };
    watch.onOutcome
        = [hold, localId](const bazarish::client::OutboundCourier::Outcome& outcome) {
              withHeldWorker(*hold, [localId, &outcome](SessionWorker& worker) {
                  if (!QMetaObject::invokeMethod(&worker, "refreshContacts", Qt::QueuedConnection)) {
                      bazarish::log::warn("contacts were not refreshed after a delivery");
                  }
                  if (outcome.stored) {
                      emit worker.sendProgress(localId, DeliveryStatus::AtRecipientServer);
                      emit worker.sendResult(localId, true, {});
                      return;
                  }
                  emit worker.sendResult(localId, false, refusalText(outcome));
              });
          };
    return watch;
}

// An edit rides after its message was delivered or read; its own trip leaves that status alone.
bazarish::client::DeliveryWatch editWatch(const std::shared_ptr<SessionPostHold>& hold)
{
    bazarish::client::DeliveryWatch watch;
    watch.onOutcome = [hold](const bazarish::client::OutboundCourier::Outcome& outcome) {
        if (outcome.stored) {
            return;
        }
        withHeldWorker(*hold, [&outcome](SessionWorker& worker) {
            emit worker.actionFailed(SessionWorker::tr("The edit was not delivered: %1").arg(refusalText(outcome)));
        });
    };
    return watch;
}

QVariantMap overviewMap(const bazarish::client::AccountOverview& overview)
{
    QVariantList devices;
    for (const bazarish::client::OverviewDevice& device : overview.devices) {
        devices.append(QVariantMap{
            {QStringLiteral("deviceId"), QString::fromStdString(device.device)},
            {QStringLiteral("current"), device.current},
            {QStringLiteral("queue"), static_cast<qulonglong>(device.queued)},
        });
    }
    return {
        {QStringLiteral("known"), !overview.version.empty()},
        {QStringLiteral("dest"), QString::fromStdString(overview.dest)},
        {QStringLiteral("state"), QString::fromStdString(overview.state)},
        {QStringLiteral("transientExpires"), static_cast<qint64>(overview.transientExpires)},
        {QStringLiteral("usedBytes"), static_cast<qulonglong>(overview.usage.usedBytes)},
        {QStringLiteral("quotaBytes"), static_cast<qulonglong>(overview.usage.quotaBytes)},
        {QStringLiteral("devices"), devices},
    };
}

}  // namespace

SessionWorker::SessionWorker()
    : postHold_(std::make_shared<SessionPostHold>())
{
    postHold_->target.store(this);
}

SessionWorker::~SessionWorker()
{
    releasePostHold();
    stopEventWaiter();
    stopOverview();
    stopApprovalWaiter();
    stopFormerServerWaiter();
    stopErrands();
    stopAliasWork();
}

bool SessionWorker::event(QEvent* event)
{
    const bool handled = QObject::event(event);
    if (event->type() == QEvent::MetaCall) {
        sessionDutiesFailed_ = false;
        armSchedule();
    }
    return handled;
}

void SessionWorker::startMaintenance()
{
    if (maintenanceTimer_ == nullptr) {
        maintenanceTimer_ = new QTimer(this);
        maintenanceTimer_->setSingleShot(true);
        connect(maintenanceTimer_, &QTimer::timeout, this, &SessionWorker::maintain);
    }
    maintaining_ = true;
    armSchedule();
}

void SessionWorker::stopMaintenance()
{
    maintaining_ = false;
    if (maintenanceTimer_ != nullptr) {
        maintenanceTimer_->stop();
    }
}

std::optional<qint64> SessionWorker::transientCheckAtMs(const qint64 nowMs) const
{
    if (!session_ || !session_->isConnected()) {
        return std::nullopt;
    }
    return bazarish::client::cadencedAtMs(nowMs, lastTransientCheckMs_);
}

std::optional<qint64> SessionWorker::aliasAttemptAtMs() const
{
    if (!session_ || !session_->isConnected() || aliasErrandRunning_) {
        return std::nullopt;
    }
    return bazarish::client::cadencedAtMs(
        bazarish::client::secondToMs(session_->aliasServiceDueAt()), lastAliasServiceMs_);
}

void SessionWorker::armSchedule()
{
    if (!session_ || !maintaining_ || maintenanceTimer_ == nullptr) {
        return;
    }
    const qint64 now = nowMillis();
    const std::optional<qint64> sessionAt = sessionDutiesFailed_
        ? std::nullopt
        : bazarish::client::atMsAfter(now, session_->untilNextDue());
    const std::optional<std::chrono::milliseconds> wait = bazarish::client::waitForSoonest(
        now, {sessionAt, transientCheckAtMs(now), aliasAttemptAtMs()});
    if (!wait.has_value()) {
        maintenanceTimer_->stop();
        return;
    }
    maintenanceTimer_->start(*wait);
}

void SessionWorker::serviceAliasesIfDue()
{
    if (session_ && session_->isConnected() && session_->aliasServicingDue()) {
        startAliasErrand();
    }
}

void SessionWorker::startReceiving()
{
    startMaintenance();
    if (session_->approvalState().pending) {
        startApprovalWaiter();
    } else {
        startEventWaiter();
    }
    if (overviewOpen_) {
        watchOverview(true);
    }
}

void SessionWorker::startErrands()
{
    if (errands_.joinable() || !session_) {
        return;
    }
    bazarish::client::Session::ContactFetchContext context;
    try {
        context = session_->contactFetchContext();
    } catch (const std::exception& error) {
        bazarish::log::warn("no errands: {}", error.what());
        return;
    }
    errandsRunning_ = true;
    errands_ = std::thread([this, context]() {
        const std::unique_ptr<bazarish::client::Client> errands
            = bazarish::client::Session::makeEventClient(context);
        while (true) {
            std::vector<std::string> acks;
            bool releaseOverview = false;
            {
                std::unique_lock<std::mutex> lock(errandMutex_);
                errandWake_.wait(
                    lock, [this]() { return !errandsRunning_ || !errandQueue_.empty(); });
                if (!errandsRunning_ && errandQueue_.empty()) {
                    return;
                }
                if (errandQueue_.front().releaseOverview) {
                    releaseOverview = true;
                    errandQueue_.pop_front();
                }
                while (!releaseOverview && !errandQueue_.empty()
                    && !errandQueue_.front().releaseOverview
                    && acks.size() < bazarish::kMaxAckIdsPerRequest) {
                    acks.push_back(std::move(errandQueue_.front().pendingId));
                    errandQueue_.pop_front();
                }
            }
            if (releaseOverview) {
                try {
                    (void)errands->overview();
                } catch (const std::exception& error) {
                    bazarish::log::info("the held overview was not released: {}", error.what());
                }
                continue;
            }
            bool confirmed = false;
            try {
                errands->ack(acks);
                confirmed = true;
            } catch (const std::exception& error) {
                bazarish::log::warn(
                    "pending items not given back, owed to the next mail wait: {}", error.what());
                const std::lock_guard<std::mutex> lock(drainMutex_);
                owedAcks_.insert(owedAcks_.end(), acks.begin(), acks.end());
            }
            QMetaObject::invokeMethod(
                this,
                [this, released = std::move(acks), confirmed]() {
                    if (confirmed) {
                        noteAcknowledged(released);
                    }
                    if (session_) {
                        for (const std::string& pendingId : released) {
                            session_->forgetPending(pendingId);
                        }
                    }
                    settleDrain();
                },
                Qt::QueuedConnection);
        }
    });
}

void SessionWorker::stopErrands()
{
    if (!errands_.joinable()) {
        return;
    }
    {
        const std::lock_guard<std::mutex> lock(errandMutex_);
        errandsRunning_ = false;
        errandQueue_.clear();
    }
    errandWake_.notify_all();
    errands_.join();
}

void SessionWorker::startEventWaiter()
{
    if (eventWaiter_.joinable() || !session_) {
        return;
    }
    bazarish::client::Session::ContactFetchContext context;
    try {
        context = session_->contactFetchContext();
    } catch (const std::exception& error) {
        bazarish::log::warn("no event waiter: {}", error.what());
        return;
    }
    noteReceiving();
    eventWaiterRunning_ = std::make_shared<std::atomic<bool>>(true);
    mailGate_.restart();
    eventWaiter_ = std::thread([this, context, running = eventWaiterRunning_]() {
        std::shared_ptr<bazarish::client::Client> waiter;
        // A held wait answers late by design: until the server has answered, it is not held.
        bool answered = false;
        // What the first answer after coming online lists is the backlog.
        bool caughtUp = false;
        bool askedAfterRegistering = false;
        while (running->load()) {
            {
                // A held wait may name only so many unacknowledged items; past that it waits for the acks.
                std::unique_lock<std::mutex> lock(drainMutex_);
                drainDone_.wait(lock, [this, &running, &context]() {
                    return !running->load()
                        || (drainSettled_
                            && (!owedAcks_.empty()
                                || bazarish::client::Session::heldBack(*context.keptMail, takenMail_).size()
                                    <= bazarish::kMaxDeferredMailItems));
                });
            }
            if (answered && !mailGate_.pausedAfterAnswer()) {
                return;
            }
            mailGate_.asking();
            try {
                if (!waiter) {
                    waiter = bazarish::client::Session::makeEventClient(context);
                    waiter->onLinkStage([this](const bazarish::client::LinkStage stage) {
                        QMetaObject::invokeMethod(
                            this, [this, stage]() { emit syncLinkStage(stage); },
                            Qt::QueuedConnection);
                    });
                    const std::lock_guard<std::mutex> lock(waiterClientMutex_);
                    if (!running->load()) {
                        return;
                    }
                    waiterClient_ = waiter;
                }
                std::vector<std::string> owed;
                {
                    const std::lock_guard<std::mutex> lock(drainMutex_);
                    owed = owedAcks_;
                }
                if (!owed.empty()) {
                    waiter->ack(owed);
                    noteAcknowledged(owed);
                    const std::lock_guard<std::mutex> lock(drainMutex_);
                    owedAcks_.erase(owedAcks_.begin(),
                        owedAcks_.begin() + static_cast<std::ptrdiff_t>(owed.size()));
                }
                const std::vector<bazarish::client::PendingEntry> waiting
                    = bazarish::client::Session::waitForMail(*waiter,
                        answered ? bazarish::client::Client::MailWait::eHeld
                                 : bazarish::client::Client::MailWait::eAtOnce,
                        *context.keptMail, *context.devices, takenMail_);
                if (!running->load()) {
                    return;
                }
                if (!answered) {
                    bazarish::log::info("the server answered the mail wait");
                    QMetaObject::invokeMethod(
                        this,
                        [this, served = context.endpoint.serverFingerprint]() {
                            if (session_) {
                                storing([this, &served]() { session_->servedBy(served); });
                            }
                        },
                        Qt::QueuedConnection);
                }
                answered = true;
                askedAfterRegistering = false;
                mailGate_.answered();
                const std::optional<bazarish::client::MailboxUsage> usage
                    = waiter->lastMailboxUsage();
                QMetaObject::invokeMethod(
                    this,
                    [this, usage]() {
                        if (usage.has_value()) {
                            storing([this, &usage]() { takeMailboxUsage(*usage); });
                        }
                        if (overview_) {
                            overview_->linkBack();
                        }
                    },
                    Qt::QueuedConnection);
                QMetaObject::invokeMethod(
                    this,
                    [this]() {
                        emit syncReachable(true, {}, bazarish::client::LinkFailure::eNone);
                    },
                    Qt::QueuedConnection);
                streamMailbox(*waiter, waiting, !caughtUp, *running);
                caughtUp = true;
            } catch (const std::exception& error) {
                if (!running->load()) {
                    return;
                }
                const bool wasHeld = answered && !bazarish::i2p::networkDown();
                answered = false;
                caughtUp = false;
                if (const auto* apiError = dynamic_cast<const bazarish::client::ApiError*>(&error);
                    apiError != nullptr
                    && apiError->code == bazarish::ErrorCode::eClientUnregistered) {
                    if (askedAfterRegistering) {
                        bazarish::log::warn(
                            "the server forgot this device right after registering it");
                    } else {
                        QMetaObject::invokeMethod(
                            this, [this]() { registerThisDevice(); }, Qt::QueuedConnection);
                    }
                }
                if (const auto* apiError = dynamic_cast<const bazarish::client::ApiError*>(&error);
                    apiError != nullptr && apiError->code == bazarish::ErrorCode::eAccountUnknown
                    && !askedAfterRegistering) {
                    QMetaObject::invokeMethod(
                        this, [this]() { finishRegistration(); }, Qt::QueuedConnection);
                }
                const QString refusal
                    = waiter ? QString::fromStdString(waiter->gatewayRefusal()) : QString();
                const bool serverDown = waiter && waiter->serverBehindFacadeDown();
                const bazarish::client::LinkFailure failure
                    = waiter ? waiter->linkFailure() : bazarish::client::LinkFailure::eNone;
                const auto* serverAnswer = dynamic_cast<const bazarish::client::ApiError*>(&error);
                const bool serverSpoke = serverAnswer != nullptr && serverAnswer->code.has_value();
                // A held wait cut by the link is asked again at once: only that ask failing shows.
                if (!(wasHeld && refusal.isEmpty() && !serverDown && !serverSpoke)) {
                    QMetaObject::invokeMethod(
                        this,
                        [this, refusal, failure]() { emit syncReachable(false, refusal, failure); },
                        Qt::QueuedConnection);
                }
                bazarish::log::info("mail wait failed ({}): {}",
                    bazarish::client::linkFailureName(failure), error.what());
                // A server that stops serving an account says no more than that; the node says why.
                if (waiter
                    && (failure == bazarish::client::LinkFailure::eServerRefused
                        || (serverAnswer != nullptr
                            && serverAnswer->code == bazarish::ErrorCode::eAccountUnknown))) {
                    try {
                        const bazarish::client::I2pDestStatus status = waiter->i2pStatus();
                        if (status.approval == bazarish::client::kApprovalPending) {
                            QMetaObject::invokeMethod(
                                this, [this, status]() { servingStopped(status); },
                                Qt::QueuedConnection);
                            return;
                        }
                    } catch (const std::exception& asked) {
                        bazarish::log::info("the approval was not asked: {}", asked.what());
                    }
                }
                const bazarish::client::MailWaitCause cause = serverDown
                    ? mailGate_.awaitServer()
                    : mailGate_.awaitCause(
                        waiter ? waiter->facadeLookups() : bazarish::client::FacadeLookups{});
                if (cause == bazarish::client::MailWaitCause::eStopped) {
                    return;
                }
                askedAfterRegistering = cause == bazarish::client::MailWaitCause::eRegistered;
                bazarish::log::info("asking for mail again: {}",
                    bazarish::client::mailWaitCauseName(cause));
                if (waiter) {
                    waiter->liftStandOff();
                }
            }
        }
    });
}

void SessionWorker::streamMailbox(bazarish::client::Client& waiter,
    const std::vector<bazarish::client::PendingEntry>& waiting, const bool catchUp,
    const std::atomic<bool>& running)
{
    const std::uint64_t network = bazarish::i2p::networkChanges();
    std::uint64_t totalBytes = 0;
    for (const bazarish::client::PendingEntry& entry : waiting) {
        totalBytes += entry.bytes;
    }
    if (!waiting.empty()) {
        const std::lock_guard<std::mutex> lock(drainMutex_);
        drainSettled_ = false;
        streamEnded_ = false;
    }
    QMetaObject::invokeMethod(
        this,
        [this, catchUp, totalBytes, items = waiting.size(), network]() {
            beginStream(catchUp, totalBytes, items, network);
        },
        Qt::QueuedConnection);
    if (waiting.empty()) {
        return;
    }
    const auto endStream = [this]() {
        {
            const std::lock_guard<std::mutex> lock(drainMutex_);
            streamEnded_ = true;
        }
        QMetaObject::invokeMethod(this, "sync", Qt::QueuedConnection);
    };
    // The next batch is on its way while the worker takes in the one before it.
    try {
        for (std::size_t begin = 0; begin < waiting.size();) {
            const std::size_t end = bazarish::client::fetchBatchEnd(waiting, begin);
            std::vector<bazarish::client::Session::MailboxItem> batch
                = bazarish::client::Session::fetchMailbox(waiter,
                    std::vector<bazarish::client::PendingEntry>(
                        waiting.begin() + static_cast<std::ptrdiff_t>(begin),
                        waiting.begin() + static_cast<std::ptrdiff_t>(end)));
            {
                std::unique_lock<std::mutex> lock(drainMutex_);
                drainDone_.wait(
                    lock, [this, &running]() { return streamed_.empty() || !running.load(); });
                if (!running.load()) {
                    return;
                }
                for (bazarish::client::Session::MailboxItem& item : batch) {
                    takenMail_.take(item.entry.id);
                    streamed_.push_back(std::move(item));
                }
            }
            QMetaObject::invokeMethod(this, "sync", Qt::QueuedConnection);
            begin = end;
        }
    } catch (const std::exception&) {
        endStream();
        throw;
    }
    endStream();
    std::unique_lock<std::mutex> lock(drainMutex_);
    drainDone_.wait(lock, [this, &running]() { return drainSettled_ || !running.load(); });
}

void SessionWorker::beginStream(const bool catchUp, const std::uint64_t totalBytes,
    const std::size_t items, const std::uint64_t network)
{
    streamBytes_ = totalBytes;
    takenBytes_ = 0;
    streamNetwork_ = network;
    if (items == 0 && session_) {
        session_->noteMailboxRead(network);
    }
    if (!catchUp) {
        return;
    }
    catchingUp_ = items > 0;
    syncShown_ = items > Session::kPendingItemsPerPass;
    emit syncProgress(catchingUp_, syncShown_, 0, static_cast<qint64>(totalBytes));
}

void SessionWorker::registerThisDevice()
{
    if (!session_ || !session_->isConnected() || registering_) {
        return;
    }
    bazarish::log::info("this device is not registered with the server: registering it");
    registerAgain({});
}

void SessionWorker::registerAgain(std::function<void()> then)
{
    registering_ = true;
    session_->begin(session_->registerAccount(),
        [this, then = std::move(then)](const std::exception_ptr& failure) {
            registering_ = false;
            if (wasDropped(failure)) {
                return;
            }
            if (failure) {
                withFailure(failure, [](const std::exception& error) {
                    bazarish::log::warn("this device could not register again: {}", error.what());
                });
            } else {
                emitI2pKeyState();
                mailGate_.registered();
                serviceAliasesIfDue();
            }
            if (then) {
                then();
            }
        });
}

void SessionWorker::finishRegistration()
{
    if (!session_ || !session_->isConnected() || !session_->registrationUnfinished() || registering_) {
        return;
    }
    bazarish::log::info("this account's registration did not finish: registering it");
    registerAgain({});
}

void SessionWorker::stopEventWaiter()
{
    if (eventWaiterRunning_) {
        const std::lock_guard<std::mutex> lock(drainMutex_);
        eventWaiterRunning_->store(false);
    }
    drainDone_.notify_all();
    mailGate_.stop();
    {
        const std::lock_guard<std::mutex> lock(waiterClientMutex_);
        if (waiterClient_) {
            waiterClient_->close();
        }
    }
    if (session_) {
        session_->releaseI2pLinks();
    }
    if (eventWaiter_.joinable()) {
        eventWaiter_.join();
    }
    eventWaiter_ = std::thread();
    eventWaiterRunning_.reset();
    {
        const std::lock_guard<std::mutex> lock(waiterClientMutex_);
        waiterClient_.reset();
    }
    const std::lock_guard<std::mutex> lock(drainMutex_);
    streamed_.clear();
    takenMail_.clear();
    streamEnded_ = true;
    drainSettled_ = true;
}

void SessionWorker::stopReceiving(const QString& reason)
{
    if (receivingStopped_) {
        return;
    }
    receivingStopped_ = true;
    bazarish::log::error("receiving stopped: {}", reason.toStdString());
    stopEventWaiter();
    emit receivingStopped(reason);
    emit actionFailed(tr("Receiving stopped: %1").arg(reason));
}

void SessionWorker::noteReceiving()
{
    if (std::exchange(receivingStopped_, false)) {
        emit receivingStopped({});
    }
}

void SessionWorker::returnPending(const QString& pendingId)
{
    if (session_) {
        session_->forgetPending(pendingId.toStdString());
    }
}

void SessionWorker::noteAcknowledged(const std::vector<std::string>& ids)
{
    {
        const std::lock_guard<std::mutex> lock(drainMutex_);
        takenMail_.acknowledged(ids);
    }
    drainDone_.notify_all();
}

void SessionWorker::settleDrain()
{
    {
        const std::lock_guard<std::mutex> lock(drainMutex_);
        if (!streamed_.empty() || !streamEnded_) {
            return;
        }
        drainSettled_ = true;
    }
    drainDone_.notify_all();
}

void SessionWorker::openAccount(
    const QString& dir, const QString& passphrase, const bool startOnline)
{
    try {
        if (Session::storedKind(toPath(dir), passphrase.toStdString())
            != bazarish::AccountKind::eUser) {
            emit openFailed(tr("This account was created as a bot or a group and cannot be opened here"));
            return;
        }
        std::unique_ptr<Session> opened = Session::open(toPath(dir), passphrase.toStdString(), deviceFiles());
        const std::lock_guard<std::mutex> lock(sessionLife_);
        session_ = std::move(opened);
        setStoryFetching(storyFetching_);
    } catch (const std::exception& e) {
        emit openFailed(QString::fromUtf8(e.what()));
        return;
    }
    {
        const std::lock_guard<std::mutex> lock(sessionLife_);
        session_->startPresence(
            [this](const std::string& peer, const bazarish::client::PresenceState& state) {
                emit peerPresence(QString::fromStdString(peer), state.online, state.typing);
            });
    }
#ifdef Q_OS_ANDROID
    // A phone speaks a call as a phone call: the voice stream and the earpiece.
    using CallSource = AndroidCallSource;
    using CallSink = AndroidCallSink;
#else
    using CallSource = QtAudioSource;
    using CallSink = QtAudioSink;
#endif
    session_->setAudioBackend(
        []() -> std::unique_ptr<bazarish::AudioSource> { return std::make_unique<CallSource>(); },
        []() -> std::unique_ptr<bazarish::AudioSink> { return std::make_unique<CallSink>(); });
    session_->onServerAnswered([this]() {
        mailGate_.serverAnswered();
        approvalGate_.serverAnswered();
        emit syncReachable(true, {}, bazarish::client::LinkFailure::eNone);
    });
    session_->openOutboxWhenAnswered(mailGate_);
    session_->onUnreadableMail([this]() {
        emit opDone(beginOp(tr("A message could not be read"), {}), false, tr("Discarded"));
    });
    session_->setAckSink([this](const std::string& pendingId) { queueAck(pendingId); });
    session_->onCourierNews([hold = postHold_]() {
        postToWorker(*hold, [](SessionWorker& worker) { worker.takeCourierNews(); });
    });
    session_->onOwnDevicesChanged(
        [this]() { QMetaObject::invokeMethod(this, "emitDeviceState", Qt::QueuedConnection); });
    session_->onLocalEcho([this](const IncomingMessage& message) { emit messageReceived(message); });
    if (session_->isPrimary()) {
        emit loginSignerReady(session_->loginSigner());
    } else {
        emit loginSignerRefused();
    }
    emitKeptOverview();
    session_->onAddressDecision([this](const std::string& served, const std::string& ours) {
        emit addressMismatch(QString::fromStdString(served), QString::fromStdString(ours));
    });
    session_->setRoutingFanoutSink([this](const std::string& peer, const bool delivered) {
        emit routingTold(QString::fromStdString(peer), delivered);
    });
    const bool connected = session_->isConnected();
    emit opened(QString::fromStdString(session_->fingerprint()),
        QString::fromStdString(session_->displayName()), connected);
    toldStatus_.reset();
    emitOwnStatus();
    toldDeviceState_.clear();
    emitDeviceState();
    armDayTimer();
    emit accountSettings(
        session_->acceptCalls(), session_->sendReceipts(), session_->showPresence());
    {
        const QVariantList rows = aliasHoldingRows(session_->aliasNames());
        if (!rows.isEmpty()) {
            emit aliasHoldings(rows, aliasHoldingsNote(session_->aliasNames(), aliasBalanceUsd_));
        }
    }
    emitContacts();
    addsResumed_ = false;
    {
        const bazarish::Bytes& own = session_->avatar();
        if (!own.empty()) {
            emit avatarReady(QString::fromStdString(session_->fingerprint()), toQByteArray(own));
        }
        for (const std::string& fp : session_->contactFingerprints()) {
            const bazarish::Bytes av = session_->contactAvatar(fp);
            if (!av.empty()) {
                emit avatarReady(QString::fromStdString(fp), toQByteArray(av));
            }
        }
    }
    emitFacadeInfo();
    if (downloadsTimer_ == nullptr) {
        downloadsTimer_ = new QTimer(this);
        downloadsTimer_->setInterval(kDownloadsEveryMs);
        connect(downloadsTimer_, &QTimer::timeout, this, &SessionWorker::emitDownloads);
    }
    downloadsTimer_->start();
    session_->setTransferHandler([this](const bazarish::client::TransferEvent& event) {
        const QString id = QString::fromStdString(event.e2eId);
        const QString peer = QString::fromStdString(event.peer);
        bool story = false;
        {
            const std::lock_guard<std::mutex> lock(storyIdsMutex_);
            story = storyIds_.contains(id);
        }
        if (story) {
            if (event.state == bazarish::client::TransferState::eDone
                || event.state == bazarish::client::TransferState::eFailed) {
                QMetaObject::invokeMethod(this, &SessionWorker::emitStories, Qt::QueuedConnection);
            }
            return;
        }
        if (const QString seed = seedStateOf(event.stage, event.peers, event.rate); !seed.isEmpty()) {
            emit seedState(peer, id, seed);
            return;
        }
        if (event.stage != bazarish::client::TransferStage::eNone) {
            emit transferStage(peer, id, textForTransferStage(event.stage));
        }
        switch (event.state) {
        case bazarish::client::TransferState::eRunning:
            emit servedProgress(peer, id, static_cast<qint64>(event.bytes),
                static_cast<qint64>(event.total), event.fetching);
            break;
        case bazarish::client::TransferState::eDone:
            emit servedFinished(peer, id, true, {}, event.fetching, pathText(event.savedTo));
            break;
        case bazarish::client::TransferState::eFailed:
            bazarish::log::info("file transfer failed: {}", event.error);
            emit servedFinished(peer, id, false, causeText(event.cause, FarSide::eContact), event.fetching, {});
            break;
        case bazarish::client::TransferState::eStopped:
            emit seedState(peer, id, {});
            emit transferStopped(peer, id);
            break;
        case bazarish::client::TransferState::eRequested:
            break;
        }
    });
    emitInvite();
    emitI2pKeyState();
    session_->onDeviceRevoked([this]() {
        QMetaObject::invokeMethod(this, "deviceRevoked", Qt::QueuedConnection);
    });
    session_->neverBlock();
    session_->setSwitchedOff(!startOnline);
    const bool online = !session_->switchedOff();
    if (online) {
        startMaintenance();
    }
    if (connected && online) {
        const auto receive = [this]() {
            startReceiving();
            sync();
        };
        if (session_->listedByServer()) {
            receive();
        } else {
            bazarish::log::info("this device is not listed by its server yet: registering it");
            registerAgain(receive);
        }
    }
}

void SessionWorker::deviceRevoked()
{
    if (!session_ || session_->deviceRevoked()) {
        return;
    }
    storing([this]() { session_->noteDeviceRevoked(); });
    setSyncEnabled(false);
    emitDeviceState();
}

void SessionWorker::emitDeviceState()
{
    if (!session_) {
        return;
    }
    QSet<QString> asked;
    for (const bazarish::client::OwnDevice& device : session_->devicesToReview()) {
        asked.insert(QString::fromStdString(device.id));
    }
    QVariantList own;
    for (const bazarish::client::OwnDevice& device : session_->ownDevices()) {
        const QString id = QString::fromStdString(device.id);
        own.append(QVariantMap{
            {QStringLiteral("deviceId"), id},
            {QStringLiteral("primary"), device.role == bazarish::DeviceRole::ePrimary},
            {QStringLiteral("current"), device.current},
            {QStringLiteral("revoked"), device.revoked},
            {QStringLiteral("registered"), device.registered},
            {QStringLiteral("departed"), device.departed},
            {QStringLiteral("issuedAt"), static_cast<qint64>(device.issuedAt)},
            {QStringLiteral("review"), asked.contains(id)},
        });
    }
    const QString deviceId = QString::fromStdString(session_->deviceId());
    const bool primary = session_->isPrimary();
    const qint64 reserveUntil
        = QDateTime::currentSecsSinceEpoch() + session_->ownEpochReserveSeconds();
    const bool reserveLow = session_->ownEpochReserveLow();
    const bool revoked = session_->deviceRevoked();
    QVariantMap card;
    if (const std::optional<bazarish::ContactCard> published = session_->publishedCard()) {
        QVariantList epochs;
        for (const bazarish::EpochPublic& epoch : published->epochs) {
            epochs.append(QVariantMap{
                {QStringLiteral("n"), static_cast<qint64>(epoch.n)},
                {QStringLiteral("until"), static_cast<qint64>(bazarish::epochEnd(epoch.n))},
            });
        }
        card = QVariantMap{
            {QStringLiteral("issuedAt"), static_cast<qint64>(published->issuedAt)},
            {QStringLiteral("address"), QString::fromStdString(published->dest)},
            {QStringLiteral("epochs"), epochs},
            {QStringLiteral("revocation"), static_cast<qint64>(published->revocation.number)},
            {QStringLiteral("revoked"), static_cast<qint64>(published->revocation.revoked.size())},
        };
    }
    const QVariantList told{deviceId, primary, own, card, reserveUntil / bazarish::kSecondsPerDay,
        reserveLow, revoked};
    if (told == toldDeviceState_) {
        return;
    }
    toldDeviceState_ = told;
    emit deviceState(deviceId, primary, own, card, reserveUntil, reserveLow, revoked);
}

void SessionWorker::deviceWoke()
{
    if (dayTimer_ != nullptr && dayTimer_->isActive()) {
        emitDeviceState();
        armDayTimer();
    }
}

void SessionWorker::armDayTimer()
{
    if (dayTimer_ == nullptr) {
        dayTimer_ = new QTimer(this);
        dayTimer_->setSingleShot(true);
        connect(dayTimer_, &QTimer::timeout, this, [this]() {
            emitDeviceState();
            armDayTimer();
        });
    }
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    const qint64 untilNextDay = bazarish::kSecondsPerDay - now % bazarish::kSecondsPerDay;
    dayTimer_->start(std::chrono::seconds(untilNextDay));
}

void SessionWorker::readContactDevices(const QString& peer)
{
    withSession([this, &peer]() {
        QVariantList devices;
        for (const bazarish::client::ContactDevice& device :
            session_->contactDevices(peer.toStdString())) {
            if (!device.revoked) {
                devices.append(QVariantMap{{QStringLiteral("deviceId"), QString::fromStdString(device.id)}});
            }
        }
        emit contactDevices(peer, devices);
    });
}

void SessionWorker::emitContacts()
{
    if (!session_) {
        return;
    }
    QVector<ContactState> contacts;
    for (const std::string& fp : session_->contactFingerprints()) {
        ContactState contact;
        contact.fingerprint = QString::fromStdString(fp);
        contact.name = QString::fromStdString(session_->contactDisplayName(fp));
        if (!session_->contactIsPending(fp)) {
            contact.request = ContactState::eAnswered;
        } else if (session_->contactAcceptInFlight(fp)) {
            contact.request = ContactState::eAccepting;
        } else {
            contact.request = ContactState::eWaiting;
        }
        try {
            contact.invite = QString::fromStdString(session_->contactInviteUri(fp));
        } catch (const std::exception& error) {
            bazarish::log::debug("contact {} is not shareable yet: {}",
                bazarish::log::redact(fp), error.what());
        }
        contact.writable = session_->canWriteTo(fp);
        contact.notifications = session_->contactNotifications(fp);
        contact.calls = session_->contactCalls(fp);
        contact.stories = session_->contactStories(fp);
        contact.kind = QString::fromUtf8(bazarish::accountKindName(session_->contactKind(fp)));
        contact.status = QString::fromStdString(session_->contactStatus(fp));
        if (const std::optional<bazarish::client::SeederState> seeder = session_->seederState(fp)) {
            contact.seederService = QString::fromStdString(bazarish::client::seederServiceName(seeder->service));
            contact.seederUsed = static_cast<qint64>(seeder->used);
            contact.seederQuota = static_cast<qint64>(seeder->quota);
        }
        contacts.push_back(contact);
    }
    QStringList blocked;
    for (const std::string& fp : session_->blockedPeers()) {
        blocked << QString::fromStdString(fp);
    }
    if (toldContacts_.has_value() && toldContacts_->first == contacts
        && toldContacts_->second == blocked) {
        return;
    }
    toldContacts_.emplace(contacts, blocked);
    emit contactsRefreshed(contacts, blocked);
}

void SessionWorker::emitStories()
{
    if (!session_) {
        return;
    }
    using bazarish::client::Session;
    QVariantList rows;
    QSet<QString> ids;
    const std::string own = session_->fingerprint();
    for (const Session::StoryItem& item : session_->stories()) {
        const bazarish::client::Story& story = item.story;
        const bool video = story.kind == bazarish::client::StoryKind::eVideo;
        QStringList seenBy;
        for (const std::string& viewer : story.seenBy) {
            seenBy.append(QString::fromStdString(viewer));
        }
        QVariantMap reactions;
        for (const auto& [reactor, emoji] : story.reactions) {
            reactions.insert(QString::fromStdString(reactor), QString::fromStdString(emoji));
        }
        const QString id = QString::fromStdString(story.id);
        ids.insert(id);
        rows.append(QVariantMap{
            {QStringLiteral("id"), id},
            {QStringLiteral("author"), QString::fromStdString(story.author)},
            {QStringLiteral("mine"), story.author == own},
            {QStringLiteral("sentAt"), static_cast<qint64>(story.sentAt)},
            {QStringLiteral("expiresAt"), static_cast<qint64>(story.expiresAt)},
            {QStringLiteral("text"), QString::fromStdString(story.text)},
            {QStringLiteral("video"), video},
            {QStringLiteral("name"), video ? QString::fromStdString(story.video.value("name", std::string())) : QString()},
            {QStringLiteral("size"), video ? static_cast<qint64>(story.video.value("size", std::uint64_t{0})) : qint64{0}},
            {QStringLiteral("phase"), static_cast<int>(item.phase)},
            {QStringLiteral("percent"), item.percent},
            {QStringLiteral("refusal"), static_cast<int>(item.refusal)},
            {QStringLiteral("seen"), story.seen},
            {QStringLiteral("seenBy"), seenBy},
            {QStringLiteral("reactions"), reactions},
            {QStringLiteral("myReaction"),
                QString::fromStdString(story.reactions.contains(own) ? story.reactions.at(own) : std::string())},
        });
    }
    {
        const std::lock_guard<std::mutex> lock(storyIdsMutex_);
        storyIds_ = ids;
    }
    QVariantMap audience;
    if (const std::optional<bazarish::client::StoryAudience> last = session_->lastStoryAudience()) {
        QStringList contacts;
        for (const std::string& contact : last->contacts) {
            contacts.append(QString::fromStdString(contact));
        }
        audience = {{QStringLiteral("only"), last->mode == bazarish::client::StoryAudienceMode::eOnly},
            {QStringLiteral("contacts"), contacts}};
    }
    const bool canPublish = session_->canPublishStory();
    const bool seederReady = session_->storySeederReady();
    const QVariantList told{rows, canPublish, seederReady, audience};
    if (toldStories_ == told) {
        return;
    }
    toldStories_ = told;
    emit stories(rows, canPublish, seederReady, audience);
}

namespace {

bazarish::client::Session::SourceCopy sourceCopyOf(const QString& path)
{
    return isConvertedCopy(path) ? bazarish::client::Session::SourceCopy::eConverted
                                 : bazarish::client::Session::SourceCopy::eOriginal;
}

bazarish::client::StoryAudience storyAudienceOf(const bool only, const QStringList& contacts)
{
    bazarish::client::StoryAudience audience;
    audience.mode = only ? bazarish::client::StoryAudienceMode::eOnly : bazarish::client::StoryAudienceMode::eExcept;
    for (const QString& contact : contacts) {
        audience.contacts.insert(contact.toStdString());
    }
    return audience;
}

}  // namespace

void SessionWorker::publishPhotoStory(const QByteArray& bytes, const QString& name, const QString& mime,
    const QString& text, const int lifeDays, const bool only, const QStringList& contacts)
{
    try {
        openSession().publishPhotoStory(Bytes(bytes.begin(), bytes.end()), name.toStdString(), mime.toStdString(),
            text.toStdString(), lifeDays, storyAudienceOf(only, contacts));
    } catch (const std::exception& e) {
        emit actionFailed(failureText(e, FarSide::eContact));
    }
    emitStories();
}

void SessionWorker::publishVideoStory(const QString& localPath, const QByteArray& poster, const QString& text,
    const int lifeDays, const bool only, const QStringList& contacts)
{
    try {
        openSession().publishVideoStory(localPath.toStdString(), sourceCopyOf(localPath), Bytes(poster.begin(), poster.end()),
            text.toStdString(), lifeDays, storyAudienceOf(only, contacts));
    } catch (const std::exception& e) {
        emit actionFailed(failureText(e, FarSide::eContact));
    }
    emitStories();
}

void SessionWorker::deleteStory(const QString& id)
{
    try {
        openSession().deleteStory(id.toStdString());
    } catch (const std::exception& e) {
        emit actionFailed(failureText(e, FarSide::eContact));
    }
    emitStories();
}

void SessionWorker::reactToStory(const QString& author, const QString& id, const QString& emoji)
{
    try {
        openSession().reactToStory(author.toStdString(), id.toStdString(), emoji.toStdString());
    } catch (const std::exception& e) {
        emit actionFailed(failureText(e, FarSide::eContact));
    }
    emitStories();
}

void SessionWorker::openStory(const QString& author, const QString& id)
{
    try {
        openSession().openStory(author.toStdString(), id.toStdString());
    } catch (const std::exception& e) {
        bazarish::log::warn("story seen not told: {}", e.what());
    }
    emitStories();
}

void SessionWorker::fetchStory(const QString& author, const QString& id)
{
    try {
        openSession().fetchStory(author.toStdString(), id.toStdString());
    } catch (const std::exception& e) {
        emit actionFailed(failureText(e, FarSide::eContact));
    }
    emitStories();
}

void SessionWorker::setStoryFetching(const bool asItComes)
{
    storyFetching_ = asItComes;
    if (!session_) {
        return;
    }
    try {
        session_->setStoryFetching(asItComes);
    } catch (const std::exception& e) {
        bazarish::log::warn("story fetching not changed: {}", e.what());
    }
}

void SessionWorker::emitOwnStatus()
{
    if (!session_) {
        return;
    }
    const QString status = QString::fromStdString(session_->status());
    if (toldStatus_ == status) {
        return;
    }
    toldStatus_ = status;
    emit ownStatus(status);
}

void SessionWorker::emitFacadeInfo()
{
    if (!session_) {
        return;
    }
    QStringList configured;
    for (const std::string& address : session_->facadeAddresses()) {
        configured << QString::fromStdString(address);
    }
    QStringList reseeds;
    for (const std::string& url : session_->endpoint().reseeds) {
        reseeds << QString::fromStdString(url);
    }
    emit facadeInfo(QString::fromStdString(session_->activeFacadeAddress()), configured,
        QString::fromStdString(session_->endpoint().serverFingerprint), reseeds);
}

void SessionWorker::connectAndRegister(const QStringList& facades, const QString& serverFp,
    const QStringList& reseedUrls)
{
    if (!session_) {
        emit actionFailed(tr("no account is open"));
        return;
    }
    if (connectRetry_ != nullptr) {
        connectRetry_->stop();
    }
    const std::string progressAccount = session_->fingerprint();
    const ServerEndpoint former = session_->endpoint();
    bool refacaded = false;
    try {
        emit connectProgress(5, tr("Preparing"));
        bazarish::client::setConnectProgressSink(progressAccount,
            [this](const bazarish::client::ConnectMilestone milestone) {
                emit connectProgress(bazarish::client::connectPercent(milestone),
                    milestoneText(milestone));
            });
        ServerEndpoint endpoint;
        endpoint.serverFingerprint = serverFp.toStdString();
        for (const QString& address : facades) {
            const QString trimmed = address.trimmed();
            if (!trimmed.isEmpty()) {
                endpoint.facades.push_back(
                    bazarish::client::parseFacadeAddress(trimmed.toStdString()));
            }
        }
        for (const QString& url : reseedUrls) {
            const QString trimmed = url.trimmed();
            if (trimmed.isEmpty()) {
                continue;
            }
            if (!trimmed.startsWith(QStringLiteral("https://"))) {
                throw std::runtime_error(
                    tr("A reseed address must be an https URL: %1").arg(trimmed).toStdString());
            }
            endpoint.reseeds.push_back(trimmed.toStdString());
        }
        if (endpoint.facades.empty()) {
            throw std::runtime_error(tr("Enter at least one facade address").toStdString());
        }
        stopEventWaiter();
        stopOverview();
        stopApprovalWaiter();
        stopErrands();
        const bool wasConnected = session_->isConnected();
        if (wasConnected && session_->isPrimary() && former.serverFingerprint != endpoint.serverFingerprint) {
            session_->leaveServer();
        }
        refacaded = wasConnected && former.serverFingerprint == endpoint.serverFingerprint
            && former != endpoint;
        session_->connectServer(endpoint);
        emitFacadeInfo();
        // Registering publishes this account's card, which a switched-off account must not do.
        if (session_->switchedOff()) {
            startReceiving();
            bazarish::client::setConnectProgressSink(progressAccount, {});
            emit actionFailed(tr("this account is switched off: the server connection is saved, "
                                 "switch the account on to connect"));
            return;
        }
        const bool overI2p = std::any_of(endpoint.facades.begin(), endpoint.facades.end(),
            [](const bazarish::client::Facade& f) {
                return bazarish::isB32I2pHost(f.host);
            });
        emit connectProgress(overI2p ? 8 : 20,
            overI2p ? tr("Connecting over I2P — the first connection takes minutes")
                    : tr("Connecting to the server"));
    } catch (const std::exception& error) {
        connectFailed(facades, serverFp, reseedUrls, former, error);
        return;
    }
    registering_ = true;
    session_->begin(session_->registerAccount(),
        [this, facades, serverFp, reseedUrls, former, refacaded](const std::exception_ptr& failure) {
            registering_ = false;
            if (wasDropped(failure)) {
                bazarish::client::setConnectProgressSink(session_->fingerprint(), {});
                withFailure(failure, [this](const std::exception& error) {
                    emit connectionChanged(false, failureText(error, FarSide::eServer));
                });
                return;
            }
            if (failure) {
                withFailure(failure, [&](const std::exception& error) {
                    connectFailed(facades, serverFp, reseedUrls, former, error);
                });
                return;
            }
            connectDone(refacaded);
        });
}

void SessionWorker::connectFailed(const QStringList& facades, const QString& serverFp,
    const QStringList& reseedUrls, const ServerEndpoint& former, const std::exception& e)
{
    const std::string progressAccount = session_->fingerprint();
    const std::optional<bazarish::client::FailureCause> cause = bazarish::client::carriedCause(e);
    if (cause.has_value() && cause->link == bazarish::client::LinkFailure::eAddressNotFound) {
        const auto now = std::chrono::steady_clock::now();
        if (!lookupGiveUpAt_.has_value()) {
            lookupGiveUpAt_ = now + kAddressLookupPatience;
        }
        if (now < *lookupGiveUpAt_) {
            bazarish::client::setConnectProgressSink(progressAccount, {});
            emit connectProgress(
                bazarish::client::connectPercent(bazarish::client::ConnectMilestone::eServerLookup),
                milestoneText(bazarish::client::ConnectMilestone::eServerLookup));
            retryConnect_ = [this, facades, serverFp, reseedUrls]() {
                connectAndRegister(facades, serverFp, reseedUrls);
            };
            if (connectRetry_ == nullptr) {
                connectRetry_ = new QTimer(this);
                connectRetry_->setSingleShot(true);
                connect(connectRetry_, &QTimer::timeout, this, [this]() { retryConnect_(); });
            }
            connectRetry_->start(kAddressLookupRetry);
            return;
        }
    }
    lookupGiveUpAt_.reset();
    if (cause.has_value() && cause->link == bazarish::client::LinkFailure::eServerMismatch) {
        session_->connectServer(
            former.serverFingerprint == serverFp.toStdString() ? ServerEndpoint{} : former);
        emitFacadeInfo();
    }
    startReceiving();
    bazarish::client::setConnectProgressSink(progressAccount, {});
    bazarish::log::warn("connecting failed: {}", e.what());
    emit connectionChanged(false, failureText(e, FarSide::eServer));
}

void SessionWorker::connectDone(const bool refacaded)
{
    lookupGiveUpAt_.reset();
    if (refacaded && session_->isPrimary()) {
        try {
            session_->announceServer();
        } catch (const std::exception& error) {
            bazarish::log::warn("the account's devices were not told the new facades: {}", error.what());
        }
    }
    emit connectProgress(100, tr("Connected"));
    bazarish::client::setConnectProgressSink(session_->fingerprint(), {});
    emit connectionChanged(true, "active");
    emitI2pKeyState();
    emitContacts();
    emitDeviceState();
    serviceAliasesIfDue();
    emit actionOk(tr("Connected"));
    emitFacadeInfo();
    startReceiving();
    sync();
}

void SessionWorker::setSyncEnabled(bool on)
{
    if (session_) {
        session_->setSwitchedOff(!on);
        on = !session_->switchedOff();
    }
    bazarish::log::info("account switched {}", on ? "on" : "off");
    if (on) {
        startReceiving();
        sync();
    } else {
        stopEventWaiter();
        stopOverview();
        stopApprovalWaiter();
        stopFormerServerWaiter();
        stopMaintenance();
        noteReceiving();
    }
}

void SessionWorker::rebuildI2pLinks()
{
    stopEventWaiter();
    if (!maintaining_) {
        return;
    }
    QMetaObject::invokeMethod(this, [this]() { emit linksRebuilding(); }, Qt::QueuedConnection);
    startEventWaiter();
    if (!eventWaiter_.joinable()) {
        QMetaObject::invokeMethod(
            this,
            [this]() { emit syncReachable(false, {}, bazarish::client::LinkFailure::eNone); },
            Qt::QueuedConnection);
    }
}

void SessionWorker::sync()
{
    drainMailbox();
    settleDrain();
    emitInvite();
    followIfSettled();
    startFormerServerWaiter();
}

void SessionWorker::followIfSettled()
{
    if (!session_ || followQueued_ || !session_->serverToFollow().has_value()) {
        return;
    }
    {
        const std::lock_guard<std::mutex> lock(drainMutex_);
        if (!drainSettled_ || !streamed_.empty() || session_->awaitingAcks() > 0) {
            return;
        }
    }
    followQueued_ = true;
    QMetaObject::invokeMethod(this, [this]() { followServer(); }, Qt::QueuedConnection);
}

void SessionWorker::followServer()
{
    followQueued_ = false;
    if (!session_ || !session_->serverToFollow().has_value()) {
        return;
    }
    stopEventWaiter();
    stopOverview();
    stopApprovalWaiter();
    stopErrands();
    const auto followed = [this](const bool moved) {
        emitFacadeInfo();
        emitDeviceState();
        startReceiving();
        if (moved) {
            emit actionOk(tr("The account moved to another server"));
        }
    };
    if (!session_->followServer()) {
        followed(false);
        return;
    }
    registering_ = true;
    session_->begin(session_->registerAccount(), [this, followed](const std::exception_ptr& failure) {
        registering_ = false;
        if (wasDropped(failure)) {
            return;
        }
        if (failure) {
            withFailure(failure, [this](const std::exception& error) {
                bazarish::log::warn("joining the account's new server failed: {}", error.what());
                emit actionFailed(tr("Joining the account's new server failed: %1")
                                      .arg(QString::fromUtf8(error.what())));
            });
        }
        followed(!failure);
    });
}

void SessionWorker::startFormerServerWaiter()
{
    if (formerWaiter_.joinable() || !session_ || session_->switchedOff()) {
        return;
    }
    const std::vector<Session::FormerServer> formers = session_->formerServersToRetire();
    if (formers.empty()) {
        return;
    }
    std::vector<std::pair<Session::FormerServer, Session::ContactFetchContext>> jobs;
    Session::ServerNotice notice;
    try {
        notice = session_->serverNotice();
        for (const Session::FormerServer& former : formers) {
            jobs.emplace_back(former, session_->formerServerContext(former.endpoint));
        }
    } catch (const std::exception& error) {
        bazarish::log::warn("the former server waits to be retired: {}", error.what());
        return;
    }
    formerWaiterRunning_ = std::make_shared<std::atomic<bool>>(true);
    formerGate_.restart();
    formerWaiter_ = std::thread([this, jobs, notice, running = formerWaiterRunning_]() {
        const auto settled = [this](const ServerEndpoint& former, const FormerOutcome outcome,
                                 const std::string& refusal) {
            QMetaObject::invokeMethod(
                this,
                [this, former, outcome, refusal]() { formerServerSettled(former, outcome, refusal); },
                Qt::QueuedConnection);
        };
        for (const auto& [former, context] : jobs) {
            std::unique_ptr<bazarish::client::Client> client;
            while (running->load()) {
                const bazarish::client::FormerServerRetry retry = bazarish::client::formerServerRetry(
                    std::chrono::milliseconds(bazarish::nowMillis() - former.leftAt));
                if (retry.pace == bazarish::client::FormerServerPace::eLapsed) {
                    settled(former.endpoint, FormerOutcome::eLapsed, {});
                    break;
                }
                try {
                    if (!client) {
                        client = Session::makeEventClient(context);
                    }
                    Session::retireFormerServer(*client, notice);
                    settled(former.endpoint, FormerOutcome::eWithdrawn, {});
                    break;
                } catch (const bazarish::client::ApiError& error) {
                    if (!running->load()) {
                        return;
                    }
                    if (error.httpStatus >= kFirstClientError && error.httpStatus < kFirstServerError) {
                        const bool gone = error.code == bazarish::ErrorCode::eAccountUnknown;
                        settled(former.endpoint, gone ? FormerOutcome::eWithdrawn : FormerOutcome::eRefused,
                            error.what());
                        break;
                    }
                    bazarish::log::info("the former server did not answer: {}", error.what());
                } catch (const std::exception& error) {
                    if (!running->load()) {
                        return;
                    }
                    bazarish::log::info("the former server was not reached: {}", error.what());
                }
                if (retry.pace == bazarish::client::FormerServerPace::eSpaced) {
                    std::unique_lock<std::mutex> lock(formerPauseMutex_);
                    if (formerPauseOver_.wait_for(
                            lock, retry.pause, [&running]() { return !running->load(); })) {
                        return;
                    }
                    continue;
                }
                const bazarish::client::MailWaitCause cause = client && client->serverBehindFacadeDown()
                    ? formerGate_.awaitServer()
                    : formerGate_.awaitCause(client ? client->facadeLookups() : bazarish::client::FacadeLookups{});
                if (cause == bazarish::client::MailWaitCause::eStopped) {
                    return;
                }
                if (client) {
                    client->liftStandOff();
                }
            }
        }
        QMetaObject::invokeMethod(
            this,
            [this, running]() {
                if (formerWaiterRunning_ == running) {
                    stopFormerServerWaiter();
                    startFormerServerWaiter();
                }
            },
            Qt::QueuedConnection);
    });
}

void SessionWorker::stopFormerServerWaiter()
{
    if (formerWaiterRunning_) {
        formerWaiterRunning_->store(false);
    }
    {
        const std::lock_guard<std::mutex> lock(formerPauseMutex_);
    }
    formerPauseOver_.notify_all();
    formerGate_.stop();
    if (formerWaiter_.joinable()) {
        formerWaiter_.join();
    }
    formerWaiter_ = std::thread();
    formerWaiterRunning_.reset();
}

void SessionWorker::formerServerSettled(
    const ServerEndpoint& former, const FormerOutcome outcome, const std::string& refusal)
{
    if (!session_) {
        return;
    }
    storing([this, &former]() { session_->formerServerSettled(former); });
    switch (outcome) {
        case FormerOutcome::eWithdrawn:
            bazarish::log::info("the former server no longer serves this account's address");
            return;
        case FormerOutcome::eRefused:
            emit actionFailed(tr("The former server did not stop serving the address: %1")
                                  .arg(QString::fromStdString(refusal)));
            return;
        case FormerOutcome::eLapsed:
            bazarish::log::warn("the former server did not answer in {} days: no more tries",
                bazarish::client::kFormerServerSpan.count());
            emit actionFailed(tr("The former server did not answer for %1 days: move the other devices by hand")
                                  .arg(bazarish::client::kFormerServerSpan.count()));
            return;
    }
}

void SessionWorker::drainMailbox()
{
    if (!session_ || !session_->isConnected()) {
        return;
    }
    std::vector<Session::MailboxItem> chunk;
    bool more = false;
    bool ended = false;
    {
        const std::lock_guard<std::mutex> lock(drainMutex_);
        while (!streamed_.empty() && chunk.size() < Session::kPendingItemsPerPass) {
            chunk.push_back(std::move(streamed_.front()));
            streamed_.pop_front();
        }
        more = !streamed_.empty();
        ended = !more && streamEnded_;
    }
    drainDone_.notify_all();
    std::uint64_t chunkBytes = 0;
    for (const Session::MailboxItem& item : chunk) {
        chunkBytes += item.entry.bytes;
    }
    const bazarish::log::Slow timed("reading the mailbox", kSlowPass);
    std::vector<IncomingMessage> messages;
    try {
        messages = session_->takeIn(std::move(chunk), false);
    } catch (const std::exception& error) {
        stopReceiving(QString::fromUtf8(error.what()));
        return;
    }
    if (!addsResumed_) {
        addsResumed_ = true;
        resumePendingAdds();
    }
    drainResolvedAdds();
    emitContacts();
    for (const IncomingMessage& m : messages) {
        if (m.contentType == "avatar") {
            emit avatarReady(QString::fromStdString(m.fromFingerprint),
                QByteArray(m.avatarData.data(), static_cast<int>(m.avatarData.size())));
            ackPending(QString::fromStdString(m.pendingId));
            continue;
        }
        if (m.contentType == "device.avatar") {
            emit avatarReady(QString::fromStdString(session_->fingerprint()),
                QByteArray(m.avatarData.data(), static_cast<int>(m.avatarData.size())));
            ackPending(QString::fromStdString(m.pendingId));
            continue;
        }
        if (m.contentType == "device.account-name") {
            emit renamed(QString::fromStdString(session_->displayName()));
            emitInvite();
            ackPending(QString::fromStdString(m.pendingId));
            continue;
        }
        if (m.contentType == bazarish::client::kTypeDeviceServers) {
            if (!m.text.empty()) {
                emit serversSynced(QByteArray::fromStdString(m.text));
            }
            ackPending(QString::fromStdString(m.pendingId));
            continue;
        }
        if (m.contentType == "device.contact-name" || m.contentType == "device.i2p-master"
            || m.contentType == bazarish::client::kTypeDeviceAccountServer) {
            ackPending(QString::fromStdString(m.pendingId));
            continue;
        }
        if (m.contentType == "file.request" || m.contentType == "file.offer"
            || m.contentType == "file.unavailable" || m.contentType == "file.cancel"
            || m.contentType == bazarish::client::kTypeStory || m.contentType == bazarish::client::kTypeStorySeen) {
            ackPending(QString::fromStdString(m.pendingId));
            continue;
        }
        emit messageReceived(m);
    }
    emitOwnStatus();
    emitStories();
    emitDeviceState();
    emitFacadeInfo();
    refreshCalls();
    takenBytes_ += chunkBytes;
    if (ended) {
        session_->noteMailboxRead(streamNetwork_);
    }
    if (catchingUp_) {
        catchingUp_ = !ended;
        emit syncProgress(catchingUp_, syncShown_, static_cast<qint64>(takenBytes_),
            static_cast<qint64>(streamBytes_));
    }
    if (more) {
        QMetaObject::invokeMethod(this, "sync", Qt::QueuedConnection);
    }
}

void SessionWorker::refreshCalls()
{
    if (!session_) {
        return;
    }
    session_->tickCalls();
    flushCallLog();
    emitCallState();
}

void SessionWorker::takeCourierNews()
{
    if (!session_) {
        return;
    }
    try {
        session_->flushPendingEchoes();
    } catch (const std::exception& error) {
        bazarish::log::warn("self-sync of our own sends failed: {}", error.what());
    }
    if (session_->keptMailReady()) {
        sync();
    }
    emitContacts();
}

void SessionWorker::maintain()
{
    if (!session_) {
        return;
    }
    const bazarish::log::Slow timed("the maintenance pass", kSlowPass);
    try {
        session_->sweepStories();
        emitStories();
    } catch (const std::exception& error) {
        bazarish::log::warn("ended stories not swept: {}", error.what());
        sessionDutiesFailed_ = true;
    }
    try {
        const bazarish::log::Slow timedEchoes("telling our own devices", kSlowStretch);
        session_->flushPendingEchoes();
    } catch (const std::exception& error) {
        bazarish::log::warn("self-sync of our own sends failed, next try on the next event: {}",
            error.what());
        sessionDutiesFailed_ = true;
    }
    const std::optional<qint64> transientAt = transientCheckAtMs(nowMillis());
    if (transientAt.has_value() && nowMillis() >= *transientAt) {
        lastTransientCheckMs_ = nowMillis();
        const double jitterShare = bazarish::randomBytes(1)[0] / kLargestByte;
        session_->begin(renewDelegation(QDateTime::currentSecsSinceEpoch(),
                            delegationRenewLead(session_->delegationDays(), jitterShare)),
            [](const std::exception_ptr& failure) {
                if (failure) {
                    withFailure(failure, [](const std::exception& error) {
                        bazarish::log::warn("delegation renewal check failed: {}", error.what());
                    });
                }
            });
    }
    const std::optional<qint64> aliasAt = aliasAttemptAtMs();
    if (aliasAt.has_value() && nowMillis() >= *aliasAt) {
        startAliasErrand();
    }
    emitDeviceState();
    armSchedule();
}

void SessionWorker::emitCallState()
{
    if (!session_) {
        return;
    }
    const Session::CallInfo call = session_->currentCall();
    ToldCall told;
    told.state = static_cast<int>(call.state);
    told.peer = QString::fromStdString(call.peerFingerprint);
    told.callId = QString::fromStdString(call.callId);
    told.muted = call.muted;
    told.stage = noteForCallStage(call.stage);
    told.peerRinging = call.peerRinging;
    told.connectedAtMs = static_cast<qint64>(call.connectedAtMs);
    if (toldCall_ != told) {
        toldCall_ = told;
        emit callStateChanged(told.state, told.peer, told.callId, told.muted, told.stage,
            told.peerRinging, told.connectedAtMs);
    }
    const std::pair<float, float> levels{call.inputLevel, call.outputLevel};
    if (levels != toldLevels_) {
        toldLevels_ = levels;
        emit callLevels(levels.first, levels.second);
    }
    reconcileCallTimer();
}

void SessionWorker::reconcileCallTimer()
{
    const bool live = session_ && session_->currentCall().state != Session::CallState::eIdle;
    if (live) {
        if (callTimer_ == nullptr) {
            callTimer_ = new QTimer(this);
            callTimer_->setInterval(kCallWatchIntervalMs);
            connect(callTimer_, &QTimer::timeout, this, &SessionWorker::refreshCalls);
        }
        if (!callTimer_->isActive()) {
            callTimer_->start();
        }
    } else if (callTimer_ != nullptr) {
        callTimer_->stop();
    }
}

void SessionWorker::flushCallLog()
{
    if (!session_) {
        return;
    }
    for (const Session::CompletedCall& call : session_->takeCallLog()) {
        if (call.record) {
            emit messageReceived(*call.record);
        }
        emit callLogged(
            QString::fromStdString(call.peer), call.incoming, static_cast<int>(call.outcome));
    }
}

void SessionWorker::startCall(const QString& peer)
{
    if (!session_) {
        return;
    }
    try {
        session_->startAudioCall(peer.toStdString());
    } catch (const std::exception& e) {
        emit actionFailed(QString::fromUtf8(e.what()));
    }
    emitCallState();
}

void SessionWorker::acceptCall(const QString& callId)
{
    if (!session_) {
        return;
    }
    try {
        session_->acceptCall(callId.toStdString());
    } catch (const std::exception& e) {
        emit actionFailed(QString::fromUtf8(e.what()));
    }
    emitCallState();
}

void SessionWorker::declineCall(const QString& callId)
{
    if (!session_) {
        emit callEndFailed(true, tr("No account is open"));
        return;
    }
    bazarish::client::DeliveryWatch watch;
    watch.onOutcome = [hold = postHold_](const bazarish::client::OutboundCourier::Outcome& outcome) {
        if (outcome.stored) {
            return;
        }
        postToWorker(*hold, [refusal = refusalText(outcome)](SessionWorker& worker) {
            emit worker.callEndFailed(true, refusal);
        });
    };
    try {
        session_->declineCall(callId.toStdString(), watch);
    } catch (const std::exception& error) {
        emit callEndFailed(true, QString::fromUtf8(error.what()));
    }
    emitCallState();
    flushCallLog();
}

void SessionWorker::endCall()
{
    if (!session_) {
        emit callEndFailed(false, tr("No account is open"));
        return;
    }
    try {
        session_->endCall();
    } catch (const std::exception& error) {
        emit callEndFailed(false, QString::fromUtf8(error.what()));
    }
    emitCallState();
    flushCallLog();
}

void SessionWorker::setCallMuted(const bool muted)
{
    if (!session_) {
        return;
    }
    session_->setCallMuted(muted);
    emitCallState();
}

void SessionWorker::watchUnsent(const QVariantList& rows)
{
    if (!session_) {
        return;
    }
    for (const QVariant& held : rows) {
        const QVariantMap row = held.toMap();
        const qint64 localId = row.value(QStringLiteral("id")).toLongLong();
        if (!session_->watchDelivery(row.value(QStringLiteral("peer")).toString().toStdString(),
                row.value(QStringLiteral("e2eId")).toString().toStdString(),
                watchFor(postHold_, localId))) {
            emit sendResult(localId, false, tr("This message did not leave this device"));
        }
    }
}

void SessionWorker::sendText(const QString& peer, const QString& text, qint64 localId,
    const QString& e2eId, const QString& replyTo, const QString& after, const bool forwarded,
    const QString& story)
{
    try {
        openSession().sendMessage(peer.toStdString(), text.toStdString(), e2eId.toStdString(),
            watchFor(postHold_, localId), replyTo.toStdString(), forwarded,
            after.toStdString(), story.toStdString());
        emitContacts();
    } catch (const std::exception& e) {
        emit sendResult(localId, false, QString::fromUtf8(e.what()));
    }
}

void SessionWorker::sendFile(const QString& peer, const QString& localPath, qint64 localId,
    const QString& e2eId, const QString& replyTo, const QString& after, const bool forwarded,
    const QString& text, const QString& partOf, const QString& key, const QByteArray& poster)
{
    try {
        openSession().sendFile(peer.toStdString(), localPath.toStdString(), e2eId.toStdString(),
            watchFor(postHold_, localId), replyTo.toStdString(), forwarded, after.toStdString(),
            {text.toStdString(), partOf.toStdString(), Bytes(poster.begin(), poster.end())}, key.toStdString());
        emitContacts();
    } catch (const std::exception& e) {
        emit sendResult(localId, false, failureText(e, FarSide::eContact));
    }
}

void SessionWorker::sendVoice(const QString& peer, const QByteArray& opus,
    const qint64 durationMs, const qint64 localId, const QString& e2eId,
    const QString& replyTo, const QString& after, const bool forwarded)
{
    try {
        const Bytes audio(opus.begin(), opus.end());
        openSession().sendVoice(peer.toStdString(), audio, durationMs, e2eId.toStdString(),
            watchFor(postHold_, localId), replyTo.toStdString(), forwarded,
            after.toStdString());
        emitContacts();
    } catch (const std::exception& e) {
        emit sendResult(localId, false, QString::fromUtf8(e.what()));
    }
}

void SessionWorker::sendFileBytes(const QString& peer, const QByteArray& bytes,
    const QString& name, qint64 localId, const QString& e2eId, const QString& replyTo,
    const QString& after, const bool forwarded, const QString& text, const QString& partOf)
{
    try {
        openSession().sendFileBytes(peer.toStdString(), name.toStdString(),
            bazarish::Bytes(bytes.begin(), bytes.end()), e2eId.toStdString(),
            watchFor(postHold_, localId), replyTo.toStdString(), forwarded,
            after.toStdString(), {text.toStdString(), partOf.toStdString(), {}});
        emitContacts();
    } catch (const std::exception& e) {
        emit sendResult(localId, false, QString::fromUtf8(e.what()));
    }
}

void SessionWorker::sendPicture(const QString& peer, const QByteArray& bytes,
    const QString& name, const QString& mime, qint64 localId, const QString& e2eId,
    const QString& replyTo, const QString& after, const bool forwarded, const QString& text,
    const QString& partOf)
{
    try {
        openSession().sendPicture(peer.toStdString(),
            bazarish::Bytes(bytes.begin(), bytes.end()), name.toStdString(), mime.toStdString(),
            e2eId.toStdString(), watchFor(postHold_, localId), replyTo.toStdString(), forwarded,
            after.toStdString(), {text.toStdString(), partOf.toStdString(), {}});
        emitContacts();
    } catch (const std::exception& e) {
        emit sendResult(localId, false, QString::fromUtf8(e.what()));
    }
}

void SessionWorker::sendReceipt(const QString& peer, const QString& refId)
{
    const QString op = beginOp(tr("Read receipt"), tr("Sending..."));
    try {
        openSession().sendReceipt(peer.toStdString(), refId.toStdString());
        emit opDone(op, true, tr("Receipt sent"));
    } catch (const std::exception&) {
        emit opDone(op, false, tr("Receipt not sent"));
    }
}

void SessionWorker::queueErrand(Errand errand)
{
    startErrands();
    {
        const std::lock_guard<std::mutex> lock(errandMutex_);
        errandQueue_.push_back(std::move(errand));
    }
    errandWake_.notify_one();
}

void SessionWorker::queueAck(const std::string& pendingId)
{
    Errand errand;
    errand.pendingId = pendingId;
    queueErrand(std::move(errand));
}

void SessionWorker::ackPending(const QString& pendingId)
{
    if (!session_ || pendingId.isEmpty()) {
        return;
    }
    storing([this, &pendingId]() { session_->releaseItem(pendingId.toStdString()); });
}

void SessionWorker::askGroupMembers(const QString& peer)
{
    try {
        openSession().askGroupMembers(peer.toStdString());
    } catch (const std::exception& error) {
        bazarish::log::warn("member list not asked for: {}", error.what());
    }
}

void SessionWorker::sendPin(
    const QString& peer, const QString& refId, const bool incoming, const bool pinned)
{
    const QString op = beginOp(pinned ? tr("Pinning a message") : tr("Unpinning a message"), tr("Sending..."));
    try {
        openSession().sendPin(peer.toStdString(), refId.toStdString(), incoming, pinned);
        emit opDone(op, true, tr("Accepted by your server"));
    } catch (const std::exception& error) {
        bazarish::log::warn("pin not sent: {}", error.what());
        emit opDone(op, false, tr("Not sent: %1").arg(QString::fromUtf8(error.what())));
    }
}

void SessionWorker::sendReaction(const QString& peer, const QString& refId, const QString& emoji)
{
    const QString op = beginOp(
        emoji.isEmpty() ? tr("Removing reaction") : tr("Reaction %1").arg(emoji), tr("Sending..."));
    try {
        openSession().sendReaction(peer.toStdString(), refId.toStdString(), emoji.toStdString());
        emit opDone(op, true, tr("Accepted by your server"));
    } catch (const std::exception& error) {
        bazarish::log::warn("reaction not sent: {}", error.what());
        emit opDone(op, false, tr("Not sent: %1").arg(QString::fromUtf8(error.what())));
    }
}

void SessionWorker::sendCallback(
    const QString& opId, const QString& peer, const QString& data, const QString& ref)
{
    try {
        openSession().sendCallback(
            peer.toStdString(), data.toStdString(), ref.toStdString(), botActionWatch(opId));
        emitContacts();
    } catch (const std::exception& e) {
        emit botActionDone(opId, false, QString::fromUtf8(e.what()));
    }
}

void SessionWorker::sendCommand(
    const QString& opId, const QString& peer, const QString& command, const QString& args)
{
    try {
        openSession().sendCommand(peer.toStdString(), command.toStdString(), args.toStdString(),
            {}, botActionWatch(opId));
        emitContacts();
    } catch (const std::exception& e) {
        emit botActionDone(opId, false, QString::fromUtf8(e.what()));
    }
}

void SessionWorker::sendEdit(const QString& peer, const QString& refId, const QString& text)
{
    try {
        openSession().sendEdit(peer.toStdString(), refId.toStdString(), text.toStdString(), {},
            editWatch(postHold_));
    } catch (const std::exception& e) {
        emit actionFailed(tr("The edit was not delivered: %1").arg(QString::fromUtf8(e.what())));
    }
}

void SessionWorker::dropSentFile(const QString& refId)
{
    try {
        openSession().unsend(refId.toStdString());
    } catch (const std::exception& error) {
        bazarish::log::debug("nothing to forget for a deleted message: {}", error.what());
    }
}

void SessionWorker::dropChatFiles(const QString& peer)
{
    try {
        openSession().forgetSentFilesFor(peer.toStdString());
    } catch (const std::exception& error) {
        bazarish::log::warn("the files of a cleared chat were not dropped: {}", error.what());
    }
}

void SessionWorker::sendDelete(const QString& peer, const QString& refId)
{
    try {
        openSession().sendDelete(peer.toStdString(), refId.toStdString());
    } catch (const std::exception& e) {
        emit actionFailed(QString::fromUtf8(e.what()));
    }
}

void SessionWorker::sendMedia(const QString& peer, const QString& localPath, const QString& key,
    const qint64 localId, const QString& e2eId, const QString& replyTo, const QString& after,
    const bool forwarded, const QByteArray& poster)
{
    try {
        openSession().sendMedia(peer.toStdString(), localPath.toStdString(), sourceCopyOf(localPath),
            bazarish::client::kTypeVideo,
            SecretBytes(fromHex(key.toStdString())), e2eId.toStdString(), watchFor(postHold_, localId),
            replyTo.toStdString(), forwarded, after.toStdString(), Bytes(poster.begin(), poster.end()));
        emitContacts();
    } catch (const std::exception& e) {
        emit sendResult(localId, false, failureText(e, FarSide::eContact));
    }
}

void SessionWorker::fetchMedia(const QString& peer, const QString& e2eId)
{
    try {
        openSession().requestMedia(peer.toStdString(), e2eId.toStdString());
    } catch (const std::exception& e) {
        emit actionFailed(failureText(e, FarSide::eContact));
    }
}

void SessionWorker::stopSeedingAll(const QString& peer)
{
    try {
        openSession().stopSeeding(peer.toStdString(), {});
    } catch (const std::exception& e) {
        emit actionFailed(failureText(e, FarSide::eContact));
    }
}

void SessionWorker::deleteSeed(const QString& peer, const QString& infoHash, const QString& e2eId)
{
    try {
        openSession().deleteSeed(peer.toStdString(), infoHash.toStdString(), e2eId.toStdString());
    } catch (const std::exception& e) {
        emit actionFailed(failureText(e, FarSide::eContact));
    }
}

void SessionWorker::deleteOnOwnDevices(const QString& peer, const QString& refId, const bool incoming)
{
    try {
        openSession().deleteOnOwnDevices(peer.toStdString(), refId.toStdString(), incoming);
    } catch (const std::exception& e) {
        emit actionFailed(QString::fromUtf8(e.what()));
    }
}

QString SessionWorker::milestoneText(const bazarish::client::ConnectMilestone milestone)
{
    using bazarish::client::ConnectMilestone;
    switch (milestone) {
    case ConnectMilestone::eGatewayConnecting: return tr("Reaching the external gateway");
    case ConnectMilestone::eRouterStarting: return tr("Starting the I2P router");
    case ConnectMilestone::eBuiltInReseeds: return tr("Starting with the built-in reseeds");
    case ConnectMilestone::eTunnelsBuilding: return tr("Building your I2P tunnels");
    case ConnectMilestone::eTunnelsStillBuilding: return tr("I2P tunnels are still building");
    case ConnectMilestone::eServerLookup: return tr("Looking up the server's I2P address");
    case ConnectMilestone::eServerReached: return tr("Connected to the server over I2P");
    case ConnectMilestone::eRegistering: return tr("Registering with this server");
    case ConnectMilestone::eRegisteringDevice: return tr("Registered; registering this device");
    case ConnectMilestone::eCheckingAddress: return tr("Checking the address your server serves");
    case ConnectMilestone::ePublishingDestination: return tr("Publishing your own destination");
    case ConnectMilestone::eDelegating: return tr("Delegating your destination to the server");
    case ConnectMilestone::ePublishingCard: return tr("Publishing your contact card");
    case ConnectMilestone::eSyncingDevices: return tr("Syncing your address to your other devices");
    }
    throw std::logic_error("no words for this connection milestone");
}

QString SessionWorker::beginOp(const QString& title, const QString& status)
{
    const QString opId = QStringLiteral("op:") + QString::number(++opSeq_);
    emit opBegin(opId, QStringLiteral("service"), title, status);
    return opId;
}

void SessionWorker::addByInvite(const QString& uri, const QString& intro, const QString& opId,
    const QString& requestId)
{
    startContactAdd(/*byAlias=*/false, uri, intro, opId, requestId);
}

void SessionWorker::addByAlias(const QString& alias, const QString& intro, const QString& opId,
    const QString& requestId)
{
    startContactAdd(/*byAlias=*/true, alias, intro, opId, requestId);
}

void SessionWorker::startContactAdd(const bool byAlias, const QString& uriOrAlias,
    const QString& intro, const QString& opId, const QString& requestId)
{
    if (!session_) {
        emit contactAddDone(opId, false, encodeSystemNote(QT_TR_NOOP("no account open")));
        emit actionFailed(tr("no account open"));
        return;
    }
    bazarish::client::Session::ContactFetchContext context;
    try {
        context = session_->contactFetchContext();
    } catch (const std::exception& e) {
        emit contactAddDone(opId, false, QString::fromUtf8(e.what()));
        emit actionFailed(QString::fromUtf8(e.what()));
        return;
    }
    bazarish::client::Session::ContactCardRequest request;
    request.byAlias = byAlias;
    request.uriOrAlias = uriOrAlias.toStdString();
    request.introText = intro.toStdString();
    request.requestId = requestId.isEmpty()
        ? bazarish::toHex(bazarish::randomBytes(kContactRequestIdBytes))
        : requestId.toStdString();
    try {
        session_->notePendingContactAdd({opId.toStdString(), request});
    } catch (const std::exception& e) {
        emit contactAddDone(opId, false, QString::fromUtf8(e.what()));
        emit actionFailed(QString::fromUtf8(e.what()));
        return;
    }
    using Step = bazarish::client::Session::CardStep;
    emit contactAddStage(opId,
        noteForCardStep(byAlias ? Step::eLookingUpAlias : Step::eFetchingCard, uriOrAlias, {}));

    if (!resolvedAdds_) {
        resolvedAdds_ = std::make_shared<ResolvedContactAddQueue>();
    }
    std::shared_ptr<ResolvedContactAddQueue> queue = resolvedAdds_;
    try {
        inBackground([context = std::move(context), request = std::move(request),
                        queue = std::move(queue), opId, alias = uriOrAlias,
                        hold = postHold_]() {
            Step step = request.byAlias ? Step::eLookingUpAlias : Step::eFetchingCard;
            const auto wake = [&hold]() {
                postToWorker(*hold, [](SessionWorker& worker) { worker.drainResolvedAdds(); });
            };
            const auto tell = [&queue, &opId, &wake](const QString& note) {
                {
                    const std::lock_guard<std::mutex> lock(queue->mutex);
                    queue->stages.push_back({opId, note});
                }
                wake();
            };
            bazarish::client::tellFetchStages(
                [&step, &tell, &alias](const bazarish::client::FetchStage stage) {
                    tell(noteForCardStep(step, alias, noteForFetchStage(stage)));
                });
            bazarish::client::Session::ContactCardResolved resolved
                = bazarish::client::Session::resolveContactCard(context, request,
                    [&step, &tell, &alias](const Step next) {
                        step = next;
                        tell(noteForCardStep(step, alias, {}));
                    });
            bazarish::client::tellFetchStages(nullptr);
            {
                const std::lock_guard<std::mutex> lock(queue->mutex);
                queue->results.push_back({opId, std::move(resolved)});
            }
            wake();
        });
    } catch (const std::exception& e) {
        emit contactAddDone(opId, false, QString::fromUtf8(e.what()));
        emit actionFailed(QString::fromUtf8(e.what()));
    }
}

void SessionWorker::forgetPendingAdd(const QString& opId)
{
    if (!session_) {
        return;
    }
    storing([this, &opId]() { session_->forgetPendingContactAdd(opId.toStdString()); });
}

void SessionWorker::resumePendingAdds()
{
    if (!session_) {
        return;
    }
    for (const bazarish::client::Session::PendingContactAdd& pending :
        session_->pendingContactAdds()) {
        const QString opId = QString::fromStdString(pending.opId);
        const QString what = QString::fromStdString(pending.request.uriOrAlias);
        const QString intro = QString::fromStdString(pending.request.introText);
        const QString requestId = QString::fromStdString(pending.request.requestId);
        emit contactAddResumed(opId, what, intro, requestId);
        startContactAdd(pending.request.byAlias, what, intro, opId, requestId);
    }
}

void SessionWorker::drainResolvedAdds()
{
    if (!session_ || !resolvedAdds_) {
        return;
    }
    std::vector<ResolvedContactAddQueue::Entry> ready;
    std::vector<std::pair<QString, QString>> stages;
    {
        const std::lock_guard<std::mutex> lock(resolvedAdds_->mutex);
        stages.swap(resolvedAdds_->stages);
        // A card found while offline is committed by the pass that follows the connect.
        if (session_->isConnected()) {
            ready.swap(resolvedAdds_->results);
        }
    }
    for (const auto& [opId, stage] : stages) {
        emit contactAddStage(opId, stage);
    }
    for (const ResolvedContactAddQueue::Entry& entry : ready) {
        const bazarish::client::Session::ContactCardResolved& resolved = entry.resolved;
        if (!resolved.ok) {
            const QString error = resolved.aliasUnknown
                ? tr("No such alias")
                : causeText(resolved.cause, cardStepSide(resolved.failedAt));
            if (resolved.aliasUnknown) {
                emit contactAliasUnknown(entry.opId, error);
            } else {
                emit contactAddDone(entry.opId, false, error);
            }
            emit actionFailed(error);
            continue;
        }
        const QString fingerprint = QString::fromStdString(resolved.fingerprint);
        const bool resending = session_->contactAwaitsAnswer(resolved.fingerprint);
        if (!resending && session_->hasContact(resolved.fingerprint)) {
            emit contactAlreadyKnown(entry.opId, fingerprint);
            continue;
        }
        const bazarish::client::DeliveryWatch watch = contactRequestWatch(entry.opId,
            fingerprint, QString::fromStdString(resolved.introText),
            QString::fromStdString(resolved.requestId), !resending);
        try {
            emit contactAddStage(
                entry.opId, encodeSystemNote(QT_TR_NOOP("Sending the contact request...")));
            if (resending) {
                session_->sendContactRequest(
                    resolved.fingerprint, resolved.requestId, resolved.introText, watch);
            } else {
                session_->commitContactAdd(resolved, watch);
                emitContacts();
            }
            emit contactAddResolved(entry.opId, fingerprint);
        } catch (const std::exception& e) {
            if (!resending) {
                storing([this, &resolved]() { session_->forgetUnansweredContact(resolved.fingerprint); });
                emitContacts();
            }
            emit contactAddDone(entry.opId, false, QString::fromUtf8(e.what()));
            emit actionFailed(QString::fromUtf8(e.what()));
        }
    }
}

bazarish::client::DeliveryWatch SessionWorker::botActionWatch(const QString& opId)
{
    bazarish::client::DeliveryWatch watch;
    watch.onOutcome = [this, opId](const bazarish::client::OutboundCourier::Outcome& outcome) {
        QMetaObject::invokeMethod(
            this,
            [this, opId, outcome]() {
                emit botActionDone(
                    opId, outcome.stored, outcome.stored ? QString() : refusalText(outcome));
            },
            Qt::QueuedConnection);
    };
    return watch;
}

bazarish::client::DeliveryWatch SessionWorker::contactRequestWatch(const QString& opId,
    const QString& fingerprint, const QString& intro, const QString& requestId,
    const bool recordedHere)
{
    bazarish::client::DeliveryWatch watch;
    watch.onOutcome = [this, opId, fingerprint, intro, requestId, recordedHere,
                          sentAtMs = nowMillis()](
                          const bazarish::client::OutboundCourier::Outcome& outcome) {
        QMetaObject::invokeMethod(
            this,
            [this, opId, fingerprint, intro, requestId, recordedHere, sentAtMs, outcome]() {
                finishContactRequest(
                    opId, fingerprint, intro, requestId, recordedHere, sentAtMs, outcome);
            },
            Qt::QueuedConnection);
    };
    return watch;
}

void SessionWorker::finishContactRequest(const QString& opId, const QString& fingerprint,
    const QString& intro, const QString& requestId, const bool recordedHere,
    const qint64 sentAtMs,
    const bazarish::client::OutboundCourier::Outcome& outcome)
{
    if (outcome.stored) {
        emit actionOk(tr("Contact request sent"));
        emit contactRequestSent(fingerprint, intro, requestId, sentAtMs);
        emit contactAddDone(opId, true, encodeSystemNote(QT_TR_NOOP("Request sent")));
        return;
    }
    const std::optional<bazarish::ErrorCode> code
        = bazarish::errorCodeFromString(outcome.errorCode);
    if (session_ && recordedHere) {
        storing([this, &fingerprint, &outcome]() {
            session_->settleContactRequest(fingerprint.toStdString(), outcome);
        });
        emitContacts();
    }
    if (code == bazarish::ErrorCode::eContactRateLimited) {
        emit contactAddRateLimited(opId, fingerprint, requestId);
        return;
    }
    const QString reason = contactRefusalText(outcome);
    emit contactAddDone(opId, false, reason);
    emit actionFailed(reason);
}

void SessionWorker::noteCommandDone()
{
    emit commandFinished();
}

void SessionWorker::acceptContact(const QString& peer)
{
    WorkerOp op(*this, QStringLiteral("accept:") + peer, QStringLiteral("contact"),
        tr("Agreeing to a contact request"), tr("Telling your server..."));
    try {
        openSession().acceptContactRequest(peer.toStdString());
        op.succeed(tr("Agreed"));
        emit contactAccepted(peer, true, {});
        emitContacts();
        sync();
    } catch (const std::exception& e) {
        op.fail(QString::fromUtf8(e.what()));
        emit contactAccepted(peer, false, QString::fromUtf8(e.what()));
        emit actionFailed(QString::fromUtf8(e.what()));
    }
}

void SessionWorker::emitInvite()
{
    if (!session_) {
        return;
    }
    QString invite;
    QString problem;
    try {
        invite = QString::fromStdString(session_->inviteUri());
    } catch (const std::exception& error) {
        problem = QString::fromUtf8(error.what());
    }
    if (invite == lastInvite_ && problem == lastInviteProblem_) {
        return;
    }
    lastInvite_ = invite;
    lastInviteProblem_ = problem;
    emit inviteState(invite, problem);
}

void SessionWorker::setAvatar(const QByteArray& bytes)
{
    if (!session_) {
        return;
    }
    const QString op = beginOp(tr("Setting your avatar"), tr("Sending to your contacts..."));
    try {
        session_->setAvatar(bazarish::Bytes(bytes.begin(), bytes.end()), "image/jpeg");
        emit avatarReady(QString::fromStdString(session_->fingerprint()), bytes);
        emit opDone(op, true, tr("Avatar set"));
    } catch (const std::exception& e) {
        emit opDone(op, false, QString::fromUtf8(e.what()));
        emit actionFailed(QString::fromUtf8(e.what()));
    }
}

void SessionWorker::clearAvatar()
{
    if (!session_) {
        return;
    }
    const QString op = beginOp(tr("Removing your avatar"), tr("Working..."));
    try {
        session_->setAvatar({}, {});
        emit avatarReady(QString::fromStdString(session_->fingerprint()), {});
        emit opDone(op, true, tr("Avatar removed"));
    } catch (const std::exception& e) {
        emit opDone(op, false, QString::fromUtf8(e.what()));
        emit actionFailed(QString::fromUtf8(e.what()));
    }
}

void SessionWorker::setDisplayName(const QString& name)
{
    withSession([&] {
        session_->setDisplayName(name.toStdString());
        emit renamed(QString::fromStdString(session_->displayName()));
        emitInvite();
        emit actionOk(tr("Name updated"));
    });
}

void SessionWorker::setStatus(const QString& status)
{
    if (!session_) {
        return;
    }
    const QString op = beginOp(tr("Setting your status"), tr("Sending to your contacts..."));
    try {
        session_->setStatus(status.toStdString());
        emitOwnStatus();
        emit opDone(op, true, tr("Status set"));
    } catch (const std::exception& e) {
        emit opDone(op, false, QString::fromUtf8(e.what()));
        emit actionFailed(QString::fromUtf8(e.what()));
    }
}

void SessionWorker::renameContact(const QString& peer, const QString& name)
{
    withSession([&] {
        session_->renameContact(peer.toStdString(), name.toStdString());
        emitContacts();
    });
}

void SessionWorker::emitSettings()
{
    if (!session_) {
        return;
    }
    emit accountSettings(
        session_->acceptCalls(), session_->sendReceipts(), session_->showPresence());
}

void SessionWorker::syncServers(const QByteArray& hosts)
{
    if (!session_ || !session_->isPrimary()) {
        return;
    }
    try {
        session_->syncServers(nlohmann::json::parse(hosts.toStdString()));
    } catch (const std::exception& error) {
        emit opDone(beginOp(tr("Servers for your other devices"), tr("Sending...")), false,
            tr("Not sent: %1").arg(QString::fromUtf8(error.what())));
    }
}

void SessionWorker::syncChatClear(const QString& peer)
{
    if (!session_) {
        return;
    }
    try {
        session_->syncChatClearToSelf(peer.toStdString());
    } catch (const std::exception& error) {
        emit opDone(beginOp(tr("Chat clearing for your other devices"), tr("Sending...")), false,
            tr("Not sent: %1").arg(QString::fromUtf8(error.what())));
    }
}

void SessionWorker::syncRead(const QString& peer, const qint64 sentAtMs)
{
    if (!session_) {
        return;
    }
    try {
        session_->syncReadToSelf(peer.toStdString(), sentAtMs);
    } catch (const std::exception& error) {
        emit opDone(beginOp(tr("Read mark for your other devices"), tr("Sending...")), false,
            tr("Not sent: %1").arg(QString::fromUtf8(error.what())));
    }
}

void SessionWorker::syncChatPin(const QString& peer, bool pinned)
{
    if (!session_) {
        return;
    }
    try {
        session_->syncChatPinToSelf(peer.toStdString(), pinned);
    } catch (const std::exception& error) {
        emit opDone(beginOp(tr("Chat pin for your other devices"), tr("Sending...")), false,
            tr("Not sent: %1").arg(QString::fromUtf8(error.what())));
    }
}

void SessionWorker::clearSaved()
{
    withSession([&] {
        session_->clearSaved();
    });
}

void SessionWorker::setBlocked(const QString& peer, const bool blocked)
{
    withSession([&] {
        try {
            session_->setBlocked(peer.toStdString(), blocked);
        } catch (const std::exception&) {
            toldContacts_.reset();
            emitContacts();
            throw;
        }
        emitContacts();
    });
}

void SessionWorker::setContactNotifications(const QString& peer, const bool on)
{
    withSession([&] {
        session_->setContactNotifications(peer.toStdString(), on);
        emitContacts();
    });
}

void SessionWorker::setContactCalls(const QString& peer, const bool allowed)
{
    withSession([&] {
        session_->setContactCalls(peer.toStdString(), allowed);
        emitContacts();
    });
}

void SessionWorker::setContactStories(const QString& peer, const bool taken)
{
    withSession([&] {
        session_->setContactStories(peer.toStdString(), taken);
        emitContacts();
        emitStories();
    });
}

void SessionWorker::removeContact(const QString& peer)
{
    withSession([&] {
        session_->removeContactEverywhere(peer.toStdString());
        emit avatarReady(peer, QByteArray());
        emitContacts();
        emit actionOk(tr("Contact deleted"));
    });
}

void SessionWorker::clearChatForEveryone(const QString& peer)
{
    withSession([&] {
        session_->sendChatClear(peer.toStdString());
    });
}

void SessionWorker::sendChatTimer(const QString& peer, const qint64 seconds)
{
    withSession([&] {
        session_->sendChatTimer(peer.toStdString(), seconds);
    });
}

void SessionWorker::releasePostHold()
{
    const std::lock_guard<std::mutex> lock(postHold_->guard);
    postHold_->target.store(nullptr);
}

void SessionWorker::shutdown()
{
    releasePostHold();
    stopEventWaiter();
    stopOverview();
    stopApprovalWaiter();
    stopFormerServerWaiter();
    stopErrands();
    stopAliasWork();
    stopMaintenance();
    if (callTimer_ != nullptr) {
        callTimer_->stop();
    }
    if (dayTimer_ != nullptr) {
        dayTimer_->stop();
    }
    if (connectRetry_ != nullptr) {
        connectRetry_->stop();
    }
    if (downloadsTimer_ != nullptr) {
        downloadsTimer_->stop();
    }
    if (session_) {
        session_->onCourierNews({});
        session_->onOwnDevicesChanged({});
        session_->onLocalEcho({});
        session_->unwatchConnectionLog();
    }
    {
        const std::lock_guard<std::mutex> lock(sessionLife_);
        session_.reset();
    }
    emit stopped();
}

void SessionWorker::leavePresenceNow()
{
    const std::lock_guard<std::mutex> lock(sessionLife_);
    if (session_) {
        session_->leavePresence();
    }
}

void SessionWorker::releaseLinksNow()
{
    const std::lock_guard<std::mutex> lock(sessionLife_);
    if (session_) {
        session_->releaseI2pLinks();
    }
}

void SessionWorker::askDevicesForContacts()
{
    withSession([&] {
        session_->askDevicesForContacts();
        emit actionOk(tr("Asked your other devices for your contacts"));
    });
}

void SessionWorker::watchConnectionLog(const bool on)
{
    if (!session_) {
        emit connectionLogReady({});
        return;
    }
    if (!on) {
        session_->unwatchConnectionLog();
        return;
    }
    QVariantList lines;
    for (const bazarish::client::WireEvent& event :
        session_->watchConnectionLog([hold = postHold_](const bazarish::client::WireEvent& recorded) {
            postToWorker(*hold, [line = wireLine(recorded)](SessionWorker& worker) {
                emit worker.connectionLogLine(line);
            });
        })) {
        lines.append(wireLine(event));
    }
    emit connectionLogReady(lines);
}

void SessionWorker::clearConnectionLog()
{
    if (session_) {
        session_->clearConnectionLog();
    }
    emit connectionLogReady({});
}

void SessionWorker::watchDownloads(const bool on)
{
    watchingDownloads_ = on;
    if (on) {
        emitDownloads();
    }
}

void SessionWorker::emitDownloads()
{
    QVariantList rows;
    bool uploading = false;
    bool downloading = false;
    bool searching = false;
    QStringList ids;
    if (session_) {
        for (const bazarish::client::TorrentItem& item : session_->downloads()) {
            ids.append(QString::fromStdString(item.id));
            uploading = uploading || item.state.uploadRate > 0;
            const bool fetching = !item.preparing && !item.checking
                && (item.state.phase == bazarish::i2p::TorrentPhase::eFetchingInfo
                    || item.state.phase == bazarish::i2p::TorrentPhase::eDownloading);
            const bool flowing = item.state.phase == bazarish::i2p::TorrentPhase::eDownloading
                && item.state.connections > 0;
            downloading = downloading || (fetching && flowing);
            searching = searching || (fetching && !flowing);
            if (watchingDownloads_) {
                rows.append(downloadRow(item, QString::fromStdString(session_->contactDisplayName(item.peer))));
            }
        }
    }
    if (uploading != uploading_ || downloading != downloading_ || searching != searching_) {
        uploading_ = uploading;
        downloading_ = downloading;
        searching_ = searching;
        emit transferActivity(uploading, downloading, searching);
    }
    if (ids != downloadIds_) {
        downloadIds_ = ids;
        emit downloadIdsListed(ids);
    }
    if (watchingDownloads_) {
        emit downloadsListed(rows);
    }
}

void SessionWorker::addDownload(const QString& source, const QString& folder)
{
    withSession([&] {
        if (source.startsWith(QLatin1String(kMagnetScheme))) {
            session_->addDownloadMagnet(source.trimmed().toStdString(), toPath(folder));
        } else {
            bazarish::Bytes torrent;
            try {
                torrent = readWhole(source);
            } catch (const std::exception& error) {
                throw bazarish::client::LocalError(bazarish::client::LocalFailure::eFileUnreadable,
                    std::string("the .torrent file cannot be read: ") + error.what());
            }
            session_->addDownloadTorrent(torrent, toPath(folder));
        }
        emitDownloads();
    });
}

void SessionWorker::seedDownload(const QString& path, const bool encrypted)
{
    withSession([&] {
        session_->seedDownload(path.toStdString(), encrypted);
        emitDownloads();
    });
}

void SessionWorker::saveTorrentFile(const QString& id, const QString& path)
{
    withSession([&] {
        const bazarish::Bytes torrent = session_->torrentFileOf(id.toStdString());
        const std::unique_ptr<bazarish::client::FileOutput> out = openOutput(path);
        out->write(torrent);
        out->finish();
    });
}

void SessionWorker::shareDownload(
    const QString& peer, const QString& id, const qint64 localId, const QString& e2eId, const bool forwarded)
{
    try {
        openSession().shareDownload(peer.toStdString(), id.toStdString(), e2eId.toStdString(),
            watchFor(postHold_, localId), forwarded);
        emitContacts();
        emitDownloads();
    } catch (const std::exception& e) {
        emit sendResult(localId, false, failureText(e, FarSide::eContact));
    }
}

void SessionWorker::signLogin(const QString& challenge)
{
    if (!session_) {
        emit actionFailed(tr("no account open"));
        return;
    }
    try {
        emit loginSigned(QString::fromStdString(session_->signLogin(challenge.toStdString())));
    } catch (const std::exception& e) {
        emit actionFailed(QString::fromUtf8(e.what()));
    }
}

void SessionWorker::runOp(const QString& id, const QString& kind, const QString& title,
    const QString& status, const std::function<QString()>& work, const FarSide side)
{
    WorkerOp op(*this, id, kind, title, status);
    try {
        op.succeed(work());
    } catch (const std::exception& error) {
        bazarish::log::warn("{} operation failed: {}", kind.toStdString(), error.what());
        const QString reason = failureText(error, side);
        op.fail(reason);
        emit actionFailed(reason);
    }
}

void SessionWorker::runServerOp(const QString& id, const QString& kind, const QString& title,
    const QString& status, bazarish::client::Task<QString> work, std::function<void()> after)
{
    auto op = std::make_shared<WorkerOp>(*this, id, kind, title, status);
    session_->begin(toldAsDone(std::move(work), op),
        [this, op, kind, after = std::move(after)](const std::exception_ptr& failure) mutable {
            if (failure) {
                withFailure(failure, [this, &op, &kind](const std::exception& error) {
                    bazarish::log::warn("{} operation failed: {}", kind.toStdString(), error.what());
                    const QString reason = failureText(error, FarSide::eServer);
                    op->fail(reason);
                    emit actionFailed(reason);
                });
            }
            op.reset();
            if (after) {
                after();
            }
        });
}

Session::AliasHold SessionWorker::aliasHold()
{
    return [this, turns = aliasTurns_](const std::function<void(Session&)>& step) {
        struct Turn {
            bool taken = false;
            bool left = false;
            std::exception_ptr failure;
        };
        const auto turn = std::make_shared<Turn>();
        QMetaObject::invokeMethod(
            this,
            [this, turns, turn, &step]() {
                const std::lock_guard<std::mutex> lock(turns->mutex);
                if (turn->left) {
                    return;
                }
                try {
                    step(openSession());
                } catch (const std::exception&) {
                    // error-hiding: allowed - rethrown on the thread that asked for the step
                    turn->failure = std::current_exception();
                }
                turn->taken = true;
                turns->changed.notify_all();
            },
            Qt::QueuedConnection);
        std::unique_lock<std::mutex> lock(turns->mutex);
        turns->changed.wait(lock, [&turns, &turn]() { return turn->taken || turns->over; });
        if (!turn->taken) {
            turn->left = true;
            throw std::runtime_error("the account is being closed");
        }
        if (turn->failure) {
            std::rethrow_exception(turn->failure);
        }
    };
}

void SessionWorker::runAliasWork(
    std::function<std::function<void()>(Session::AliasWork&)> work, std::function<void(const std::exception&)> failed)
{
    if (!aliasLane_) {
        aliasLane_ = std::make_unique<bazarish::client::Errands>([this]() {
            QMetaObject::invokeMethod(this, [this]() { settleAliasWork(); }, Qt::QueuedConnection);
        });
    }
    aliasLane_->run(
        [hold = aliasHold(), work = std::move(work)](const std::stop_token&) {
            Session::AliasWork registry(hold);
            return work(registry);
        },
        [](const std::function<void()>& tell) { tell(); }, std::move(failed));
}

void SessionWorker::setRegistryLinkMaker(bazarish::client::RegistryLinkMaker maker)
{
    openSession().setRegistryLinkMaker(std::move(maker));
}

void SessionWorker::settleAliasWork()
{
    if (session_ && aliasLane_) {
        aliasLane_->settle();
    }
}

void SessionWorker::stopAliasWork()
{
    if (!aliasLane_) {
        return;
    }
    {
        const std::lock_guard<std::mutex> lock(aliasTurns_->mutex);
        aliasTurns_->over = true;
    }
    aliasTurns_->changed.notify_all();
    aliasLane_->stop([this]() {
        if (session_) {
            session_->stopRegistryWork();
        }
    });
    aliasLane_.reset();
}

void SessionWorker::runAliasOp(const QString& id, const QString& title,
    std::function<std::function<QString()>(Session::AliasWork&)> work, std::function<void()> after)
{
    const auto op = std::make_shared<std::unique_ptr<WorkerOp>>(std::make_unique<WorkerOp>(
        *this, id, kAliasOpKind, title, tr("Asking the alias registry...")));
    runAliasWork(
        [this, id, op, work = std::move(work), after](Session::AliasWork& registry) -> std::function<void()> {
            bazarish::client::tellFetchStages([this, id](const bazarish::client::FetchStage stage) {
                emit opStage(id, registryStageText(stage));
            });
            const std::shared_ptr<void> untold(nullptr, [](void*) { bazarish::client::tellFetchStages(nullptr); });
            return [op, after, tell = work(registry)]() {
                (*op)->succeed(tell());
                op->reset();
                if (after) {
                    after();
                }
            };
        },
        [this, op, after](const std::exception& error) {
            bazarish::log::warn("alias operation failed: {}", error.what());
            const QString reason = failureText(error, FarSide::eRegistry);
            (*op)->fail(reason);
            op->reset();
            emit actionFailed(reason);
            if (after) {
                after();
            }
        });
}

QString SessionWorker::loggedFailureText(const std::exception& error)
{
    bazarish::log::warn("account action failed: {}", error.what());
    return failureText(error, FarSide::eServer);
}

void SessionWorker::emitAliasHoldings()
{
    emit aliasHoldings(
        aliasHoldingRows(session_->aliasNames()), aliasHoldingsNote(session_->aliasNames(), aliasBalanceUsd_));
}

SessionWorker::AliasWalletRead SessionWorker::readAliasWallet(
    Session::AliasWork& work, const bool withNewest)
{
    AliasWalletRead read;
    if (!work.primary()) {
        return read;
    }
    read.primary = true;
    read.balanceUsd = work.aliasBalanceUsd();
    read.expiredUsd = work.aliasExpiredUsd();
    read.ready = work.aliasWalletReady();
    read.deposits = work.aliasDeposits();
    std::reverse(read.deposits.begin(), read.deposits.end());
    if (withNewest && !read.deposits.empty()) {
        read.newest = work.aliasDepositState(read.deposits.front().id);
    }
    read.gifts = work.aliasGifts();
    return read;
}

void SessionWorker::showAliasWallet(const AliasWalletRead& read)
{
    if (!read.primary) {
        return;
    }
    QVariantMap wallet;
    aliasBalanceUsd_ = read.balanceUsd;
    wallet[QStringLiteral("balanceUsd")] = static_cast<qint64>(read.balanceUsd);
    wallet[QStringLiteral("expiredUsd")] = static_cast<qint64>(read.expiredUsd);
    wallet[QStringLiteral("ready")] = read.ready;
    wallet[QStringLiteral("storageFeeUsd")] = static_cast<qint64>(bazarish::registry::kCellFeeUsd);
    if (read.newest.has_value()) {
        aliasDepositStates_[read.newest->id] = *read.newest;
    }
    QVariantList deposits;
    for (const bazarish::client::Session::AliasDeposit& plain : read.deposits) {
        const auto stated = aliasDepositStates_.find(plain.id);
        const bool known = stated != aliasDepositStates_.end();
        const bazarish::client::Session::AliasDeposit& deposit = known ? stated->second : plain;
        QVariantMap row;
        row[QStringLiteral("id")] = QString::fromStdString(deposit.id);
        row[QStringLiteral("address")] = QString::fromStdString(deposit.address);
        row[QStringLiteral("known")] = known;
        const auto failed = aliasDepositFailures_.find(plain.id);
        if (failed != aliasDepositFailures_.end()) {
            row[QStringLiteral("failure")] = failed->second;
        }
        const auto checks = aliasDepositChecks_.find(plain.id);
        row[QStringLiteral("checks")] = checks != aliasDepositChecks_.end() ? checks->second : 0;
        row[QStringLiteral("credited")] = usdText(deposit.creditedMicroUsd);
        const std::uint64_t storageUsd = deposit.cellMade ? bazarish::registry::kCellFeeUsd : 0;
        row[QStringLiteral("taken")]
            = usdText(deposit.redeemedMicroUsd - storageUsd * bazarish::registry::kMicroUsdPerUsd);
        row[QStringLiteral("storageUsd")] = static_cast<qint64>(storageUsd);
        row[QStringLiteral("takeable")] = static_cast<qint64>(deposit.takeableUsd);
        row[QStringLiteral("feeUsd")] = static_cast<qint64>(deposit.cellFeeDueUsd);
        row[QStringLiteral("leftoverMicroUsd")]
            = static_cast<qint64>(deposit.creditedMicroUsd - deposit.redeemedMicroUsd);
        const auto quoted = aliasQuotes_.find(deposit.id);
        if (quoted != aliasQuotes_.end() && quoted->second.untilSecs > QDateTime::currentSecsSinceEpoch()) {
            row[QStringLiteral("rate")] = static_cast<qint64>(quoted->second.microUsdPerXmr);
            row[QStringLiteral("rateText")] = usdText(quoted->second.microUsdPerXmr);
            row[QStringLiteral("quoteUntil")] = quoted->second.untilSecs;
        }
        deposits << row;
    }
    wallet[QStringLiteral("deposits")] = deposits;
    QVariantList gifts;
    for (const bazarish::client::Session::AliasGift& gift : read.gifts) {
        gifts << QVariantMap{{QStringLiteral("id"), QString::fromStdString(gift.id)},
            {QStringLiteral("usd"), static_cast<qint64>(gift.usd)},
            {QStringLiteral("at"), static_cast<qint64>(gift.at)},
            {QStringLiteral("until"), static_cast<qint64>(gift.until)}};
    }
    wallet[QStringLiteral("gifts")] = gifts;
    wallet[QStringLiteral("maxDeposits")] = static_cast<qint64>(bazarish::registry::kMaxDeposits);
    emit aliasWallet(wallet);
    emitAliasHoldings();
}

void SessionWorker::publishThisDeviceAddress()
{
    if (!session_) {
        return;
    }
    runServerOp(QStringLiteral("i2p-address"), QStringLiteral("status"), tr("Publishing your address"),
        tr("Telling your server..."),
        saying(session_->publishThisDeviceAddress(), tr("Your server serves this address now")),
        [this]() { refreshI2pStatus(); });
}

void SessionWorker::publishFreshAddress()
{
    if (!session_) {
        return;
    }
    runServerOp(QStringLiteral("i2p-address"), QStringLiteral("status"), tr("Making a new address"),
        tr("Building it..."), saying(session_->publishFreshAddress(), tr("A new address is published")),
        [this]() { refreshI2pStatus(); });
}

void SessionWorker::refreshContacts()
{
    if (session_) {
        emitContacts();
    }
}

void SessionWorker::emitI2pKeyState()
{
    const bool hasKey = session_->hasI2pDestination();
    emit i2pKeyState(hasKey, QString::fromStdString(
        hasKey ? session_->i2pAddress() : session_->servedDestination()));
}

void SessionWorker::refreshI2pStatus()
{
    if (!session_) {
        return;
    }
    emitInvite();
    emitI2pKeyState();
    emitDeviceState();
    if (session_->switchedOff() || !session_->isConnected()) {
        return;
    }
    const bool hasKey = session_->hasI2pDestination();
    const QString op = QStringLiteral("i2p-status");
    emit opBegin(op, QStringLiteral("status"), tr("Checking your destination"), tr("Asking your server..."));
    const auto summary = std::make_shared<QString>();
    session_->begin(summarizeI2pStatus(hasKey, summary),
        [this, op, hasKey, summary](const std::exception_ptr& failure) {
            if (failure) {
                withFailure(failure, [](const std::exception& error) {
                    bazarish::log::warn("destination status poll failed: {}", error.what());
                });
                *summary = hasKey ? tr("Destination key ready; connect to publish it")
                                  : tr("No destination key yet");
            }
            emit opDone(op, true, *summary);
            const Session::ApprovalState approval = session_->approvalState();
            emit approvalState(
                approval.pending, approval.held, approval.refused, QString::fromStdString(approval.message));
        });
}

bazarish::client::Task<> SessionWorker::summarizeI2pStatus(
    const bool hasKey, const std::shared_ptr<QString> summary)
{
    const bazarish::client::I2pDestStatus status = co_await session_->i2pDestStatus();
    if (status.approved() && status.transientExpires != 0) {
        *summary = tr("Published — your destination is live");
    } else if (status.approval == "pending") {
        *summary = status.registrationMessage.empty()
            ? tr("Awaiting operator approval — no destination until then")
            : QString::fromStdString(status.registrationMessage);
    } else {
        *summary = hasKey ? tr("Not published — nobody can reach you yet") : tr("No destination key yet");
    }
}

bazarish::client::Task<> SessionWorker::renewDelegation(const qint64 nowSecs, const qint64 leadSeconds)
{
    const bool renewed = co_await session_->renewDelegationIfDue(nowSecs, leadSeconds);
    if (renewed) {
        bazarish::log::info("delegation re-issued for this account");
        refreshI2pStatus();
    }
}

bazarish::client::Task<QString> SessionWorker::saying(bazarish::client::Task<> work, const QString done)
{
    co_await work;
    co_return done;
}

void SessionWorker::watchOverview(const bool open)
{
    overviewOpen_ = open;
    if (!session_) {
        return;
    }
    if (!open) {
        if (overview_) {
            overview_->close();
        }
        return;
    }
    emitKeptOverview();
    if (!session_->isConnected() || session_->switchedOff()) {
        return;
    }
    if (!overview_) {
        bazarish::client::Session::ContactFetchContext context;
        try {
            context = session_->contactFetchContext();
        } catch (const std::exception& error) {
            bazarish::log::warn("no overview: {}", error.what());
            return;
        }
        const std::shared_ptr<bazarish::client::Client> asker
            = bazarish::client::Session::makeEventClient(context);
        overviewClient_ = asker;
        overview_ = std::make_unique<bazarish::client::OverviewWatch>(
            bazarish::client::OverviewWatch::Hooks{
                [asker](const std::string& since) { return asker->overview(since); },
                [this]() {
                    QMetaObject::invokeMethod(this, "releaseOverviewHold", Qt::QueuedConnection);
                },
                [this](const bazarish::client::AccountOverview& overview) {
                    QMetaObject::invokeMethod(
                        this,
                        [this, overview]() {
                            if (!session_) {
                                return;
                            }
                            storing([this, &overview]() { session_->keepOverview(overview); });
                            toldUsage_ = overview.usage;
                            emit overviewReady(overviewMap(overview), true);
                        },
                        Qt::QueuedConnection);
                },
                [this](const std::string&) {
                    QMetaObject::invokeMethod(
                        this, [this]() { emit overviewFailed(); }, Qt::QueuedConnection);
                },
            });
    }
    overview_->open();
}

void SessionWorker::stopOverview()
{
    if (overviewClient_) {
        overviewClient_->close();
    }
    overview_.reset();
    overviewClient_.reset();
}

void SessionWorker::releaseOverviewHold()
{
    if (!session_) {
        return;
    }
    Errand errand;
    errand.releaseOverview = true;
    queueErrand(std::move(errand));
}

void SessionWorker::emitKeptOverview()
{
    if (!session_) {
        return;
    }
    try {
        if (const std::optional<bazarish::client::AccountOverview> kept = session_->keptOverview()) {
            toldUsage_ = kept->usage;
            emit overviewReady(overviewMap(*kept), false);
        }
    } catch (const std::exception& error) {
        bazarish::log::warn("the kept overview is unreadable: {}", error.what());
    }
}

void SessionWorker::takeMailboxUsage(const bazarish::client::MailboxUsage& usage)
{
    if (!session_ || toldUsage_ == usage) {
        return;
    }
    toldUsage_ = usage;
    session_->keepMailboxUsage(usage);
    emit mailboxUsage(static_cast<qulonglong>(usage.usedBytes),
        static_cast<qulonglong>(usage.quotaBytes));
}

void SessionWorker::startApprovalWaiter()
{
    if (approvalWaiter_.joinable() || !session_) {
        return;
    }
    bazarish::client::Session::ContactFetchContext context;
    try {
        context = session_->contactFetchContext();
    } catch (const std::exception& error) {
        bazarish::log::warn("no approval waiter: {}", error.what());
        return;
    }
    approvalWaiterRunning_ = std::make_shared<std::atomic<bool>>(true);
    approvalGate_.restart();
    approvalWaiter_ = std::thread([this, context, running = approvalWaiterRunning_]() {
        std::unique_ptr<bazarish::client::Client> waiter;
        bool answered = false;
        while (running->load()) {
            if (answered && !approvalGate_.pausedAfterAnswer()) {
                return;
            }
            answered = false;
            approvalGate_.asking();
            try {
                if (!waiter) {
                    waiter = bazarish::client::Session::makeEventClient(context);
                }
                const bazarish::client::I2pDestStatus status
                    = waiter->awaitApprovalChange(bazarish::client::kApprovalPending);
                if (!running->load()) {
                    return;
                }
                approvalGate_.answered();
                answered = true;
                QMetaObject::invokeMethod(
                    this, [this, status]() { approvalAnswered(status); }, Qt::QueuedConnection);
                if (status.approval != bazarish::client::kApprovalPending) {
                    return;
                }
            } catch (const bazarish::client::ApiError& error) {
                if (!running->load()) {
                    return;
                }
                if (error.httpStatus >= kFirstClientError && error.httpStatus < kFirstServerError) {
                    const std::string reason = error.what();
                    QMetaObject::invokeMethod(
                        this, [this, reason]() { approvalRefused(reason); }, Qt::QueuedConnection);
                    return;
                }
                bazarish::log::info("approval wait failed: {}", error.what());
                const bazarish::client::MailWaitCause cause = waiter->serverBehindFacadeDown()
                    ? approvalGate_.awaitServer()
                    : approvalGate_.awaitCause(waiter->facadeLookups());
                if (cause == bazarish::client::MailWaitCause::eStopped) {
                    return;
                }
                waiter->liftStandOff();
            } catch (const std::exception& error) {
                if (!running->load()) {
                    return;
                }
                bazarish::log::info("approval wait failed: {}", error.what());
                const bazarish::client::MailWaitCause cause = approvalGate_.awaitCause(
                    waiter ? waiter->facadeLookups() : bazarish::client::FacadeLookups{});
                if (cause == bazarish::client::MailWaitCause::eStopped) {
                    return;
                }
            }
        }
    });
}

void SessionWorker::stopApprovalWaiter()
{
    if (approvalWaiterRunning_) {
        approvalWaiterRunning_->store(false);
    }
    approvalGate_.stop();
    if (approvalWaiter_.joinable()) {
        // Only taking its link down ends a held wait before the server answers it.
        if (session_) {
            session_->releaseI2pLinks();
        }
        approvalWaiter_.join();
    }
    approvalWaiter_ = std::thread();
    approvalWaiterRunning_.reset();
}

void SessionWorker::approvalAnswered(const bazarish::client::I2pDestStatus& status)
{
    if (!session_) {
        return;
    }
    if (status.approval == bazarish::client::kApprovalPending) {
        session_->takeApproval(status);
    } else if (status.approved()) {
        session_->takeApproval(status);
        if (approvalWaiter_.joinable()) {
            approvalWaiter_.join();
        }
        approvalWaiter_ = std::thread();
        registerAgain([this]() {
            startEventWaiter();
            refreshI2pStatus();
        });
    } else {
        approvalRefused({});
        return;
    }
    const Session::ApprovalState approval = session_->approvalState();
    emit approvalState(
        approval.pending, approval.held, approval.refused, QString::fromStdString(approval.message));
}

void SessionWorker::servingStopped(const bazarish::client::I2pDestStatus& status)
{
    if (!session_) {
        return;
    }
    stopEventWaiter();
    if (status.held) {
        bazarish::log::info("the server operator took this account out of service");
    } else {
        bazarish::log::info("this account waits for the server operator's approval");
    }
    session_->takeApproval(status);
    const Session::ApprovalState approval = session_->approvalState();
    emit approvalState(
        approval.pending, approval.held, approval.refused, QString::fromStdString(approval.message));
    startApprovalWaiter();
}

void SessionWorker::approvalRefused(const std::string& reason)
{
    if (!session_) {
        return;
    }
    if (approvalWaiter_.joinable()) {
        approvalWaiter_.join();
    }
    approvalWaiter_ = std::thread();
    bazarish::log::info("the server declined this account");
    session_->refuseApproval(reason);
    emit approvalState(false, false, true, QString::fromStdString(reason));
}

void SessionWorker::revokeDevice(const QString& deviceId)
{
    if (!session_) {
        return;
    }
    runServerOp(QStringLiteral("device-revoke"), QStringLiteral("status"), tr("Revoking a device"),
        tr("Telling your server..."),
        confirming(session_->revokeDevice(deviceId.toStdString()), tr("Device revoked"), tr("Revoked")),
        [this]() { emitDeviceState(); });
}

void SessionWorker::clearDeviceQueue(const QString& deviceId)
{
    if (!session_) {
        return;
    }
    runServerOp(QStringLiteral("device-clear"), QStringLiteral("status"), tr("Clearing a device's queue"),
        tr("Telling your server..."),
        confirming(session_->clearDeviceQueue(deviceId.toStdString()),
            tr("The device's queue is cleared"), tr("Cleared")),
        [this]() { emitDeviceState(); });
}

bazarish::client::Task<QString> SessionWorker::confirming(
    bazarish::client::Task<> work, const QString notice, const QString done)
{
    co_await work;
    emit actionOk(notice);
    co_return done;
}

void SessionWorker::reviewDevices(const QStringList& revoke)
{
    if (!session_) {
        return;
    }
    std::vector<std::string> ids;
    for (const QString& id : revoke) {
        ids.push_back(id.toStdString());
    }
    runServerOp(QStringLiteral("device-review"), QStringLiteral("status"), tr("Revoking a device"),
        tr("Telling your server..."),
        saying(session_->reviewDevices(ids), revoke.isEmpty() ? tr("Done") : tr("Revoked")),
        [this]() { emitDeviceState(); });
}

void SessionWorker::leaveAccount()
{
    if (!session_) {
        emit accountLeft(false, tr("This account is not open"));
        return;
    }
    if (session_->deviceRevoked()) {
        emit accountLeft(true, {});
        return;
    }
    endOnServer(session_->leaveAccount(), QStringLiteral("account-leave"), tr("Removing from this device"),
        tr("Removed from the server"), [this](const bool gone, const QString& reason) { emit accountLeft(gone, reason); });
}

void SessionWorker::endOnServer(bazarish::client::Task<> work, const QString& id, const QString& title,
    const QString& done, std::function<void(bool gone, const QString& reason)> ended)
{
    auto op = std::make_shared<WorkerOp>(
        *this, id, QStringLiteral("status"), title, tr("Telling your server..."));
    session_->begin(std::move(work),
        [op, done, ended = std::move(ended)](const std::exception_ptr& failure) mutable {
            if (!failure) {
                op->succeed(done);
                op.reset();
                ended(true, {});
                return;
            }
            withFailure(failure, [&op, &ended](const std::exception& error) {
                const auto* const refusal = dynamic_cast<const bazarish::client::ApiError*>(&error);
                if (refusal != nullptr && refusal->httpStatus > 0 && refusal->httpStatus < kFirstServerError) {
                    bazarish::log::info("the server holds nothing of ours to end ({}); only this "
                                        "device's copy goes", error.what());
                    op->succeed(tr("Already gone from the server"));
                    op.reset();
                    ended(true, {});
                    return;
                }
                bazarish::log::warn("the account was not ended on the server: {}", error.what());
                const QString reason = failureText(error, FarSide::eServer);
                op->fail(reason);
                op.reset();
                ended(false, reason);
            });
        });
}

void SessionWorker::closeAccountOnServer()
{
    if (!session_) {
        emit accountClosed(false, tr("This account is not open"));
        return;
    }
    if (session_->deviceRevoked()) {
        emit accountClosed(true, {});
        return;
    }
    endOnServer(session_->closeAccountOnServer(), QStringLiteral("account-close"), tr("Deleting the account"),
        tr("Deleted on the server"), [this](const bool gone, const QString& reason) { emit accountClosed(gone, reason); });
}

void SessionWorker::generatePersonalKey()
{
    if (!session_) {
        return;
    }
    runOp(QStringLiteral("dest-key"), QStringLiteral("dest"), tr("Creating your destination key"),
        tr("Generating..."), [this]() {
            const QString address = QString::fromStdString(session_->ensureI2pDestination());
            emit i2pKeyState(true, address);
            emit actionOk(tr("Personal I2P key created"));
            return address;
        });
    refreshI2pStatus();
}

void SessionWorker::loadPersonalKey(const QString& path)
{
    if (!session_) {
        return;
    }
    try {
        session_->loadI2pDestination(readWhole(path));
        emit actionOk(tr("Personal I2P key loaded"));
    } catch (const std::exception& e) {
        emit actionFailed(QString::fromUtf8(e.what()));
    }
    refreshI2pStatus();
}

void SessionWorker::replacePersonalKey()
{
    if (!session_) {
        return;
    }
    runServerOp(QStringLiteral("new-dest-key"), QStringLiteral("dest"), tr("Raising a new address"),
        tr("Delegating it to your server..."),
        confirming(session_->replaceOwnAddress(), tr("New address published; your contacts are being told"),
            tr("Raised")),
        [this]() {
            refreshI2pStatus();
            serviceAliasesIfDue();
        });
}

void SessionWorker::setAliasBinding(const QString& alias, const bool on)
{
    if (!session_) {
        return;
    }
    runAliasOp(QStringLiteral("alias-binding-") + alias, on ? tr("Pointing %1 here").arg(alias) : tr("Unpointing %1").arg(alias),
        [this, alias = alias.toStdString(), on](Session::AliasWork& registry) -> std::function<QString()> {
            registry.setAliasBinding(alias, on);
            return [this, on]() {
                emitAliasHoldings();
                return on ? tr("Points here") : tr("Points nowhere");
            };
        }, [this]() { emitAliasHoldings(); });
}

void SessionWorker::refreshAliasWallet()
{
    if (!session_) {
        emit aliasWalletSettled();
        return;
    }
    runAliasOp(QStringLiteral("alias-wallet"), tr("Checking the alias wallet"),
        [this](Session::AliasWork& registry) -> std::function<QString()> {
            if (registry.primary()) {
                (void)registry.aliasRereadNow();
                (void)registry.settleOfferedAliases();
            }
            return [this, wallet = readAliasWallet(registry, true)]() {
                showAliasWallet(wallet);
                return tr("Checked");
            };
        }, [this]() { emit aliasWalletSettled(); });
}

void SessionWorker::openAliasDeposit()
{
    if (!session_) {
        return;
    }
    runAliasOp(QStringLiteral("alias-deposit"), tr("Opening a deposit"),
        [this](Session::AliasWork& registry) -> std::function<QString()> {
            (void)registry.aliasOpenDeposit();
            return [this, wallet = readAliasWallet(registry, true)]() {
                showAliasWallet(wallet);
                return tr("Opened");
            };
        });
}

void SessionWorker::quoteAliasDeposit(const QString& id)
{
    if (!session_) {
        return;
    }
    runAliasOp(QStringLiteral("alias-quote-") + id, tr("Fixing the XMR rate"),
        [this, id = id.toStdString()](Session::AliasWork& registry) -> std::function<QString()> {
            const qint64 askedAt = QDateTime::currentSecsSinceEpoch();
            const Session::AliasQuote quoted = registry.aliasDepositQuote(id);
            return [this, id, quoted, askedAt, wallet = readAliasWallet(registry, true)]() {
                aliasQuotes_[id] = HeldQuote{quoted.microUsdPerXmr, askedAt + static_cast<qint64>(quoted.seconds)};
                showAliasWallet(wallet);
                return tr("Fixed");
            };
        });
}

void SessionWorker::checkAliasDeposit(const QString& id)
{
    if (!session_ || !session_->isPrimary()) {
        return;
    }
    const std::string key = id.toStdString();
    runAliasWork(
        [this, key](Session::AliasWork& registry) -> std::function<void()> {
            std::optional<Session::AliasDeposit> state;
            QString failure;
            try {
                state = registry.aliasDepositState(key);
            } catch (const std::exception& error) {
                bazarish::log::info("alias deposit not checked: {}", error.what());
                failure = failureText(error, FarSide::eRegistry);
            }
            return [this, key, state, failure, wallet = readAliasWallet(registry, false)]() {
                aliasDepositFailures_.erase(key);
                if (state.has_value()) {
                    aliasDepositStates_[key] = *state;
                } else {
                    aliasDepositFailures_[key] = failure;
                }
                ++aliasDepositChecks_[key];
                showAliasWallet(wallet);
            };
        },
        [this](const std::exception& error) { emit actionFailed(failureText(error, FarSide::eRegistry)); });
}

void SessionWorker::redeemAliasDeposit(const QString& id)
{
    if (!session_) {
        return;
    }
    runAliasOp(QStringLiteral("alias-redeem-") + id, tr("Taking the deposit into the wallet"),
        [this, id = id.toStdString()](Session::AliasWork& registry) -> std::function<QString()> {
            const std::uint64_t taken = registry.aliasRedeem(id);
            const Session::AliasDeposit state = registry.aliasDepositState(id);
            return [this, id, taken, state, wallet = readAliasWallet(registry, false)]() {
                aliasDepositStates_.clear();
                aliasDepositStates_[id] = state;
                showAliasWallet(wallet);
                return tr("%1 USD taken").arg(static_cast<qint64>(taken));
            };
        });
}

void SessionWorker::buyAlias(const QString& nameWithWord, const int years)
{
    if (!session_) {
        return;
    }
    runAliasOp(QStringLiteral("alias-buy-") + nameWithWord, tr("Buying %1").arg(nameWithWord),
        [this, name = nameWithWord.toStdString(), years](Session::AliasWork& registry) -> std::function<QString()> {
            registry.aliasBuy(name, static_cast<std::uint64_t>(years));
            return [this, wallet = readAliasWallet(registry, false)]() {
                showAliasWallet(wallet);
                return tr("Bought");
            };
        });
}

void SessionWorker::renewAlias(const QString& alias)
{
    if (!session_) {
        return;
    }
    runAliasOp(QStringLiteral("alias-renew-") + alias, tr("Renewing %1").arg(alias),
        [this, alias = alias.toStdString()](Session::AliasWork& registry) -> std::function<QString()> {
            registry.aliasRenew(alias, kAliasRenewYears);
            return [this, wallet = readAliasWallet(registry, false)]() {
                showAliasWallet(wallet);
                return tr("Renewed");
            };
        });
}

void SessionWorker::aliasReceivingCode(const QString& nameWithWord)
{
    if (!session_) {
        return;
    }
    runAliasOp(QStringLiteral("alias-receive-") + nameWithWord, tr("Making a receiving code for %1").arg(nameWithWord),
        [this, name = nameWithWord.toStdString()](Session::AliasWork& registry) -> std::function<QString()> {
            const QString made = QString::fromStdString(registry.aliasReceivingCode(name));
            return [this, made]() {
                emit aliasCode(QStringLiteral("receive"), made);
                return tr("Ready");
            };
        });
}

void SessionWorker::offerAlias(const QString& alias, const QString& receivingCode)
{
    if (!session_) {
        return;
    }
    if (!codeIsWhole(receivingCode)) {
        emit actionFailed(tr("The code is damaged or incomplete"));
        return;
    }
    runAliasOp(QStringLiteral("alias-offer-") + alias, tr("Giving %1 away").arg(alias),
        [this, alias = alias.toStdString(), code = receivingCode.trimmed().toStdString()](Session::AliasWork& registry) -> std::function<QString()> {
            const QString made = QString::fromStdString(registry.aliasOffer(alias, code));
            return [this, made]() {
                emit aliasCode(QStringLiteral("offer"), made);
                return tr("Offered");
            };
        });
}

void SessionWorker::giveAliasTokens(const int usd)
{
    if (!session_ || usd <= 0) {
        return;
    }
    runAliasOp(QStringLiteral("alias-give-tokens"), tr("Sending %1 USD").arg(usd),
        [this, usd](Session::AliasWork& registry) -> std::function<QString()> {
            const QString made = QString::fromStdString(registry.aliasGiveTokens(static_cast<std::uint64_t>(usd)));
            return [this, made, wallet = readAliasWallet(registry, false)]() {
                emit aliasCode(QStringLiteral("tokens"), made);
                showAliasWallet(wallet);
                return tr("Code ready");
            };
        });
}

void SessionWorker::takeAliasTokens(const QString& code)
{
    if (!session_) {
        return;
    }
    if (!codeIsWhole(code)) {
        emit actionFailed(tr("The code is damaged or incomplete"));
        return;
    }
    runAliasOp(QStringLiteral("alias-take-tokens"), tr("Receiving into the wallet"),
        [this, code = code.trimmed().toStdString()](Session::AliasWork& registry) -> std::function<QString()> {
            const Session::AliasTaken taken = registry.aliasTakeTokens(code);
            return [this, taken, wallet = readAliasWallet(registry, false)]() {
                showAliasWallet(wallet);
                if (taken.cellFeeUsd != 0) {
                    emit aliasCode(QStringLiteral("storage"), QString::number(taken.cellFeeUsd));
                }
                emit aliasCode(QStringLiteral("taken"), QString::number(taken.usd));
                return tr("%1 USD received").arg(static_cast<qint64>(taken.usd));
            };
        });
}

void SessionWorker::makeAliasStorage()
{
    if (!session_) {
        return;
    }
    runAliasOp(QStringLiteral("alias-storage"), tr("Creating the wallet storage"),
        [this](Session::AliasWork& registry) -> std::function<QString()> {
            (void)registry.aliasMakeCell();
            return [this, wallet = readAliasWallet(registry, false)]() {
                showAliasWallet(wallet);
                emit aliasCode(QStringLiteral("storage-made"), QString());
                return tr("Wallet storage created");
            };
        });
}

void SessionWorker::forgetExpiredAliasTokens()
{
    if (!session_) {
        return;
    }
    runAliasWork(
        [this](Session::AliasWork& registry) -> std::function<void()> {
            registry.aliasForgetExpired();
            return [this, wallet = readAliasWallet(registry, false)]() { showAliasWallet(wallet); };
        },
        [this](const std::exception& error) { emit actionFailed(failureText(error, FarSide::eRegistry)); });
}

void SessionWorker::removeAliasDeposit(const QString& id)
{
    if (!session_) {
        return;
    }
    runAliasOp(QStringLiteral("alias-deposit-remove-") + id, tr("Deleting the deposit"),
        [this, id = id.toStdString()](Session::AliasWork& registry) -> std::function<QString()> {
            registry.aliasRemoveDeposit(id);
            return [this, id, wallet = readAliasWallet(registry, false)]() {
                aliasDepositStates_.erase(id);
                showAliasWallet(wallet);
                return tr("Deleted");
            };
        });
}

void SessionWorker::showAliasGift(const QString& id)
{
    if (!session_) {
        return;
    }
    runAliasWork(
        [this, id = id.toStdString()](Session::AliasWork& registry) -> std::function<void()> {
            QString code;
            QString failure;
            try {
                code = QString::fromStdString(registry.aliasGiftCode(id));
            } catch (const std::exception& error) {
                failure = QString::fromStdString(error.what());
            }
            return [this, code, failure, wallet = readAliasWallet(registry, false)]() {
                if (failure.isEmpty()) {
                    emit aliasCode(QStringLiteral("tokens"), code);
                    return;
                }
                emit actionFailed(failure);
                showAliasWallet(wallet);
            };
        },
        [this](const std::exception& error) { emit actionFailed(QString::fromStdString(error.what())); });
}

void SessionWorker::returnAliasGift(const QString& id, const int usd)
{
    if (!session_) {
        return;
    }
    runAliasOp(QStringLiteral("alias-return-") + id, tr("Returning %1 USD").arg(usd),
        [this, id = id.toStdString()](Session::AliasWork& registry) -> std::function<QString()> {
            const std::uint64_t returned = registry.aliasTakeBack(id);
            return [this, returned, wallet = readAliasWallet(registry, false)]() {
                showAliasWallet(wallet);
                return returned == 0 ? tr("The code was already used")
                                     : tr("%1 USD returned").arg(static_cast<qint64>(returned));
            };
        });
}

void SessionWorker::acceptAlias(const QString& nameWithWord, const QString& offerCode)
{
    if (!session_) {
        return;
    }
    if (!codeIsWhole(offerCode)) {
        emit actionFailed(tr("The code is damaged or incomplete"));
        return;
    }
    runAliasOp(QStringLiteral("alias-accept-") + nameWithWord, tr("Taking %1").arg(nameWithWord),
        [this, name = nameWithWord.toStdString(), code = offerCode.trimmed().toStdString()](Session::AliasWork& registry) -> std::function<QString()> {
            registry.aliasAccept(name, code);
            return [this, wallet = readAliasWallet(registry, false)]() {
                showAliasWallet(wallet);
                return tr("Taken");
            };
        });
}

void SessionWorker::retryRoutingTo(const QString& peer)
{
    if (!session_) {
        return;
    }
    storing([this, &peer]() { session_->retryRoutingTo(peer.toStdString()); });
}

void SessionWorker::setDelegationDays(const int days)
{
    if (!session_) {
        return;
    }
    session_->begin(session_->setDelegationDays(days), [this](const std::exception_ptr& failure) {
        if (failure) {
            withFailure(failure, [this](const std::exception& error) { emit actionFailed(loggedFailureText(error)); });
        }
    });
}

void SessionWorker::setShowPresence(const bool on)
{
    withSession([&] {
        session_->setShowPresence(on);
    });
}

void SessionWorker::setPresenceFocused(const bool focused)
{
    if (session_) {
        session_->setPresenceFocused(focused);
    }
}

void SessionWorker::setPresenceAway(const bool away)
{
    if (session_) {
        session_->setPresenceAway(away);
    }
}

void SessionWorker::setPresenceOrder(const QStringList& chatOrder)
{
    if (!session_) {
        return;
    }
    std::vector<std::string> order;
    for (const QString& peer : chatOrder) {
        order.push_back(peer.toStdString());
    }
    session_->setPresenceOrder(order);
}

void SessionWorker::watchPresence(const QStringList& peers)
{
    if (!session_) {
        return;
    }
    std::vector<std::string> watched;
    for (const QString& peer : peers) {
        watched.push_back(peer.toStdString());
    }
    session_->presenceWatch(std::move(watched));
}

void SessionWorker::presenceStoppedTyping(const QString& peer)
{
    if (session_) {
        session_->presenceStoppedTyping(peer.toStdString());
    }
}

void SessionWorker::presenceTyped(const QString& peer)
{
    if (session_) {
        session_->presenceTyped(peer.toStdString());
    }
}

void SessionWorker::setSendReceipts(const bool on)
{
    withSession([&] {
        session_->setSendReceipts(on);
    });
}

void SessionWorker::setAcceptCalls(const bool accept)
{
    withSession([&] {
        session_->setAcceptCalls(accept);
    });
}

void SessionWorker::cancelTransfer(const QString& e2eId)
{
    if (!session_) {
        return;
    }
    storing([this, &e2eId]() { session_->cancelTransfer(e2eId.toStdString()); });
}

void SessionWorker::pauseDownload(const QString& id)
{
    withSession([&] {
        session_->pauseDownload(id.toStdString());
        emitDownloads();
    });
}

void SessionWorker::resumeDownload(const QString& id)
{
    withSession([&] {
        session_->resumeDownload(id.toStdString());
        emitDownloads();
    });
}

void SessionWorker::seedForever(const QString& id, const bool on)
{
    withSession([&] {
        session_->seedForever(id.toStdString(), on);
        emitDownloads();
    });
}

void SessionWorker::verifyDownload(const QString& id)
{
    withSession([&] {
        session_->verifyDownload(id.toStdString());
        emitDownloads();
    });
}

void SessionWorker::removeDownload(const QString& id, const bool withData)
{
    withSession([&] {
        session_->removeDownload(id.toStdString(), withData);
        emitDownloads();
    });
}

void SessionWorker::listDownloadFiles(const QString& id)
{
    QVariantList files;
    withSession([&] {
        for (const bazarish::client::FolderFile& file : session_->downloadFiles(id.toStdString())) {
            files.append(QVariantMap{{QStringLiteral("path"), QString::fromStdString(file.path)},
                {QStringLiteral("size"), static_cast<qint64>(file.size)}});
        }
    });
    emit downloadFilesListed(id, files);
}

void SessionWorker::relocateDownload(const QString& id, const QString& path)
{
    withSession([&] {
        session_->relocateDownload(id.toStdString(), toPath(path));
        emitDownloads();
    });
}

void SessionWorker::seedAgain(const QString& e2eId)
{
    if (!session_) {
        return;
    }
    try {
        session_->seedAgain(e2eId.toStdString());
    } catch (const std::exception& e) {
        emit actionFailed(failureText(e, FarSide::eContact));
    }
}

void SessionWorker::publishPersonalDest(const bool renew)
{
    if (!session_) {
        emit destChangeSettled();
        return;
    }
    runServerOp(QStringLiteral("publish-dest"), QStringLiteral("dest"),
        renew ? tr("Renewing your destination") : tr("Publishing your destination"),
        tr("Delegating it to your server..."),
        confirming(session_->publishRouting(),
            renew ? tr("Destination renewed") : tr("Routing published: your card now carries this destination"),
            renew ? tr("Renewed") : tr("Published")),
        [this]() {
            refreshI2pStatus();
            serviceAliasesIfDue();
            emit destChangeSettled();
        });
}

void SessionWorker::disablePersonalDest()
{
    if (!session_) {
        emit destChangeSettled();
        return;
    }
    session_->begin(session_->disableI2pDest(), [this](const std::exception_ptr& failure) {
        if (failure) {
            withFailure(failure, [this](const std::exception& error) {
                bazarish::log::warn("the I2P destination was not revoked: {}", error.what());
                emit actionFailed(failureText(error, FarSide::eServer));
            });
        } else {
            emit actionOk(tr("I2P destination revoked"));
        }
        refreshI2pStatus();
        emit destChangeSettled();
    });
}

void SessionWorker::saveAttachment(const QString& peer, const QString& e2eId,
    const QString& announcedSha256, const QString& destPath, qint64 token)
{
    if (session_ == nullptr) {
        emit downloadFinished(token, false, tr("No open session"));
        return;
    }
    if (isDocumentUri(destPath)) {
        emit downloadFinished(token, false, tr("This file cannot be saved to the chosen place"));
        return;
    }
    try {
        session_->requestFile(
            peer.toStdString(), e2eId.toStdString(), announcedSha256.toStdString(), toPath(destPath));
    } catch (const std::exception& e) {
        emit downloadFinished(token, false, failureText(e, FarSide::eContact));
    }
}

void SessionWorker::reportPairing(const bazarish::client::Session::PairingEvent& event)
{
    using Stage = bazarish::client::Session::PairingStage;
    switch (event.stage) {
    case Stage::ePublishing:
        emit pairStage(tr("Publishing the address"), kProgressUnknown);
        break;
    case Stage::eWaiting:
        emit pairStage(tr("Waiting for the new device"), kProgressUnknown);
        break;
    case Stage::eWrongCode:
        emit pairStage(
            tr("Wrong code. %1 tries left").arg(bazarish::client::kMaxWrongCodes
                - event.wrongCodes),
            kProgressUnknown);
        break;
    case Stage::eSending:
        emit pairStage(tr("Sending the account"),
            event.total > 0 ? static_cast<double>(event.done) / static_cast<double>(event.total)
                            : kProgressUnknown);
        break;
    case Stage::eDone:
        emit pairFinished(true, tr("The new device has the account"));
        break;
    case Stage::eRefused:
        emit pairFinished(false,
            tr("Wrong code %1 times. The address is closed.").arg(event.wrongCodes));
        break;
    case Stage::eFailed:
        bazarish::log::warn("pairing failed: {}", event.error);
        emit pairFinished(false, causeText(event.cause, FarSide::eDevice));
        break;
    }
}

void SessionWorker::startPairing(const bool primary)
{
    if (!session_) {
        return;
    }
    try {
        const bazarish::client::Session::PairingOffer offer = session_->startPairing(
            [this](const bazarish::client::Session::PairingEvent& event) {
                reportPairing(event);
            },
            roleOf(primary));
        emit pairOfferReady(
            QString::fromStdString(offer.uri), QString::fromStdString(offer.code));
    } catch (const std::exception& e) {
        bazarish::log::warn("pairing did not start: {}", e.what());
        emit pairFinished(false, failureText(e, FarSide::eDevice));
    }
}

void SessionWorker::stopPairing()
{
    if (!session_) {
        return;
    }
    session_->stopPairing();
}

void SessionWorker::exportAccount(
    const QString& path, const QString& password, const bool primary)
{
    WorkerOp op(*this, QStringLiteral("export"), QStringLiteral("account"),
        tr("Exporting your backup"), tr("Sealing the account..."));
    try {
        const bazarish::Bytes sealed
            = openSession().exportAccountBytes(password.toStdString(), roleOf(primary));
        const std::unique_ptr<bazarish::client::FileOutput> out = openOutput(path);
        out->write(sealed);
        out->finish();
        op.succeed(tr("Backup exported"));
        emit actionOk(tr("Backup exported"));
    } catch (const std::exception& e) {
        op.fail(QString::fromUtf8(e.what()));
        emit actionFailed(QString::fromUtf8(e.what()));
    }
}

void SessionWorker::startAliasErrand()
{
    if (session_ == nullptr || aliasErrandRunning_) {
        return;
    }
    // Snapshotted here, on the thread that owns the session; the thread below touches nothing of it.
    bazarish::client::Session::AliasErrandContext context;
    try {
        context = session_->aliasErrandContext();
    } catch (const std::exception& e) {
        bazarish::log::info("name servicing not started: {}", e.what());
        return;
    }
    if (!aliasErrands_) {
        aliasErrands_ = std::make_shared<AliasErrandQueue>();
    }
    std::shared_ptr<AliasErrandQueue> queue = aliasErrands_;
    aliasErrandRunning_ = true;
    lastAliasServiceMs_ = nowMillis();
    try {
        inBackground([context = std::move(context), queue = std::move(queue),
                         hold = postHold_]() {
            bazarish::client::Session::AliasErrandResult result
                = bazarish::client::Session::runAliasErrand(context);
            {
                const std::lock_guard<std::mutex> lock(queue->mutex);
                queue->results.push_back(std::move(result));
            }
            postToWorker(*hold, [](SessionWorker& worker) { worker.drainAliasErrands(); });
        });
    } catch (const std::exception& e) {
        aliasErrandRunning_ = false;
        bazarish::log::info("name servicing not started: {}", e.what());
    }
}

void SessionWorker::drainAliasErrands()
{
    if (session_ == nullptr || !aliasErrands_) {
        return;
    }
    std::vector<bazarish::client::Session::AliasErrandResult> ready;
    {
        const std::lock_guard<std::mutex> lock(aliasErrands_->mutex);
        ready.swap(aliasErrands_->results);
    }
    for (const bazarish::client::Session::AliasErrandResult& result : ready) {
        aliasErrandRunning_ = false;
        if (!result.ok) {
            bazarish::log::info("name servicing will try again: {}", result.error);
            continue;
        }
        storing([this, &result]() { session_->applyAliasErrand(result); });
        serviceAliasWallet();
    }
}

void SessionWorker::serviceAliasWallet()
{
    runAliasWork(
        [this](Session::AliasWork& registry) -> std::function<void()> {
            const auto attempted = [](const char* const unfinished, const std::function<void()>& step) {
                try {
                    step();
                } catch (const std::exception& error) {
                    bazarish::log::info("{}: {}", unfinished, error.what());
                }
            };
            attempted("alias wallet operations still unfinished", [&registry]() {
                if (registry.aliasFinishOpen()) {
                    bazarish::log::info("alias wallet: unfinished operations settled");
                }
            });
            bool walletMoved = false;
            attempted("alias wallet cell not reread", [&registry, &walletMoved]() {
                walletMoved = registry.rereadAliasCellIfDue();
                if (walletMoved) {
                    bazarish::log::info("alias wallet: cell reread after another device wrote it");
                }
            });
            attempted("aliases not updated", [&registry]() { (void)registry.pushAliasDescriptor(); });
            attempted("alias wallet tokens not refreshed", [&registry, &walletMoved]() {
                if (const std::size_t exchanged = registry.refreshAliasTokens(); exchanged != 0) {
                    bazarish::log::info("alias wallet: {} tokens moved to the current keys", exchanged);
                    walletMoved = true;
                }
                walletMoved = walletMoved || registry.aliasHasExpired();
            });
            attempted("alias wallet cell not written", [&registry]() {
                if (registry.writeAliasCellIfDue()) {
                    bazarish::log::info("alias wallet: cell written");
                }
            });
            std::optional<AliasWalletRead> wallet;
            if (walletMoved) {
                attempted("alias wallet not shown",
                    [&registry, &wallet]() { wallet = readAliasWallet(registry, false); });
            }
            return [this, wallet]() {
                if (wallet.has_value()) {
                    showAliasWallet(*wallet);
                } else {
                    emitAliasHoldings();
                }
            };
        },
        [](const std::exception& error) {
            bazarish::log::info("the alias wallet was not serviced: {}", error.what());
        });
}

bazarish::client::Session& SessionWorker::openSession()
{
    if (!session_) {
        throw std::runtime_error(tr("No account is open").toStdString());
    }
    return *session_;
}

}  // namespace bazarish::app
