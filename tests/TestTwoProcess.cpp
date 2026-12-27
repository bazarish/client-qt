// Bazarish project (c) 2026
#include "AccountCommands.hpp"
#include "AccountEvents.hpp"
#include "AppCommands.hpp"
#include "AppEvents.hpp"
#include "CoreSocket.hpp"
#include "I2pEvents.hpp"
#include "Wire.hpp"

#include "TestUtil.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QProcess>
#include <QStringList>
#include <QTemporaryDir>

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>

using namespace bazarish::app;

namespace {

constexpr int kCoreStartMs = 30000;
constexpr int kSettleMs = 10000;
constexpr const char* kLockedName = "locked";
constexpr const char* kLockedPassphrase = "correct horse";
constexpr const char* kNewPassphrase = "battery staple";
constexpr const char* kNotDeclined = "The call was not declined";
constexpr const char* kUiPin = "2580";
constexpr const char* kWrongPin = "1111";
constexpr int kPauseLimitMs = 15000;

// The core leaves with _Exit, so its socket file outlives it.
struct LeftSocket {
    const QString name;

    ~LeftSocket()
    {
        if (!QLocalServer::removeServer(name)) {
            std::fprintf(stderr, "the core socket %s stays\n", qPrintable(name));
        }
    }
};

bool settleUntil(const std::function<bool()>& done, const int limitMs = kSettleMs)
{
    QElapsedTimer waited;
    waited.start();
    while (!done() && waited.elapsed() < limitMs) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    return done();
}

struct Window {
    Relay relay;
    AppCommands commands;
    AppEvents events;
    I2pEvents i2p;
    int started = 0;
    int lists = 0;
    bool i2pState = false;
    std::unique_ptr<CoreLink> link;
    bool lost = false;
    bool closing = false;

    Window()
    {
        relay.sendFrom(QStringLiteral("app"), commands);
        relay.deliverTo(QStringLiteral("app"), events);
        relay.deliverTo(QStringLiteral("i2p"), i2p);
        QObject::connect(&events, &AppEvents::started, [this]() { ++started; });
        QObject::connect(
            &events, &AppEvents::accountList, [this](const QVector<AccountListRow>&) { ++lists; });
        QObject::connect(&i2p, &I2pEvents::state, [this](const I2pState&) { i2pState = true; });
        QObject::connect(&events, &AppEvents::closing, [this]() { closing = true; });
        QObject::connect(&relay, &Relay::broken, [](const QString& reason) {
            std::fprintf(stderr, "the relay broke: %s\n", qPrintable(reason));
            std::exit(1);
        });
    }

    void connectTo(const QString& path)
    {
        link = std::make_unique<CoreLink>(relay, path);
        QObject::connect(link.get(), &CoreLink::lost, [this]() { lost = true; });
        link->open();
    }
};

}  // namespace

int main(int argc, char** argv)
try {
    const QCoreApplication app(argc, argv);
    CHECK(argc == 2);
    const QTemporaryDir home;
    CHECK(home.isValid());
    const QString accounts = home.filePath(QStringLiteral("data/accounts"));
    qputenv("BAZARISH_ACCOUNTS_DIR", accounts.toUtf8());
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("HOME"), home.path());
    environment.insert(QStringLiteral("BAZARISH_ACCOUNTS_DIR"), accounts);
    environment.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));

    const QString path = coreSocketName();
    const LeftSocket left{path};
    QProcess core;
    core.setProcessEnvironment(environment);
    bool listening = false;
    QObject::connect(&core, &QProcess::readyReadStandardError, [&core, &listening]() {
        const QByteArray said = core.readAllStandardError();
        std::fwrite(said.constData(), 1, static_cast<std::size_t>(said.size()), stderr);
        listening = listening || said.contains("wire: the core listens");
    });
    core.start(QString::fromLocal8Bit(argv[1]), {});
    CHECK(core.waitForStarted());
    CHECK(settleUntil([&]() { return listening; }, kCoreStartMs));

    {
        Window first;
        first.connectTo(path);
        CHECK(settleUntil([&]() { return first.started == 1; }));
        CHECK(first.lists == 1);
        CHECK(first.i2pState);
        first.link.reset();
    }

    Window second;
    second.connectTo(path);
    CHECK(settleUntil([&]() { return second.started == 1; }));
    CHECK(second.lists == 1);
    CHECK(second.i2pState);

    {
        QString id;
        bool open = false;
        QString name;
        bool serverless = false;
        bool rekeying = false;
        bool openWhileRekeying = false;
        const QObject blockScope;
        QStringList ended;
        QStringList asked;
        QObject::connect(&second.events, &AppEvents::accountList, &blockScope,
            [&](const QVector<AccountListRow>& rows) {
                for (const AccountListRow& row : rows) {
                    if (id.isEmpty() && row.name == QLatin1String(kLockedName)) {
                        id = row.id;
                    }
                    if (!id.isEmpty() && row.id == id) {
                        open = row.open;
                        name = row.name;
                        serverless = row.serverless;
                        rekeying = row.rekeying;
                        openWhileRekeying = openWhileRekeying || (rekeying && open);
                    }
                }
            });
        QObject::connect(&second.events, &AppEvents::sessionEnded, &blockScope,
            [&](const QString& gone) { ended << gone; });
        QObject::connect(&second.events, &AppEvents::needPassphrase, &blockScope,
            [&](const QString& locked, const QString&) { asked << locked; });
        int unlockFailures = 0;
        QObject::connect(&second.events, &AppEvents::unlockFailed, &blockScope,
            [&](const QString&) { ++unlockFailures; });

        emit second.commands.createAccount(
            QLatin1String(kLockedName), QLatin1String(kLockedPassphrase));
        CHECK(settleUntil([&]() { return !id.isEmpty() && open; }));

        emit second.commands.lockAccount(id);
        CHECK(settleUntil([&]() { return !open && ended.contains(id); }));
        CHECK(name.isEmpty());

        emit second.commands.openAccount(id, QString());
        CHECK(settleUntil([&]() { return asked.contains(id); }));
        CHECK(!open);

        emit second.commands.openAccount(id, QLatin1String(kLockedPassphrase));
        CHECK(settleUntil([&]() { return open; }));

        AccountCommands accountCommands;
        AccountEvents accountEvents;
        second.relay.sendFrom(id, accountCommands);
        second.relay.deliverTo(id, accountEvents);
        int endFailures = 0;
        QStringList failures;
        QObject::connect(&accountEvents, &AccountEvents::callEndFailed, [&]() { ++endFailures; });
        QObject::connect(&accountEvents, &AccountEvents::actionFailed,
            [&](const QString& reason) { failures << reason; });
        emit accountCommands.declineCall();
        CHECK(settleUntil([&]() { return endFailures == 1 && !failures.isEmpty(); }));
        CHECK(failures.front().startsWith(QLatin1String(kNotDeclined)));
        second.relay.forget(id);

        CHECK(settleUntil([&]() { return serverless; }));
        emit second.commands.changePassphrase(id, QLatin1String(kNewPassphrase));
        emit second.commands.openAccount(id, QLatin1String(kLockedPassphrase));
        CHECK(settleUntil([&]() { return rekeying; }));
        CHECK(settleUntil([&]() { return !rekeying && open; }, kCoreStartMs));
        CHECK(!openWhileRekeying);

        emit second.commands.lockAccount(id);
        CHECK(settleUntil([&]() { return !open; }));
        emit second.commands.openAccount(id, QLatin1String(kLockedPassphrase));
        CHECK(settleUntil([&]() { return unlockFailures == 1; }));
        CHECK(!open);
        emit second.commands.openAccount(id, QLatin1String(kNewPassphrase));
        CHECK(settleUntil([&]() { return open; }));
    }

    {
        bool enabled = false;
        bool locked = false;
        qint64 waitUntilMs = 0;
        QList<bool> answers;
        int photoWanted = 0;
        int intruders = -1;
        QByteArray photo;
        const QObject blockScope;
        QObject::connect(&second.events, &AppEvents::uiLock, &blockScope,
            [&](const bool on, const bool shut, const qint64 until, int, bool, bool, bool) {
                enabled = on;
                locked = shut;
                waitUntilMs = until;
            });
        QObject::connect(&second.events, &AppEvents::uiUnlockAnswer, &blockScope,
            [&](const bool ok) { answers << ok; });
        QObject::connect(&second.events, &AppEvents::intruderPhotoWanted, &blockScope,
            [&]() { ++photoWanted; });
        QObject::connect(&second.events, &AppEvents::intruder, &blockScope,
            [&](const int count, qint64, const QByteArray& jpeg, qint64) {
                intruders = count;
                photo = jpeg;
            });
        const auto pauseOver = [&]() {
            return settleUntil(
                [&]() { return QDateTime::currentMSecsSinceEpoch() >= waitUntilMs; }, kPauseLimitMs);
        };
        const QString note = home.filePath(QStringLiteral("data/intruder.json"));

        emit second.commands.enableUiLock(QLatin1String(kUiPin));
        CHECK(settleUntil([&]() { return enabled && !locked; }));
        emit second.commands.lockUi();
        CHECK(settleUntil([&]() { return locked; }));

        emit second.commands.unlockUi(QLatin1String(kWrongPin));
        CHECK(settleUntil([&]() { return answers.size() == 1; }));
        CHECK(!answers.back() && waitUntilMs == 0);
        emit second.commands.unlockUi(QLatin1String(kWrongPin));
        CHECK(settleUntil([&]() { return answers.size() == 2 && waitUntilMs > 0; }));
        emit second.commands.unlockUi(QLatin1String(kUiPin));
        CHECK(settleUntil([&]() { return answers.size() == 3; }));
        CHECK(!answers.back() && locked && photoWanted == 0);
        CHECK(pauseOver());
        emit second.commands.unlockUi(QLatin1String(kWrongPin));
        CHECK(settleUntil([&]() { return answers.size() == 4 && photoWanted == 1; }));
        CHECK(intruders == 3 && photo.isEmpty() && QFileInfo::exists(note));
        emit second.commands.keepIntruderPhoto(QByteArray("\xff\xd8\xff"));
        CHECK(settleUntil([&]() { return !photo.isEmpty(); }));
        emit second.commands.intruderSeen();
        CHECK(pauseOver());
        emit second.commands.unlockUi(QLatin1String(kUiPin));
        CHECK(settleUntil([&]() { return answers.size() == 5 && !locked; }));
        CHECK(answers.back() && intruders == 3 && !photo.isEmpty());
        emit second.commands.intruderSeen();
        CHECK(settleUntil([&]() { return intruders == 0 && photo.isEmpty(); }));
        CHECK(!QFileInfo::exists(note));

        emit second.commands.disableUiLock();
        CHECK(settleUntil([&]() { return !enabled; }));
        emit second.commands.enableUiLock(QLatin1String(kUiPin));
        CHECK(settleUntil([&]() { return enabled && !locked; }));
    }

    {
        QStringList open;
        QString active;
        const QObject blockScope;
        QObject::connect(&second.events, &AppEvents::accounts, &blockScope,
            [&](const QVector<AccountRow>& rows) {
                open.clear();
                active.clear();
                for (const AccountRow& row : rows) {
                    if (row.open) {
                        open << row.id;
                    }
                    if (row.active) {
                        active = row.id;
                    }
                }
            });
        emit second.commands.createAccount(QStringLiteral("other"), {});
        CHECK(settleUntil([&]() { return open.size() == 2; }));
        const QString chosen = open.front() == active ? open.back() : open.front();
        emit second.commands.switchTo(chosen);
        CHECK(settleUntil([&]() { return active == chosen; }));
        emit second.commands.closeAllSessions();
        CHECK(settleUntil([&]() { return open.isEmpty(); }));
        QFile settings(home.filePath(QStringLiteral("data/settings.json")));
        CHECK(settings.open(QIODevice::ReadOnly));
        CHECK(QJsonDocument::fromJson(settings.readAll()).object().value(QStringLiteral("activeAccount")).toString()
            == chosen);
    }

    Window third;
    bool thirdEnabled = false;
    bool thirdLocked = true;
    QObject::connect(&third.events, &AppEvents::uiLock,
        [&](const bool on, const bool shut, qint64, int, bool, bool, bool) {
            thirdEnabled = on;
            thirdLocked = shut;
        });
    third.connectTo(path);
    CHECK(settleUntil([&]() { return third.started == 1 && second.lost && thirdEnabled; }));
    CHECK(!thirdLocked);

    emit third.commands.quit();
    CHECK(settleUntil([&]() { return core.state() == QProcess::NotRunning; }));
    CHECK(core.exitStatus() == QProcess::NormalExit);
    CHECK(core.exitCode() == EXIT_SUCCESS);
    CHECK(settleUntil([&]() { return third.lost; }));
    CHECK(third.closing);

    std::fprintf(stderr, "TestTwoProcess passed\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
