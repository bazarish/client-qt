// Bazarish project (c) 2026
#include "TestUtil.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QVariantMap>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>
#include <cstdio>

namespace {

constexpr qint64 kSeedMs = 60 * 60 * 1000;
constexpr int kSettleMs = 300;

// Delegates have a visual parent only, so the item tree is walked instead of the object tree.
QList<QQuickItem*> descendants(QQuickItem* root)
{
    QList<QQuickItem*> found;
    for (QQuickItem* const child : root->childItems()) {
        found << child << descendants(child);
    }
    return found;
}

const QString kLongName
    = QStringLiteral("a-very-long-name-of-a-disc-image-that-would-push-the-buttons-out-of-the-row-if-it-were-not-cut.iso");

QList<QQuickItem*> shownButtons(QQuickItem* root, const QString& icon)
{
    QList<QQuickItem*> found;
    for (QQuickItem* const item : descendants(root)) {
        if (item->inherits("QQuickAbstractButton") && item->isVisible()
            && item->property("iconName").toString() == icon) {
            found << item;
        }
    }
    return found;
}

QQuickItem* buttonInRowOf(QQuickItem* root, const QString& name, const QString& icon)
{
    for (QQuickItem* const item : descendants(root)) {
        if (item->inherits("QQuickLabel") && item->property("text").toString() == name) {
            const QList<QQuickItem*> buttons = shownButtons(item->parentItem()->parentItem()->parentItem()->parentItem(), icon);
            CHECK(buttons.size() == 1);
            return buttons.first();
        }
    }
    CHECK(false);
    return nullptr;
}

void click(QQuickWindow* window, QQuickItem* item)
{
    const QPointF centre = item->mapToScene(QPointF(item->width() / 2, item->height() / 2));
    QTest::mouseClick(window, Qt::LeftButton, {}, centre.toPoint());
    QTest::qWait(kSettleMs);
}

// Pictures of each step land in BAZARISH_SHOT_DIR when it is set.
void shoot(QQuickWindow* window, const QString& name)
{
    const QString shots = qEnvironmentVariable("BAZARISH_SHOT_DIR");
    if (!shots.isEmpty()) {
        CHECK(window->grabWindow().save(shots + '/' + name + QStringLiteral(".png")));
    }
}

bool shows(QQuickItem* root, const char* property, const QString& text)
{
    const QList<QQuickItem*> items = descendants(root);
    return std::any_of(items.begin(), items.end(), [&](QQuickItem* const item) {
        return item->isVisible() && item->property(property).toString() == text;
    });
}

QStringList shownNames(QQuickItem* content)
{
    QStringList names;
    for (QQuickItem* const item : descendants(content)) {
        const QString text = item->property("text").toString();
        if (item->inherits("QQuickLabel") && item->isVisible()
            && (text.endsWith(QStringLiteral(".bin")) || text.endsWith(QStringLiteral(".iso")))) {
            names << text;
        }
    }
    return names;
}

QQuickItem* toggle(QQuickItem* content, const QString& icon)
{
    for (QQuickItem* const item : descendants(content)) {
        if (item->inherits("QQuickAbstractButton") && item->property("iconName").toString() == icon) {
            return item;
        }
    }
    CHECK(false);
    return nullptr;
}

QQuickItem* popupContent(QObject* popup)
{
    auto* const content = popup->property("contentItem").value<QQuickItem*>();
    CHECK(content != nullptr);
    return content;
}

}  // namespace

int main(int argc, char** argv)
try {
    QGuiApplication app(argc, argv);
    const QString qmlDir = QStringLiteral(BAZARISH_QML_DIR);
    const QString stubDir = QStringLiteral(BAZARISH_DOWNLOADS_STUBS);

    const QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString module = dir.filePath(QStringLiteral("Bazarish"));
    CHECK(QDir().mkpath(module));
    QString qmldir = QStringLiteral("module Bazarish\n");
    const QStringList stubs = QDir(stubDir).entryList({QStringLiteral("*.qml")});
    QStringList reals{QStringLiteral("DownloadsSheet.qml"), QStringLiteral("DownloadDetails.qml"),
        QStringLiteral("SeedTermButton.qml"),
        QStringLiteral("ForwardSheet.qml"),
        QStringLiteral("Theme.qml")};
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
        qmldir += (singleton ? QStringLiteral("singleton ") : QString()) + type
            + QStringLiteral(" 1.0 ") + name + '\n';
    }
    QFile qmldirFile(module + QStringLiteral("/qmldir"));
    CHECK(qmldirFile.open(QIODevice::WriteOnly));
    CHECK(qmldirFile.write(qmldir.toUtf8()) == qmldir.toUtf8().size());
    qmldirFile.close();

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(
        QStringLiteral("I2p"), QVariantMap{{QStringLiteral("transport"), QStringLiteral("embedded")}});
    engine.addImportPath(dir.path());
    engine.load(QUrl::fromLocalFile(dir.filePath(QStringLiteral("Scene.qml"))));
    CHECK(engine.rootObjects().size() == 1);
    auto* const window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    CHECK(window != nullptr);
    CHECK(QTest::qWaitForWindowExposed(window));
    QObject* const session = window->findChild<QObject*>(QStringLiteral("session"));
    QObject* const sheet = window->findChild<QObject*>(QStringLiteral("downloads"));
    CHECK(session != nullptr && sheet != nullptr);

    CHECK(QMetaObject::invokeMethod(sheet, "open"));
    QTest::qWait(kSettleMs);
    CHECK(session->property("watched").toList() == QVariantList{true});
    QQuickItem* const content = popupContent(sheet);
    shoot(window, QStringLiteral("1-list"));
    CHECK(shows(content, "text", QStringLiteral("514 KB/s, files: 1")));
    CHECK(shows(content, "text", QStringLiteral("96 KB/s, files: 1")));
    CHECK(shows(content, "text", QStringLiteral("14")) && shows(content, "text", QStringLiteral("8")));
    QStringList folderRows;
    for (QQuickItem* const item : descendants(content)) {
        if (item->inherits("QQuickLabel") && item->isVisible() && item->property("text").toString().endsWith(".iso")) {
            for (QQuickItem* const sibling : descendants(item->parentItem())) {
                if (sibling->isVisible() && sibling->property("name").toString() == QStringLiteral("folder")) {
                    folderRows << item->property("text").toString();
                }
            }
        }
    }
    CHECK(folderRows == QStringList{QStringLiteral("public.iso")});
    for (QQuickItem* const item : descendants(content)) {
        if (item->inherits("QQuickLabel") && item->property("text").toString() == kLongName) {
            CHECK(item->property("truncated").toBool());
        }
        if (item->inherits("QQuickLabel") && item->property("text").toString() == QStringLiteral("secret.bin")) {
            CHECK(!item->property("truncated").toBool());
        }
    }
    QQuickItem* const longTrash = buttonInRowOf(content, kLongName, QStringLiteral("trash"));
    QQuickItem* const shortTrash = buttonInRowOf(content, QStringLiteral("secret.bin"), QStringLiteral("trash"));
    CHECK(longTrash->mapToItem(content, QPointF(longTrash->width(), 0)).x() <= content->width());
    CHECK(qFuzzyCompare(longTrash->mapToItem(content, QPointF()).x(), shortTrash->mapToItem(content, QPointF()).x()));
    QQuickItem* const settling = buttonInRowOf(content, kLongName, QStringLiteral("signal"));
    CHECK(!settling->isEnabled());
    bool spinning = false;
    for (QQuickItem* const sibling : settling->parentItem()->childItems()) {
        spinning = spinning || (sibling != settling && sibling->isVisible());
    }
    CHECK(spinning);
    QStringList addItems;
    for (QObject* const candidate : sheet->findChildren<QObject*>()) {
        if (candidate->inherits("QQuickMenuItem")) {
            addItems << candidate->property("text").toString();
        }
    }
    CHECK(addItems.contains(QStringLiteral("Seed a folder...")));
    CHECK(shownNames(content)
        == (QStringList{QStringLiteral("secret.bin"), QStringLiteral("public.iso"), kLongName,
            QStringLiteral("moved.bin")}));
    click(window, toggle(content, QStringLiteral("lock")));
    CHECK(shownNames(content) == (QStringList{QStringLiteral("public.iso"), kLongName}));
    shoot(window, QStringLiteral("2-plain-only"));
    click(window, toggle(content, QStringLiteral("lock")));
    click(window, toggle(content, QStringLiteral("file")));
    CHECK(shownNames(content) == (QStringList{QStringLiteral("secret.bin"), QStringLiteral("moved.bin")}));
    click(window, toggle(content, QStringLiteral("file")));
    click(window, toggle(content, QStringLiteral("up")));
    CHECK(shownNames(content) == (QStringList{QStringLiteral("public.iso"), kLongName}));
    click(window, toggle(content, QStringLiteral("up")));
    click(window, toggle(content, QStringLiteral("down")));
    CHECK(shownNames(content) == (QStringList{QStringLiteral("secret.bin"), QStringLiteral("moved.bin")}));
    click(window, toggle(content, QStringLiteral("down")));
    QObject* search = nullptr;
    for (QQuickItem* const item : descendants(content)) {
        if (item->inherits("QQuickTextField") && item->isVisible()) {
            search = item;
            break;
        }
    }
    CHECK(search != nullptr && search->setProperty("text", QStringLiteral("ISO")));
    QTest::qWait(kSettleMs);
    CHECK(shownNames(content) == (QStringList{QStringLiteral("public.iso"), kLongName}));
    shoot(window, QStringLiteral("3-search"));
    CHECK(search->setProperty("text", QStringLiteral("nothing here")));
    QTest::qWait(kSettleMs);
    CHECK(shownNames(content).isEmpty());
    shoot(window, QStringLiteral("4-nothing"));
    CHECK(search->setProperty("text", QString()));
    QTest::qWait(kSettleMs);

    for (QQuickItem* const item : descendants(content)) {
        if (item->inherits("QQuickLabel") && item->isVisible() && item->property("text").toString() == "public.iso") {
            click(window, item);
            break;
        }
    }
    CHECK(shows(content, "title", QStringLiteral("Folder")));
    CHECK(shows(content, "text", QStringLiteral("disc/readme.txt")));
    CHECK(shows(content, "text", QStringLiteral("Copy magnet")) && shows(content, "text", QStringLiteral("Save .torrent")));
    CHECK(shownNames(content) == (QStringList{QStringLiteral("public.iso"), QStringLiteral("/tmp/public.iso")}));
    for (const char* const label : {"Download speed", "Upload speed", "Have the whole file", "Still downloading"}) {
        CHECK(shows(content, "text", QString::fromLatin1(label)));
    }
    shoot(window, QStringLiteral("6-details"));
    const auto buttonIn = [](QQuickItem* const root, const char* property, const QString& value) {
        for (QQuickItem* const item : descendants(root)) {
            if (item->inherits("QQuickAbstractButton") && item->isVisible()
                && item->property(property).toString() == value) {
                return item;
            }
        }
        return static_cast<QQuickItem*>(nullptr);
    };
    QQuickItem* const shareButton = buttonIn(content, "text", QStringLiteral("Share"));
    CHECK(shareButton != nullptr);
    click(window, shareButton);
    QObject* shareSheet = nullptr;
    for (QObject* const candidate : sheet->findChildren<QObject*>()) {
        if (candidate->inherits("QQuickPopup") && candidate->property("visible").toBool()
            && candidate->property("downloadId").toString() == QStringLiteral("d-plain")) {
            shareSheet = candidate;
        }
    }
    CHECK(shareSheet != nullptr);
    shoot(window, QStringLiteral("5-share"));
    CHECK(shows(popupContent(shareSheet), "title", QStringLiteral("Share")));
    QQuickItem* const back = buttonIn(popupContent(shareSheet), "iconName", QStringLiteral("back"));
    CHECK(back != nullptr);
    click(window, back);
    CHECK(!shareSheet->property("visible").toBool() && sheet->property("visible").toBool());
    CHECK(shows(content, "title", QStringLiteral("Folder")));
    click(window, shareButton);
    QStringList listed;
    QQuickItem* alice = nullptr;
    for (QQuickItem* const item : descendants(popupContent(shareSheet))) {
        if (item->inherits("QQuickItemDelegate") && item->isVisible()) {
            for (QQuickItem* const label : descendants(item)) {
                if (label->inherits("QQuickLabel")) {
                    listed << label->property("text").toString();
                }
            }
            alice = item;
        }
    }
    CHECK(listed == QStringList{QStringLiteral("Alice")});
    click(window, alice);
    CHECK(session->property("shared").toStringList()
        == (QStringList{QStringLiteral("d-plain"), QStringLiteral("fp-alice")}));
    CHECK(!shareSheet->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTest::qWait(kSettleMs);
    CHECK(sheet->property("visible").toBool());
    CHECK(shows(content, "title", QStringLiteral("Downloads")));
    CHECK(shownNames(content).size() == 4);

    QQuickItem* const term = buttonInRowOf(content, QStringLiteral("secret.bin"), QStringLiteral("infinity"));
    click(window, term);
    CHECK(session->property("forever").toStringList() == QStringList{QStringLiteral("d-enc:on")});
    click(window, buttonInRowOf(content, QStringLiteral("secret.bin"), QStringLiteral("blocked")));
    CHECK(session->property("paused").toStringList() == QStringList{QStringLiteral("d-enc")});
    click(window, buttonInRowOf(content, kLongName, QStringLiteral("trash")));
    CHECK(session->property("removed").toStringList() == QStringList{QStringLiteral("d-bad:app")});
    click(window, buttonInRowOf(content, QStringLiteral("public.iso"), QStringLiteral("trash")));
    shoot(window, QStringLiteral("7-delete"));
    QQuickItem* appOnly = nullptr;
    for (QQuickItem* const item : descendants(window->contentItem())) {
        if (item->inherits("QQuickAbstractButton") && item->isVisible()
            && item->property("text").toString() == QStringLiteral("In the app only")) {
            appOnly = item;
        }
    }
    CHECK(appOnly != nullptr);
    click(window, appOnly);
    CHECK(session->property("removed").toStringList()
        == (QStringList{QStringLiteral("d-bad:app"), QStringLiteral("d-plain:app")}));
    click(window, buttonInRowOf(content, QStringLiteral("moved.bin"), QStringLiteral("trash")));
    CHECK(session->property("removed").toStringList().last() == QStringLiteral("d-lost:app"));

    for (QObject* const candidate : sheet->findChildren<QObject*>()) {
        if (candidate->inherits("QQuickMenuItem") && candidate->property("text").toString() == "Seed a file...") {
            CHECK(QMetaObject::invokeMethod(candidate, "triggered"));
        }
    }
    QTest::qWait(kSettleMs);
    shoot(window, QStringLiteral("8-seed-kind"));
    QQuickItem* plainChoice = nullptr;
    QQuickItem* encryptedChoice = nullptr;
    for (QQuickItem* const item : descendants(window->contentItem())) {
        if (item->inherits("QQuickAbstractButton") && item->isVisible()) {
            if (item->property("text").toString() == QStringLiteral("Plain torrent")) {
                plainChoice = item;
            }
            if (item->property("text").toString() == QStringLiteral("Encrypted torrent")) {
                encryptedChoice = item;
            }
        }
    }
    CHECK(plainChoice != nullptr && encryptedChoice != nullptr);
    CHECK(encryptedChoice->property("positive").toBool() && !plainChoice->property("positive").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTest::qWait(kSettleMs);

    CHECK(QMetaObject::invokeMethod(shareSheet, "openForDownload", Q_ARG(QVariant, QStringLiteral("d-enc"))));
    QTest::qWait(kSettleMs);
    QQuickItem* const closeAll = buttonIn(popupContent(shareSheet), "iconName", QStringLiteral("close"));
    CHECK(closeAll != nullptr);
    click(window, closeAll);
    CHECK(!shareSheet->property("visible").toBool() && !sheet->property("visible").toBool());
    CHECK(QMetaObject::invokeMethod(sheet, "close"));
    QTest::qWait(kSettleMs);
    CHECK(session->property("watched").toList() == (QVariantList{true, false}));

    QObject* const appStub = engine.singletonInstance<QObject*>("Bazarish", "App");
    CHECK(appStub != nullptr);
    const QString updateName = QStringLiteral("bazarish_1.0.1.bin");
    QVariantMap update = session->property("downloads").toList().first().toMap();
    update.insert({{QStringLiteral("id"), QStringLiteral("update")}, {QStringLiteral("name"), updateName},
        {QStringLiteral("encrypted"), false}, {QStringLiteral("own"), false}, {QStringLiteral("folder"), false},
        {QStringLiteral("phase"), QStringLiteral("seeding")}, {QStringLiteral("progress"), 1},
        {QStringLiteral("lost"), QString()}, {QStringLiteral("forever"), false}, {QStringLiteral("addedAt"), 0},
        {QStringLiteral("seedUntil"), QDateTime::currentMSecsSinceEpoch() + kSeedMs}, {QStringLiteral("ready"), true}});
    CHECK(appStub->setProperty("updateDownload", update));
    CHECK(QMetaObject::invokeMethod(sheet, "open"));
    QTest::qWait(kSettleMs);
    CHECK(shownNames(content).first() == updateName);
    CHECK(shows(content, "text", QStringLiteral("Update")));
    CHECK(shownButtons(content, QStringLiteral("trash")).size() == shownNames(content).size() - 1);
    shoot(window, QStringLiteral("9-update"));
    const qsizetype total = session->property("downloads").toList().size();
    click(window, buttonIn(content, "text", QStringLiteral("Show on disk")));
    CHECK(appStub->property("updateUses").toInt() == 1);
    click(window, buttonInRowOf(content, updateName, QStringLiteral("blocked")));
    CHECK(appStub->property("updateStops").toInt() == 1);
    CHECK(!shownNames(content).contains(updateName) && shownNames(content).size() == total);
    CHECK(QMetaObject::invokeMethod(sheet, "close"));
    QTest::qWait(kSettleMs);

    CHECK(QMetaObject::invokeMethod(sheet, "open"));
    QTest::qWait(kSettleMs);
    sheet->setProperty("detailId", QStringLiteral("d-enc"));
    QTest::qWait(kSettleMs);
    shoot(window, QStringLiteral("9-chat-link"));
    QQuickItem* chatLink = nullptr;
    for (QQuickItem* const item : descendants(popupContent(sheet))) {
        if (item->inherits("QQuickLabel") && item->isVisible() && item->property("text").toString() == QStringLiteral("Alice")) {
            chatLink = item;
        }
    }
    CHECK(chatLink != nullptr);
    click(window, chatLink);
    CHECK(session->property("opened").toString() == QStringLiteral("fp-alice"));
    CHECK(!sheet->property("visible").toBool());
    // Qt 6.8.2: a clicked layered item outliving its window's delivery agent reads freed memory.
    qDeleteAll(window->contentItem()->childItems());
    std::fprintf(stderr, "TestDownloadsUi passed\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
