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

#include <algorithm>
#include <cstdio>

namespace {

constexpr int kSettleMs = 400;
constexpr int kPictureEdge = 64;
constexpr int kWide = 1280;
constexpr int kNarrow = 720;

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
        QStringLiteral("StoryViewer.qml"), QStringLiteral("StoryComposer.qml"), QStringLiteral("Theme.qml"),
        QStringLiteral("ImageViewer.qml")};
    for (const QString& name : QDir(qmlDir + QStringLiteral("/components")).entryList({QStringLiteral("*.qml")})) {
        reals << QStringLiteral("components/") + name;
    }
    CHECK(QFile::copy(qmlDir + QStringLiteral("/Stories.js"), module + QStringLiteral("/Stories.js")));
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

    shoot(window, QStringLiteral("1-list"));
    const QQuickItem* const mine = shownWithText(strip, QStringLiteral("My story"));
    QQuickItem* const bob = shownWithText(strip, QStringLiteral("Bob"));
    QQuickItem* const carol = shownWithText(strip, QStringLiteral("Carol"));
    CHECK(mine != nullptr && bob != nullptr && carol != nullptr);
    CHECK(mine->mapToScene({}).x() < bob->mapToScene({}).x());
    CHECK(bob->mapToScene({}).x() < carol->mapToScene({}).x());
    CHECK(shownWithText(strip, QStringLiteral("Dan")) == nullptr);

    click(window, bob);
    CHECK(viewer->property("opened").toBool());
    CHECK(viewer->property("story").toMap().value(QStringLiteral("id")).toString() == QStringLiteral("b2"));
    CHECK(list(session, "opened") == QStringList{QStringLiteral("b2")});
    shoot(window, QStringLiteral("2-viewer-photo"));

    QQuickItem* const viewed = popupContent(viewer);
    click(window, buttonWithIcon(viewed, QStringLiteral("smile")));
    shoot(window, QStringLiteral("3-reactions"));
    click(window, shownWithText(viewed, QString::fromUtf8("\xe2\x9d\xa4\xef\xb8\x8f")));
    CHECK(list(session, "reacted") == QStringList{QString::fromUtf8("b2:\xe2\x9d\xa4\xef\xb8\x8f")});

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
    shoot(window, QStringLiteral("4-reply"));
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
    QQuickItem* const deleteItem = shownWithText(window->contentItem(), QStringLiteral("Delete"));
    CHECK(deleteItem != nullptr);
    CHECK(deleteItem->mapToScene({}).x() > window->width() / 2.0);
    click(window, deleteItem);
    CHECK(list(session, "deleted") == QStringList{QStringLiteral("m1")});

    clickAt(window, QPointF(window->width() * 0.85, window->height() / 2.0));
    CHECK(viewer->property("story").toMap().value(QStringLiteral("id")).toString() == QStringLiteral("m2"));
    CHECK(buttonWithIcon(viewed, QStringLiteral("down")) == nullptr);
    shoot(window, QStringLiteral("9-own-publishing"));
    CHECK(QMetaObject::invokeMethod(viewer, "close"));
    QTest::qWait(kSettleMs);

    CHECK(appStub->property("picks").toInt() == 0);
    click(window, shownWithText(strip, QStringLiteral("My story")));
    CHECK(viewer->property("opened").toBool());
    CHECK(QMetaObject::invokeMethod(viewer, "close"));
    QTest::qWait(kSettleMs);

    const QString photo = QUrl::fromLocalFile(dir.filePath(QStringLiteral("pics/tall.png"))).toString();
    CHECK(QMetaObject::invokeMethod(appStub, "storyMediaPicked", Q_ARG(QString, photo)));
    QTest::qWait(kSettleMs);
    CHECK(composer->property("opened").toBool());
    CHECK(composer->property("only").toBool());
    shoot(window, QStringLiteral("10-composer"));
    QQuickItem* const composed = popupContent(composer);
    click(window, shownWithText(composed, QStringLiteral("2 days")));
    click(window, shownWithText(composed, QStringLiteral("Dan")));
    shoot(window, QStringLiteral("11-composer-chosen"));
    CHECK(QMetaObject::invokeMethod(composer, "accept"));
    QTest::qWait(kSettleMs);
    CHECK(list(session, "published") == QStringList{photo + QStringLiteral("||2|true|fp-carol,fp-dan")});

    session->setProperty("canPublishStory", false);
    CHECK(QMetaObject::invokeMethod(appStub, "storyMediaPicked", Q_ARG(QString, QStringLiteral("file:///tmp/clip.mp4"))));
    QTest::qWait(kSettleMs);
    CHECK(shownWithText(popupContent(composer), QStringLiteral("At most 24 stories at a time, delete one to publish")) != nullptr);
    CHECK(shownWithText(popupContent(composer), QStringLiteral("A video story needs a seeder")) != nullptr);
    shoot(window, QStringLiteral("12-composer-refused"));
    CHECK(QMetaObject::invokeMethod(composer, "close"));
    QTest::qWait(kSettleMs);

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
    shoot(window, QStringLiteral("13-pictures"));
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

    std::fprintf(stderr, "TestStoriesUi passed\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
