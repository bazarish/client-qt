// Bazarish project (c) 2026
#include "I2pController.hpp"

#include "GatewayAddress.hpp"
#include "Wire.hpp"

#include <QVariantMap>

#include <algorithm>
#include <optional>
#include <tuple>

namespace bazarish::app {

namespace {

const QString kI2pScope = QStringLiteral("i2p");

auto statusOf(const I2pState& state)
{
    return std::tie(state.running, state.ready, state.paused, state.knownRouters, state.minKnownRouters,
        state.floodfills, state.inboundTunnels, state.outboundTunnels, state.transports,
        state.transportsUnread, state.destinations, state.proxyUnreachable);
}

auto samOf(const I2pState& state)
{
    return std::tie(state.samEnabled, state.samHost, state.samPort);
}

auto gatewayOf(const I2pState& state)
{
    return std::tie(state.gatewayAsked, state.gatewayEnabled, state.gatewayAddress,
        state.gatewayHost);
}

auto transportFields(const I2pState& state)
{
    return std::tie(state.samEnabled, state.gatewayEnabled, state.restartNeeded,
        state.restartForProxy);
}

}  // namespace

I2pController::I2pController(QObject* parent)
    : QObject(parent)
{
    connect(&events_, &I2pEvents::state, this, &I2pController::take);
    connect(&events_, &I2pEvents::proxyRefused, this, &I2pController::proxyRefused);
    connect(&events_, &I2pEvents::gatewaySaved, this, &I2pController::gatewaySaved);
    connect(&events_, &I2pEvents::gatewayRefused, this, &I2pController::gatewayRefused);
    connect(&events_, &I2pEvents::samSaved, this, &I2pController::samSaved);
    connect(&events_, &I2pEvents::samRefused, this, &I2pController::samRefused);
    connect(&events_, &I2pEvents::destinationDetail, this, &I2pController::takeDetail);
}

void I2pController::attach(Relay& relay)
{
    relay.sendFrom(kI2pScope, commands_);
    relay.deliverTo(kI2pScope, events_);
}

void I2pController::take(const I2pState& state)
{
    const I2pState was = std::exchange(state_, state);
    if (was.loggingEnabled != state_.loggingEnabled) {
        emit loggingChanged();
    }
    if (was.privacyLevel != state_.privacyLevel) {
        emit privacyLevelChanged();
    }
    if (statusOf(was) != statusOf(state_)) {
        emit statusChanged();
    }
    if (was.proxyHost != state_.proxyHost || was.proxyPort != state_.proxyPort) {
        emit proxyChanged();
    }
    if (was.proxyChecking != state_.proxyChecking) {
        emit proxyCheckingChanged();
    }
    if (samOf(was) != samOf(state_)) {
        emit samChanged();
    }
    if (was.samChecking != state_.samChecking) {
        emit samCheckingChanged();
    }
    if (gatewayOf(was) != gatewayOf(state_)) {
        emit gatewayChanged();
    }
    if (was.gatewayChecking != state_.gatewayChecking) {
        emit gatewayCheckingChanged();
    }
    if (transportFields(was) != transportFields(state_)) {
        emit transportChanged();
    }
}

void I2pController::setPrivacyLevel(const int level)
{
    const int wanted = boundedPrivacyLevel(level);
    if (state_.privacyLevel == wanted) {
        return;
    }
    state_.privacyLevel = wanted;
    emit privacyLevelChanged();
    emit commands_.setPrivacyLevel(wanted);
}

void I2pController::setLoggingEnabled(const bool on)
{
    if (state_.loggingEnabled == on) {
        return;
    }
    state_.loggingEnabled = on;
    emit loggingChanged();
    emit commands_.setLoggingEnabled(on);
}

bool I2pController::tunnelsBuilding() const
{
    if (!state_.running) {
        return true;
    }
    const bool building = std::any_of(state_.destinations.cbegin(), state_.destinations.cend(),
        [](const QVariant& entry) {
            return entry.toMap().value(QStringLiteral("state")).toString()
                == QLatin1String("building");
        });
    return building || state_.destinations.isEmpty();
}

QString I2pController::gatewayOrigin() const
{
    const std::optional<client::GatewayAddress> address
        = client::GatewayAddress::fromLink(state_.gatewayAddress.toStdString());
    return address.has_value() ? QString::fromStdString(address->origin()) : QString();
}

QString I2pController::transport() const
{
    return transportOf(state_);
}

void I2pController::checkAndSaveProxy(const QString& host, const int port)
{
    emit commands_.checkAndSaveProxy(host, port);
}

void I2pController::checkAndSaveSam(const QString& host, const int port)
{
    emit commands_.checkAndSaveSam(host, port);
}

void I2pController::useSam(const bool on)
{
    emit commands_.useSam(on);
}

void I2pController::useGateway(const bool on)
{
    emit commands_.useGateway(on);
}

void I2pController::checkAndSaveGateway(const QString& address)
{
    emit commands_.checkAndSaveGateway(address);
}

void I2pController::skipGateway()
{
    emit commands_.skipGateway();
}

void I2pController::useEmbedded()
{
    emit commands_.useEmbedded();
}

void I2pController::refresh()
{
    emit commands_.refresh();
}

void I2pController::inspectDestination(const QString& host)
{
    if (host != inspected_) {
        inspected_ = host;
        detail_.clear();
        emit destinationDetailChanged();
    }
    emit commands_.inspectDestination(host);
}

void I2pController::refreshLeaseSet(const QString& remoteHost)
{
    emit commands_.refreshLeaseSet(inspected_, remoteHost);
}

void I2pController::takeDetail(const QString& host, const QVariantMap& detail)
{
    if (host != inspected_ || (detail == detail_ && !detail.isEmpty())) {
        return;
    }
    if (detail != detail_) {
        detail_ = detail;
        emit destinationDetailChanged();
    }
    if (detail_.isEmpty()) {
        emit destinationGone();
    }
}

}  // namespace bazarish::app
