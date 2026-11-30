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
    for (const QString& real : {QStringLiteral("DownloadsSheet"), QStringLiteral("ForwardSheet"),
             QStringLiteral("components/WindowPopup")}) {
        const QString type = real.section('/', -1);
        CHECK(QFile::copy(qmlDir + '/' + real + QStringLiteral(".qml"),
            module + '/' + type + QStringLiteral(".qml")));
        qmldir += type + QStringLiteral(" 1.0 ") + type + QStringLiteral(".qml\n");
    }
    for (const QString& name : QDir(stubDir).entryList({QStringLiteral("*.qml")})) {
        if (name == QStringLiteral("Scene.qml")) {
            CHECK(QFile::copy(stubDir + '/' + name, dir.filePath(name)));
            continue;
        }
        CHECK(QFile::copy(stubDir + '/' + name, module + '/' + name));
        const QString type = name.chopped(4);
        const bool singleton = type == QStringLiteral("Theme") || type == QStringLiteral("App");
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
