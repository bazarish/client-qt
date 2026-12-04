// Bazarish project (c) 2026
#include "ModalGuard.hpp"
#include "TestUtil.hpp"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>

namespace {

constexpr int kSettleMs = 200;

// Rows that answer taps inside a modal popup, over content that answers them too.
constexpr char kScene[] = R"(
import QtQuick
import QtQuick.Controls
import Guard
ApplicationWindow {
    id: w
    width: 400; height: 400; visible: true
    property int below: 0
    property int inside: 0
    property int over: 0
    ModalGuard { id: guard; overlay: w.Overlay.overlay }
    Item {
        objectName: "content"
        anchors.fill: parent
        enabled: !guard.open
        TextField { objectName: "field"; x: 10; y: 10; width: 200 }
        Rectangle {
            x: 0; y: 100; width: 400; height: 300
            TapHandler { onTapped: w.below++ }
        }
    }
    Popup {
        objectName: "popup"
        modal: true
        x: 50; y: 100; width: 300; height: 250
        ListView {
            anchors.fill: parent
            model: 5
            delegate: Rectangle {
                width: ListView.view.width; height: 40
                Rectangle {
                    anchors.right: parent.right; width: 60; height: 40
                    TapHandler { onTapped: w.inside++ }
                }
            }
        }
    }
    Popup { objectName: "aside"; modal: false; x: 0; y: 360; width: 40; height: 40 }
    Popup {
        objectName: "upper"
        modal: true
        x: 50; y: 100; width: 300; height: 100
        TextField { objectName: "upperField"; width: 100 }
        Rectangle {
            x: 210; y: 0; width: 60; height: 60
            TapHandler { onTapped: w.over++ }
        }
    }
}
)";

// On the button in a row, on a row away from it, and on the popup below its rows.
constexpr QPoint kPresses[] = {{310, 130}, {150, 130}, {150, 320}};
constexpr QPoint kField{20, 20};

}  // namespace

int main(int argc, char** argv)
try {
    QGuiApplication app(argc, argv);
    qmlRegisterType<bazarish::app::ModalGuard>("Guard", 1, 0, "ModalGuard");
    QQmlApplicationEngine engine;
    engine.loadData(kScene);
    CHECK(engine.rootObjects().size() == 1);
    auto* const window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    CHECK(window != nullptr && QTest::qWaitForWindowExposed(window));
    auto* const content = window->findChild<QQuickItem*>(QStringLiteral("content"));
    auto* const field = window->findChild<QQuickItem*>(QStringLiteral("field"));
    QObject* const popup = window->findChild<QObject*>(QStringLiteral("popup"));
    QObject* const aside = window->findChild<QObject*>(QStringLiteral("aside"));
    CHECK(content != nullptr && field != nullptr && popup != nullptr && aside != nullptr);

    QTest::mouseClick(window, Qt::LeftButton, {}, kField);
    CHECK(field->hasActiveFocus());
    CHECK(QMetaObject::invokeMethod(aside, "open"));
    QTest::qWait(kSettleMs);
    CHECK(content->isEnabled());
    CHECK(QMetaObject::invokeMethod(aside, "close"));

    CHECK(QMetaObject::invokeMethod(popup, "open"));
    QTest::qWait(kSettleMs);
    CHECK(!content->isEnabled());
    for (const QPoint at : kPresses) {
        QTest::mouseClick(window, Qt::LeftButton, {}, at);
    }
    QTest::qWait(kSettleMs);
    CHECK(window->property("below").toInt() == 0);
    CHECK(window->property("inside").toInt() == 1);

    QObject* const upper = window->findChild<QObject*>(QStringLiteral("upper"));
    auto* const upperField = window->findChild<QQuickItem*>(QStringLiteral("upperField"));
    CHECK(upper != nullptr && upperField != nullptr);
    CHECK(QMetaObject::invokeMethod(upper, "open"));
    QTest::qWait(kSettleMs);
    QTest::mouseClick(window, Qt::LeftButton, {}, kPresses[0]);
    QTest::qWait(kSettleMs);
    CHECK(window->property("over").toInt() == 1);
    CHECK(window->property("inside").toInt() == 1);
    CHECK(window->property("below").toInt() == 0);
    CHECK(QMetaObject::invokeMethod(upper, "close"));
    QTest::qWait(kSettleMs);
    QTest::mouseClick(window, Qt::LeftButton, {}, kPresses[0]);
    QTest::qWait(kSettleMs);
    CHECK(window->property("inside").toInt() == 2);
    CHECK(!content->isEnabled());

    CHECK(QMetaObject::invokeMethod(popup, "close"));
    QTest::qWait(kSettleMs);
    CHECK(content->isEnabled());
    CHECK(field->hasActiveFocus());
    return 0;
} catch (...) {
    return testutil::failed();
}
