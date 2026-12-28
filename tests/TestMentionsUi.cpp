// Bazarish project (c) 2026
#include "MentionText.hpp"
#include "TestUtil.hpp"

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QInputMethodEvent>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>

#include <cstdio>

namespace {

constexpr int kSettleMs = 200;

int failures = 0;

void expect(const bool ok, const char* what)
{
    std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) {
        ++failures;
    }
}

class Kit : public QObject {
    Q_OBJECT
public:
    Q_INVOKABLE QVariantMap mentionOffer(
        const QString& before, const QStringList& members, const QString& own) const
    {
        return bazarish::app::mentionOffer(before, members, own);
    }
    Q_INVOKABLE QString mentionText(const QString& name) const
    {
        return bazarish::app::mentionText(name);
    }
    Q_INVOKABLE QStringList namesInOrder(const QStringList& names, const QString& language) const
    {
        return bazarish::app::namesInOrder(names, language);
    }
    Q_INVOKABLE QStringList namesMatching(const QStringList& names, const QString& query) const
    {
        return bazarish::app::namesMatching(names, query);
    }
};

template <typename Wanted>
QList<Wanted*> itemsOf(QObject* root, const char* className)
{
    QList<Wanted*> found;
    for (Wanted* const item : root->findChildren<Wanted*>()) {
        if (item->inherits(className)) {
            found << item;
        }
    }
    return found;
}

QQuickItem* firstItem(QObject* root, const char* className)
{
    const QList<QQuickItem*> items = itemsOf<QQuickItem>(root, className);
    CHECK(!items.isEmpty());
    return items.first();
}

QStringList choicesOf(QQuickItem* composer)
{
    return composer->property("mentionChoices").toStringList();
}

QList<QQuickItem*> shownChoices(QObject* popup)
{
    QList<QQuickItem*> shown;
    auto* const column = popup->property("contentItem").value<QQuickItem*>();
    for (QQuickItem* const row : column->childItems()) {
        if (row->inherits("QQuickItemDelegate") && row->isVisible()) {
            shown << row;
        }
    }
    return shown;
}

void typeText(QWindow* window, const QString& text)
{
    for (const QChar c : text) {
        QTest::sendKeyEvent(QTest::Press, window, Qt::Key_unknown, QString(c), Qt::NoModifier);
        QTest::sendKeyEvent(QTest::Release, window, Qt::Key_unknown, QString(c), Qt::NoModifier);
    }
}

void putText(QQuickItem* input, const QString& text)
{
    CHECK(input->setProperty("text", text));
    CHECK(input->setProperty("cursorPosition", static_cast<int>(text.size())));
    QTest::qWait(kSettleMs);
}

}  // namespace

int main(int argc, char** argv)
try {
    QGuiApplication app(argc, argv);
    const QString qmlDir = QStringLiteral(BAZARISH_QML_DIR);
    const QString stubDir = QStringLiteral(BAZARISH_MENTION_STUBS);

    const QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString module = dir.filePath(QStringLiteral("Bazarish"));
    CHECK(QDir().mkpath(module));
    QString qmldir = QStringLiteral("module Bazarish\n");
    for (const QString& real : {QStringLiteral("Composer"), QStringLiteral("MemberListSheet"),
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
        const bool singleton = type == QStringLiteral("Theme") || type == QStringLiteral("App")
            || type == QStringLiteral("Tr") || type == QStringLiteral("TextSelection");
        qmldir += (singleton ? QStringLiteral("singleton ") : QString()) + type
            + QStringLiteral(" 1.0 ") + name + '\n';
    }
    QFile qmldirFile(module + QStringLiteral("/qmldir"));
    CHECK(qmldirFile.open(QIODevice::WriteOnly));
    CHECK(qmldirFile.write(qmldir.toUtf8()) == qmldir.toUtf8().size());
    qmldirFile.close();

    Kit kit;
    QQmlApplicationEngine engine;
    engine.addImportPath(dir.path());
    engine.rootContext()->setContextProperty(QStringLiteral("kit"), &kit);
    engine.load(QUrl::fromLocalFile(dir.filePath(QStringLiteral("Scene.qml"))));
    CHECK(engine.rootObjects().size() == 1);
    auto* const window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    CHECK(window != nullptr);
    CHECK(QTest::qWaitForWindowExposed(window));

    QObject* const session = window->findChild<QObject*>(QStringLiteral("session"));
    auto* const composer = window->findChild<QQuickItem*>(QStringLiteral("composer"));
    CHECK(session != nullptr && composer != nullptr);
    QQuickItem* const input = firstItem(composer, "QQuickTextEdit");
    QObject* popup = nullptr;
    for (QObject* const candidate : itemsOf<QObject>(composer, "QQuickPopup")) {
        const auto* const content = candidate->property("contentItem").value<QQuickItem*>();
        if (content != nullptr && content->inherits("QQuickColumn")) {
            popup = candidate;
        }
    }
    CHECK(popup != nullptr);
    input->forceActiveFocus();
    QTest::qWait(kSettleMs);

    typeText(window, QStringLiteral("hi @an"));
    QTest::qWait(kSettleMs);
    expect(choicesOf(composer) == QStringList({QStringLiteral("Anna Maria"), QStringLiteral("Annika")}),
        "@an offers the two names that start with it");
    expect(popup->property("visible").toBool() && shownChoices(popup).size() == 2,
        "the list shows both names");

    QTest::keyClick(window, Qt::Key_Tab);
    QTest::qWait(kSettleMs);
    expect(input->property("text").toString() == QStringLiteral("hi @an"),
        "Tab with two names writes nothing");
    expect(input->hasActiveFocus(), "Tab with two names keeps the field focused");

    typeText(window, QStringLiteral("na"));
    QTest::qWait(kSettleMs);
    expect(choicesOf(composer) == QStringList{QStringLiteral("Anna Maria")}, "@anna leaves one name");
    QTest::keyClick(window, Qt::Key_Tab);
    QTest::qWait(kSettleMs);
    expect(input->property("text").toString() == QStringLiteral("hi @Anna_Maria "),
        "Tab writes the mention form and a space");
    expect(!popup->property("visible").toBool(), "the list closes after the choice");

    typeText(window, QStringLiteral("@m"));
    QTest::qWait(kSettleMs);
    expect(choicesOf(composer) == QStringList{QStringLiteral("Mark")}, "the own name is not offered");

    putText(input, QStringLiteral("x @"));
    expect(choicesOf(composer).isEmpty(), "a bare @ offers nothing");
    putText(input, QStringLiteral("mail@b"));
    expect(choicesOf(composer).isEmpty(), "an @ inside a word offers nothing");
    putText(input, QStringLiteral("x (@b"));
    const QList<QQuickItem*> bob = shownChoices(popup);
    expect(bob.size() == 1, "an @ after a bracket offers a name");
    if (bob.size() == 1) {
        const QPointF centre = bob.first()->mapToScene(
            QPointF(bob.first()->width() / 2, bob.first()->height() / 2));
        QTest::mouseClick(window, Qt::LeftButton, {}, centre.toPoint());
        QTest::qWait(kSettleMs);
    }
    expect(input->property("text").toString() == QStringLiteral("x (@Bob "),
        "a click on a name writes it");
    expect(input->hasActiveFocus(), "the click leaves the focus in the field");

    putText(input, QStringLiteral("y @"));
    QInputMethodEvent composing(QString::fromUtf8("е"), {});
    QCoreApplication::sendEvent(input, &composing);
    QTest::qWait(kSettleMs);
    expect(choicesOf(composer) == QStringList{QString::fromUtf8("Елена")},
        "a letter still being composed by a keyboard is taken");
    QInputMethodEvent composed(QString(), {});
    QCoreApplication::sendEvent(input, &composed);

    const auto formatted = [&](const QString& text, const int from, const int to, const Qt::Key key,
                               const Qt::KeyboardModifiers modifiers) {
        putText(input, text);
        CHECK(QMetaObject::invokeMethod(input, "select", Q_ARG(int, from), Q_ARG(int, to)));
        QTest::keyClick(window, key, modifiers);
        QTest::qWait(kSettleMs);
        return input->property("text").toString();
    };
    const QString hello = QStringLiteral("hello world");
    const int helloEnd = 5;
    expect(formatted(hello, 0, helloEnd, Qt::Key_B, Qt::ControlModifier)
            == QStringLiteral("**hello** world"),
        "Ctrl+B makes the selection bold");
    expect(formatted(hello, 0, helloEnd, Qt::Key_I, Qt::ControlModifier)
            == QStringLiteral("*hello* world"),
        "Ctrl+I makes the selection italic");
    expect(formatted(hello, 0, helloEnd, Qt::Key_X, Qt::ControlModifier | Qt::ShiftModifier)
            == QStringLiteral("~~hello~~ world"),
        "Ctrl+Shift+X strikes the selection through");
    expect(formatted(hello, 0, helloEnd, Qt::Key_E, Qt::ControlModifier)
            == QStringLiteral("```hello``` world"),
        "Ctrl+E makes the selection code");
    expect(formatted(hello, helloEnd, helloEnd, Qt::Key_B, Qt::ControlModifier) == hello,
        "Ctrl+B without a selection writes nothing");

    constexpr int kStubTextRoom = 64;
    constexpr int kPasted = 100;
    putText(input, QString(kPasted, QLatin1Char('x')));
    expect(input->property("text").toString().size() == kStubTextRoom,
        "text past the room beside the attachment is not taken");
    expect(composer->property("roomLeft").toInt() == 0, "the room left reads zero");
    putText(input, QString::fromUtf8("ж").repeated(kPasted));
    expect(input->property("text").toString().toUtf8().size() == kStubTextRoom,
        "the room is counted in bytes, not letters");

    putText(input, QStringLiteral("draft"));
    QTest::keyClick(window, Qt::Key_Up);
    QTest::qWait(kSettleMs);
    expect(!session->property("editBegun").toMap().contains(QStringLiteral("msgId")),
        "Up in a field with text edits nothing");
    putText(input, QString());
    QTest::keyClick(window, Qt::Key_Up);
    QTest::qWait(kSettleMs);
    const QVariantMap begun = session->property("editBegun").toMap();
    expect(begun.value(QStringLiteral("msgId")).toInt() == 7
            && begun.value(QStringLiteral("text")).toString() == QStringLiteral("my last"),
        "Up in an empty field edits the last own message");

    CHECK(session->setProperty("replying", true));
    QTest::qWait(kSettleMs);
    QTest::keyClick(window, Qt::Key_Escape);
    QTest::qWait(kSettleMs);
    expect(session->property("replyCancels").toInt() == 1 && !session->property("replying").toBool(),
        "Esc drops the reply being written");

    constexpr int kDraftSettleMs = 1500;
    const auto draftOf = [&session](const char* peer) {
        QVariant text;
        CHECK(QMetaObject::invokeMethod(session, "draftFor", Q_RETURN_ARG(QVariant, text),
            Q_ARG(QVariant, QString::fromLatin1(peer))));
        return text.toString();
    };
    putText(input, QStringLiteral("not sent"));
    QTest::qWait(kDraftSettleMs);
    expect(draftOf("club") == QStringLiteral("not sent"), "text left in the field is kept as it is typed");
    CHECK(session->setProperty("activePeer", QStringLiteral("quiet")));
    QTest::qWait(kSettleMs);
    expect(input->property("text").toString() == QStringLiteral("kept before"), "another chat shows its own draft");
    CHECK(session->setProperty("activePeer", QStringLiteral("club")));
    QTest::qWait(kDraftSettleMs);
    expect(input->property("text").toString() == QStringLiteral("not sent")
            && draftOf("quiet") == QStringLiteral("kept before"),
        "a chat come back to shows what was not sent");
    CHECK(QMetaObject::invokeMethod(composer, "send"));
    QTest::qWait(kDraftSettleMs);
    expect(draftOf("club").isEmpty(), "a sent text is no draft");

    QObject* const sheet = window->findChild<QObject*>(QStringLiteral("members"));
    CHECK(sheet != nullptr);
    CHECK(QMetaObject::invokeMethod(sheet, "open"));
    QTest::qWait(kSettleMs);
    const QStringList shown = sheet->property("shown").toStringList();
    expect(shown.size() == session->property("activeMembers").toStringList().size(),
        "the member list shows every member");
    const auto before = [&shown](const char* a, const char* b) {
        return shown.indexOf(QString::fromUtf8(a)) < shown.indexOf(QString::fromUtf8(b));
    };
    expect(before("Anna Maria", "Annika") && before("Annika", "Bob") && before("Елена", "ёлка")
            && before("ёлка", "Жора"),
        "the member list is in alphabetical order");
    QQuickItem* const content = sheet->property("contentItem").value<QQuickItem*>();
    QQuickItem* const list = firstItem(content, "QQuickListView");
    expect(list->property("count").toInt() == shown.size(), "every name has a row");

    QQuickItem* search = nullptr;
    for (QQuickItem* const item : content->findChildren<QQuickItem*>()) {
        if (item->property("iconName").toString() == QStringLiteral("search")) {
            search = item;
        }
    }
    CHECK(search != nullptr);
    CHECK(QMetaObject::invokeMethod(search, "clicked"));
    QTest::qWait(kSettleMs);
    typeText(window, QString::fromUtf8("ЛЕН"));
    QTest::qWait(kSettleMs);
    expect(sheet->property("shown").toStringList() == QStringList{QString::fromUtf8("Елена")},
        "search keeps the names that contain the typed letters");
    expect(list->property("count").toInt() == 1, "the list shows the one match");
    CHECK(QMetaObject::invokeMethod(search, "clicked"));
    QTest::qWait(kSettleMs);
    expect(list->property("count").toInt() == shown.size(), "closing the search shows everyone");

    const auto rowOf = [&list](const char* name) -> QQuickItem* {
        auto* const rows = list->property("contentItem").value<QQuickItem*>();
        for (QQuickItem* const item : rows->childItems()) {
            if (item->property("modelData").toString() == QString::fromUtf8(name)) {
                return item;
            }
        }
        return nullptr;
    };
    const auto centreOf = [](const QQuickItem* item) {
        return item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
    };
    const auto openMenus = [&list]() {
        QList<QObject*> open;
        for (QQuickItem* const row : list->property("contentItem").value<QQuickItem*>()->childItems()) {
            for (QObject* const menu : itemsOf<QObject>(row, "QQuickMenu")) {
                if (menu->property("visible").toBool()) {
                    open << menu;
                }
            }
        }
        return open;
    };
    QQuickItem* const own = rowOf("Me");
    QQuickItem* const bobRow = rowOf("Bob");
    CHECK(own != nullptr && bobRow != nullptr);
    QTest::mouseClick(window, Qt::LeftButton, {}, centreOf(own));
    QTest::qWait(kSettleMs);
    expect(openMenus().isEmpty(), "a tap on the own row opens no menu");
    QTest::mouseClick(window, Qt::LeftButton, {}, centreOf(bobRow));
    QTest::qWait(kSettleMs);
    const QList<QObject*> menus = openMenus();
    expect(menus.size() == 1, "one tap on a member opens the menu");
    expect(sheet->property("mentioned").toString().isEmpty(), "the tap itself mentions nobody");
    QQuickItem* mentionItem = nullptr;
    if (menus.size() == 1) {
        for (QQuickItem* const item : itemsOf<QQuickItem>(menus.first(), "QQuickMenuItem")) {
            if (item->property("text").toString() == QStringLiteral("Mention")) {
                mentionItem = item;
            }
        }
    }
    expect(mentionItem != nullptr, "the menu offers Mention");
    if (mentionItem != nullptr) {
        QTest::mouseClick(window, Qt::LeftButton, {}, centreOf(mentionItem));
        QTest::qWait(kSettleMs);
    }
    expect(sheet->property("mentioned").toString() == QStringLiteral("Bob"),
        "Mention in the menu mentions the member");
    expect(!sheet->property("visible").toBool(), "the member list closes after the mention");

    std::printf("TestMentionsUi: %s\n", failures == 0 ? "all checks passed" : "FAILED");
    return failures == 0 ? 0 : 1;
} catch (...) {
    return testutil::failed();
}

#include "TestMentionsUi.moc"
