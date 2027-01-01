// Bazarish project (c) 2026
#include "TestUtil.hpp"

#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QJSValue>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>
#include <QTranslator>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace {

constexpr int kSettleMs = 300;
constexpr int kPlayerMs = 5000;
constexpr int kFontPixels = 14;
constexpr int kNameLines = 2;
constexpr qreal kSlack = 1;
constexpr qreal kFillShare = 0.1;
constexpr int kVoiceMs = 10000;
constexpr int kPackageBytes = 52000000;
constexpr int kPackageRate = 90000;
constexpr std::array kPopups{"contact", "call", "invite", "devices", "storage", "video", "password", "newChat", "settings",
    "aliasOptions", "update"};

class Catalog : public QTranslator {
public:
    using QTranslator::QTranslator;

    void choose(const QString& language)
    {
        language_ = language;
        QFile file(QStringLiteral(BAZARISH_CATALOG));
        CHECK(file.open(QIODevice::ReadOnly));
        messages_ = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("messages")).toObject();
    }
    QString translate(const char*, const char* source, const char* comment, int) const override
    {
        QString key = QString::fromUtf8(source);
        if (comment != nullptr && *comment != '\0') {
            key += '|' + QString::fromUtf8(comment);
        }
        return messages_.value(key).toObject().value(language_).toString();
    }
    bool isEmpty() const override { return false; }

private:
    QString language_;
    QJsonObject messages_;
};

QList<QQuickItem*> descendants(QQuickItem* root)
{
    QList<QQuickItem*> found;
    for (QQuickItem* const child : root->childItems()) {
        found << child << descendants(child);
    }
    return found;
}

QQuickItem* itemWith(QQuickItem* root, const char* property, const QString& value)
{
    for (QQuickItem* const item : descendants(root)) {
        if (item->isVisible() && item->property(property).toString() == value) {
            return item;
        }
    }
    return nullptr;
}

QQuickItem* itemWithin(QQuickItem* root, const char* property, const QString& value)
{
    for (QQuickItem* const item : descendants(root)) {
        if (item->property(property).toString() == value) {
            return item;
        }
    }
    CHECK(false);
    return nullptr;
}

QRectF sceneRect(const QQuickItem* item)
{
    return item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
}

bool belongsToFlickable(const QQuickItem* item, const QQuickItem* root)
{
    for (const QQuickItem* up = item->parentItem(); up != nullptr && up != root; up = up->parentItem()) {
        if (up->inherits("QQuickFlickable")) {
            return true;
        }
    }
    return false;
}

bool holdsItsText(QQuickItem* root)
{
    const QRectF room = sceneRect(root);
    bool fits = true;
    for (const QQuickItem* const item : descendants(root)) {
        const QString text = item->property("text").toString();
        if (!item->isVisible() || text.isEmpty() || item->width() <= 0) {
            continue;
        }
        const QRectF at = sceneRect(item);
        const bool spills = item->inherits("QQuickText") && !item->property("truncated").toBool()
            && item->property("contentWidth").toReal() > item->width() + kSlack;
        const bool scrolled = belongsToFlickable(item, root);
        if (at.left() < room.left() - kSlack || at.right() > room.right() + kSlack || spills
            || (!scrolled && (at.top() < room.top() - kSlack || at.bottom() > room.bottom() + kSlack))) {
            std::fprintf(stderr, "%s: \"%s\" at %.0f..%.0f, down to %.0f, in %.0f..%.0f\n", root->metaObject()->className(),
                qPrintable(text), at.left(), at.right(), at.bottom(), room.left(), room.right());
            fits = false;
        }
    }
    return fits;
}

void shoot(QQuickWindow* window, const QString& name)
{
    const QString shots = qEnvironmentVariable("BAZARISH_SHOT_DIR");
    if (!shots.isEmpty()) {
        CHECK(window->grabWindow().save(shots + QStringLiteral("/pages-") + name + QStringLiteral(".png")));
    }
}

QQuickItem* contentOf(QObject* popup)
{
    auto* const content = popup->property("contentItem").value<QQuickItem*>();
    CHECK(content != nullptr);
    return content;
}

}  // namespace

int main(int argc, char** argv)
try {
    QGuiApplication app(argc, argv);
    CHECK(QFontDatabase::addApplicationFont(QStringLiteral(BAZARISH_FONT)) >= 0);
    QFont font(QStringLiteral("Roboto Mono"));
    font.setPixelSize(kFontPixels);
    QGuiApplication::setFont(font);
    Catalog catalog;
    CHECK(QCoreApplication::installTranslator(&catalog));

    const QString qmlDir = QStringLiteral(BAZARISH_QML_DIR);
    const QString stubDir = QStringLiteral(BAZARISH_PAGES_STUBS);
    const QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString module = dir.filePath(QStringLiteral("Bazarish"));
    CHECK(QDir().mkpath(module));
    QString qmldir = QStringLiteral("module Bazarish\n");
    const QStringList stubs = QDir(stubDir).entryList({QStringLiteral("*.qml")});
    QStringList sources;
    for (const QString& folder : {qmlDir, qmlDir + QStringLiteral("/components"), stubDir}) {
        for (const QString& name : QDir(folder).entryList({QStringLiteral("*.qml"), QStringLiteral("*.js")})) {
            if (folder == stubDir || !stubs.contains(name)) {
                sources << folder + '/' + name;
            }
        }
    }
    for (const QString& source : sources) {
        const QString name = source.section('/', -1);
        if (name == QStringLiteral("Scene.qml")) {
            CHECK(QFile::copy(source, dir.filePath(name)));
            continue;
        }
        CHECK(QFile::copy(source, module + '/' + name));
        if (name.endsWith(QStringLiteral(".js"))) {
            continue;
        }
        QFile file(source);
        CHECK(file.open(QIODevice::ReadOnly));
        qmldir += (file.readAll().contains("pragma Singleton") ? QStringLiteral("singleton ") : QString())
            + name.chopped(4) + QStringLiteral(" 1.0 ") + name + '\n';
    }
    QFile qmldirFile(module + QStringLiteral("/qmldir"));
    CHECK(qmldirFile.open(QIODevice::WriteOnly));
    CHECK(qmldirFile.write(qmldir.toUtf8()) == qmldir.toUtf8().size());
    qmldirFile.close();
    QFile broken(dir.filePath(QStringLiteral("broken.mp4")));
    CHECK(broken.open(QIODevice::WriteOnly) && broken.write("not a video") > 0);
    broken.close();

    QQmlApplicationEngine engine;
    engine.addImportPath(dir.path());
    engine.load(QUrl::fromLocalFile(dir.filePath(QStringLiteral("Scene.qml"))));
    CHECK(engine.rootObjects().size() == 1);
    auto* const window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    CHECK(window != nullptr);
    CHECK(QTest::qWaitForWindowExposed(window));
    QObject* const appStub = engine.singletonInstance<QObject*>("Bazarish", "App");
    QObject* const tr = engine.singletonInstance<QObject*>("Bazarish", "Tr");
    QObject* const session = window->findChild<QObject*>(QStringLiteral("session"));
    CHECK(appStub != nullptr && tr != nullptr && session != nullptr);
    const auto named = [window](const char* name) {
        QObject* const found = window->findChild<QObject*>(QString::fromLatin1(name));
        CHECK(found != nullptr);
        return found;
    };

    CHECK(named("aliasOptions")->setProperty("alias", QStringLiteral("sixteencharacter")));
    QObject* const filePlayer = named("filePlayer");
    CHECK(filePlayer != nullptr);
    const auto whole = [filePlayer]() {
        return filePlayer->property("stream").value<QJSValue>().property(QStringLiteral("whole")).toBool();
    };
    const auto shown = [filePlayer](const QString& id, const bool downloading) {
        filePlayer->setProperty("entry", QVariantMap{{QStringLiteral("e2eId"), id}, {QStringLiteral("attSize"), 4000},
            {QStringLiteral("attName"), QStringLiteral("a.mp3")}, {QStringLiteral("outgoing"), false},
            {QStringLiteral("downloading"), downloading}});
    };
    CHECK(whole());
    shown(QStringLiteral("coming"), true);
    CHECK(!whole());
    filePlayer->setProperty("waiting", true);
    shown(QStringLiteral("come"), false);
    CHECK(whole());
    CHECK(!filePlayer->property("waiting").toBool());
    filePlayer->setProperty("waiting", true);
    QObject* const stubSession = named("session");
    CHECK(testutil::waitFor([&]() {
        QTest::qWait(kSettleMs);
        return stubSession->property("started").toString() == QStringLiteral("come");
    }));
    CHECK(!filePlayer->property("waiting").toBool());

    auto* const aliasPane = qobject_cast<QQuickItem*>(named("aliasPane"));
    CHECK(aliasPane != nullptr);
    CHECK(QMetaObject::invokeMethod(itemWithin(aliasPane, "text", QStringLiteral("My aliases")), "clicked"));
    QFile latestFile(QStringLiteral(BAZARISH_LATEST_SAMPLE));
    CHECK(latestFile.open(QIODevice::ReadOnly));
    const QJsonObject latest = QJsonDocument::fromJson(latestFile.readAll()).object();
    const QVariantMap changelog = latest.value(QStringLiteral("app")).toObject().value(QStringLiteral("changelog")).toObject().toVariantMap();
    const QVariantList packages = latest.value(QStringLiteral("packages")).toArray().toVariantList();
    CHECK(appStub->setProperty("updateVersion", QStringLiteral("1.0.1")));
    CHECK(appStub->setProperty("updateChangelog", changelog));
    CHECK(appStub->setProperty("updatePackages", packages));
    auto* const strip = qobject_cast<QQuickItem*>(named("updateStrip"));
    CHECK(strip != nullptr && strip->isVisible());
    CHECK(strip->height() == qobject_cast<QQuickItem*>(named("reserveStrip"))->height());
    bool fits = true;
    for (const QString& language : {QStringLiteral("en"), QStringLiteral("ru"), QStringLiteral("es"),
             QStringLiteral("zh"), QStringLiteral("ar")}) {
        catalog.choose(language);
        CHECK(tr->setProperty("language", language));
        CHECK(window->setProperty("rightToLeft", language == QStringLiteral("ar")));
        engine.retranslate();
        for (const char* const name : kPopups) {
            QObject* const popup = named(name);
            CHECK(QMetaObject::invokeMethod(popup, "open"));
            QTest::qWait(kSettleMs);
            if (popup->objectName() == QStringLiteral("video")) {
                CHECK(QTest::qWaitFor([&]() {
                    return itemWith(contentOf(popup), "text",
                        QCoreApplication::translate("", "The video format does not suit streaming")) != nullptr
                        || (language == QStringLiteral("en")
                            && itemWith(contentOf(popup), "text", QStringLiteral("The video format does not suit streaming")) != nullptr);
                }, kPlayerMs));
            }
            shoot(window, QString::fromLatin1(name) + '-' + language);
            fits = holdsItsText(contentOf(popup)) && fits;
            CHECK(QMetaObject::invokeMethod(popup, "close"));
            QTest::qWait(kSettleMs);
        }
        aliasPane->setVisible(true);
        QTest::qWait(kSettleMs);
        shoot(window, QStringLiteral("aliases-") + language);
        fits = holdsItsText(aliasPane) && fits;
        aliasPane->setVisible(false);
    }
    CHECK(fits);
    QObject* const updateWindow = named("update");
    CHECK(tr->setProperty("language", QStringLiteral("ru")));
    shoot(window, QStringLiteral("update-strip-ar"));
    CHECK(window->setProperty("rightToLeft", false));
    QTest::mouseClick(window, Qt::LeftButton, {}, sceneRect(strip).center().toPoint());
    CHECK(QTest::qWaitFor([&]() { return updateWindow->property("opened").toBool(); }, kPlayerMs));
    CHECK(itemWith(contentOf(updateWindow), "text", changelog.value(QStringLiteral("ru")).toString()) != nullptr);
    const QVariantMap package = packages.first().toMap();
    const QString packageNews = package.value(QStringLiteral("changelog")).toMap().value(QStringLiteral("ru")).toString();
    CHECK(itemWith(contentOf(updateWindow), "text", packageNews) == nullptr);
    CHECK(QMetaObject::invokeMethod(
        itemWithin(contentOf(updateWindow), "text", package.value(QStringLiteral("name")).toString()), "clicked"));
    QTest::qWait(kSettleMs);
    CHECK(itemWith(contentOf(updateWindow), "text", packageNews) != nullptr);
    CHECK(holdsItsText(contentOf(updateWindow)));
    shoot(window, QStringLiteral("update-opened"));
    CHECK(QMetaObject::invokeMethod(updateWindow, "close"));
    QTest::qWait(kSettleMs);
    const QString fileName = QStringLiteral("bazarish_1.0.1_arm64.apk");
    CHECK(appStub->setProperty("updateFile", QVariantMap{{QStringLiteral("name"), fileName}, {QStringLiteral("size"), kPackageBytes}}));
    CHECK(QMetaObject::invokeMethod(updateWindow, "open"));
    QTest::qWait(kSettleMs);
    shoot(window, QStringLiteral("update-offered"));
    const auto row = [&fileName](const char* phase, const double progress, const bool ready) {
        return QVariantMap{{QStringLiteral("id"), QStringLiteral("update")}, {QStringLiteral("name"), fileName},
            {QStringLiteral("phase"), QString::fromLatin1(phase)}, {QStringLiteral("progress"), progress},
            {QStringLiteral("downloadRate"), kPackageRate}, {QStringLiteral("ready"), ready}};
    };
    CHECK(appStub->setProperty("mobile", true));
    CHECK(QMetaObject::invokeMethod(updateWindow, "fetch"));
    CHECK(appStub->property("updateFetched").toStringList() == QStringList{QString()});
    CHECK(appStub->setProperty("updateDownload", row("downloading", 0.4, false)));
    QTest::qWait(kSettleMs);
    CHECK(holdsItsText(contentOf(updateWindow)));
    CHECK(updateWindow->property("fetching").toBool());
    shoot(window, QStringLiteral("update-downloading"));
    CHECK(appStub->setProperty("updateDownload", row("checking", 1, false)));
    CHECK(updateWindow->property("fetching").toBool());
    CHECK(appStub->setProperty("updateDownload", row("seeding", 1, true)));
    QTest::qWait(kSettleMs);
    CHECK(!updateWindow->property("fetching").toBool());
    shoot(window, QStringLiteral("update-ready"));
    CHECK(appStub->setProperty("updateDownload", row("failed", 0.2, false)));
    QTest::qWait(kSettleMs);
    CHECK(updateWindow->property("failed").toBool() && !updateWindow->property("fetching").toBool());
    shoot(window, QStringLiteral("update-failed"));
    CHECK(appStub->setProperty("updateDownload", row("refused", 0, false)));
    QTest::qWait(kSettleMs);
    CHECK(itemWith(contentOf(updateWindow), "text", catalog.translate(nullptr,
              "The file is not signed by the release key and was deleted", nullptr, 0)) != nullptr);
    CHECK(holdsItsText(contentOf(updateWindow)));
    shoot(window, QStringLiteral("update-refused"));
    CHECK(appStub->setProperty("mobile", false));
    CHECK(QMetaObject::invokeMethod(updateWindow, "close"));
    QTest::qWait(kSettleMs);
    shoot(window, QStringLiteral("update-strip"));
    const auto* const dismiss = qobject_cast<QQuickItem*>(named("dismissUpdate"));
    QTest::mouseClick(window, Qt::LeftButton, {}, sceneRect(dismiss).center().toPoint());
    QTest::qWait(kSettleMs);
    CHECK(!strip->isVisible() && !updateWindow->property("opened").toBool());
    std::printf("TestPagesUi: a phone's width holds every page in five languages\n");

    CHECK(appStub->setProperty("ringingPeer", window->property("kLongName")));
    auto* const ringing = qobject_cast<QQuickWindow*>(named("ringing"));
    CHECK(ringing != nullptr && QTest::qWaitForWindowExposed(ringing));
    QTest::qWait(kSettleMs);
    shoot(ringing, QStringLiteral("ringing"));
    CHECK(holdsItsText(ringing->contentItem()));
    CHECK(itemWith(ringing->contentItem(), "text", window->property("kLongName").toString())
              ->property("lineCount").toInt() >= kNameLines);
    CHECK(appStub->setProperty("ringingPeer", QString()));

    auto* const bars = qobject_cast<QQuickItem*>(named("bars"));
    auto* const fill = qobject_cast<QQuickItem*>(named("fill"));
    auto* const voice = qobject_cast<QQuickItem*>(named("voice"));
    CHECK(bars != nullptr && fill != nullptr && voice != nullptr);
    bars->setVisible(true);
    const QQuickItem* const filled = fill->childItems().first();
    for (const bool mirrored : {false, true}) {
        CHECK(window->setProperty("rightToLeft", mirrored));
        QTest::qWait(kSettleMs);
        shoot(window, mirrored ? QStringLiteral("bars-rtl") : QStringLiteral("bars"));
        CHECK(std::abs(filled->width() - kFillShare * fill->width()) < kSlack);
        CHECK(std::abs(mirrored ? sceneRect(filled).right() - sceneRect(fill).right()
                                : sceneRect(filled).left() - sceneRect(fill).left()) < kSlack);
        const QRectF track = sceneRect(voice->childItems().first());
        const QPointF first(mirrored ? track.right() - kSlack : track.left() + kSlack, track.center().y());
        const QPointF last(mirrored ? track.left() + kSlack : track.right() - kSlack, track.center().y());
        QTest::mouseClick(window, Qt::LeftButton, {}, first.toPoint());
        CHECK(window->property("voiceAt").toDouble() < kVoiceMs * kFillShare);
        QTest::mouseClick(window, Qt::LeftButton, {}, last.toPoint());
        CHECK(window->property("voiceAt").toDouble() > kVoiceMs * (1 - kFillShare));
    }
    CHECK(window->setProperty("rightToLeft", false));
    bars->setVisible(false);
    std::printf("TestPagesUi: bars and voice notes run from the start of the line both ways\n");

    catalog.choose(QStringLiteral("en"));
    engine.retranslate();
    const QString link = QStringLiteral("https://bazari.sh/#gateway?x");
    auto* const firstRun = qobject_cast<QQuickItem*>(named("firstRun"));
    const QVariant stepBefore = firstRun->property("step");
    CHECK(QMetaObject::invokeMethod(firstRun, "offerGateway", Q_ARG(QVariant, link)));
    CHECK(firstRun->property("step") == stepBefore);
    CHECK(named("gatewayAddress")->property("text").toString() == link);
    firstRun->setVisible(true);
    CHECK(firstRun->setProperty("step", firstRun->property("kStepGateway")));
    QTest::qWait(kSettleMs);
    shoot(window, QStringLiteral("first-run-gateway"));
    firstRun->setVisible(false);

    auto* const connectPage = qobject_cast<QQuickItem*>(named("connectPage"));
    connectPage->setVisible(true);
    QTest::qWait(kSettleMs);
    shoot(window, QStringLiteral("connect"));
    CHECK(holdsItsText(connectPage));
    QQuickItem* const setUp = itemWith(connectPage, "text", QStringLiteral("Set up your own server"));
    CHECK(setUp != nullptr && QMetaObject::invokeMethod(setUp, "clicked"));
    CHECK(window->property("ownServerAsked").toBool());
    connectPage->setVisible(false);

    QObject* const settings = named("settings");
    CHECK(QMetaObject::invokeMethod(settings, "open"));
    QTest::qWait(kSettleMs);
    CHECK(itemWith(contentOf(settings), "text", QStringLiteral("My servers")) == nullptr);

    QObject* const newChat = named("newChat");
    CHECK(QMetaObject::invokeMethod(newChat, "open"));
    QTest::qWait(kSettleMs);
    {
        const auto part = [&](const char* const name) {
            auto* const item = contentOf(newChat)->findChild<QQuickItem*>(QString::fromLatin1(name));
            CHECK(item != nullptr);
            return item;
        };
        const QQuickItem* const target = part("targetField");
        CHECK(target->height() == part("introduction")->height());
        CHECK(target->parentItem()->height() == target->height());
        CHECK(part("scanTarget")->height() == target->height());
        shoot(window, QStringLiteral("new-chat"));
    }
    CHECK(QMetaObject::invokeMethod(newChat, "openInvite", Q_ARG(QVariant, QStringLiteral("https://bazari.sh/#invite?y"))));
    CHECK(itemWith(contentOf(newChat), "text", QStringLiteral("https://bazari.sh/#invite?y")) != nullptr);
    CHECK(QMetaObject::invokeMethod(newChat, "close"));

    QObject* const router = named("router");
    CHECK(QMetaObject::invokeMethod(router, "open"));
    QTest::qWait(kSettleMs);
    {
        const auto* const list = contentOf(router)->findChild<QQuickItem*>(QStringLiteral("transports"));
        const auto* const copy = contentOf(router)->findChild<QQuickItem*>(QStringLiteral("copyTransports"));
        CHECK(list != nullptr && copy != nullptr && copy->isVisible());
        CHECK(list->property("rightPadding").toReal() < copy->width());
        for (const QQuickItem* up = copy; up != nullptr; up = up->parentItem()) {
            if (up->inherits("QQuickFlickable")) {
                CHECK(const_cast<QQuickItem*>(up)->setProperty("contentY",
                    up->property("contentHeight").toReal() - up->height()));
                break;
            }
        }
        QTest::qWait(kSettleMs);
        shoot(window, QStringLiteral("router"));
    }
    CHECK(QMetaObject::invokeMethod(router, "close"));

    QObject* const password = named("password");
    CHECK(QMetaObject::invokeMethod(password, "open"));
    QTest::qWait(kSettleMs);
    QObject* const typed = password->property("contentItem").value<QQuickItem*>()->findChild<QObject*>(QStringLiteral("password"));
    QObject* const again
        = password->property("contentItem").value<QQuickItem*>()->findChild<QObject*>(QStringLiteral("passwordAgain"));
    CHECK(typed != nullptr && again != nullptr);
    CHECK(!password->property("ready").toBool());
    CHECK(typed->setProperty("text", QStringLiteral("one")) && again->setProperty("text", QStringLiteral("two")));
    CHECK(!password->property("ready").toBool());
    QTest::qWait(kSettleMs);
    shoot(window, QStringLiteral("password-differs"));
    CHECK(again->setProperty("text", QStringLiteral("one")) && password->property("ready").toBool());
    CHECK(QMetaObject::invokeMethod(password, "accept"));
    CHECK(password->property("given").toString() == QStringLiteral("one"));
    CHECK(typed->property("text").toString().isEmpty() && again->property("text").toString().isEmpty());

    QObject* const operations = named("operations");
    CHECK(operations->setProperty("visible", true) && operations->setProperty("open", true));
    QTest::qWait(kSettleMs);
    auto* const panel = qobject_cast<QQuickItem*>(operations);
    CHECK(itemWith(panel, "text", QStringLiteral("Nothing running right now")) != nullptr);
    CHECK(QMetaObject::invokeMethod(window, "startOperation"));
    QTest::qWait(kSettleMs);
    CHECK(itemWith(panel, "text", QStringLiteral("Nothing running right now")) == nullptr);
    shoot(window, QStringLiteral("operations"));

    // Qt drops the window's pointer grabs before the popups inside it.
    for (const char* const name : kPopups) {
        delete named(name);
    }
    std::printf("TestPagesUi: all checks passed\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
