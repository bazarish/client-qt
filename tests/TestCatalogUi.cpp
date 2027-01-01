// Bazarish project (c) 2026
#include "TestUtil.hpp"

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>
#include <QVariantMap>

#include <algorithm>

namespace {

constexpr int kSettleMs = 300;
constexpr char kFingerprint[] = "abcdefghijklmnopqrstuvwxyz234567abcdefghijklmnopqrst";
constexpr char kNode[] = "ypklcyigqh2wq5ttr5dkj3zv6xn7m4bw2a5cdefghijklmnopqrs.b32.i2p";
constexpr int kNarrowWidth = 340;
constexpr int kWideWidth = 480;
constexpr char kInvite[] = "https://bazari.sh/#c?x";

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
        if (item->property("text").toString() != text) {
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

QQuickItem* rowNamed(QQuickItem* root, const QString& name)
{
    for (QQuickItem* const item : descendants(root)) {
        if (item->property("modelData").toMap().value(QStringLiteral("name")).toString() == name) {
            return item;
        }
    }
    return nullptr;
}

QVariantMap hit(const QString& name, const QStringList& aliases, const QString& about)
{
    return {{QStringLiteral("kind"), QStringLiteral("group")}, {QStringLiteral("name"), name},
        {QStringLiteral("about"), about}, {QStringLiteral("invite"), QString::fromLatin1(kInvite)},
        {QStringLiteral("aliases"), aliases}, {QStringLiteral("fingerprint"), QString::fromLatin1(kFingerprint)}};
}

void answer(QObject* session, const QString& call, const QVariantList& hits, const QString& problem)
{
    CHECK(QMetaObject::invokeMethod(session, "catalogResult", Q_ARG(QString, call), Q_ARG(QVariant, QVariant(hits)),
        Q_ARG(QString, problem)));
    QTest::qWait(kSettleMs);
}

}  // namespace

int main(int argc, char** argv)
try {
    QGuiApplication app(argc, argv);
    const QString qmlDir = QStringLiteral(BAZARISH_QML_DIR);
    const QString stubDir = QStringLiteral(BAZARISH_CATALOG_STUBS);

    const QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString module = dir.filePath(QStringLiteral("Bazarish"));
    CHECK(QDir().mkpath(module));
    QString qmldir = QStringLiteral("module Bazarish\n");
    const QStringList stubs = QDir(stubDir).entryList({QStringLiteral("*.qml")});
    QStringList reals{QStringLiteral("Theme.qml"), QStringLiteral("CatalogSearchPane.qml"),
        QStringLiteral("NewChatSheet.qml")};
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
        const QString type = name.chopped(4);
        const bool singleton = type == QStringLiteral("App") || type == QStringLiteral("Tr");
        qmldir += (singleton ? QStringLiteral("singleton ") : QString()) + type + QStringLiteral(" 1.0 ") + name + '\n';
    }
    QFile qmldirFile(module + QStringLiteral("/qmldir"));
    CHECK(qmldirFile.open(QIODevice::WriteOnly));
    CHECK(qmldirFile.write(qmldir.toUtf8()) == qmldir.toUtf8().size());
    qmldirFile.close();

    QQmlApplicationEngine engine;
    engine.addImportPath(dir.path());
    engine.load(QUrl::fromLocalFile(dir.filePath(QStringLiteral("Scene.qml"))));
    CHECK(engine.rootObjects().size() == 1);
    auto* const window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    CHECK(window != nullptr);
    CHECK(QTest::qWaitForWindowExposed(window));
    QObject* const session = window->findChild<QObject*>(QStringLiteral("session"));
    auto* const pane = window->findChild<QQuickItem*>(QStringLiteral("pane"));
    CHECK(session != nullptr && pane != nullptr);

    CHECK(QMetaObject::invokeMethod(pane, "search"));
    CHECK(session->property("calls").toInt() == 0);

    QQuickItem* field = nullptr;
    for (QQuickItem* const item : descendants(pane)) {
        if (item->inherits("QQuickTextField")) {
            field = item;
        }
    }
    CHECK(field != nullptr);
    field->setProperty("text", QStringLiteral("  tea club "));
    CHECK(QMetaObject::invokeMethod(pane, "search"));
    CHECK(session->property("asked").toString() == QStringLiteral("tea club"));
    QTest::qWait(kSettleMs);
    CHECK(showsText(pane, QStringLiteral("Looking for catalog nodes...")));
    const auto step = [session](const QString& call, const QString& connectingTo, const QString& waitingFor) {
        CHECK(QMetaObject::invokeMethod(session, "catalogStep", Q_ARG(QString, call), Q_ARG(QString, connectingTo),
            Q_ARG(QString, waitingFor)));
        QTest::qWait(kSettleMs);
    };
    const auto statusLine = [pane](const QString& prefix) -> QQuickItem* {
        for (QQuickItem* const item : descendants(pane)) {
            if (item->isVisible() && item->property("text").toString().startsWith(prefix)) {
                return item;
            }
        }
        return nullptr;
    };
    const auto shootPane = [window](const QString& name) {
        if (const QString shots = qEnvironmentVariable("BAZARISH_SHOT_DIR"); !shots.isEmpty()) {
            CHECK(window->grabWindow().save(shots + '/' + name));
        }
    };
    const QString node = QString::fromLatin1(kNode);
    window->setWidth(kNarrowWidth);
    step(QStringLiteral("0"), node, {});
    CHECK(statusLine(QStringLiteral("Connecting to ")) == nullptr);
    step(QStringLiteral("1"), node, {});
    QQuickItem* const connecting = statusLine(QStringLiteral("Connecting to "));
    CHECK(connecting != nullptr);
    CHECK(connecting->property("text").toString().contains(QStringLiteral("...")));
    CHECK(connecting->property("text").toString().endsWith(QStringLiteral(".i2p")));
    CHECK(connecting->property("contentWidth").toReal() <= connecting->width());
    CHECK(connecting->mapRectToItem(pane, QRectF(0, 0, connecting->width(), 1)).right() < pane->width());
    shootPane(QStringLiteral("catalog-connecting.png"));
    step(QStringLiteral("1"), {}, node);
    CHECK(statusLine(QStringLiteral("Waiting for an answer from ")) != nullptr);
    CHECK(QMetaObject::invokeMethod(session, "catalogPart", Q_ARG(QString, QStringLiteral("1")),
        Q_ARG(QVariant, QVariant(QVariantList{hit(QStringLiteral("Early"), {}, {})}))));
    QTest::qWait(kSettleMs);
    CHECK(rowNamed(pane, QStringLiteral("Early")) != nullptr);
    CHECK(statusLine(QStringLiteral("Waiting for an answer from ")) != nullptr);
    window->setWidth(kWideWidth);
    CHECK(QMetaObject::invokeMethod(pane, "search"));
    CHECK(session->property("calls").toInt() == 1);

    answer(session, QStringLiteral("0"), {hit(QStringLiteral("Stale"), {}, {})}, {});
    CHECK(rowNamed(pane, QStringLiteral("Stale")) == nullptr);

    answer(session, QStringLiteral("1"),
        {hit(QStringLiteral("Tea club"), {QStringLiteral("tea"), QStringLiteral("greentea-leaf")},
             QStringLiteral("Green and black")),
            hit(QStringLiteral("Chess"), {}, {})},
        {});
    CHECK(statusLine(QStringLiteral("Waiting for an answer from ")) == nullptr);
    QQuickItem* const tea = rowNamed(pane, QStringLiteral("Tea club"));
    CHECK(tea != nullptr && rowNamed(pane, QStringLiteral("Chess")) != nullptr);
    CHECK(showsText(tea, QStringLiteral("!tea")));
    CHECK(showsText(tea, QStringLiteral("!greentea-leaf")));
    CHECK(showsText(tea, QStringLiteral("Green and black")));
    const QList<QQuickItem*> inTea = descendants(tea);
    CHECK(std::any_of(inTea.begin(), inTea.end(), [](QQuickItem* const item) {
        return item->property("value").toString() == QLatin1StringView(kFingerprint)
            && item->property("text").toString().startsWith(QStringLiteral("abcd efgh "))
            && item->property("implicitWidth").toReal() <= item->width() + 1;
    }));
    CHECK(QMetaObject::invokeMethod(tea, "clicked"));
    CHECK(pane->property("picked").toString() == QString::fromLatin1(kInvite));

    CHECK(QMetaObject::invokeMethod(pane, "search"));
    answer(session, QStringLiteral("2"), {}, {});
    CHECK(showsText(pane, QStringLiteral("Nothing found")));

    CHECK(QMetaObject::invokeMethod(pane, "search"));
    answer(session, QStringLiteral("3"), {}, QStringLiteral("No catalog node answers"));
    CHECK(showsText(pane, QStringLiteral("No catalog node answers")));
    CHECK(!showsText(pane, QStringLiteral("Nothing found")));

    CHECK(QMetaObject::invokeMethod(pane, "search"));
    CHECK(QMetaObject::invokeMethod(pane, "reset"));
    CHECK(session->property("cancels").toInt() == 1);
    CHECK(field->property("text").toString().isEmpty());
    answer(session, QStringLiteral("4"), {hit(QStringLiteral("Late"), {}, {})}, {});
    CHECK(rowNamed(pane, QStringLiteral("Late")) == nullptr);
    CHECK(QMetaObject::invokeMethod(pane, "reset"));
    CHECK(session->property("cancels").toInt() == 1);
    field->setProperty("text", QStringLiteral("tea"));

    if (const QString shots = qEnvironmentVariable("BAZARISH_SHOT_DIR"); !shots.isEmpty()) {
        CHECK(QMetaObject::invokeMethod(pane, "search"));
        answer(session, QStringLiteral("5"),
            {hit(QStringLiteral("Tea club"), {QStringLiteral("tea"), QStringLiteral("greentea-leaf")},
                 QStringLiteral("Green and black tea, every evening")),
                hit(QStringLiteral("Chess"), {}, QStringLiteral("Blitz"))},
            {});
        CHECK(window->grabWindow().save(shots + QStringLiteral("/catalog.png")));
    }

    QObject* const sheet = window->findChild<QObject*>(QStringLiteral("newChat"));
    CHECK(sheet != nullptr);
    CHECK(QMetaObject::invokeMethod(sheet, "openSearch", Q_ARG(QVariant, QStringLiteral("tea"))));
    CHECK(QTest::qWaitFor([sheet]() { return sheet->property("opened").toBool(); }));
    QTest::qWait(kSettleMs);
    auto* const content = sheet->property("contentItem").value<QQuickItem*>();
    CHECK(content != nullptr);
    const auto shownBack = [content]() {
        const QList<QQuickItem*> items = descendants(content);
        return std::any_of(items.begin(), items.end(), [](const QQuickItem* const item) {
            return item->isVisible() && item->property("iconName").toString() == QStringLiteral("back");
        });
    };
    CHECK(showsText(content, QStringLiteral("Search bots and groups")));
    CHECK(showsText(content, QStringLiteral("tea")));
    CHECK(!shownBack());
    CHECK(window->activeFocusItem() != nullptr);
    CHECK(window->activeFocusItem()->property("text").toString() == QStringLiteral("tea"));
    shootPane(QStringLiteral("catalog-from-chats.png"));

    QTest::keyClick(window, Qt::Key_Return);
    answer(session, session->property("calls").toString(), {hit(QStringLiteral("Tea club"), {}, {})}, {});
    CHECK(QMetaObject::invokeMethod(rowNamed(content, QStringLiteral("Tea club")), "clicked"));
    QTest::qWait(kSettleMs);
    CHECK(showsText(content, QStringLiteral("New chat")));
    CHECK(showsText(content, QString::fromLatin1(kInvite)));

    CHECK(QMetaObject::invokeMethod(sheet, "close"));
    CHECK(QTest::qWaitFor([sheet]() { return !sheet->property("visible").toBool(); }));
    CHECK(QMetaObject::invokeMethod(sheet, "open"));
    CHECK(QTest::qWaitFor([sheet]() { return sheet->property("opened").toBool(); }));
    CHECK(showsText(content, QStringLiteral("New chat")));
    CHECK(QMetaObject::invokeMethod(sheet, "close"));
    CHECK(QTest::qWaitFor([sheet]() { return !sheet->property("visible").toBool(); }));
    delete sheet;
    return 0;
} catch (...) {
    return testutil::failed();
}
