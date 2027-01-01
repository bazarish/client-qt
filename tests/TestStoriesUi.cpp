// Bazarish project (c) 2026
#include "TestUtil.hpp"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>
#include <QWheelEvent>

#include <algorithm>
#include <array>
#include <cstdio>

namespace {

constexpr int kSettleMs = 400;
constexpr qreal kLinkInset = 20;
constexpr qreal kLastLineShare = 0.75;
constexpr int kPictureEdge = 64;
constexpr int kWide = 1280;
constexpr int kNarrow = 720;
constexpr double kDoubleZoom = 2.0;
constexpr qreal kStoryCell = 68;
constexpr int kLoadMs = 10000;
constexpr int kTrimFromMs = 1500;
constexpr int kTrimLengthMs = 1500;
constexpr int kDragSteps = 10;
// QQuickImage::Status
constexpr int kImageReady = 1;
constexpr int kDragStepMs = 20;
constexpr int kFoldSampleMs = 60;
constexpr qreal kTrimHandle = 14;
constexpr qreal kFingerMiss = 12;
constexpr qreal kTrimDrag = 80;
constexpr int kKeyboard = 300;
constexpr double kPlateAlpha = 0.5;
constexpr int kNameFont = 10;
constexpr qreal kShortPull = 40;
constexpr qreal kLongPull = 240;
constexpr int kManyAuthors = 15;
constexpr int kStripDrag = 200;
constexpr int kUnread = 12;
constexpr std::array kNarrowLists{213, 243, 299};
constexpr qreal kHeaderNameReach = 64;
constexpr qreal kHeaderEdge = 12;
constexpr int kWheelNotch = 120;

QList<QQuickItem*> descendants(QQuickItem* root)
{
    QList<QQuickItem*> found;
    for (QQuickItem* const child : root->childItems()) {
        found << child << descendants(child);
    }
    return found;
}

bool isA(const QObject* object, const char* type)
{
    return QString::fromLatin1(object->metaObject()->className()).startsWith(QLatin1String(type));
}

QObject* findTyped(QObject* root, const char* type)
{
    for (QObject* const child : root->findChildren<QObject*>()) {
        if (isA(child, type)) {
            return child;
        }
    }
    CHECK(false);
    return nullptr;
}

QQuickItem* findItemTyped(QQuickItem* root, const char* type)
{
    for (QQuickItem* const item : descendants(root)) {
        if (isA(item, type)) {
            return item;
        }
    }
    CHECK(false);
    return nullptr;
}

QQuickItem* shownWithText(QQuickItem* root, const QString& text)
{
    for (QQuickItem* const item : descendants(root)) {
        if (item->isVisible() && item->property("text").toString() == text) {
            return item;
        }
    }
    return nullptr;
}

QQuickItem* buttonWithIcon(QQuickItem* root, const QString& icon)
{
    for (QQuickItem* const item : descendants(root)) {
        if (item->inherits("QQuickAbstractButton") && item->isVisible()
            && item->property("iconName").toString() == icon) {
            return item;
        }
    }
    return nullptr;
}

void clickAt(QQuickWindow* window, const QPointF& point)
{
    QTest::mouseClick(window, Qt::LeftButton, {}, point.toPoint());
    QTest::qWait(kSettleMs);
}

void click(QQuickWindow* window, QQuickItem* item)
{
    CHECK(item != nullptr);
    clickAt(window, item->mapToScene(QPointF(item->width() / 2, item->height() / 2)));
}

void touchDrag(QQuickWindow* window, QPointingDevice* device, const QPointF& from, const QPointF& to)
{
    QTest::touchEvent(window, device).press(0, from.toPoint(), window);
    for (int step = 1; step <= kDragSteps; ++step) {
        QTest::touchEvent(window, device).move(0, (from + (to - from) * step / kDragSteps).toPoint(), window);
        QTest::qWait(kDragStepMs);
    }
    QTest::touchEvent(window, device).release(0, to.toPoint(), window);
    QTest::qWait(kSettleMs);
}

void mouseDrag(QQuickWindow* window, const QPointF& from, const QPointF& to)
{
    QTest::mousePress(window, Qt::LeftButton, {}, from.toPoint());
    for (int step = 1; step <= kDragSteps; ++step) {
        QTest::mouseMove(window, (from + (to - from) * step / kDragSteps).toPoint());
        QTest::qWait(kDragStepMs);
    }
    QTest::mouseRelease(window, Qt::LeftButton, {}, to.toPoint());
    QTest::qWait(kSettleMs);
}

void shoot(QQuickWindow* window, const QString& name)
{
    const QString shots = qEnvironmentVariable("BAZARISH_SHOT_DIR");
    if (!shots.isEmpty()) {
        CHECK(window->grabWindow().save(shots + '/' + name + QStringLiteral(".png")));
    }
}

void writePicture(const QString& path, const int width, const int height, const QColor& colour)
{
    QImage image(width, height, QImage::Format_RGB32);
    image.fill(colour);
    QPainter painter(&image);
    painter.setPen(QPen(Qt::white, kPictureEdge / 4));
    painter.drawEllipse(QRect(width / 4, height / 4, width / 2, height / 2));
    painter.end();
    CHECK(image.save(path));
}

QQuickItem* popupContent(QObject* popup)
{
    auto* const content = popup->property("contentItem").value<QQuickItem*>();
    CHECK(content != nullptr);
    return content;
}

QStringList list(QObject* session, const char* name)
{
    return session->property(name).toStringList();
}

}  // namespace

int main(int argc, char** argv)
try {
    QGuiApplication app(argc, argv);
    const QString qmlDir = QStringLiteral(BAZARISH_QML_DIR);
    const QString stubDir = QStringLiteral(BAZARISH_STORIES_STUBS);

    const QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString module = dir.filePath(QStringLiteral("Bazarish"));
    CHECK(QDir().mkpath(module));
    CHECK(QDir().mkpath(dir.filePath(QStringLiteral("pics"))));
    writePicture(dir.filePath(QStringLiteral("pics/wide.png")), kWide, kNarrow, QColor(0x2e, 0x7d, 0x6b));
    writePicture(dir.filePath(QStringLiteral("pics/tall.png")), kNarrow, kWide, QColor(0xb0, 0x4a, 0x5a));
    writePicture(dir.filePath(QStringLiteral("pics/poster.png")), kWide, kNarrow, QColor(0x3a, 0x3f, 0x6e));

    QString qmldir = QStringLiteral("module Bazarish\n");
    const QStringList stubs = QDir(stubDir).entryList({QStringLiteral("*.qml")});
    QStringList reals{QStringLiteral("ChatList.qml"), QStringLiteral("StoryStrip.qml"),
        QStringLiteral("StoryViewer.qml"), QStringLiteral("StoryComposer.qml"), QStringLiteral("StoryAudienceWindow.qml"),
        QStringLiteral("StoryTrimBar.qml"), QStringLiteral("Theme.qml"),
        QStringLiteral("ImageViewer.qml"), QStringLiteral("ReactionPicker.qml"), QStringLiteral("EmojiPicker.qml")};
    for (const QString& name : QDir(qmlDir + QStringLiteral("/components")).entryList({QStringLiteral("*.qml")})) {
        reals << QStringLiteral("components/") + name;
    }
    CHECK(QFile::copy(qmlDir + QStringLiteral("/Stories.js"), module + QStringLiteral("/Stories.js")));
    CHECK(QFile::copy(qmlDir + QStringLiteral("/Placement.js"), module + QStringLiteral("/Placement.js")));
    CHECK(QFile::copy(qmlDir + QStringLiteral("/Emoji.js"), module + QStringLiteral("/Emoji.js")));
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
        const bool singleton = type == QStringLiteral("App") || type == QStringLiteral("Tr")
            || type == QStringLiteral("TextSelection");
        qmldir += (singleton ? QStringLiteral("singleton ") : QString()) + type
            + QStringLiteral(" 1.0 ") + name + '\n';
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
    QTest::qWait(kSettleMs);
    QObject* const session = window->findChild<QObject*>(QStringLiteral("session"));
    CHECK(session != nullptr);
    QObject* const appStub = engine.singletonInstance<QObject*>("Bazarish", "App");
    CHECK(appStub != nullptr);
    QObject* const viewer = findTyped(window, "StoryViewer");
    QObject* const composer = findTyped(window, "StoryComposer");
    QQuickItem* const strip = findItemTyped(window->contentItem(), "StoryStrip");

    QObject* const chats = window->findChild<QObject*>(QStringLiteral("chats"));
    CHECK(chats != nullptr);
    CHECK(chats->property("storiesOpen").toBool());
    std::printf("TestStoriesUi: the stories are open at the start\n");
    shoot(window, QStringLiteral("1-list"));
    {
        auto* const link = window->findChild<QQuickItem*>(QStringLiteral("globalSearch"));
        auto* const chatPane = qobject_cast<QQuickItem*>(chats);
        CHECK(link != nullptr && chatPane != nullptr);
        CHECK(!link->isVisible());
        QQuickItem* const search = findItemTyped(chatPane, "TextField");
        click(window, search);
        CHECK(search->hasActiveFocus());
        CHECK(link->isVisible());
        shoot(window, QStringLiteral("1a-search-focused"));
        click(window, link);
        CHECK(search->setProperty("text", QStringLiteral(" tea ")));
        QTest::qWait(kSettleMs);
        click(window, link);
        CHECK(chats->property("globalSearches").toStringList() == (QStringList{QString(), QStringLiteral("tea")}));
        CHECK(QMetaObject::invokeMethod(search, "clear"));
        search->setFocus(false);
        QTest::qWait(kSettleMs);
        CHECK(!link->isVisible());
    }
    QQuickItem* fold = nullptr;
    for (QQuickItem* const item : descendants(window->contentItem())) {
        if (item->objectName() == QStringLiteral("storyFold")) {
            fold = item;
        }
    }
    CHECK(fold != nullptr);
    QTest::qWait(kSettleMs);
    const qreal foldOpen = fold->height();
    CHECK(foldOpen > 0);
    {
        QPointingDevice* const pullFinger = QTest::createTouchDevice();
        const QPointF from(window->width() / 2.0, window->height() / 2.0);
        qreal heightAtClose = -1;
        bool closed = false;
        QTest::touchEvent(window, pullFinger).press(0, from.toPoint(), window);
        for (int step = 1; step <= kDragSteps; ++step) {
            QTest::touchEvent(window, pullFinger).move(0, (from - QPointF(0, kTrimDrag * step / kDragSteps)).toPoint(), window);
            QTest::qWait(kDragStepMs / 2);
            if (!closed && !chats->property("storiesOpen").toBool()) {
                closed = true;
                QTest::qWait(kFoldSampleMs);
                heightAtClose = fold->height();
            }
        }
        QTest::touchEvent(window, pullFinger).release(0, (from - QPointF(0, kTrimDrag)).toPoint(), window);
        CHECK(heightAtClose > 0 && heightAtClose < foldOpen);
        CHECK(QTest::qWaitFor([fold]() { return !fold->isVisible(); }, kLoadMs));
    }
    CHECK(QMetaObject::invokeMethod(chats, "setStoriesOpen", Q_ARG(QVariant, true)));
    QTest::qWait(kSettleMs);
    CHECK(fold->height() == foldOpen);
    const QQuickItem* const mine = shownWithText(strip, QStringLiteral("Me"));
    QQuickItem* const bob = shownWithText(strip, QStringLiteral("Bob"));
    QQuickItem* const carol = shownWithText(strip, QStringLiteral("Carol"));
    CHECK(mine != nullptr && bob != nullptr && carol != nullptr);
    CHECK(mine->mapToScene({}).x() < bob->mapToScene({}).x());
    CHECK(bob->mapToScene({}).x() < carol->mapToScene({}).x());
    CHECK(shownWithText(strip, QStringLiteral("Dan")) == nullptr);
    QQuickItem* const publish = shownWithText(strip, QStringLiteral("Publish"));
    CHECK(publish != nullptr);
    for (QQuickItem* const name : {publish, bob, carol}) {
        CHECK(!name->property("truncated").toBool());
        CHECK(name->property("font").value<QFont>().pixelSize() == kNameFont);
    }
    QList<int> rings;
    for (QQuickItem* const item : descendants(strip)) {
        if (isA(item, "StoryRing") && item->isVisible()) {
            rings << item->property("count").toInt();
        }
    }
    CHECK((rings == QList<int>{2, 3, 1}));

    click(window, bob);
    CHECK(viewer->property("opened").toBool());
    CHECK(viewer->property("story").toMap().value(QStringLiteral("id")).toString() == QStringLiteral("b2"));
    CHECK(list(session, "opened") == QStringList{QStringLiteral("b2")});
    shoot(window, QStringLiteral("2-viewer-photo"));

    QQuickItem* const viewed = popupContent(viewer);
    QQuickItem* caption = nullptr;
    for (QQuickItem* const item : descendants(viewed)) {
        if (item->isVisible() && item->property("text").toString().contains(QStringLiteral("<a href="))) {
            caption = item;
        }
    }
    CHECK(caption != nullptr);
    QTest::mouseClick(window, Qt::LeftButton, {}, caption->mapToScene(QPointF(kLinkInset, caption->height() * kLastLineShare)).toPoint());
    QObject* const linkWarning = findTyped(window, "LinkWarningDialog");
    CHECK(QTest::qWaitFor([linkWarning]() { return linkWarning->property("opened").toBool(); }, kLoadMs));
    CHECK(linkWarning->property("address").toString() == QStringLiteral("https://example.org/plovdiv"));
    CHECK(viewer->property("paused").toBool());
    shoot(window, QStringLiteral("2b-viewer-link-warning"));
    CHECK(QMetaObject::invokeMethod(linkWarning, "close"));
    CHECK(QTest::qWaitFor([viewer]() { return !viewer->property("paused").toBool(); }, kLoadMs));
    CHECK(appStub->setProperty("uiLocked", true));
    CHECK(viewer->property("paused").toBool());
    CHECK(appStub->setProperty("uiLocked", false) && !viewer->property("paused").toBool());
    CHECK(appStub->setProperty("inFront", false));
    CHECK(viewer->property("paused").toBool());
    CHECK(appStub->setProperty("inFront", true) && !viewer->property("paused").toBool());
    QQuickItem* const closeButton = buttonWithIcon(viewed, QStringLiteral("close"));
    CHECK(closeButton != nullptr);
    const auto plate = [closeButton]() {
        return closeButton->property("background").value<QQuickItem*>()->property("color").value<QColor>();
    };
    const QColor rest = plate();
    CHECK(rest.lightness() == 0 && rest.alphaF() > kPlateAlpha);
    QTest::mouseMove(window, closeButton->mapToScene(QPointF(closeButton->width() / 2, closeButton->height() / 2)).toPoint());
    QTest::qWait(kSettleMs);
    const QColor hover = plate();
    CHECK(hover.lightness() == 0 && hover.alphaF() > rest.alphaF());
    shoot(window, QStringLiteral("2a-viewer-hover"));
    QObject* const picker = findTyped(window, "ReactionPicker");
    click(window, buttonWithIcon(viewed, QStringLiteral("smile")));
    CHECK(picker->property("opened").toBool());
    CHECK(viewer->property("paused").toBool());
    shoot(window, QStringLiteral("3-reactions"));
    click(window, shownWithText(popupContent(picker), QString::fromUtf8("\xe2\x9d\xa4\xef\xb8\x8f")));
    CHECK(list(session, "reacted") == QStringList{QString::fromUtf8("b2:\xe2\x9d\xa4\xef\xb8\x8f")});
    CHECK(!picker->property("opened").toBool());
    CHECK(window->property("toasts").toStringList()
        == QStringList{QStringLiteral("Reaction sent: ") + QString::fromUtf8("\xe2\x9d\xa4\xef\xb8\x8f")});
    CHECK(QMetaObject::invokeMethod(window, "clearToasts"));

    QQuickItem* field = nullptr;
    for (QQuickItem* const item : descendants(viewed)) {
        if (item->inherits("QQuickTextField") && item->isVisible()) {
            field = item;
        }
    }
    CHECK(field != nullptr);
    click(window, field);
    CHECK(field->setProperty("text", QStringLiteral("Nice view")));
    QTest::qWait(kSettleMs);
    CHECK(viewer->property("paused").toBool());
    CHECK(appStub->setProperty("keyboardInset", kKeyboard));
    QTest::qWait(kSettleMs);
    CHECK(field->mapToScene(QPointF(0, field->height())).y() <= window->height() - kKeyboard);
    shoot(window, QStringLiteral("4-reply"));
    CHECK(appStub->setProperty("keyboardInset", 0));
    QTest::keyClick(window, Qt::Key_Return);
    QTest::qWait(kSettleMs);
    CHECK(list(session, "replies") == QStringList{QStringLiteral("b2:Nice view")});
    CHECK(window->property("toasts").toStringList() == QStringList{QStringLiteral("Reply sent")});

    clickAt(window, QPointF(window->width() * 0.85, window->height() / 2.0));
    CHECK(viewer->property("story").toMap().value(QStringLiteral("id")).toString() == QStringLiteral("b3"));
    CHECK(!viewer->property("whole").toBool());
    CHECK(list(session, "opened") == QStringList{QStringLiteral("b2")});
    shoot(window, QStringLiteral("5-video-not-fetched"));
    click(window, buttonWithIcon(viewed, QStringLiteral("down")));
    CHECK(list(session, "fetched") == QStringList{QStringLiteral("b3")});

    clickAt(window, QPointF(window->width() * 0.1, window->height() / 2.0));
    CHECK(viewer->property("story").toMap().value(QStringLiteral("id")).toString() == QStringLiteral("b2"));
    clickAt(window, QPointF(window->width() * 0.1, window->height() / 2.0));
    CHECK(viewer->property("story").toMap().value(QStringLiteral("id")).toString() == QStringLiteral("b1"));
    clickAt(window, QPointF(window->width() * 0.1, window->height() / 2.0));
    CHECK(viewer->property("groupIndex").toInt() == 0);
    CHECK(viewer->property("story").toMap().value(QStringLiteral("mine")).toBool());
    shoot(window, QStringLiteral("6-own"));

    click(window, shownWithText(viewed, QStringLiteral("Seen by 2")));
    CHECK(shownWithText(viewed, QStringLiteral("Carol")) != nullptr);
    shoot(window, QStringLiteral("7-viewers"));
    click(window, shownWithText(viewed, QStringLiteral("Seen by 2")));
    click(window, buttonWithIcon(viewed, QStringLiteral("more")));
    shoot(window, QStringLiteral("8-own-menu"));
    CHECK(viewer->property("paused").toBool());
    QQuickItem* const deleteItem = shownWithText(window->contentItem(), QStringLiteral("Delete"));
    CHECK(deleteItem != nullptr);
    CHECK(deleteItem->mapToScene({}).x() > window->width() / 2.0);
    CHECK(findTyped(viewer, "ContextMenu")->property("fill").value<QColor>() == QColor(Qt::white));
    click(window, deleteItem);
    CHECK(list(session, "deleted").isEmpty());
    QObject* const confirm = findTyped(window, "BotConfirm");
    CHECK(confirm->property("opened").toBool() && viewer->property("paused").toBool());
    shoot(window, QStringLiteral("8a-own-delete"));
    CHECK(QMetaObject::invokeMethod(confirm, "accept"));
    QTest::qWait(kSettleMs);
    CHECK(list(session, "deleted") == QStringList{QStringLiteral("m1")});

    clickAt(window, QPointF(window->width() * 0.85, window->height() / 2.0));
    CHECK(viewer->property("story").toMap().value(QStringLiteral("id")).toString() == QStringLiteral("m2"));
    CHECK(buttonWithIcon(viewed, QStringLiteral("down")) == nullptr);
    shoot(window, QStringLiteral("9-own-publishing"));
    {
        QPointingDevice* const finger = QTest::createTouchDevice();
        const QPointF from(window->width() / 2.0, window->height() / 2.0);
        QTest::touchEvent(window, finger).press(0, from.toPoint(), window);
        for (int step = 1; step <= kDragSteps; ++step) {
            QTest::touchEvent(window, finger).move(0, (from + QPointF(0, kShortPull * step / kDragSteps)).toPoint(), window);
            QTest::qWait(kDragStepMs);
        }
        CHECK(viewer->property("y").toReal() > 0);
        CHECK(viewer->property("paused").toBool());
        QTest::touchEvent(window, finger).release(0, (from + QPointF(0, kShortPull)).toPoint(), window);
        QTest::qWait(kSettleMs);
        CHECK(viewer->property("opened").toBool());
        CHECK(viewer->property("y").toReal() == 0);
        CHECK(!viewer->property("paused").toBool());
        touchDrag(window, finger, from, from + QPointF(0, kLongPull));
        CHECK(!viewer->property("opened").toBool());
    }

    CHECK(QMetaObject::invokeMethod(chats, "showStory", Q_ARG(QVariant, QStringLiteral("c1"))));
    QTest::qWait(kSettleMs);
    CHECK(viewer->property("opened").toBool());
    CHECK(viewer->property("story").toMap().value(QStringLiteral("id")).toString() == QStringLiteral("c1"));
    CHECK(QMetaObject::invokeMethod(viewer, "close"));
    QTest::qWait(kSettleMs);
    CHECK(QMetaObject::invokeMethod(chats, "showStory", Q_ARG(QVariant, QStringLiteral("gone"))));
    QTest::qWait(kSettleMs);
    CHECK(!viewer->property("opened").toBool());
    CHECK(window->property("toasts").toStringList().last() == QStringLiteral("Story unavailable"));

    CHECK(appStub->property("picks").toInt() == 0);
    QQuickItem* const me = shownWithText(strip, QStringLiteral("Me"));
    CHECK(me != nullptr);
    clickAt(window, me->mapToScene(QPointF(me->width() / 2 - kStoryCell, -me->height())));
    CHECK(appStub->property("picks").toInt() == 1);
    CHECK(!viewer->property("opened").toBool());
    click(window, me);
    CHECK(viewer->property("opened").toBool());
    CHECK(QMetaObject::invokeMethod(viewer, "close"));
    QTest::qWait(kSettleMs);

    const QString photo = QUrl::fromLocalFile(dir.filePath(QStringLiteral("pics/tall.png"))).toString();
    CHECK(QMetaObject::invokeMethod(appStub, "storyMediaPicked", Q_ARG(QString, photo), Q_ARG(QString, photo)));
    QTest::qWait(kSettleMs);
    CHECK(composer->property("opened").toBool());
    CHECK(composer->property("only").toBool());
    CHECK(composer->property("step").toInt() == 0);
    shoot(window, QStringLiteral("10-composer-media"));
    QQuickItem* const composed = popupContent(composer);
    click(window, shownWithText(composed, QStringLiteral("Next")));
    CHECK(composer->property("step").toInt() == 1);
    click(window, shownWithText(composed, QStringLiteral("2 days")));
    shoot(window, QStringLiteral("11-composer-details"));
    click(window, shownWithText(composed, QStringLiteral("Contacts")));
    QObject* const audience = findTyped(window, "StoryAudienceWindow");
    CHECK(audience->property("opened").toBool());
    click(window, shownWithText(popupContent(audience), QStringLiteral("Dan")));
    shoot(window, QStringLiteral("12-composer-audience"));
    CHECK(QMetaObject::invokeMethod(audience, "close"));
    QTest::qWait(kSettleMs);
    click(window, shownWithText(composed, QStringLiteral("Publish")));
    CHECK(!composer->property("opened").toBool());
    CHECK(list(session, "published")
        == QStringList{photo + QStringLiteral("||2|true|fp-carol,fp-dan|0.000,0.000,1.000,1.000")});

    const QString picked = QStringLiteral("content://media/picker/0/1");
    const int dropsBefore = appStub->property("storyDrops").toInt();
    CHECK(QMetaObject::invokeMethod(appStub, "storyMediaPicked", Q_ARG(QString, picked), Q_ARG(QString, photo)));
    QTest::qWait(kSettleMs);
    QObject* const preview = composed->findChild<QObject*>(QStringLiteral("storyPicture"));
    CHECK(preview != nullptr && preview->property("status").toInt() == kImageReady);
    click(window, shownWithText(composed, QStringLiteral("Next")));
    click(window, shownWithText(composed, QStringLiteral("Publish")));
    CHECK(list(session, "published").last().startsWith(picked + QStringLiteral("|")));
    CHECK(appStub->property("storyDrops").toInt() == dropsBefore + 1);
    CHECK(preview->property("source").toUrl().isEmpty());
    CHECK(list(session, "published").size() == 2);

    const QString widePhoto = QUrl::fromLocalFile(dir.filePath(QStringLiteral("pics/wide.png"))).toString();
    CHECK(QMetaObject::invokeMethod(appStub, "storyMediaPicked", Q_ARG(QString, widePhoto), Q_ARG(QString, widePhoto)));
    QTest::qWait(kSettleMs);
    CHECK(QMetaObject::invokeMethod(composer, "zoomCentred", Q_ARG(QVariant, kDoubleZoom)));
    QTest::qWait(kSettleMs);
    shoot(window, QStringLiteral("13-composer-zoomed"));
    click(window, shownWithText(composed, QStringLiteral("Next")));
    click(window, shownWithText(composed, QStringLiteral("Publish")));
    CHECK(list(session, "published").size() == 3);
    CHECK(list(session, "published").last()
        == widePhoto + QStringLiteral("||1|true|fp-carol|0.421,0.250,0.158,0.500"));

    session->setProperty("canPublishStory", false);
    const QString missingClip = QStringLiteral("file:///tmp/clip.mp4");
    CHECK(QMetaObject::invokeMethod(appStub, "storyMediaPicked", Q_ARG(QString, missingClip), Q_ARG(QString, missingClip)));
    QTest::qWait(kSettleMs);
    CHECK(shownWithText(popupContent(composer), QStringLiteral("At most 24 stories at a time, delete one to publish")) != nullptr);
    CHECK(shownWithText(popupContent(composer), QStringLiteral("A video story needs a seeder")) != nullptr);
    shoot(window, QStringLiteral("14-composer-refused"));
    CHECK(QMetaObject::invokeMethod(composer, "close"));
    QTest::qWait(kSettleMs);

    const QString clipPath = dir.filePath(QStringLiteral("pics/clip.mp4"));
    CHECK(QFile::copy(QStringLiteral(BAZARISH_TEST_DATA) + QStringLiteral("/turned.mkv"), clipPath));
    session->setProperty("canPublishStory", true);
    session->setProperty("storySeederReady", true);
    const QString clip = QUrl::fromLocalFile(clipPath).toString();
    CHECK(QMetaObject::invokeMethod(appStub, "storyMediaPicked", Q_ARG(QString, clip), Q_ARG(QString, clip)));
    QQuickItem* const trim = findItemTyped(popupContent(composer), "StoryTrimBar");
    CHECK(QTest::qWaitFor([trim]() { return trim->property("duration").toDouble() > 0; }, kLoadMs));
    const double duration = trim->property("duration").toDouble();
    CHECK(trim->property("to").toDouble() == duration);
    QTest::qWait(kSettleMs);
    QQuickItem* const track = trim->childItems().first();
    QPointingDevice* const finger = QTest::createTouchDevice();
    const qreal middle = track->height() / 2;
    const QPointF startGrab = track->mapToScene(QPointF(kTrimHandle / 2 + kFingerMiss, middle));
    touchDrag(window, finger, startGrab, startGrab + QPointF(kTrimDrag, 0));
    const double movedFrom = trim->property("from").toDouble();
    CHECK(movedFrom > 0);
    CHECK(trim->property("to").toDouble() == duration);
    const QPointF endGrab = track->mapToScene(QPointF(track->width() - kTrimHandle / 2 - kFingerMiss, middle));
    touchDrag(window, finger, endGrab, endGrab - QPointF(kTrimDrag, 0));
    const double movedTo = trim->property("to").toDouble();
    CHECK(movedTo < duration);
    CHECK(trim->property("from").toDouble() == movedFrom);
    const QPointF centre = track->mapToScene(QPointF(track->width() / 2, middle));
    touchDrag(window, finger, centre, centre + QPointF(kTrimDrag / 2, 0));
    CHECK(trim->property("from").toDouble() > movedFrom);
    CHECK(std::abs((trim->property("to").toDouble() - trim->property("from").toDouble()) - (movedTo - movedFrom)) < 1);
    shoot(window, QStringLiteral("15a-composer-trimmed-by-touch"));
    CHECK(QMetaObject::invokeMethod(trim, "moveStart", Q_ARG(QVariant, kTrimFromMs)));
    CHECK(QMetaObject::invokeMethod(trim, "moveEnd", Q_ARG(QVariant, kTrimFromMs + kTrimLengthMs)));
    QTest::qWait(kSettleMs);
    shoot(window, QStringLiteral("15-composer-video"));
    click(window, shownWithText(composed, QStringLiteral("Next")));
    click(window, shownWithText(composed, QStringLiteral("Publish")));
    CHECK(list(session, "published").last()
        == clip + QStringLiteral("||1|true|fp-carol|") + QString::number(kTrimFromMs) + QLatin1Char('+')
            + QString::number(kTrimLengthMs));

    QObject* const pictures = findTyped(window, "ImageViewer");
    CHECK(appStub->setProperty("mobile", false));
    const QString wide = QUrl::fromLocalFile(dir.filePath(QStringLiteral("pics/wide.png"))).toString();
    CHECK(QMetaObject::invokeMethod(pictures, "show", Q_ARG(QVariant, wide), Q_ARG(QVariant, QStringLiteral("p2")),
        Q_ARG(QVariant, QStringLiteral("p2.png"))));
    QTest::qWait(kSettleMs);
    QQuickItem* const shown = popupContent(pictures);
    const auto pageButton = [shown](const char* name) {
        QQuickItem* const button = shown->findChild<QQuickItem*>(QString::fromLatin1(name));
        CHECK(button != nullptr);
        return button;
    };
    CHECK(pageButton("previousPicture")->isVisible() && pageButton("nextPicture")->isVisible());
    shoot(window, QStringLiteral("16-pictures"));
    {
        auto* const view = shown->findChild<QQuickItem*>(QStringLiteral("pictureView"));
        CHECK(view != nullptr);
        const QPointF spot = view->mapToScene(QPointF(view->width() * 0.75, view->height() / 2));
        clickAt(window, spot);
        clickAt(window, view->mapToScene(QPointF(view->width() / 2, view->height() - 1)));
        CHECK(pictures->property("opened").toBool());
        CHECK(!view->property("zoomed").toBool());
        QTest::mouseDClick(window, Qt::LeftButton, {}, spot.toPoint());
        QTest::qWait(kSettleMs);
        CHECK(view->property("zoomed").toBool());
        CHECK(view->property("contentX").toReal() > view->width() / 2);
        shoot(window, QStringLiteral("16b-picture-zoomed"));
        QTest::mouseDClick(window, Qt::LeftButton, {}, spot.toPoint());
        QTest::qWait(kSettleMs);
        CHECK(!view->property("zoomed").toBool());
        CHECK(view->property("contentX").toReal() == 0 && view->property("contentY").toReal() == 0);
        CHECK(pictures->property("opened").toBool());
    }
    QTest::keyClick(window, Qt::Key_Right, Qt::ControlModifier);
    QTest::qWait(kSettleMs);
    CHECK(pictures->property("e2eId").toString() == QStringLiteral("p3"));
    CHECK(!pageButton("nextPicture")->isVisible());
    QTest::keyClick(window, Qt::Key_Left, Qt::ControlModifier);
    QTest::qWait(kSettleMs);
    CHECK(pictures->property("e2eId").toString() == QStringLiteral("p2"));
    click(window, pageButton("previousPicture"));
    CHECK(pictures->property("e2eId").toString() == QStringLiteral("p1"));
    CHECK(!pageButton("previousPicture")->isVisible());
    click(window, pageButton("savePicture"));
    CHECK(pictures->property("saved").toBool() && pictures->property("opened").toBool());
    shoot(window, QStringLiteral("16a-picture-saved"));
    click(window, pageButton("closePicture"));
    CHECK(QTest::qWaitFor([pictures]() { return !pictures->property("opened").toBool(); }, kLoadMs));
    QTest::qWait(kSettleMs);
    QVariantList crowd;
    for (int at = 0; at < kManyAuthors; ++at) {
        QVariant made;
        CHECK(QMetaObject::invokeMethod(window, "story", Q_RETURN_ARG(QVariant, made),
            Q_ARG(QVariant, QStringLiteral("s%1").arg(at)), Q_ARG(QVariant, QStringLiteral("fp-%1").arg(at)),
            Q_ARG(QVariant, false), Q_ARG(QVariant, at + 1), Q_ARG(QVariant, false), Q_ARG(QVariant, 0),
            Q_ARG(QVariant, false), Q_ARG(QVariant, QString())));
        crowd << made;
    }
    CHECK(session->setProperty("stories", crowd));
    QTest::qWait(kSettleMs);
    QQuickItem* row = nullptr;
    for (QQuickItem* const item : descendants(strip)) {
        if (item->inherits("QQuickListView")) {
            row = item;
        }
    }
    CHECK(row != nullptr);
    CHECK(row->property("contentWidth").toDouble() > row->width());
    CHECK(row->property("contentX").toDouble() <= 0);
    shoot(window, QStringLiteral("17-strip-many"));
    const QPointF stripMiddle = row->mapToScene(QPointF(row->width() / 2, row->height() / 2));
    touchDrag(window, finger, stripMiddle, stripMiddle - QPointF(kStripDrag, 0));
    const double swiped = row->property("contentX").toDouble();
    std::fprintf(stderr, "strip contentX after a swipe: %.1f\n", swiped);
    CHECK(swiped > 0);
    CHECK(QMetaObject::invokeMethod(row, "positionViewAtBeginning"));
    QTest::qWait(kSettleMs);
    const double atStart = row->property("contentX").toDouble();
    mouseDrag(window, stripMiddle, stripMiddle - QPointF(kStripDrag, 0));
    const double dragged = row->property("contentX").toDouble();
    std::fprintf(stderr, "strip contentX after a mouse drag: %.1f\n", dragged);
    CHECK(QMetaObject::invokeMethod(row, "positionViewAtBeginning"));
    QTest::qWait(kSettleMs);
    QWheelEvent wheel(stripMiddle, window->mapToGlobal(stripMiddle), {}, QPoint(0, -kWheelNotch * 3), Qt::NoButton,
        Qt::NoModifier, Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(window, &wheel);
    QTest::qWait(kSettleMs);
    const double wheeled = row->property("contentX").toDouble();
    std::fprintf(stderr, "strip contentX after a wheel: %.1f (start %.1f)\n", wheeled, atStart);
    shoot(window, QStringLiteral("18-strip-scrolled"));
    CHECK(dragged > atStart);
    CHECK(wheeled > atStart);

    const auto made = [window](const QString& id, const QString& author, const int hoursAgo, const bool seen) {
        QVariant story;
        CHECK(QMetaObject::invokeMethod(window, "story", Q_RETURN_ARG(QVariant, story), Q_ARG(QVariant, id),
            Q_ARG(QVariant, author), Q_ARG(QVariant, false), Q_ARG(QVariant, hoursAgo), Q_ARG(QVariant, false),
            Q_ARG(QVariant, 0), Q_ARG(QVariant, seen), Q_ARG(QVariant, QString())));
        return story;
    };
    const auto shownId = [viewer]() { return viewer->property("story").toMap().value(QStringLiteral("id")).toString(); };
    const auto stepOn = [viewer]() { CHECK(QMetaObject::invokeMethod(viewer, "step", Q_ARG(QVariant, 1))); };
    CHECK(session->setProperty("marksSeen", true));
    CHECK(session->setProperty("stories", QVariantList{made(QStringLiteral("b1"), QStringLiteral("fp-bob"), 5, true),
        made(QStringLiteral("b2"), QStringLiteral("fp-bob"), 1, false),
        made(QStringLiteral("c1"), QStringLiteral("fp-carol"), 2, false),
        made(QStringLiteral("d1"), QStringLiteral("fp-dan"), 3, false)}));
    QVariant found;
    CHECK(QMetaObject::invokeMethod(viewer, "showStory", Q_RETURN_ARG(QVariant, found), Q_ARG(QVariant, QStringLiteral("b2"))));
    CHECK(found.toBool());
    CHECK(shownId() == QStringLiteral("b2"));
    stepOn();
    CHECK(viewer->property("opened").toBool());
    CHECK(shownId() == QStringLiteral("c1"));
    QVariantList withoutCarol = session->property("stories").toList();
    withoutCarol.removeIf([](const QVariant& story) {
        return story.toMap().value(QStringLiteral("author")).toString() == QStringLiteral("fp-carol");
    });
    CHECK(session->setProperty("stories", withoutCarol));
    CHECK(viewer->property("opened").toBool());
    CHECK(shownId() == QStringLiteral("d1"));
    stepOn();
    CHECK(QTest::qWaitFor([viewer]() { return !viewer->property("opened").toBool(); }, kLoadMs));
    std::printf("TestStoriesUi: the viewer walks every author though one turns seen or goes away\n");

    const auto evenlySpaced = [&](const bool rightToLeft) {
        QVariantMap reacted = made(QStringLiteral("b1"), QStringLiteral("fp-bob"), 5, false).toMap();
        reacted[QStringLiteral("myReaction")] = QStringLiteral("nice");
        CHECK(session->setProperty("stories", QVariantList{reacted}));
        CHECK(QMetaObject::invokeMethod(viewer, "showStory", Q_RETURN_ARG(QVariant, found), Q_ARG(QVariant, QStringLiteral("b1"))));
        QTest::qWait(kSettleMs);
        shoot(window, rightToLeft ? QStringLiteral("18b-reaction-rtl") : QStringLiteral("18a-reaction"));
        const auto span = [](QQuickItem* const item) {
            return item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
        };
        const QRectF reply = span(field);
        const QRectF reaction = span(shownWithText(viewed, QStringLiteral("nice")));
        const QRectF smile = span(findItemTyped(buttonWithIcon(viewed, QStringLiteral("smile")), "Icon"));
        const qreal before = rightToLeft ? reply.left() - reaction.right() : reaction.left() - reply.right();
        const qreal after = rightToLeft ? reaction.left() - smile.right() : smile.left() - reaction.right();
        const qreal edge = rightToLeft ? smile.left() : window->width() - smile.right();
        std::printf("TestStoriesUi: around the reaction %.1f and %.1f, to the edge %.1f\n", before, after, edge);
        CHECK(qAbs(before - after) <= 1 && qAbs(after - edge) <= 1);
        CHECK(QMetaObject::invokeMethod(viewer, "close"));
        QTest::qWait(kSettleMs);
    };
    evenlySpaced(false);

    CHECK(window->setProperty("rightToLeft", true));
    QTest::qWait(kSettleMs);
    evenlySpaced(true);
    CHECK(session->setProperty("stories", QVariantList{made(QStringLiteral("b1"), QStringLiteral("fp-bob"), 5, false),
        made(QStringLiteral("b2"), QStringLiteral("fp-bob"), 1, false)}));
    CHECK(QMetaObject::invokeMethod(viewer, "showStory", Q_RETURN_ARG(QVariant, found), Q_ARG(QVariant, QStringLiteral("b1"))));
    QTest::qWait(kSettleMs);
    clickAt(window, QPointF(window->width() * 0.15, window->height() / 2.0));
    CHECK(shownId() == QStringLiteral("b2"));
    shoot(window, QStringLiteral("19-viewer-rtl"));
    clickAt(window, QPointF(window->width() * 0.9, window->height() / 2.0));
    CHECK(shownId() == QStringLiteral("b1"));
    CHECK(QMetaObject::invokeMethod(viewer, "close"));
    CHECK(QMetaObject::invokeMethod(pictures, "show", Q_ARG(QVariant, wide), Q_ARG(QVariant, QStringLiteral("p2")),
        Q_ARG(QVariant, QStringLiteral("p2.png"))));
    QTest::qWait(kSettleMs);
    CHECK(pageButton("nextPicture")->mapToScene({}).x() < window->width() / 2.0);
    shoot(window, QStringLiteral("20-pictures-rtl"));
    QTest::keyClick(window, Qt::Key_Left, Qt::ControlModifier);
    QTest::qWait(kSettleMs);
    CHECK(pictures->property("e2eId").toString() == QStringLiteral("p3"));
    CHECK(QMetaObject::invokeMethod(pictures, "close"));
    CHECK(window->setProperty("rightToLeft", false));
    std::printf("TestStoriesUi: right to left the viewers turn the other way\n");

    CHECK(session->setProperty("displayName", QStringLiteral("Konstantin Dmitrievich")));
    CHECK(appStub->setProperty("uiLockEnabled", true) && appStub->setProperty("unreadElsewhere", kUnread));
    auto* const menu = window->findChild<QQuickItem*>(QStringLiteral("menuButton"));
    CHECK(menu != nullptr);
    for (const int width : kNarrowLists) {
        CHECK(window->setProperty("chatsWidth", width));
        QTest::qWait(kSettleMs);
        CHECK(menu->isVisible() && menu->mapToScene(QPointF(menu->width(), 0)).x() <= width);
        shoot(window, QStringLiteral("21-list-%1").arg(width));
    }
    std::printf("TestStoriesUi: the menu button stays in a narrow list\n");
    CHECK(session->setProperty("displayName", QStringLiteral("weepee")));
    CHECK(appStub->setProperty("uiLockEnabled", false) && appStub->setProperty("unreadElsewhere", 0));
    auto* const name = window->findChild<QQuickItem*>(QStringLiteral("accountName"));
    CHECK(name != nullptr);
    auto* const downloads = window->findChild<QQuickItem*>(QStringLiteral("downloadsButton"));
    CHECK(downloads != nullptr);
    CHECK(window->setProperty("chatsWidth", window->width()));
    QTest::qWait(kSettleMs);
    shoot(window, QStringLiteral("22-header-short-name"));
    CHECK(name->mapToScene({}).x() < kHeaderNameReach);
    CHECK(downloads->isVisible());
    CHECK(window->width() - downloads->mapToScene(QPointF(downloads->width(), 0)).x() < kHeaderEdge);
    std::printf("TestStoriesUi: a short account name stays by the picture and the buttons at the edge\n");

    std::fprintf(stderr, "TestStoriesUi passed\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
