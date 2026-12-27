// Bazarish project (c) 2026
#include "I2pController.hpp"
#include "TestUtil.hpp"
#include "Wire.hpp"

#include <QCoreApplication>
#include <QSignalSpy>
#include <QTest>

#include <cstdio>

using namespace bazarish::app;

int main(int argc, char** argv)
try {
    const QCoreApplication app(argc, argv);
    InProcessChannel channel;
    Relay core;
    core.attach(channel.first());
    Relay window;
    window.attach(channel.second());
    I2pEvents events;
    core.sendFrom(QStringLiteral("i2p"), events);
    I2pController controller;
    controller.attach(window);

    QSignalSpy samSaved(&controller, &I2pController::samChanged);
    QSignalSpy samChecking(&controller, &I2pController::samCheckingChanged);
    QSignalSpy gatewaySaved(&controller, &I2pController::gatewayChanged);
    QSignalSpy gatewayChecking(&controller, &I2pController::gatewayCheckingChanged);

    I2pState state;
    state.samChecking = true;
    state.gatewayChecking = true;
    emit events.state(state);
    CHECK(QTest::qWaitFor([&]() { return gatewayChecking.size() == 1; }));
    CHECK(samChecking.size() == 1);
    CHECK(controller.samChecking() && controller.gatewayChecking());
    CHECK(samSaved.isEmpty() && gatewaySaved.isEmpty());

    state.samChecking = false;
    state.gatewayChecking = false;
    state.samHost = QStringLiteral("router.example");
    state.gatewayAddress = QStringLiteral("https://gw.example");
    emit events.state(state);
    CHECK(QTest::qWaitFor([&]() { return gatewayChecking.size() == 2; }));
    CHECK(samChecking.size() == 2 && samSaved.size() == 1 && gatewaySaved.size() == 1);

    std::printf("TestI2pController passed\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
