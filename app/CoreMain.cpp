// Bazarish project (c) 2026
#include "CoreMain.hpp"

#include "AppSettings.hpp"
#include "CoreHost.hpp"
#include "CoreSocket.hpp"
#include "Notifier.hpp"
#include "PathText.hpp"
#include "SingleInstance.hpp"
#include "Translations.hpp"
#ifdef Q_OS_ANDROID
#include "AndroidShade.hpp"

#include <QtCore/private/qandroidextras_p.h>
#endif

#pragma push_macro("emit")
#undef emit
#include <bazarish/Log.hpp>
#pragma pop_macro("emit")

#include <QCoreApplication>

#include <cstdio>
#include <cstdlib>
#include <filesystem>

namespace bazarish::app {

namespace {

void exitNow()
{
    std::fflush(nullptr);
    std::_Exit(EXIT_SUCCESS);
}

int refuse(const QString& why)
{
    bazarish::log::error("the core cannot work: {}", why.toStdString());
#ifdef Q_OS_ANDROID
    // The service ends itself: after a bare exit the system would start it again.
    AndroidShade::refuse(why);
    return QCoreApplication::exec();
#else
    return EXIT_FAILURE;
#endif
}

}  // namespace

int runCore(int argc, char** argv)
{
#ifdef Q_OS_ANDROID
    // Qt holds the service's start until this kind of application exists.
    QAndroidService app(argc, argv);
#else
    QCoreApplication app(argc, argv);
#endif
    QCoreApplication::setApplicationName("Bazarish");
    QCoreApplication::setOrganizationName("Bazarish");
    Translations translations;
    QCoreApplication::installTranslator(&translations);
    SingleInstance instance(pathText(accountsRoot()));
    switch (instance.claim()) {
    case SingleInstance::Claim::eOurs:
        break;
    case SingleInstance::Claim::eTaken:
        return refuse(QObject::tr("Another Bazarish already uses this data folder"));
    case SingleInstance::Claim::eRefused:
        return refuse(instance.refusalText());
    }
    if (const std::string why = AppSettings::instance().unreadable(); !why.empty()) {
        return refuse(QStringLiteral("%1: %2").arg(
            pathText(AppSettings::instance().path()), QString::fromStdString(why)));
    }
    CoreHost core;
    QObject::connect(
        &core, &CoreHost::languageChosen, &translations, &Translations::setLanguage);
    core.start();
    Notifier notifier(core);
    CoreListener listener(core, coreSocketName());
    QObject::connect(&core, &CoreHost::windowBroken, &listener, [&listener](const QString& reason) {
        bazarish::log::warn("wire: {}; letting the window go", reason.toStdString());
        listener.dropWindow();
    });
#ifdef Q_OS_ANDROID
    AndroidShade shade(core, notifier, translations);
    QObject::connect(&core, &CoreHost::readyToExit, &shade, &AndroidShade::stop);
    QObject::connect(&core, &CoreHost::windowArrived, &shade, &AndroidShade::windowArrived);
    QObject::connect(&core, &CoreHost::becameIdle, &shade, []() {
        bazarish::log::info("core: idle, no account open and no window attached; it leaves unless a window is coming");
        std::fflush(nullptr);
        AndroidShade::leaveIfAlone();
        bazarish::log::info("core: a window is coming; the core stays");
    });
    AndroidShade::listening();
#endif
    QObject::connect(&core, &CoreHost::readyToExit, &app, [&listener]() {
        listener.flushWindow();
        exitNow();
    });
    return QCoreApplication::exec();
}

}  // namespace bazarish::app
