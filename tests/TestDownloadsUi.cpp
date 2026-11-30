// Bazarish project (c) 2026
#include "TestUtil.hpp"

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>

#include <cstdio>

namespace {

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

QList<QQuickItem*> shownButtons(QQuickItem* root, const QString& text)
{
    QList<QQuickItem*> found;
    for (QQuickItem* const item : descendants(root)) {
        if (item->inherits("QQuickAbstractButton") && item->isVisible()
            && item->property("text").toString() == text) {
            found << item;
        }
    }
    return found;
}

QQuickItem* buttonInRowOf(QQuickItem* root, const QString& name, const QString& text)
{
    for (QQuickItem* const item : descendants(root)) {
        if (item->inherits("QQuickLabel") && item->property("text").toString() == name) {
            const QList<QQuickItem*> buttons = shownButtons(item->parentItem(), text);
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
    QStringList reals{QStringLiteral("DownloadsSheet.qml"), QStringLiteral("ForwardSheet.qml"),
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
        if (name == QStringLiteral("Icon.qml")) {
            // Qt 6.8.2: a layered Icon under the software renderer makes window teardown read freed memory.
            QFile icon(module + '/' + name);
            CHECK(icon.open(QIODevice::ReadOnly));
            QByteArray text = icon.readAll();
            icon.close();
            const QByteArray layered("layer.enabled: GraphicsInfo.api === GraphicsInfo.Software");
            CHECK(text.contains(layered));
            text.replace(layered, "layer.enabled: false");
            CHECK(icon.open(QIODevice::WriteOnly | QIODevice::Truncate) && icon.write(text) == text.size());
        }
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
        const bool singleton = type == QStringLiteral("App");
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
    QObject* const session = window->findChild<QObject*>(QStringLiteral("session"));
    QObject* const sheet = window->findChild<QObject*>(QStringLiteral("downloads"));
    CHECK(session != nullptr && sheet != nullptr);

    CHECK(QMetaObject::invokeMethod(sheet, "open"));
    QTest::qWait(kSettleMs);
    CHECK(session->property("watched").toList() == QVariantList{true});
    QQuickItem* const content = popupContent(sheet);
    shoot(window, QStringLiteral("1-list"));
    QStringList folderRows;
    for (QQuickItem* const item : descendants(content)) {
        if (item->inherits("QQuickLabel") && item->isVisible() && item->property("text").toString().endsWith(".iso")) {
            for (QQuickItem* const sibling : item->parentItem()->childItems()) {
                if (sibling->isVisible() && sibling->property("name").toString() == QStringLiteral("folder")) {
                    folderRows << item->property("text").toString();
                }
            }
        }
    }
    CHECK(folderRows == QStringList{QStringLiteral("public.iso")});
    QStringList addItems;
    for (QObject* const candidate : sheet->findChildren<QObject*>()) {
        if (candidate->inherits("QQuickMenuItem")) {
            addItems << candidate->property("text").toString();
        }
    }
    CHECK(addItems.contains(QStringLiteral("Seed a folder...")));
    CHECK(shownNames(content)
        == (QStringList{QStringLiteral("secret.bin"), QStringLiteral("public.iso"), QStringLiteral("broken.iso")}));
    click(window, toggle(content, QStringLiteral("key")));
    CHECK(shownNames(content) == (QStringList{QStringLiteral("public.iso"), QStringLiteral("broken.iso")}));
    shoot(window, QStringLiteral("2-plain-only"));
    click(window, toggle(content, QStringLiteral("key")));
    click(window, toggle(content, QStringLiteral("unlock")));
    CHECK(shownNames(content) == QStringList{QStringLiteral("secret.bin")});
    click(window, toggle(content, QStringLiteral("unlock")));
    QObject* search = nullptr;
    for (QQuickItem* const item : descendants(content)) {
        if (item->inherits("QQuickTextField") && item->isVisible()) {
            search = item;
            break;
        }
    }
    CHECK(search != nullptr && search->setProperty("text", QStringLiteral("ISO")));
    QTest::qWait(kSettleMs);
    CHECK(shownNames(content) == (QStringList{QStringLiteral("public.iso"), QStringLiteral("broken.iso")}));
    shoot(window, QStringLiteral("3-search"));
    CHECK(search->setProperty("text", QStringLiteral("nothing here")));
    QTest::qWait(kSettleMs);
    CHECK(shownNames(content).isEmpty());
    shoot(window, QStringLiteral("4-nothing"));
    CHECK(search->setProperty("text", QString()));
    QTest::qWait(kSettleMs);

    CHECK(!buttonInRowOf(content, QStringLiteral("broken.iso"), QStringLiteral("Share"))->isEnabled());
    click(window, buttonInRowOf(content, QStringLiteral("secret.bin"), QStringLiteral("Share")));

    QObject* shareSheet = nullptr;
    for (QObject* const candidate : sheet->findChildren<QObject*>()) {
        if (candidate->inherits("QQuickPopup") && candidate->property("visible").toBool()
            && candidate->property("downloadId").toString() == QStringLiteral("d-enc")) {
            shareSheet = candidate;
        }
    }
    CHECK(shareSheet != nullptr);
    shoot(window, QStringLiteral("5-share-with"));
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
        == (QStringList{QStringLiteral("d-enc"), QStringLiteral("fp-alice")}));
    CHECK(!shareSheet->property("visible").toBool());

    for (QQuickItem* const item : descendants(content)) {
        if (item->inherits("QQuickLabel") && item->property("text").toString() == QStringLiteral("public.iso")) {
            for (QQuickItem* const sibling : item->parentItem()->childItems()) {
                if (sibling->inherits("QQuickAbstractButton") && sibling->property("text").toString().isEmpty()) {
                    click(window, sibling);
                }
            }
        }
    }
    CHECK(session->property("removed").toStringList() == QStringList{QStringLiteral("d-plain")});

    CHECK(QMetaObject::invokeMethod(sheet, "close"));
    QTest::qWait(kSettleMs);
    CHECK(session->property("watched").toList() == (QVariantList{true, false}));
    std::fprintf(stderr, "TestDownloadsUi passed\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
