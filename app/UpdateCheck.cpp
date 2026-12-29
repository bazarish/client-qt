// Bazarish project (c) 2026
#include "I2pRouter.hpp"

#include <BuildVersion.hpp>
#include <bazarish/I2p.hpp>
#include <bazarish/I2pHttp.hpp>
#include <bazarish/Log.hpp>

#include "UpdateCheck.hpp"

#include "AppSettings.hpp"
#include "Background.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QPointer>
#include <QRandomGenerator>

#include <chrono>
#include <exception>
#include <functional>
#include <memory>
#include <stdexcept>

namespace bazarish::app {

namespace {

// bazarish.i2p
constexpr char kSiteHost[] = "bazarimgy4dbtcsh23hlsqunh6a42iuzat7hw7zff6artc4jtjza.b32.i2p";
constexpr char kLatestPath[] = "/latest.json?version=";
// RFC 9110 15.4.5
constexpr int kNotModified = 304;
constexpr char kEndpointLabel[] = "update check";
constexpr std::size_t kMaxDocumentBytes = 64 * 1024;
constexpr std::chrono::seconds kAnswerWait{60};

using std::chrono::milliseconds;
constexpr milliseconds kSoonest = std::chrono::minutes(1);
constexpr milliseconds kSoonestSpread = std::chrono::minutes(4);
constexpr milliseconds kRouterWait = std::chrono::minutes(5);
constexpr milliseconds kPeriod = std::chrono::hours(18);
constexpr milliseconds kPeriodSpread = std::chrono::hours(12);

qint64 randomIn(const milliseconds least, const milliseconds spread)
{
    return least.count() + QRandomGenerator::system()->bounded(static_cast<qint64>(spread.count()));
}

std::shared_ptr<i2p::Endpoint> oneTimeEndpoint(i2p::Router& router, const std::stop_token& stop)
{
    const i2p::Privacy privacy = client::tunnelPrivacy();
    std::shared_ptr<i2p::Endpoint> endpoint = client::acquireWarmDest(privacy);
    if (endpoint) {
        router.retagEndpoint(*endpoint, kEndpointLabel, {});
        return endpoint;
    }
    i2p::EndpointConfig config;
    config.privacy = privacy;
    config.published = false;
    config.label = kEndpointLabel;
    endpoint = router.createEndpoint(config);
    if (!endpoint->waitReady(std::chrono::seconds(client::kOwnTunnelsSeconds), stop)) {
        endpoint->stop();
        throw std::runtime_error("no I2P tunnels of its own");
    }
    return endpoint;
}

std::optional<LatestRelease> fetchLatest(const std::stop_token& stop)
{
    const std::optional<std::reference_wrapper<i2p::Router>> router = client::sharedI2pRouterIfRunning();
    if (!router.has_value()) {
        throw std::runtime_error("the I2P router stopped");
    }
    const std::shared_ptr<i2p::Endpoint> endpoint = oneTimeEndpoint(*router, stop);
    const std::shared_ptr<void> spent(nullptr, [endpoint](void*) { endpoint->stop(); });
    const std::stop_callback cut(stop, [&endpoint] { endpoint->stop(); });
    const std::unique_ptr<i2p::Stream> stream
        = endpoint->connect(kSiteHost, std::chrono::seconds(client::kDialSeconds));
    if (!stream) {
        throw std::runtime_error("the site's lease set was not found");
    }
    stream->setReadTimeout(kAnswerWait);
    const std::string request = buildI2pHttpRequest(
        "GET", kSiteHost, kLatestPath + std::string(releaseName(kBuildVersion)), {}, 0);
    stream->writeAll(ByteView(reinterpret_cast<const std::uint8_t*>(request.data()), request.size()));
    const I2pHttpResponse response = readI2pHttpResponse(*stream, kMaxDocumentBytes);
    if (response.status == kNotModified) {
        return std::nullopt;
    }
    if (response.status != kI2pHttpOk) {
        throw std::runtime_error("the site answered " + std::to_string(response.status));
    }
    return parseLatestRelease(response.body);
}

}  // namespace

UpdateCheck::UpdateCheck(QObject* const parent)
    : QObject(parent)
{
    due_.setSingleShot(true);
    connect(&due_, &QTimer::timeout, this, &UpdateCheck::arm);
}

UpdateCheck::~UpdateCheck()
{
    stop();
}

void UpdateCheck::start()
{
    AppSettings& settings = AppSettings::instance();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const qint64 at = settings.updateCheckAt();
    if (at <= now || at > now + (kPeriod + kPeriodSpread).count()) {
        settings.setUpdateCheckAt(now + randomIn(kSoonest, kSoonestSpread));
    }
    arm();
}

void UpdateCheck::setEnabled(const bool on)
{
    AppSettings::instance().setUpdateCheck(on);
    if (on) {
        start();
    } else {
        stop();
    }
}

void UpdateCheck::deviceWoke()
{
    if (due_.isActive()) {
        arm();
    }
}

void UpdateCheck::stop()
{
    due_.stop();
    stop_.request_stop();
    running_ = false;
}

void UpdateCheck::arm()
{
    const AppSettings& settings = AppSettings::instance();
    if (!settings.updateCheck() || running_) {
        return;
    }
    const qint64 left = settings.updateCheckAt() - QDateTime::currentMSecsSinceEpoch();
    if (left > 0) {
        due_.start(milliseconds(left));
    } else if (!client::sharedI2pRouterIfRunning().has_value()) {
        due_.start(kRouterWait);
    } else {
        check();
    }
}

void UpdateCheck::check()
{
    running_ = true;
    stop_ = std::stop_source();
    const QPointer<UpdateCheck> self(this);
    inBackground([self, stop = stop_.get_token()]() {
        std::optional<LatestRelease> latest;
        try {
            latest = fetchLatest(stop);
        } catch (const std::exception& error) {
            log::warn("update check: {}", error.what());
        }
        QMetaObject::invokeMethod(
            QCoreApplication::instance(),
            [self, stop, latest]() {
                if (self && !stop.stop_requested()) {
                    self->finish(latest);
                }
            },
            Qt::QueuedConnection);
    });
}

void UpdateCheck::finish(const std::optional<LatestRelease>& latest)
{
    running_ = false;
    AppSettings::instance().setUpdateCheckAt(
        QDateTime::currentMSecsSinceEpoch() + randomIn(kPeriod, kPeriodSpread));
    if (latest.has_value() && newerRelease(latest->version, kBuildVersion)) {
        emit found(QString::fromStdString(latest->version), latest->changelog, latest->packages);
    }
    arm();
}

}  // namespace bazarish::app
