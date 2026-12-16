// Bazarish project (c) 2026
#include "TestUtil.hpp"

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>
#include <cstdio>
#include <tuple>

namespace {

constexpr int kSettleMs = 300;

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
    const QString qmlDir = QStringLiteral(BAZARISH_QML_DIR);
    const QString stubDir = QStringLiteral(BAZARISH_SERVER_STUBS);

    const QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString module = dir.filePath(QStringLiteral("Bazarish"));
    CHECK(QDir().mkpath(module));
    QString qmldir = QStringLiteral("module Bazarish\n");
    const QStringList stubs = QDir(stubDir).entryList({QStringLiteral("*.qml")});
    QStringList reals{QStringLiteral("Theme.qml"), QStringLiteral("AddServerWindow.qml"),
        QStringLiteral("EndpointField.qml"), QStringLiteral("FrontForm.qml")};
    for (const QString& name : QDir(qmlDir).entryList({QStringLiteral("Server*.qml")})) {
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
        qmldir += (type == QStringLiteral("Theme") ? QStringLiteral("singleton ") : QString()) + type
            + QStringLiteral(" 1.0 ") + name + '\n';
    }
    for (const QString& name : stubs) {
        if (name == QStringLiteral("Scene.qml")) {
            CHECK(QFile::copy(stubDir + '/' + name, dir.filePath(name)));
            continue;
        }
        CHECK(QFile::copy(stubDir + '/' + name, module + '/' + name));
        const bool singleton = name == QStringLiteral("App.qml") || name == QStringLiteral("Tr.qml");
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
    CHECK(QMetaObject::invokeMethod(add, "join"));
    QTest::qWait(kSettleMs);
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
    }
    server->setProperty("section", QStringLiteral("logs"));
    QTest::qWait(kSettleMs);
    CHECK(showsText(content, QStringLiteral("log line")));
    server->setProperty("section", QStringLiteral("portal"));
    QTest::qWait(kSettleMs);
    CHECK(showsText(content, QStringLiteral("https://p.example")));

    CHECK(warnings == 0);
    std::printf("TestServerUi: all checks passed\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
