// Bazarish project (c) 2026
#include "TestUtil.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSet>
#include <QTemporaryDir>
#include <QTest>
#include <QVariantMap>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

constexpr int kSettleMs = 300;
constexpr int kAliases = 500;
constexpr int kDeposits = 300;
constexpr int kDepositAddressRepeats = 80;
constexpr int kMostRowsMade = 60;
constexpr qreal kPixelSlack = 0.5;
constexpr int kQuoteSeconds = 3600;
constexpr int kPaidUntil = 1828000000;
constexpr int kSilentMs = 6000;

QList<QQuickItem*> descendants(QQuickItem* root)
{
    QList<QQuickItem*> found;
    for (QQuickItem* const child : root->childItems()) {
        found << child << descendants(child);
    }
    return found;
}

void shoot(QQuickWindow* window, const QString& name)
{
    const QString shots = qEnvironmentVariable("BAZARISH_SHOT_DIR");
    if (!shots.isEmpty()) {
        CHECK(window->grabWindow().save(shots + '/' + name + QStringLiteral(".png")));
    }
}

QObject* popupOf(QObject* parent, const char* type)
{
    for (QObject* const child : parent->findChildren<QObject*>()) {
        if (QString::fromLatin1(child->metaObject()->className()).startsWith(QLatin1String(type))) {
            return child;
        }
    }
    CHECK(false);
    return nullptr;
}

QQuickItem* contentOf(QObject* popup)
{
    auto* const content = popup->property("contentItem").value<QQuickItem*>();
    CHECK(content != nullptr);
    return content;
}

QQuickItem* listIn(QQuickItem* content)
{
    for (QQuickItem* const item : descendants(content)) {
        if (item->inherits("QQuickListView")) {
            return item;
        }
    }
    CHECK(false);
    return nullptr;
}

QList<QQuickItem*> rowsOf(QQuickItem* list)
{
    auto* const flicked = list->property("contentItem").value<QQuickItem*>();
    CHECK(flicked != nullptr);
    QList<QQuickItem*> rows;
    for (QQuickItem* const child : flicked->childItems()) {
        if (child->property("modelData").isValid()) {
            rows << child;
        }
    }
    return rows;
}

void checkRowsInset(QQuickItem* list, const qreal inset)
{
    for (QQuickItem* const row : rowsOf(list)) {
        CHECK(!row->childItems().isEmpty());
        QQuickItem* const card = row->childItems().first();
        const QRectF placed = card->mapRectToItem(list, QRectF(0, 0, card->width(), card->height()));
        CHECK(std::abs(placed.left() - inset) < kPixelSlack);
        CHECK(std::abs(list->width() - placed.right() - inset) < kPixelSlack);
    }
}

bool rowShows(QQuickItem* list, const QString& key, const QString& value)
{
    const QList<QQuickItem*> rows = rowsOf(list);
    return std::any_of(rows.begin(), rows.end(), [&](QQuickItem* const row) {
        return row->property("modelData").toMap().value(key).toString() == value;
    });
}

bool showsText(QQuickItem* root, const QString& text)
{
    const QList<QQuickItem*> items = descendants(root);
    return std::any_of(items.begin(), items.end(), [&](QQuickItem* const item) {
        if (item->property("text").toString() != text) {
            return false;
        }
        for (QQuickItem* up = item; up != root; up = up->parentItem()) {
            if (!up->isVisible()) {
                return false;
            }
        }
        return true;
    });
}

QQuickItem* itemWith(QQuickItem* root, const char* property, const QString& value)
{
    for (QQuickItem* const item : descendants(root)) {
        if (item->property(property).toString() == value) {
            return item;
        }
    }
    CHECK(false);
    return nullptr;
}

void toEnd(QQuickItem* list)
{
    CHECK(QMetaObject::invokeMethod(list, "positionViewAtEnd"));
    QTest::qWait(kSettleMs);
}

QRectF sceneRect(QQuickItem* item)
{
    return item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
}

void checkBotAliases(QQmlApplicationEngine& engine)
{
    engine.loadFromModule("Bazarish", "BotAliasesHost");
    CHECK(engine.rootObjects().size() == 2);
    auto* const window = qobject_cast<QQuickWindow*>(engine.rootObjects().last());
    CHECK(window != nullptr);
    CHECK(QTest::qWaitForWindowExposed(window));
    auto* const pane = window->findChild<QQuickItem*>(QStringLiteral("botAliases"));
    CHECK(pane != nullptr);
    const auto sent = [window]() { return window->property("sent").toStringList(); };
    const auto finish = [window](const bool ok, const QString& error) {
        CHECK(QMetaObject::invokeMethod(window, "finish", Q_ARG(QVariant, ok), Q_ARG(QVariant, error)));
        QTest::qWait(kSettleMs);
    };
    QTest::qWait(kSettleMs);
    CHECK(sent() == QStringList{QStringLiteral("refresh")});
    QQuickItem* const spinner = [pane]() {
        QQuickItem* const label = itemWith(pane, "text", QStringLiteral("Balance: 20 USD"));
        for (QQuickItem* const item : label->parentItem()->childItems()) {
            if (item->property("beam").isValid()) {
                return item;
            }
        }
        CHECK(false);
        return label;
    }();
    CHECK(spinner->isVisible());
    CHECK(!showsText(pane, QStringLiteral("Asking the alias registry...")));
    QQuickItem* const walletButton = itemWith(pane, "text", QStringLiteral("Wallet"));
    shoot(window, QStringLiteral("20-bot-aliases"));

    CHECK(QMetaObject::invokeMethod(walletButton, "clicked"));
    QTest::qWait(kSettleMs);
    QQuickItem* const open = itemWith(pane, "text", QStringLiteral("New deposit address"));
    const qreal openTop = sceneRect(open).top();
    CHECK(open->isVisible() && open->isEnabled());
    shoot(window, QStringLiteral("21-bot-wallet-asking"));
    CHECK(QMetaObject::invokeMethod(open, "clicked"));
    QTest::qWait(kSettleMs);
    CHECK(sent().size() == 1);
    CHECK(!open->isEnabled());
    CHECK(showsText(pane, QStringLiteral("Opening a deposit")));

    finish(true, QString());
    CHECK((sent() == QStringList{QStringLiteral("refresh"), QStringLiteral("deposit.open")}));
    CHECK(!open->isEnabled());
    CHECK(spinner->isVisible());
    CHECK(std::abs(sceneRect(open).top() - openTop) < kPixelSlack);

    finish(true, QString());
    CHECK(sent().last() == QStringLiteral("deposit.quote"));
    CHECK(showsText(pane, QStringLiteral("Opened")));
    CHECK(open->isEnabled());

    finish(false, QStringLiteral("no rate"));
    CHECK(!spinner->isVisible());
    CHECK(pane->property("errorText").toString() == QStringLiteral("no rate"));
    CHECK(open->isEnabled());

    CHECK(window->setProperty("quoteUntil", static_cast<int>(QDateTime::currentSecsSinceEpoch() + kQuoteSeconds)));
    CHECK(QMetaObject::invokeMethod(pane, "refresh"));
    QTest::qWait(kSettleMs);
    CHECK(sent().last() == QStringLiteral("deposit.quote"));
    CHECK(pane->setProperty("lastDepositCheckMs", 0));
    CHECK(window->setProperty("takeable", 5));
    CHECK(QMetaObject::invokeMethod(pane, "refresh"));
    QTest::qWait(kSettleMs);
    CHECK(sent().last() == QStringLiteral("deposit.quote"));
    CHECK(window->setProperty("takeable", 0));
    CHECK(QMetaObject::invokeMethod(pane, "refresh"));
    QTest::qWait(kSettleMs);
    CHECK(sent().last() == QStringLiteral("deposit.check"));
    CHECK(window->setProperty("takeable", 5));
    CHECK(QMetaObject::invokeMethod(pane, "refresh"));
    QTest::qWait(kSettleMs);
    CHECK(open->isEnabled());
    QQuickItem* const take = itemWith(pane, "text", QStringLiteral("Take 5 USD into the wallet"));
    CHECK(take->isVisible() && take->isEnabled());
    const qreal checkingTop = sceneRect(open).top();
    finish(false, QStringLiteral("silent"));
    CHECK(pane->property("errorText").toString() != QStringLiteral("silent"));
    CHECK(std::abs(sceneRect(open).top() - checkingTop) < kPixelSlack);
    CHECK(QMetaObject::invokeMethod(take, "clicked"));
    QTest::qWait(kSettleMs);
    CHECK(sent().last() == QStringLiteral("deposit.redeem"));
    CHECK(!take->isEnabled());
    CHECK(showsText(pane, QStringLiteral("Taking the deposit into the wallet")));
    shoot(window, QStringLiteral("22-bot-wallet-taking"));
    finish(false, QStringLiteral("refused"));
    CHECK(pane->property("errorText").toString() == QStringLiteral("refused"));
    CHECK(QMetaObject::invokeMethod(pane, "refresh"));
    QTest::qWait(kSettleMs);
    CHECK(sent().last() == QStringLiteral("deposit.redeem"));
    CHECK(pane->property("errorText").toString() == QStringLiteral("refused"));
    CHECK(take->isEnabled());

    CHECK(window->setProperty("held",
        QVariantList{QVariantMap{{QStringLiteral("alias"), QStringLiteral("name")}, {QStringLiteral("word"), QStringLiteral("word")},
            {QStringLiteral("priceUsd"), 5}, {QStringLiteral("notAfter"), kPaidUntil}, {QStringLiteral("resolving"), true},
            {QStringLiteral("live"), true}}}));
    CHECK(QMetaObject::invokeMethod(pane, "leaveItem"));
    CHECK(QMetaObject::invokeMethod(itemWith(pane, "text", QStringLiteral("My aliases")), "clicked"));
    CHECK(QMetaObject::invokeMethod(pane, "refresh"));
    QTest::qWait(kSettleMs);
    CHECK(showsText(pane, QStringLiteral("Point nowhere")));
    CHECK(!showsText(pane, QStringLiteral("Give away")) && !showsText(pane, QStringLiteral("Renew for a year")));
    shoot(window, QStringLiteral("23-bot-alias-row"));
    CHECK(QMetaObject::invokeMethod(itemWith(pane, "iconName", QStringLiteral("gear")), "clicked"));
    QTest::qWait(kSettleMs);
    QObject* const options = window->findChild<QObject*>(QStringLiteral("aliasOptions"));
    CHECK(options != nullptr && options->property("opened").toBool());
    QQuickItem* const shown = contentOf(options);
    CHECK(showsText(shown, QStringLiteral("Give away")));
    CHECK(QMetaObject::invokeMethod(itemWith(shown, "text", QStringLiteral("Renew for a year")), "clicked"));
    QTest::qWait(kSettleMs);
    CHECK(sent().isEmpty() || sent().last() != QStringLiteral("renew"));
    QObject* const renewQuestion = popupOf(pane, "BotConfirm");
    CHECK(renewQuestion->property("opened").toBool());
    shoot(window, QStringLiteral("24a-bot-renew-question"));
    CHECK(QMetaObject::invokeMethod(renewQuestion, "accept"));
    QTest::qWait(kSettleMs);
    CHECK(sent().last() == QStringLiteral("renew"));
    CHECK(showsText(shown, QStringLiteral("Renewing name")));
    finish(false, QStringLiteral("refused"));
    shoot(window, QStringLiteral("24-bot-alias-options"));
    CHECK(itemWith(shown, "label", QStringLiteral("Receiving code"))->setProperty("text", QStringLiteral("code")));
    CHECK(QMetaObject::invokeMethod(itemWith(shown, "text", QStringLiteral("Make an offer code")), "clicked"));
    QTest::qWait(kSettleMs);
    finish(true, QString());
    CHECK(showsText(shown, QStringLiteral("offer-code")));
    shoot(window, QStringLiteral("25-bot-alias-offer"));
    CHECK(window->setProperty("held", QVariantList()));
    CHECK(QMetaObject::invokeMethod(pane, "refresh"));
    QTest::qWait(kSettleMs);
    CHECK(!options->property("opened").toBool());

    CHECK(window->setProperty("silent", true));
    CHECK(QMetaObject::invokeMethod(pane, "refresh"));
    QTest::qWait(kSilentMs);
    CHECK(window->property("unanswered").toInt() == 1);
    window->close();
}

}  // namespace

int main(int argc, char** argv)
try {
    QGuiApplication app(argc, argv);
    const QString qmlDir = QStringLiteral(BAZARISH_QML_DIR);
    const QString stubDir = QStringLiteral(BAZARISH_ALIASES_STUBS);

    const QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString module = dir.filePath(QStringLiteral("Bazarish"));
    CHECK(QDir().mkpath(module));
    QString qmldir = QStringLiteral("module Bazarish\n");
    const QStringList stubs = QDir(stubDir).entryList({QStringLiteral("*.qml")});
    QStringList reals{QStringLiteral("Theme.qml"), QStringLiteral("BotAliasesPane.qml")};
    for (const QString& name : QDir(qmlDir).entryList({QStringLiteral("Alias*.qml")})) {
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
        qmldir += (singleton ? QStringLiteral("singleton ") : QString()) + type + QStringLiteral(" 1.0 ") + name
            + '\n';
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
    QObject* const page = window->findChild<QObject*>(QStringLiteral("aliases"));
    CHECK(session != nullptr && page != nullptr);
    QObject* const theme = engine.singletonInstance<QObject*>(QStringLiteral("Bazarish"), QStringLiteral("Theme"));
    CHECK(theme != nullptr);
    const qreal inset = theme->property("contentInset").toReal();

    CHECK(QMetaObject::invokeMethod(page, "open"));
    QTest::qWait(kSettleMs);
    CHECK(session->property("refreshes").toInt() == 1);
    QQuickItem* const aliasList = listIn(contentOf(page));
    CHECK(aliasList->property("count").toInt() == kAliases);
    const qsizetype madeAtTop = rowsOf(aliasList).size();
    CHECK(madeAtTop > 0 && madeAtTop < kMostRowsMade);
    CHECK(rowShows(aliasList, QStringLiteral("alias"), QStringLiteral("name0")));
    checkRowsInset(aliasList, inset);
    {
        QQuickItem* const search = itemWith(contentOf(page), "placeholderText", QStringLiteral("Search"));
        const QRectF field = search->mapRectToItem(aliasList, QRectF(0, 0, search->width(), search->height()));
        QQuickItem* const firstRow = rowsOf(aliasList).first();
        const QRectF row = firstRow->mapRectToItem(aliasList, QRectF(0, 0, firstRow->width(), firstRow->height()));
        CHECK(row.top() - field.bottom() >= aliasList->property("spacing").toReal() - kPixelSlack);
    }
    shoot(window, QStringLiteral("1-aliases-top"));

    toEnd(aliasList);
    CHECK(rowShows(aliasList, QStringLiteral("alias"), QStringLiteral("name499")));
    CHECK(rowsOf(aliasList).size() < kMostRowsMade);
    checkRowsInset(aliasList, inset);
    shoot(window, QStringLiteral("2-aliases-end"));

    CHECK(page->setProperty("query", QStringLiteral("name42")));
    QTest::qWait(kSettleMs);
    CHECK(aliasList->property("count").toInt() == 11);
    shoot(window, QStringLiteral("3-aliases-search"));
    CHECK(page->setProperty("query", QString()));
    QTest::qWait(kSettleMs);

    QObject* const wallet = popupOf(page, "AliasWalletWindow");
    CHECK(QMetaObject::invokeMethod(wallet, "open"));
    QTest::qWait(kSettleMs);
    CHECK(showsText(contentOf(wallet), QStringLiteral("Send exactly 0.028851702 XMR to get 10 USD")));
    CHECK(showsText(contentOf(wallet), QStringLiteral("Deposits: 300")));
    CHECK(showsText(contentOf(wallet), QStringLiteral("90 USD")));
    CHECK(session->setProperty("aliasWalletChecking", true));
    QTest::qWait(kSettleMs);
    CHECK(!showsText(contentOf(wallet), QStringLiteral("90 USD")));
    shoot(window, QStringLiteral("4b-wallet-checking"));
    CHECK(session->setProperty("aliasWalletChecking", false));
    QTest::qWait(kSettleMs);
    CHECK(showsText(contentOf(wallet), QStringLiteral("90 USD")));
    CHECK(showsText(contentOf(wallet), QStringLiteral("At most 10 deposits")));
    CHECK(session->property("checked").toStringList().isEmpty());
    const QString trocadorText = QStringLiteral("Pay with another cryptocurrency via <a href=\"trocador\">Trocador</a>");
    CHECK(showsText(contentOf(wallet), trocadorText));
    for (QQuickItem* const item : descendants(contentOf(wallet))) {
        if (item->property("text").toString() == trocadorText) {
            CHECK(QMetaObject::invokeMethod(item, "linkActivated", Q_ARG(QString, QStringLiteral("trocador"))));
        }
    }
    QObject* const trocadorWarning = popupOf(wallet, "LinkWarningDialog");
    CHECK(trocadorWarning->property("opened").toBool());
    CHECK(trocadorWarning->property("address").toString()
        == QStringLiteral("https://trocador.app/anonpay/?ticker_to=xmr&network_to=Mainnet&address=8%1%2&ref=NkGyQ90sT4")
               .arg(QString(kDepositAddressRepeats, QLatin1Char('A')), QStringLiteral("0")));
    QTest::qWait(kSettleMs);
    shoot(window, QStringLiteral("4a-trocador-warning"));
    CHECK(QMetaObject::invokeMethod(trocadorWarning, "close"));
    QTest::qWait(kSettleMs);
    shoot(window, QStringLiteral("4-wallet-top"));

    QObject* const depositsWindow = popupOf(wallet, "AliasDepositsWindow");
    CHECK(QMetaObject::invokeMethod(depositsWindow, "open"));
    QTest::qWait(kSettleMs);
    QQuickItem* const depositList = listIn(contentOf(depositsWindow));
    CHECK(depositList->property("count").toInt() == kDeposits);
    const QStringList checkedAtTop = session->property("checked").toStringList();
    CHECK(!checkedAtTop.isEmpty() && checkedAtTop.size() < kMostRowsMade);
    CHECK(checkedAtTop.size() == rowsOf(depositList).size() - 1);
    CHECK(!checkedAtTop.contains(QStringLiteral("dep0")));
    {
        QQuickItem* const recheck = itemWith(contentOf(depositsWindow), "iconName", QStringLiteral("refresh"));
        CHECK(recheck->isVisible());
        CHECK(QMetaObject::invokeMethod(recheck, "clicked"));
        QTest::qWait(kSettleMs);
        CHECK(session->property("checked").toStringList().contains(QStringLiteral("dep0")));
        CHECK(!recheck->isVisible());
        shoot(window, QStringLiteral("5d-deposit-rechecking"));
    }
    checkRowsInset(depositList, inset);
    shoot(window, QStringLiteral("5-deposits-top"));

    QQuickItem* const trash = itemWith(contentOf(depositsWindow), "iconName", QStringLiteral("trash"));
    CHECK(trash->isVisible());
    CHECK(QMetaObject::invokeMethod(trash, "clicked"));
    QTest::qWait(kSettleMs);
    shoot(window, QStringLiteral("5a-deposit-delete"));
    QObject* const sure = popupOf(depositsWindow, "Dialog");
    CHECK(sure->property("opened").toBool());
    CHECK(QMetaObject::invokeMethod(sure, "accept"));
    QTest::qWait(kSettleMs);
    CHECK(session->property("removedDeposit").toString() == QStringLiteral("dep0"));

    toEnd(depositList);
    const QStringList checkedAtEnd = session->property("checked").toStringList();
    CHECK(checkedAtEnd.contains(QStringLiteral("dep299")));
    CHECK(checkedAtEnd.size() < kDeposits / 2);
    CHECK(QSet<QString>(checkedAtEnd.begin(), checkedAtEnd.end()).size() == checkedAtEnd.size());
    checkRowsInset(depositList, inset);
    shoot(window, QStringLiteral("5b-deposits-end"));
    const QVariantList depositRows = session->property("aliasWallet").toMap().value(QStringLiteral("deposits")).toList();
    CHECK(QMetaObject::invokeMethod(depositsWindow, "choose", Q_ARG(QVariant, depositRows.at(0))));
    QTest::qWait(kSettleMs);
    CHECK(!depositsWindow->property("opened").toBool());
    CHECK(session->property("aliasDepositChoice").toString().isEmpty());
    constexpr int kChosenDeposit = 7;
    CHECK(QMetaObject::invokeMethod(depositsWindow, "open"));
    QTest::qWait(kSettleMs);
    CHECK(QMetaObject::invokeMethod(depositsWindow, "choose", Q_ARG(QVariant, depositRows.at(kChosenDeposit))));
    QTest::qWait(kSettleMs);
    CHECK(!depositsWindow->property("opened").toBool());
    CHECK(session->property("aliasDepositChoice").toString() == QStringLiteral("dep%1").arg(kChosenDeposit));
    CHECK(depositsWindow->property("currentId").toString() == QStringLiteral("dep%1").arg(kChosenDeposit));
    CHECK(session->property("checked").toStringList().contains(QStringLiteral("dep%1").arg(kChosenDeposit)));
    CHECK(showsText(contentOf(wallet), QStringLiteral("Received:")));
    shoot(window, QStringLiteral("5c-deposit-chosen"));
    CHECK(QMetaObject::invokeMethod(depositsWindow, "open"));
    QTest::qWait(kSettleMs);
    CHECK(QMetaObject::invokeMethod(depositsWindow, "choose", Q_ARG(QVariant, depositRows.at(0))));
    QTest::qWait(kSettleMs);
    CHECK(depositsWindow->property("currentId").toString() == QStringLiteral("dep0"));

    const QVariantMap unpaidWallet = session->property("aliasWallet").toMap();
    QVariantMap paidWallet = unpaidWallet;
    QVariantList paidRows = paidWallet.value(QStringLiteral("deposits")).toList();
    QVariantMap paid = paidRows.at(0).toMap();
    paid.remove(QStringLiteral("quoteUntil"));
    paid[QStringLiteral("credited")] = QStringLiteral("20.00");
    paid[QStringLiteral("taken")] = QStringLiteral("10.00");
    paid[QStringLiteral("takeable")] = 10;
    paid[QStringLiteral("feeUsd")] = 10;
    paidRows[0] = paid;
    paidWallet[QStringLiteral("deposits")] = paidRows;
    CHECK(session->setProperty("aliasWallet", paidWallet));
    CHECK(QMetaObject::invokeMethod(wallet, "close"));
    QTest::qWait(kSettleMs);
    CHECK(QMetaObject::invokeMethod(wallet, "open"));
    QTest::qWait(kSettleMs);
    CHECK(showsText(contentOf(wallet), QStringLiteral("Waiting for the registry's XMR/USD rate")));
    CHECK(!showsText(contentOf(wallet), QStringLiteral("No fixed rate yet")));
    CHECK(showsText(contentOf(wallet), QStringLiteral("Less a one-time 10 USD for the wallet storage")));
    CHECK(showsText(contentOf(wallet), QStringLiteral("Credited to the wallet: 10.00 USD")));
    QQuickItem* const takeButton = itemWith(contentOf(wallet), "text", QStringLiteral("Take 10 USD into the wallet"));
    CHECK(takeButton->isEnabled());
    CHECK(QMetaObject::invokeMethod(takeButton, "clicked"));
    QTest::qWait(kSettleMs);
    CHECK(!takeButton->isVisible());
    CHECK(showsText(contentOf(wallet), QStringLiteral("Creating the wallet storage and taking the deposit")));
    shoot(window, QStringLiteral("5e-deposit-taking"));
    const QStringList bothOps{QStringLiteral("alias-quote-dep0"), QStringLiteral("alias-redeem-dep0")};
    const QStringList redeemOnly{QStringLiteral("alias-redeem-dep0")};
    CHECK(QMetaObject::invokeMethod(session, "setRunningOps", Q_ARG(QVariant, bothOps)));
    CHECK(QMetaObject::invokeMethod(session, "setRunningOps", Q_ARG(QVariant, redeemOnly)));
    QTest::qWait(kSettleMs);
    CHECK(showsText(contentOf(wallet), QStringLiteral("No fixed rate yet")));
    CHECK(showsText(contentOf(wallet), QStringLiteral("Creating the wallet storage and taking the deposit")));
    CHECK(session->setProperty("aliasStage", QStringLiteral("Building tunnels")));
    QTest::qWait(kSettleMs);
    CHECK(showsText(contentOf(wallet), QStringLiteral("Building tunnels")));
    shoot(window, QStringLiteral("5f-deposit-stage"));
    CHECK(session->setProperty("aliasStage", QString()));
    CHECK(QMetaObject::invokeMethod(session, "setRunningOps", Q_ARG(QVariant, QStringList())));
    QTest::qWait(kSettleMs);
    CHECK(!showsText(contentOf(wallet), QStringLiteral("Creating the wallet storage and taking the deposit")));
    CHECK(takeButton->isVisible());
    CHECK(!showsText(contentOf(wallet), QStringLiteral("10 USD paid for the wallet storage")));
    paid[QStringLiteral("takeable")] = 0;
    paid[QStringLiteral("feeUsd")] = 0;
    paid[QStringLiteral("storageUsd")] = 10;
    paidRows[0] = paid;
    paidWallet[QStringLiteral("deposits")] = paidRows;
    CHECK(session->setProperty("aliasWallet", paidWallet));
    QTest::qWait(kSettleMs);
    CHECK(showsText(contentOf(wallet), QStringLiteral("Credited to the wallet: 10.00 USD")));
    CHECK(showsText(contentOf(wallet), QStringLiteral("10 USD paid for the wallet storage")));
    shoot(window, QStringLiteral("5g-deposit-taken"));

    QVariantMap expiredWallet = unpaidWallet;
    expiredWallet[QStringLiteral("balanceUsd")] = 0;
    expiredWallet[QStringLiteral("expiredUsd")] = 30;
    const QString expiredText = QStringLiteral("30 USD expired: the wallet was offline for too long");
    CHECK(!showsText(contentOf(wallet), expiredText));
    CHECK(session->setProperty("aliasWallet", expiredWallet));
    QTest::qWait(kSettleMs);
    CHECK(showsText(contentOf(wallet), expiredText));
    shoot(window, QStringLiteral("5j-expired-wallet"));
    CHECK(QMetaObject::invokeMethod(contentOf(wallet)->findChild<QQuickItem*>(QStringLiteral("forgetExpired")), "clicked"));
    QTest::qWait(kSettleMs);
    CHECK(!showsText(contentOf(wallet), expiredText));

    QVariantMap bareWallet = unpaidWallet;
    bareWallet[QStringLiteral("ready")] = false;
    bareWallet[QStringLiteral("balanceUsd")] = 10;
    bareWallet[QStringLiteral("storageFeeUsd")] = 10;
    CHECK(session->setProperty("aliasWallet", bareWallet));
    QTest::qWait(kSettleMs);
    shoot(window, QStringLiteral("5h-storage-offer"));
    QQuickItem* const makeStorage
        = itemWith(contentOf(wallet), "text", QStringLiteral("Create the wallet storage for 10 USD"));
    CHECK(!showsText(contentOf(wallet), QStringLiteral("Wallet storage created")));
    CHECK(QMetaObject::invokeMethod(makeStorage, "clicked"));
    QTest::qWait(kSettleMs);
    CHECK(!makeStorage->isVisible());
    CHECK(showsText(contentOf(wallet), QStringLiteral("Wallet storage created")));
    shoot(window, QStringLiteral("5i-storage-created"));
    CHECK(session->setProperty("aliasWallet", unpaidWallet));
    QTest::qWait(kSettleMs);

    constexpr int kSentUsd = 7;
    QObject* const send = popupOf(wallet, "AliasSendWindow");
    CHECK(QMetaObject::invokeMethod(send, "open"));
    QTest::qWait(kSettleMs);
    QQuickItem* const makeCode = itemWith(contentOf(send), "text", QStringLiteral("Make a code"));
    CHECK(!makeCode->isEnabled());
    CHECK(itemWith(contentOf(send), "label", QStringLiteral("Sum, USD"))->setProperty("text", QString::number(kSentUsd)));
    QTest::qWait(kSettleMs);
    CHECK(makeCode->isEnabled());
    shoot(window, QStringLiteral("7-send-sum"));
    CHECK(QMetaObject::invokeMethod(makeCode, "clicked"));
    QTest::qWait(kSettleMs);
    CHECK(session->property("givenUsd").toInt() == kSentUsd);
    CHECK(showsText(contentOf(send), QStringLiteral("7 USD left the wallet")));
    CHECK(!makeCode->isVisible());
    shoot(window, QStringLiteral("8-send-code"));
    CHECK(QMetaObject::invokeMethod(send, "close"));
    QTest::qWait(kSettleMs);

    CHECK(showsText(contentOf(wallet), QStringLiteral("Recent transfers")));
    shoot(window, QStringLiteral("8a-wallet-sent"));
    CHECK(QMetaObject::invokeMethod(itemWith(contentOf(wallet), "text", QStringLiteral("Show the code")), "clicked"));
    QTest::qWait(kSettleMs);
    CHECK(session->property("shownGift").toString() == QStringLiteral("gift0"));
    CHECK(send->property("opened").toBool());
    CHECK(showsText(contentOf(send), QStringLiteral("7 USD left the wallet")));
    CHECK(QMetaObject::invokeMethod(
        itemWith(contentOf(send), "text", QStringLiteral("Return to the wallet")), "clicked"));
    QTest::qWait(kSettleMs);
    CHECK(session->property("returnedGift").toString() == QStringLiteral("gift0"));
    CHECK(!send->property("opened").toBool());

    QObject* const take = popupOf(wallet, "AliasTakeWindow");
    CHECK(QMetaObject::invokeMethod(take, "open"));
    QTest::qWait(kSettleMs);
    CHECK(itemWith(contentOf(take), "label", QStringLiteral("Transfer code"))->setProperty("text", QStringLiteral("code")));
    QTest::qWait(kSettleMs);
    CHECK(QMetaObject::invokeMethod(itemWith(contentOf(take), "text", QStringLiteral("Receive")), "clicked"));
    QTest::qWait(kSettleMs);
    CHECK(session->property("takenCode").toString() == QStringLiteral("code"));
    CHECK(showsText(contentOf(take), QStringLiteral("7 USD received")));
    shoot(window, QStringLiteral("9-take-done"));
    CHECK(QMetaObject::invokeMethod(take, "close"));
    QTest::qWait(kSettleMs);

    CHECK(QMetaObject::invokeMethod(wallet, "close"));
    QTest::qWait(kSettleMs);

    {
        QObject* const one = popupOf(page, "AliasWindow");
        CHECK(one->setProperty("alias", QStringLiteral("name1")));
        CHECK(QMetaObject::invokeMethod(one, "open"));
        QTest::qWait(kSettleMs);
        CHECK(showsText(contentOf(one), QStringLiteral("Paid until 2027-12-09")));
        QQuickItem* const renew = itemWith(contentOf(one), "text", QStringLiteral("Renew for a year"));
        CHECK(renew->isEnabled());
        CHECK(QMetaObject::invokeMethod(renew, "clicked"));
        QTest::qWait(kSettleMs);
        CHECK(showsText(contentOf(one), QStringLiteral("An alias is paid for at most 2 years ahead")));
        CHECK(session->property("renewed").toString().isEmpty());
        shoot(window, QStringLiteral("11-renew-too-far"));
        CHECK(QMetaObject::invokeMethod(one, "close"));
        QTest::qWait(kSettleMs);

        CHECK(one->setProperty("alias", QStringLiteral("name0")));
        CHECK(QMetaObject::invokeMethod(one, "open"));
        QTest::qWait(kSettleMs);
        CHECK(!showsText(contentOf(one), QStringLiteral("An alias is paid for at most 2 years ahead")));
        CHECK(QMetaObject::invokeMethod(renew, "clicked"));
        QTest::qWait(kSettleMs);
        CHECK(session->property("renewed").toString().isEmpty());
        shoot(window, QStringLiteral("11b-renew-question"));
        QObject* const question = popupOf(one, "BotConfirm");
        CHECK(question->property("text").toString()
            == QStringLiteral("%1 USD will be taken from the wallet").arg(one->property("renewPrice").toInt()));
        CHECK(QMetaObject::invokeMethod(question, "reject"));
        QTest::qWait(kSettleMs);
        CHECK(session->property("renewed").toString().isEmpty());
        CHECK(QMetaObject::invokeMethod(renew, "clicked"));
        QTest::qWait(kSettleMs);
        CHECK(QMetaObject::invokeMethod(question, "accept"));
        QTest::qWait(kSettleMs);
        CHECK(session->property("renewed").toString() == QStringLiteral("name0"));
        CHECK(!renew->isEnabled());
        QQuickItem* const queued = itemWith(contentOf(one), "text", QStringLiteral("In the queue"));
        const QRectF renewRect = renew->mapRectToScene(QRectF(0, 0, renew->width(), renew->height()));
        const QRectF noteRect = queued->mapRectToScene(QRectF(0, 0, queued->width(), queued->height()));
        QQuickItem* const offer = itemWith(contentOf(one), "text", QStringLiteral("Make an offer code"));
        const QRectF offerRect = offer->mapRectToScene(QRectF(0, 0, offer->width(), offer->height()));
        CHECK(noteRect.top() >= renewRect.bottom() && noteRect.bottom() <= offerRect.top());
        shoot(window, QStringLiteral("11a-renew-queued"));
        CHECK(QMetaObject::invokeMethod(session, "setRunningOps", Q_ARG(QVariant, QStringList{QStringLiteral("alias-renew-name0")})));
        CHECK(QMetaObject::invokeMethod(session, "setRunningOps", Q_ARG(QVariant, QStringList())));
        QTest::qWait(kSettleMs);
        CHECK(renew->isEnabled());

        const QVariantMap richWallet = session->property("aliasWallet").toMap();
        QVariantMap poorWallet = richWallet;
        poorWallet[QStringLiteral("balanceUsd")] = 1;
        CHECK(session->setProperty("aliasWallet", poorWallet));
        QTest::qWait(kSettleMs);
        CHECK(!renew->isEnabled());
        CHECK(session->setProperty("aliasWallet", richWallet));
        QObject* const offerField = itemWith(contentOf(one), "label", QStringLiteral("Receiving code"));
        CHECK(offerField->setProperty("text", QStringLiteral("typed")));
        CHECK(QMetaObject::invokeMethod(one, "close"));
        QTest::qWait(kSettleMs);
        CHECK(QMetaObject::invokeMethod(one, "open"));
        QTest::qWait(kSettleMs);
        CHECK(offerField->property("text").toString().isEmpty());
        CHECK(QMetaObject::invokeMethod(one, "close"));
        QTest::qWait(kSettleMs);
    }

    {
        QObject* const receive = popupOf(page, "AliasReceiveWindow");
        CHECK(QMetaObject::invokeMethod(receive, "open"));
        QTest::qWait(kSettleMs);
        QObject* const nameField = itemWith(contentOf(receive), "label", QStringLiteral("Alias to receive"));
        QObject* const offerField = itemWith(contentOf(receive), "label", QStringLiteral("Offer code"));
        CHECK(nameField->setProperty("text", QStringLiteral("stale")));
        CHECK(QMetaObject::invokeMethod(receive, "close"));
        QTest::qWait(kSettleMs);
        CHECK(QMetaObject::invokeMethod(receive, "open"));
        QTest::qWait(kSettleMs);
        CHECK(nameField->property("text").toString().isEmpty());
        CHECK(nameField->setProperty("text", QStringLiteral("gift")));
        CHECK(offerField->setProperty("text", QStringLiteral("offer")));
        QTest::qWait(kSettleMs);
        CHECK(QMetaObject::invokeMethod(itemWith(contentOf(receive), "text", QStringLiteral("Take the alias")), "clicked"));
        QTest::qWait(kSettleMs);
        CHECK(!receive->property("opened").toBool());
        CHECK(page->property("fresh").toString() == QStringLiteral("gift"));
        CHECK(rowShows(aliasList, QStringLiteral("alias"), QStringLiteral("gift")));
        shoot(window, QStringLiteral("12-received-fresh"));
    }

    {
        QObject* const buy = popupOf(page, "AliasBuyWindow");
        CHECK(QMetaObject::invokeMethod(buy, "open"));
        QTest::qWait(kSettleMs);
        CHECK(itemWith(contentOf(buy), "label", QStringLiteral("Alias, with a word after a dash if wanted"))
                  ->setProperty("text", QStringLiteral("fresh")));
        QTest::qWait(kSettleMs);
        QQuickItem* const buyButton = itemWith(contentOf(buy), "text", QStringLiteral("Buy for one year"));
        CHECK(buyButton->isEnabled());
        CHECK(QMetaObject::invokeMethod(buyButton, "clicked"));
        QTest::qWait(kSettleMs);
        CHECK(!buyButton->isEnabled());
        CHECK(showsText(contentOf(buy), QStringLiteral("In the queue")));
        shoot(window, QStringLiteral("10-buy-queued"));
        CHECK(QMetaObject::invokeMethod(session, "setRunningOps", Q_ARG(QVariant, QStringList{QStringLiteral("alias-buy-fresh")})));
        QTest::qWait(kSettleMs);
        CHECK(showsText(contentOf(buy), QStringLiteral("Waiting for the registry")));
        CHECK(session->setProperty("aliasStage", QStringLiteral("Sending the request")));
        QTest::qWait(kSettleMs);
        CHECK(showsText(contentOf(buy), QStringLiteral("Sending the request")));
        shoot(window, QStringLiteral("10a-buy-stage"));
        CHECK(session->setProperty("aliasStage", QString()));
        CHECK(QMetaObject::invokeMethod(session, "setRunningOps", Q_ARG(QVariant, QStringList())));
        QTest::qWait(kSettleMs);
        CHECK(!showsText(contentOf(buy), QStringLiteral("Waiting for the registry")));
        CHECK(buyButton->isEnabled());
        CHECK(QMetaObject::invokeMethod(buy, "close"));
        QTest::qWait(kSettleMs);
    }

    CHECK(session->setProperty("aliasWallet",
        QVariantMap{{QStringLiteral("balanceUsd"), 0}, {QStringLiteral("ready"), false},
            {QStringLiteral("deposits"), QVariantList{}}}));
    QObject* const receive = popupOf(page, "AliasReceiveWindow");
    CHECK(QMetaObject::invokeMethod(receive, "open"));
    QTest::qWait(kSettleMs);
    CHECK(!showsText(contentOf(receive), QStringLiteral("Top up")));
    CHECK(showsText(contentOf(receive), QStringLiteral("Make a receiving code")));
    shoot(window, QStringLiteral("6-receive-without-wallet"));
    for (QObject* const popup : window->findChildren<QObject*>()) {
        if (popup->inherits("QQuickPopup")) {
            popup->deleteLater();
        }
    }
    QTest::qWait(kSettleMs);
    checkBotAliases(engine);
    std::fprintf(stderr, "TestAliasesUi passed\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
