// Bazarish project (c) 2026
#include "TestUtil.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <tuple>

namespace {

constexpr int kSettleMs = 300;
constexpr int kForbidden = 403;
constexpr int kLineShownMs = 600;
constexpr int kAllAnswers = 9;
constexpr int kLoads = 3;
constexpr int kPhoneWidth = 360;
constexpr int kLines = 30;
constexpr int kReadLine = 10;
constexpr qreal kEndSlack = 24;
constexpr double kHourSeconds = 3600;

int warnings = 0;

void countWarnings(const QtMsgType type, const QMessageLogContext&, const QString& message)
{
    if (type != QtDebugMsg && type != QtInfoMsg) {
        ++warnings;
        std::fprintf(stderr, "%s\n", qPrintable(message));
    }
}

QList<QQuickItem*> descendants(QQuickItem* root)
{
    QList<QQuickItem*> found;
    for (QQuickItem* const child : root->childItems()) {
        found << child << descendants(child);
    }
    return found;
}

bool showsText(QQuickItem* root, const QString& text)
{
    const QList<QQuickItem*> items = descendants(root);
    return std::any_of(items.begin(), items.end(), [&](QQuickItem* const item) {
        if (!item->property("text").toString().contains(text)) {
            return false;
        }
        for (QQuickItem* up = item; up != nullptr && up != root; up = up->parentItem()) {
            if (!up->isVisible()) {
                return false;
            }
        }
        return true;
    });
}

QQuickItem* paneWith(QQuickItem* root, const char* property)
{
    for (QQuickItem* const item : descendants(root)) {
        if (item->metaObject()->indexOfProperty(property) >= 0) {
            return item;
        }
    }
    return nullptr;
}

QQuickItem* contentOf(QObject* popup)
{
    auto* const item = popup->property("contentItem").value<QQuickItem*>();
    CHECK(item != nullptr);
    return item;
}

}  // namespace

int main(int argc, char** argv)
try {
    QGuiApplication app(argc, argv);
    CHECK(QFontDatabase::addApplicationFont(QStringLiteral(BAZARISH_FONT)) >= 0);
    QGuiApplication::setFont(QFont(QStringLiteral("Roboto Mono")));
    const QString qmlDir = QStringLiteral(BAZARISH_QML_DIR);
    const QString stubDir = QStringLiteral(BAZARISH_SERVER_STUBS);

    const QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString module = dir.filePath(QStringLiteral("Bazarish"));
    CHECK(QDir().mkpath(module));
    QString qmldir = QStringLiteral("module Bazarish\n");
    const QStringList stubs = QDir(stubDir).entryList({QStringLiteral("*.qml")});
    QStringList reals{QStringLiteral("Theme.qml"), QStringLiteral("AddServerWindow.qml"),
        QStringLiteral("EndpointField.qml"), QStringLiteral("FrontFields.qml"), QStringLiteral("FrontForm.qml"), QStringLiteral("GatewayWindow.qml"),
        QStringLiteral("AliasCodeBox.qml"), QStringLiteral("AliasStorageOffer.qml")};
    for (const QString& name :
        QDir(qmlDir).entryList({QStringLiteral("Server*.qml"), QStringLiteral("Bot*.qml")})) {
        reals << name;
    }
    for (const QString& name : QDir(qmlDir + QStringLiteral("/components")).entryList({QStringLiteral("*.qml")})) {
        reals << QStringLiteral("components/") + name;
    }
    for (const QString& real : reals) {
        const QString name = real.section('/', -1);
        if (stubs.contains(name)) {
            continue;
        }
        CHECK(QFile::copy(qmlDir + '/' + real, module + '/' + name));
        const QString type = name.chopped(4);
        qmldir += (type == QStringLiteral("Theme") || type == QStringLiteral("ServerMemory")
                       ? QStringLiteral("singleton ") : QString()) + type
            + QStringLiteral(" 1.0 ") + name + '\n';
    }
    for (const QString& name : stubs) {
        if (name == QStringLiteral("Scene.qml")) {
            CHECK(QFile::copy(stubDir + '/' + name, dir.filePath(name)));
            continue;
        }
        CHECK(QFile::copy(stubDir + '/' + name, module + '/' + name));
        const bool singleton = name == QStringLiteral("App.qml") || name == QStringLiteral("Tr.qml")
            || name == QStringLiteral("I2p.qml");
        qmldir += (singleton ? QStringLiteral("singleton ") : QString()) + name.chopped(4) + QStringLiteral(" 1.0 ") + name
            + '\n';
    }
    QFile qmldirFile(module + QStringLiteral("/qmldir"));
    CHECK(qmldirFile.open(QIODevice::WriteOnly));
    CHECK(qmldirFile.write(qmldir.toUtf8()) == qmldir.toUtf8().size());
    qmldirFile.close();

    qInstallMessageHandler(countWarnings);
    QQmlApplicationEngine engine;
    engine.addImportPath(dir.path());
    engine.load(QUrl::fromLocalFile(dir.filePath(QStringLiteral("Scene.qml"))));
    CHECK(engine.rootObjects().size() == 1);
    auto* const window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    CHECK(window != nullptr);
    CHECK(QTest::qWaitForWindowExposed(window));
    QObject* const session = window->findChild<QObject*>(QStringLiteral("session"));
    QObject* const add = window->findChild<QObject*>(QStringLiteral("add"));
    QObject* const server = window->findChild<QObject*>(QStringLiteral("server"));
    CHECK(session != nullptr && add != nullptr && server != nullptr);

    CHECK(QMetaObject::invokeMethod(add, "openLink",
        Q_ARG(QVariant, QStringLiteral("https://bazari.sh/#serveradmin?v=1&dest=panel.b32.i2p&key=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa&invite=secret")),
        Q_ARG(QVariant, QVariant())));
    QTest::qWait(kSettleMs);
    const QString shots = qEnvironmentVariable("BAZARISH_SHOT_DIR");
    if (!shots.isEmpty()) {
        CHECK(window->grabWindow().save(shots + QStringLiteral("/server-add.png")));
    }
    CHECK(session->setProperty("holding", true));
    CHECK(QMetaObject::invokeMethod(add, "join"));
    CHECK(session->setProperty("problem", QStringLiteral("the invite is used or has expired")));
    CHECK(session->setProperty("problemStatus", kForbidden) && session->setProperty("holding", false));
    CHECK(QMetaObject::invokeMethod(session, "release", Q_ARG(QVariant, 1)));
    QTest::qWait(kSettleMs);
    CHECK(add->property("errorText").toString() == QStringLiteral("The server did not take the invite. A new link is needed."));
    CHECK(session->setProperty("problem", QString()) && session->setProperty("problemStatus", 0));

    CHECK(session->setProperty("holding", true));
    CHECK(QMetaObject::invokeMethod(add, "join"));
    const QString call = session->property("seq").toString();
    const QString starting = QStringLiteral("Starting the built-in I2P router");
    const QString firstStart = QStringLiteral("The first start takes a few minutes. Do not close the app.");
    CHECK(QMetaObject::invokeMethod(session, "serverStage", Q_ARG(QString, call), Q_ARG(QString, starting), Q_ARG(bool, true)));
    QTest::qWait(kSettleMs);
    CHECK(showsText(contentOf(add), starting) && showsText(contentOf(add), firstStart));
    if (!shots.isEmpty()) {
        CHECK(window->grabWindow().save(shots + QStringLiteral("/server-router-starting.png")));
    }
    const QString reaching = QStringLiteral("Looking up the server's I2P address");
    CHECK(QMetaObject::invokeMethod(session, "serverStage", Q_ARG(QString, call), Q_ARG(QString, reaching), Q_ARG(bool, false)));
    QTest::qWait(kSettleMs);
    CHECK(showsText(contentOf(add), reaching) && !showsText(contentOf(add), firstStart));
    CHECK(session->setProperty("holding", false));
    CHECK(QMetaObject::invokeMethod(session, "release", Q_ARG(QVariant, 1)));
    QTest::qWait(kSettleMs);
    CHECK(!showsText(contentOf(add), reaching));
    const QStringList joined = session->property("asked").toStringList();
    CHECK(joined.contains(QStringLiteral("GET /hello")) && joined.contains(QStringLiteral("POST /api/admin/join")));
    CHECK(add->property("joinedKind").toString() == QStringLiteral("server"));
    CHECK(showsText(contentOf(add), QStringLiteral("This account manages the server now")));
    CHECK(QMetaObject::invokeMethod(add, "save"));
    CHECK(session->property("saved").toString() == QStringLiteral("panel.b32.i2p My server server"));
    QTest::qWait(kSettleMs);

    CHECK(QMetaObject::invokeMethod(server, "open"));
    QTest::qWait(kSettleMs);
    QQuickItem* const content = contentOf(server);
    CHECK(showsText(content, QStringLiteral("facade-1 - facade")));
    CHECK(showsText(content, QStringLiteral("refused")));
    const QVariantList sections = server->property("sections").toList();
    CHECK(sections.size() == 10);
    const QStringList expected{QStringLiteral("users"), QStringLiteral("registration"), QStringLiteral("portal"),
        QStringLiteral("addresses"), QStringLiteral("accounts"), QStringLiteral("server"), QStringLiteral("facades"),
        QStringLiteral("gateways"), QStringLiteral("panel"), QStringLiteral("logs")};
    if (!shots.isEmpty()) {
        CHECK(window->grabWindow().save(shots + QStringLiteral("/server-overview.png")));
    }
    for (const QString& key : expected) {
        server->setProperty("section", key);
        QTest::qWait(kSettleMs);
        CHECK(server->property("section").toString() == key);
        if (!shots.isEmpty()) {
            CHECK(window->grabWindow().save(shots + QStringLiteral("/server-") + key + QStringLiteral(".png")));
        }
    }
    server->setProperty("section", QStringLiteral("users"));
    QTest::qWait(kSettleMs);
    CHECK(showsText(content, QStringLiteral("approved, delegated")) || showsText(content, QStringLiteral("approved, lapsed")));
    QQuickItem* const users = paneWith(content, "exhausted");
    CHECK(users != nullptr);
    users->setProperty("selected", users->property("users").toList().first());
    QTest::qWait(kSettleMs);
    CHECK(showsText(content, QStringLiteral("Take out of service")));
    if (!shots.isEmpty()) {
        CHECK(window->grabWindow().save(shots + QStringLiteral("/server-user.png")));
    }
    for (const auto& [section, property, name] : {std::tuple{"gateways", "gateways", "gw"},
             std::tuple{"facades", "facades", "facade-1"}}) {
        server->setProperty("section", QString::fromLatin1(section));
        QTest::qWait(kSettleMs);
        QQuickItem* const list = paneWith(content, property);
        CHECK(list != nullptr);
        list->setProperty("selected", QString::fromLatin1(name));
        QTest::qWait(kSettleMs);
        CHECK(showsText(content, QStringLiteral("Version")));
        if (!shots.isEmpty()) {
            CHECK(window->grabWindow().save(shots + QStringLiteral("/server-") + name + QStringLiteral(".png")));
        }
        if (QLatin1String(name) == QLatin1String("gw")) {
            QQuickItem* const page = paneWith(content, "i2pLogLevels");
            CHECK(page != nullptr);
            QObject* const address = page->findChild<QObject*>(QStringLiteral("gatewayAddress"));
            CHECK(address != nullptr);
            CHECK(QMetaObject::invokeMethod(address, "open"));
            QTest::qWait(kSettleMs);
            CHECK(showsText(contentOf(address), QStringLiteral("https://gw.example")));
            if (!shots.isEmpty()) {
                CHECK(window->grabWindow().save(shots + QStringLiteral("/server-gw-address.png")));
            }
            CHECK(session->property("asked").toStringList().contains(
                QStringLiteral("PUT /api/service-addresses?service=gw")));
            CHECK(QMetaObject::invokeMethod(address, "close"));
            QTest::qWait(kSettleMs);
        }
    }
    server->setProperty("section", QStringLiteral("logs"));
    QTest::qWait(kSettleMs);
    CHECK(showsText(content, QStringLiteral("log line")));
    server->setProperty("section", QStringLiteral("portal"));
    QTest::qWait(kSettleMs);
    CHECK(showsText(content, QStringLiteral("https://p.example")));
    {
        QObject* const front = server->findChild<QObject*>(QStringLiteral("frontWindow"));
        CHECK(front != nullptr);
        CHECK(QMetaObject::invokeMethod(front, "open"));
        QTest::qWait(kSettleMs);
        QObject* const remove = front->findChild<QObject*>(QStringLiteral("frontRemove"));
        CHECK(remove != nullptr && remove->property("visible").toBool());
        if (const QString shots = qEnvironmentVariable("BAZARISH_SHOT_DIR"); !shots.isEmpty()) {
            CHECK(window->grabWindow().save(shots + QStringLiteral("/server-portal-address.png")));
        }
        CHECK(QMetaObject::invokeMethod(remove, "clicked"));
        QTest::qWait(kSettleMs);
        if (const QString shots = qEnvironmentVariable("BAZARISH_SHOT_DIR"); !shots.isEmpty()) {
            CHECK(window->grabWindow().save(shots + QStringLiteral("/server-portal-remove.png")));
        }
        CHECK(!session->property("front").toMap().value(QStringLiteral("applied")).isNull());
        QObject* const confirm = front->findChild<QObject*>(QStringLiteral("frontConfirm"));
        CHECK(confirm != nullptr && QMetaObject::invokeMethod(confirm, "accept"));
        QTest::qWait(kSettleMs);
        CHECK(session->property("front").toMap().value(QStringLiteral("applied")).isNull());
        CHECK(!remove->property("visible").toBool());
        CHECK(QMetaObject::invokeMethod(front, "close"));
        QTest::qWait(kSettleMs);
    }

    QObject* const paneClient = server->findChild<QObject*>(QStringLiteral("paneClient"));
    CHECK(paneClient != nullptr);
    session->setProperty("holding", true);
    server->setProperty("section", QStringLiteral("users"));
    QTest::qWait(kSettleMs);
    CHECK(paneClient->property("busy").toBool());
    CHECK(QMetaObject::invokeMethod(server, "leaveSection"));
    QTest::qWait(kSettleMs);
    CHECK(paneClient->property("busy").toBool());
    CHECK(QMetaObject::invokeMethod(session, "release", Q_ARG(QVariant, kAllAnswers)));
    QTest::qWait(kSettleMs);
    CHECK(!paneClient->property("busy").toBool());
    session->setProperty("holding", false);
    server->setProperty("section", QStringLiteral("users"));
    QTest::qWait(kSettleMs);
    QQuickItem* const userList = paneWith(content, "exhausted");
    CHECK(userList != nullptr);
    userList->setProperty("selected", userList->property("users").toList().first());
    QTest::qWait(kSettleMs);
    session->setProperty("holding", true);
    CHECK(QMetaObject::invokeMethod(paneWith(content, "held"), "act", Q_ARG(QVariant, QStringLiteral("/api/ban")),
        Q_ARG(QVariant, QVariantMap()), Q_ARG(QVariant, QStringLiteral("Banned"))));
    CHECK(paneClient->property("acting").toBool());
    CHECK(QMetaObject::invokeMethod(server, "leaveSection"));
    QTest::qWait(kSettleMs);
    CHECK(QMetaObject::invokeMethod(session, "release", Q_ARG(QVariant, kAllAnswers)));
    QTest::qWait(kSettleMs);
    CHECK(!paneClient->property("acting").toBool());
    session->setProperty("holding", false);

    const auto remembered = [&]() {
        QVariant count;
        CHECK(QMetaObject::invokeMethod(window, "remembered", Q_RETURN_ARG(QVariant, count)));
        return count.toStringList();
    };
    const QStringList kept = remembered();
    CHECK(!kept.isEmpty());
    CHECK(std::none_of(kept.begin(), kept.end(),
        [](const QString& place) { return place.contains(QStringLiteral("/api/users?")); }));
    CHECK(QMetaObject::invokeMethod(window, "closeAccount", Q_ARG(QVariant, QStringLiteral("other"))));
    CHECK(remembered().size() == kept.size());
    CHECK(QMetaObject::invokeMethod(window, "closeAccount", Q_ARG(QVariant, QStringLiteral("me"))));
    CHECK(remembered().isEmpty());

    CHECK(QMetaObject::invokeMethod(server, "close"));
    const auto shoot = [&](const QString& name) {
        if (!shots.isEmpty()) {
            CHECK(window->grabWindow().save(shots + '/' + name + QStringLiteral(".png")));
        }
    };
    const auto release = [&](const int count) {
        CHECK(QMetaObject::invokeMethod(session, "release", Q_ARG(QVariant, count)));
        QTest::qWait(kSettleMs);
    };
    QObject* const bots = window->findChild<QObject*>(QStringLiteral("bots"));
    CHECK(bots != nullptr);
    session->setProperty("holding", true);
    CHECK(QMetaObject::invokeMethod(bots, "open"));
    QTest::qWait(kLineShownMs);
    QQuickItem* const botContent = contentOf(bots);
    CHECK(paneWith(botContent, "kShowAfterMs")->property("shown").toBool());
    CHECK(showsText(botContent, QStringLiteral("Seeders")));
    shoot(QStringLiteral("bots-loading"));
    release(kLoads - 1);
    CHECK(!showsText(botContent, QStringLiteral("Registry")) && !showsText(botContent, QStringLiteral("other")));
    release(1);
    CHECK(showsText(botContent, QStringLiteral("Registry")) && showsText(botContent, QStringLiteral("Dev group")));
    QTest::qWait(kLineShownMs);
    CHECK(!paneWith(botContent, "kShowAfterMs")->property("shown").toBool());
    shoot(QStringLiteral("bots-loaded"));

    QObject* const client = window->findChild<QObject*>(QStringLiteral("bots"))->findChild<QObject*>(
        QStringLiteral("client"));
    CHECK(client != nullptr);
    CHECK(QMetaObject::invokeMethod(client, "call", Q_ARG(QVariant, QStringLiteral("DELETE")),
        Q_ARG(QVariant, QStringLiteral("/ui/admins/other")), Q_ARG(QVariant, QVariant()),
        Q_ARG(QVariant, QVariant()), Q_ARG(QVariant, QVariant())));
    CHECK(QMetaObject::invokeMethod(client, "call", Q_ARG(QVariant, QStringLiteral("POST")),
        Q_ARG(QVariant, QStringLiteral("/ui/admins/invites")), Q_ARG(QVariant, QVariant()),
        Q_ARG(QVariant, QVariant()), Q_ARG(QVariant, QVariant())));
    QTest::qWait(kLineShownMs);
    const auto working = [&]() {
        const QList<QQuickItem*> items = descendants(botContent);
        return std::count_if(items.begin(), items.end(), [](QQuickItem* const item) {
            return item->property("iconName").isValid() && item->property("working").toBool();
        });
    };
    CHECK(working() == 2);
    shoot(QStringLiteral("bots-acting"));
    release(kAllAnswers);
    CHECK(working() == 0);

    session->setProperty("problem", QStringLiteral("no answer"));
    session->setProperty("holding", false);
    CHECK(QMetaObject::invokeMethod(bots, "refresh"));
    QTest::qWait(kLineShownMs);
    CHECK(client->property("silence").toString() == QStringLiteral("no answer"));
    CHECK(showsText(botContent, QStringLiteral("Registry")));
    CHECK(showsText(botContent->parentItem(), QStringLiteral("Data as of")));
    shoot(QStringLiteral("bots-silent"));
    session->setProperty("problem", QString());
    CHECK(QMetaObject::invokeMethod(client, "retry"));
    QTest::qWait(kSettleMs);
    CHECK(client->property("silence").toString().isEmpty());
    CHECK(QMetaObject::invokeMethod(bots, "close"));
    QTest::qWait(kSettleMs);

    session->setProperty("holding", true);
    CHECK(QMetaObject::invokeMethod(bots, "open"));
    QTest::qWait(kSettleMs);
    CHECK(showsText(botContent, QStringLiteral("Registry")));
    CHECK(QMetaObject::invokeMethod(bots, "openAccount", Q_ARG(QVariant, QStringLiteral("a1")),
        Q_ARG(QVariant, QStringLiteral("Registry"))));
    QTest::qWait(kLineShownMs);
    shoot(QStringLiteral("account-loading"));
    release(kAllAnswers);
    QObject* const account = window->findChild<QObject*>(QStringLiteral("account"));
    CHECK(account != nullptr);
    CHECK(showsText(contentOf(account), QStringLiteral("Bot server")));
    CHECK(account->setProperty("section", QStringLiteral("contacts")));
    QTest::qWait(kSettleMs);
    release(kAllAnswers);
    CHECK(showsText(contentOf(account), QStringLiteral("Bot server - Registry")));
    shoot(QStringLiteral("account-section"));
    session->setProperty("holding", false);
    CHECK(account->setProperty("section", QStringLiteral("account")));
    QTest::qWait(kSettleMs);
    QQuickItem* const settings = paneWith(contentOf(account), "exportPassword");
    CHECK(settings != nullptr);
    QObject* const keeps = settings->findChild<QObject*>(QStringLiteral("keepsHistory"));
    CHECK(keeps != nullptr && keeps->property("checked").toBool());
    for (const bool wanted : {false, true}) {
        CHECK(keeps->setProperty("checked", !wanted));
        session->setProperty("problem", QStringLiteral("no answer"));
        CHECK(QMetaObject::invokeMethod(settings, "keepHistory", Q_ARG(QVariant, wanted)));
        QTest::qWait(kSettleMs);
        CHECK(keeps->property("checked").toBool() == !wanted);
        CHECK(settings->property("errorText").toString() == QStringLiteral("no answer"));
        session->setProperty("problem", QString());
        CHECK(QMetaObject::invokeMethod(settings, "keepHistory", Q_ARG(QVariant, wanted)));
        QTest::qWait(kSettleMs);
        CHECK(keeps->property("checked").toBool() == wanted);
        CHECK(settings->property("errorText").toString().isEmpty());
    }
    session->setProperty("holding", true);
    CHECK(account->setProperty("section", QString()));
    session->setProperty("holding", false);
    const int roomyWidth = window->width();
    window->setWidth(kPhoneWidth);
    CHECK(QMetaObject::invokeMethod(session, "talk", Q_ARG(QVariant, kLines)));
    CHECK(account->setProperty("section", QStringLiteral("chats")));
    QTest::qWait(kSettleMs);
    QQuickItem* const talk = paneWith(contentOf(account), "lastEventId");
    CHECK(talk != nullptr && talk->setProperty("peer", QStringLiteral("p1")));
    QTest::qWait(kSettleMs);
    auto* const thread = talk->findChild<QQuickItem*>(QStringLiteral("thread"));
    CHECK(thread != nullptr);
    const auto below = [&]() {
        return thread->property("originY").toReal() + thread->property("contentHeight").toReal()
            - thread->property("contentY").toReal() - thread->height();
    };
    const auto fits = [&]() {
        const QRectF room = thread->mapRectToScene(QRectF(0, 0, thread->width(), thread->height()));
        const QList<QQuickItem*> items = descendants(thread);
        return std::all_of(items.begin(), items.end(), [&](QQuickItem* const item) {
            const QRectF at = item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
            return !item->isVisible() || (at.left() >= room.left() - 1 && at.right() <= room.right() + 1);
        });
    };
    CHECK(QTest::qWaitFor([&]() { return below() < kEndSlack && fits(); }));
    shoot(QStringLiteral("bot-chat"));
    CHECK(QMetaObject::invokeMethod(session, "talk", Q_ARG(QVariant, kLines + 1)));
    CHECK(QMetaObject::invokeMethod(talk, "refresh"));
    QTest::qWait(kSettleMs);
    CHECK(QTest::qWaitFor([&]() { return below() < kEndSlack; }));
    CHECK(thread->setProperty("follows", false));
    CHECK(QMetaObject::invokeMethod(thread, "positionViewAtIndex", Q_ARG(int, kReadLine), Q_ARG(int, 0)));
    CHECK(QMetaObject::invokeMethod(thread, "noteEnd"));
    QTest::qWait(kSettleMs);
    CHECK(!thread->property("follows").toBool());
    const auto readingAt = [&]() {
        for (QQuickItem* const item : descendants(thread)) {
            if (item->property("modelData").toMap().value(QStringLiteral("messageId")).toString()
                == QStringLiteral("m%1").arg(kReadLine)) {
                return item->mapToItem(thread, QPointF()).y();
            }
        }
        return -kEndSlack;
    };
    const qreal readBefore = readingAt();
    CHECK(QMetaObject::invokeMethod(session, "talk", Q_ARG(QVariant, kLines + 2)));
    CHECK(QMetaObject::invokeMethod(talk, "refresh"));
    QTest::qWait(kSettleMs);
    CHECK(std::abs(readingAt() - readBefore) < 1);
    CHECK(window->setProperty("rightToLeft", true));
    CHECK(QTest::qWaitFor(fits));
    shoot(QStringLiteral("bot-chat-rtl"));
    CHECK(window->setProperty("rightToLeft", false));
    window->setWidth(roomyWidth);
    session->setProperty("holding", true);
    CHECK(QMetaObject::invokeMethod(account, "close"));

    QObject* const gateway = window->findChild<QObject*>(QStringLiteral("gateway"));
    CHECK(gateway != nullptr);
    for (QObject* const child : window->findChildren<QObject*>()) {
        if (child != gateway && child->property("opened").toBool()) {
            CHECK(QMetaObject::invokeMethod(child, "close"));
        }
    }
    CHECK(QMetaObject::invokeMethod(gateway, "open"));
    QTest::qWait(kLineShownMs);
    shoot(QStringLiteral("gateway-loading"));
    release(kLoads);
    release(1);
    QTest::qWait(kLineShownMs);
    CHECK(showsText(contentOf(gateway), QStringLiteral("https://gw.example")));
    CHECK(showsText(contentOf(gateway), QStringLiteral("Available")));
    CHECK(showsText(contentOf(gateway), QStringLiteral("Does not answer")));
    CHECK(showsText(contentOf(gateway), QStringLiteral("Another server answers")));
    shoot(QStringLiteral("gateway-loaded"));

    session->setProperty("holding", false);
    QObject* const adding = window->findChild<QObject*>(QStringLiteral("gateway"))
                                ->findChild<QObject*>(QStringLiteral("addressAdding"));
    CHECK(adding != nullptr);
    CHECK(QMetaObject::invokeMethod(adding, "open"));
    QTest::qWait(kSettleMs);
    CHECK(showsText(contentOf(adding), QStringLiteral("Domain or IP address")));
    shoot(QStringLiteral("gateway-address-new"));
    QQuickItem* const fields = contentOf(adding)->findChild<QQuickItem*>(QStringLiteral("addressFields"));
    CHECK(fields != nullptr && !fields->property("complete").toBool());
    CHECK(QMetaObject::invokeMethod(fields, "fill",
        Q_ARG(QVariant, (QVariantMap{{"name", "https://hand.example"}, {"port", 443}, {"tls", "own"}}))));
    QTest::qWait(kSettleMs);
    CHECK(fields->property("complete").toBool() && !showsText(fields, QStringLiteral("For other visitors")));
    shoot(QStringLiteral("gateway-address-own"));
    CHECK(QMetaObject::invokeMethod(adding, "close"));
    QTest::qWait(kSettleMs);

    QObject* const options = gateway->findChild<QObject*>(QStringLiteral("addressOptions"));
    CHECK(options != nullptr);
    CHECK(QMetaObject::invokeMethod(options, "show", Q_ARG(QVariant, QStringLiteral("https://192.168.1.5"))));
    QTest::qWait(kSettleMs);
    CHECK(showsText(contentOf(options), QStringLiteral("Own web server")));
    CHECK(showsText(contentOf(options), QStringLiteral("Use on this device")));
    shoot(QStringLiteral("gateway-address-options"));
    CHECK(QMetaObject::invokeMethod(options, "close"));
    QTest::qWait(kSettleMs);
    window->setWidth(kPhoneWidth);
    QTest::qWait(kSettleMs);
    shoot(QStringLiteral("gateway-phone"));
    CHECK(window->setProperty("rightToLeft", true));
    QTest::qWait(kSettleMs);
    shoot(QStringLiteral("gateway-phone-rtl"));
    CHECK(window->setProperty("rightToLeft", false));
    window->setWidth(roomyWidth);
    session->setProperty("holding", true);
    QTest::qWait(kSettleMs);

    CHECK(QMetaObject::invokeMethod(gateway, "saveSettings"));
    QTest::qWait(kLineShownMs);
    shoot(QStringLiteral("gateway-saving"));
    release(1);
    shoot(QStringLiteral("gateway-saved"));

    CHECK(QMetaObject::invokeMethod(gateway, "close"));
    QTest::qWait(kSettleMs);
    QQmlComponent publicPane(&engine);
    publicPane.setData("import QtQuick\nimport Bazarish\n"
                       "Rectangle { anchors.fill: parent; color: Theme.bg\n"
                       "property alias state_: pane.state\n"
                       "BotPublicPane { id: pane; anchors.fill: parent } }", QUrl());
    const std::unique_ptr<QObject> made(publicPane.create());
    auto* const publicity = qobject_cast<QQuickItem*>(made.get());
    CHECK(publicity != nullptr);
    publicity->setParentItem(window->contentItem());
    const double now = static_cast<double>(QDateTime::currentSecsSinceEpoch());
    const auto showCard = [&](const bool listed, const bool removed, const bool leaving, const double refreshAt) {
        const QVariantMap card{{"issuedAt", now}, {"removed", removed}, {"leaving", leaving}, {"takenBy", 1},
            {"note", ""}, {"expired", false}, {"changed", false}, {"powBytes", 3}, {"miningBytes", 0},
            {"miningSince", 0}, {"nextTryAt", 0}, {"noNodeAnswered", false}, {"refreshAt", refreshAt}};
        CHECK(publicity->setProperty("state_", QVariantMap{{"listed", listed}, {"aliases", QVariantList()},
            {"aliasLimit", 5}, {"name", "Tea"}, {"about", "Leaves"}, {"card", card}}));
        QTest::qWait(kSettleMs);
    };
    showCard(true, false, false, now + kHourSeconds);
    CHECK(showsText(publicity, QStringLiteral("Published on 1 catalog nodes")) && showsText(publicity, QStringLiteral("Tea")));
    shoot(QStringLiteral("public-shown"));
    showCard(true, false, true, now + kHourSeconds);
    CHECK(showsText(publicity, QStringLiteral("Being removed from search")) && !showsText(publicity, QStringLiteral("Tea")));
    showCard(true, true, false, now + kHourSeconds);
    CHECK(showsText(publicity, QStringLiteral("Will be published after")));
    shoot(QStringLiteral("public-waits"));
    showCard(true, true, false, now - 1);
    CHECK(showsText(publicity, QStringLiteral("Being published...")));
    showCard(false, true, false, now + kHourSeconds);
    CHECK(showsText(publicity, QStringLiteral("Removed from search")));

    CHECK(warnings == 0);
    std::printf("TestServerUi: all checks passed\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
