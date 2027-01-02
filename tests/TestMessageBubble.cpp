// Bazarish project (c) 2026
#include "Models.hpp"
#include "TestUtil.hpp"

#include <QPointer>
#include <QClipboard>
#include <QDir>
#include <QMap>
#include <QFile>
#include <QColor>
#include <QGuiApplication>
#include <QImage>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QTemporaryDir>
#include <QSet>
#include <QSignalSpy>
#include <QTest>
#include <QWheelEvent>

#include <cstdio>
#include <cmath>
#include <algorithm>
#include <functional>
#include <mutex>
#include <vector>

using bazarish::app::ConversationModel;
using bazarish::app::StoredMessage;
using bazarish::app::ViewLanding;

namespace {

constexpr float kHalf = 0.5F;
constexpr double kConvertedShare = 0.4;
constexpr int kPageRows = 25;
constexpr int kShortRows = 2;
constexpr int kPhotoRows = 3;
constexpr int kSettleMs = 400;
constexpr int kQuickSwitchMs = 30;
constexpr double kInsideText = 12;
constexpr qint64 kSentAt = 1'700'000'000'000;
constexpr qint64 kDayMs = 86'400'000;
constexpr qint64 kRowsPerDay = 4;
constexpr qint64 kFirstChat = 1;
constexpr qint64 kSecondChat = 101;
constexpr qint64 kThirdChat = 201;
constexpr qint64 kLandingRow = 5;
constexpr int kLongEvery = 3;
constexpr int kLongWords = 30;
constexpr qint64 kClipBytes = 4200000;

const QStringList kRealFiles = {QStringLiteral("ConversationView.qml"),
    QStringLiteral("MessageBubble.qml"), QStringLiteral("AttachmentRow.qml"), QStringLiteral("SeedRate.qml"),
    QStringLiteral("AlbumMosaic.qml"), QStringLiteral("PicturePreview.qml"), QStringLiteral("VoiceTrack.qml"), QStringLiteral("Format.js"),
    QStringLiteral("Placement.js"), QStringLiteral("Theme.qml")};
const QStringList kRealComponents = {QStringLiteral("Label"), QStringLiteral("BeamSpinner"), QStringLiteral("Icon"),
    QStringLiteral("IconButton"), QStringLiteral("MenuButton"), QStringLiteral("IconLabel"),
    QStringLiteral("ContextMenu"), QStringLiteral("ContextMenuItem"),
    QStringLiteral("CopyableError"), QStringLiteral("Fingerprint"), QStringLiteral("ScrollBoost"),
    QStringLiteral("MiddleElided")};

int failures = 0;
std::mutex warningsMutex;
QStringList warnings;

void expect(const bool ok, const char* what)
{
    std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) {
        ++failures;
    }
}

void keepWarnings(QtMsgType type, const QMessageLogContext&, const QString& message)
{
    if (type != QtDebugMsg) {
        const std::lock_guard<std::mutex> lock(warningsMutex);
        warnings << message;
    }
}

int takeWarnings()
{
    const std::lock_guard<std::mutex> lock(warningsMutex);
    for (const QString& line : warnings) {
        std::printf("    %s\n", qPrintable(line));
    }
    const int count = static_cast<int>(warnings.size());
    warnings.clear();
    return count;
}

QVector<StoredMessage> rowsFrom(const qint64 firstId, const int count)
{
    QVector<StoredMessage> rows;
    for (qint64 id = firstId; id < firstId + count; ++id) {
        StoredMessage message;
        message.id = id;
        message.orderKey = id;
        message.ts = kSentAt + id / kRowsPerDay * kDayMs;
        message.peer = QStringLiteral("peer");
        message.e2eId = QStringLiteral("e2e-%1").arg(id);
        message.type = QStringLiteral("text");
        message.outgoing = id % 2 == 0;
        message.text = QStringLiteral("message %1").arg(id);
        if (id % kLongEvery == 0) {
            message.text += QStringLiteral(" word").repeated(kLongWords);
        }
        rows << message;
    }
    return rows;
}

}  // namespace

int main(int argc, char** argv)
try {
    QGuiApplication app(argc, argv);
    const QString qmlDir = QStringLiteral(BAZARISH_QML_DIR);
    const QString stubDir = QStringLiteral(BAZARISH_BUBBLE_STUBS);
    const QString viewStubDir = QStringLiteral(BAZARISH_VIEW_STUBS);

    const QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString module = dir.filePath(QStringLiteral("Bazarish"));
    CHECK(QDir().mkpath(module));
    QString qmldir = QStringLiteral("module Bazarish\n");
    const auto add = [&](const QString& from, const QString& name) {
        CHECK(QFile::copy(from, module + '/' + name));
        if (name.endsWith(QStringLiteral(".qml"))) {
            const QString type = name.chopped(4);
            const bool singleton = type == QStringLiteral("Theme") || type == QStringLiteral("App")
                || type == QStringLiteral("Tr");
            qmldir += (singleton ? QStringLiteral("singleton ") : QString()) + type
                + QStringLiteral(" 1.0 ") + name + '\n';
        }
    };
    for (const QString& name : kRealFiles) {
        add(qmlDir + '/' + name, name);
    }
    for (const QString& type : kRealComponents) {
        add(qmlDir + QStringLiteral("/components/") + type + QStringLiteral(".qml"),
            type + QStringLiteral(".qml"));
    }
    const QStringList own = QDir(stubDir).entryList({QStringLiteral("*.qml")});
    for (const QString& name : QDir(viewStubDir).entryList({QStringLiteral("*.qml")})) {
        const bool replaced = own.contains(name) || name.endsWith(QStringLiteral("Scene.qml"))
            || QFile::exists(module + '/' + name);
        if (!replaced) {
            add(viewStubDir + '/' + name, name);
        }
    }
    for (const QString& name : own) {
        if (name == QStringLiteral("Scene.qml")) {
            CHECK(QFile::copy(stubDir + '/' + name, dir.filePath(name)));
        } else {
            add(stubDir + '/' + name, name);
        }
    }
    QFile qmldirFile(module + QStringLiteral("/qmldir"));
    CHECK(qmldirFile.open(QIODevice::WriteOnly));
    CHECK(qmldirFile.write(qmldir.toUtf8()) == qmldir.toUtf8().size());
    qmldirFile.close();

    ConversationModel rows;
    rows.setMessages(rowsFrom(kFirstChat, kPageRows), {ViewLanding::eEnd, 0});
    qInstallMessageHandler(keepWarnings);
    QQuickView view;
    view.engine()->addImportPath(dir.path());
    view.rootContext()->setContextProperty(QStringLiteral("rows"), &rows);
    view.setSource(QUrl::fromLocalFile(dir.filePath(QStringLiteral("Scene.qml"))));
    CHECK(view.status() == QQuickView::Ready);
    view.show();
    CHECK(QTest::qWaitForWindowExposed(&view));
    QTest::qWait(kSettleMs);
    QObject* const session = view.rootObject()->findChild<QObject*>(QStringLiteral("session"));
    CHECK(session != nullptr);
    QQuickItem* list = nullptr;
    for (QQuickItem* const item : view.rootObject()->findChildren<QQuickItem*>()) {
        if (item->inherits("QQuickListView") && item->property("highlightId").isValid()) {
            list = item;
        }
    }
    CHECK(list != nullptr);
    int shown = 0;
    for (QQuickItem* const item : list->property("contentItem").value<QQuickItem*>()->childItems()) {
        shown += item->property("msgE2eId").toString().startsWith(QStringLiteral("e2e-")) ? 1 : 0;
    }
    std::printf("  bubbles on screen: %d\n", shown);
    expect(shown > 0, "the list draws real bubbles");
    expect(takeWarnings() == 0, "bubbles draw their rows without a warning");

    for (QQuickItem* const item : list->property("contentItem").value<QQuickItem*>()->childItems()) {
        if (item->property("msgE2eId").toString().startsWith(QStringLiteral("e2e-"))) {
            QVariant tappable;
            CHECK(QMetaObject::invokeMethod(item, "onTappablePart", Q_RETURN_ARG(QVariant, tappable),
                Q_ARG(QVariant, QVariant::fromValue(QPointF()))));
            break;
        }
    }
    expect(takeWarnings() == 0, "a touch on a bubble reaches every part it can land on");

    {
        QVector<StoredMessage> album = rowsFrom(kFirstChat, kShortRows);
        const QString head = album.last().e2eId;
        album.last().type = QStringLiteral("image");
        album.last().text = QStringLiteral("the post");
        album.last().attName = QStringLiteral("one.jpg");
        album.last().outgoing = true;
        StoredMessage second = album.last();
        second.id += 1;
        second.orderKey += 1;
        second.e2eId = QStringLiteral("e2e-second");
        second.text.clear();
        second.attName = QStringLiteral("two.jpg");
        second.partOf = head;
        StoredMessage file = second;
        file.id += 1;
        file.orderKey += 1;
        file.e2eId = QStringLiteral("e2e-file");
        file.type = QStringLiteral("file");
        file.attName = QStringLiteral("notes.txt");
        file.attSize = 12;
        StoredMessage clip = file;
        clip.id += 1;
        clip.orderKey += 1;
        clip.e2eId = QStringLiteral("e2e-clip");
        clip.attName = QStringLiteral("trip.mp4");
        clip.attSize = kClipBytes;
        album << second << file << clip;
        rows.setMessages(album, {ViewLanding::eEnd, 0});
        QTest::qWait(kSettleMs);
        QMap<QString, qreal> topOf;
        std::function<void(QQuickItem*)> walk = [&](QQuickItem* const item) {
            const QVariant entry = item->property("entry");
            const QString name = entry.toMap().value(QStringLiteral("attName")).toString();
            const bool shown = item->isVisible() && item->height() > 0;
            if (shown && entry.isValid() && !name.isEmpty() && !topOf.contains(name)) {
                topOf.insert(name, item->mapToScene({}).y());
            }
            if (shown && item->objectName() == QStringLiteral("videoCard")) {
                topOf.insert(QStringLiteral("card"), item->mapToScene({}).y());
            }
            if (shown && item->property("text").toString().contains(QStringLiteral("the post"))
                && !topOf.contains(QStringLiteral("text"))) {
                topOf.insert(QStringLiteral("text"), item->mapToScene({}).y());
            }
            for (QQuickItem* const child : item->childItems()) {
                walk(child);
            }
        };
        walk(list->property("contentItem").value<QQuickItem*>());
        const QStringList order{QStringLiteral("one.jpg"), QStringLiteral("card"), QStringLiteral("text"),
            file.attName};
        bool ordered = true;
        for (qsizetype at = 0; at < order.size(); ++at) {
            ordered = ordered && topOf.contains(order[at])
                && (at == 0 || topOf.value(order[at - 1]) < topOf.value(order[at]));
        }
        expect(ordered, "an album draws pictures, then video cards, then its text, then its files");
        const QString albumShots = qEnvironmentVariable("BAZARISH_SHOT_DIR");
        if (!albumShots.isEmpty()) {
            expect(view.grabWindow().save(albumShots + QStringLiteral("/6-album-bubble.png")), "the album bubble is shot");
        }
        expect(takeWarnings() == 0, "an album draws without a warning");
    }
    for (const QString& type : {QStringLiteral("image"), QStringLiteral("video")}) {
        QVector<StoredMessage> single = rowsFrom(kFirstChat, kShortRows);
        single.last().type = type;
        single.last().text = QStringLiteral("the caption");
        single.last().attName = type == QStringLiteral("image") ? QStringLiteral("one.jpg") : QStringLiteral("clip.mp4");
        single.last().attSize = kClipBytes;
        rows.setMessages(single, {ViewLanding::eEnd, 0});
        QTest::qWait(kSettleMs);
        qreal mediaTop = -1;
        qreal textTop = -1;
        std::function<void(QQuickItem*)> walk = [&](QQuickItem* const item) {
            const bool shown = item->isVisible() && item->height() > 0;
            const bool media = item->objectName() == QStringLiteral("videoCard")
                || item->property("reason").toString() == QStringLiteral("Broken picture");
            if (shown && media && mediaTop < 0) {
                mediaTop = item->mapToScene({}).y();
            }
            if (shown && textTop < 0 && item->property("text").toString().contains(QStringLiteral("the caption"))) {
                textTop = item->mapToScene({}).y();
            }
            for (QQuickItem* const child : item->childItems()) {
                walk(child);
            }
        };
        walk(list->property("contentItem").value<QQuickItem*>());
        expect(mediaTop >= 0 && textTop > mediaTop, "a single picture or video draws above its text");
        const QString singleShots = qEnvironmentVariable("BAZARISH_SHOT_DIR");
        if (!singleShots.isEmpty()) {
            expect(view.grabWindow().save(singleShots + QStringLiteral("/6-single-") + type + QStringLiteral(".png")),
                "the single media bubble is shot");
        }
    }

    {
        QVector<StoredMessage> pinned = rowsFrom(kFirstChat, kShortRows);
        pinned[0].pinnedMessage = true;
        pinned[1].pinnedMessage = true;
        rows.setMessages(pinned, {ViewLanding::eEnd, 0});
        CHECK(session->setProperty("activePins", QVariantList{pinned[0].id, pinned[1].id}));
        QTest::qWait(kSettleMs);
        QSet<qint64> marked;
        std::function<void(QQuickItem*)> walk = [&](QQuickItem* const item) {
            if (item->objectName() == QStringLiteral("pinMark") && item->isVisible()) {
                for (QQuickItem* up = item->parentItem(); up != nullptr; up = up->parentItem()) {
                    const QVariant entry = up->property("ownEntry");
                    if (entry.isValid()) {
                        marked.insert(entry.toMap().value(QStringLiteral("msgId")).toLongLong());
                        break;
                    }
                }
            }
            for (QQuickItem* const child : item->childItems()) {
                walk(child);
            }
        };
        walk(list->property("contentItem").value<QQuickItem*>());
        expect(marked == QSet<qint64>{pinned[0].id, pinned[1].id}, "a pushpin marks the pinned bubbles and no other");
        expect(takeWarnings() == 0, "pins draw without a warning");
        const QString shots = qEnvironmentVariable("BAZARISH_SHOT_DIR");
        if (!shots.isEmpty()) {
            expect(view.grabWindow().save(shots + QStringLiteral("/8-pins.png")), "the pins are shot");
        }
        CHECK(session->setProperty("activePins", QVariantList{}));
    }

    {
        QVector<StoredMessage> folder = rowsFrom(kFirstChat, kShortRows);
        folder.last().type = QStringLiteral("file");
        folder.last().outgoing = false;
        folder.last().text.clear();
        folder.last().attName = QStringLiteral("holiday photos");
        folder.last().attMime = QStringLiteral("inode/directory");
        folder.last().attSize = 123456789;
        folder.first().type = QStringLiteral("file");
        folder.first().outgoing = false;
        folder.first().text.clear();
        folder.first().attName = QStringLiteral("report.pdf");
        folder.first().attMime = QStringLiteral("application/pdf");
        folder.first().attSize = 1234567;
        rows.setMessages(folder, {ViewLanding::eEnd, 0});
        QTest::qWait(kSettleMs);
        QStringList marked;
        std::function<void(QQuickItem*)> walk = [&](QQuickItem* const item) {
            const QVariant entry = item->property("entry");
            if (entry.isValid() && item->isVisible()) {
                for (QQuickItem* const part : item->findChildren<QQuickItem*>()) {
                    if (part->isVisible() && part->property("name").toString() == QStringLiteral("folder")
                        && part->parentItem() != nullptr && !part->parentItem()->inherits("QQuickAbstractButton")) {
                        marked << entry.toMap().value(QStringLiteral("attName")).toString();
                    }
                }
            }
            for (QQuickItem* const child : item->childItems()) {
                walk(child);
            }
        };
        walk(list->property("contentItem").value<QQuickItem*>());
        marked.removeDuplicates();
        expect(marked == QStringList{QStringLiteral("holiday photos")}, "a folder, and only a folder, shows the folder mark");
        expect(takeWarnings() == 0, "a folder draws without a warning");
        const QString shots = qEnvironmentVariable("BAZARISH_SHOT_DIR");
        if (!shots.isEmpty()) {
            expect(view.grabWindow().save(shots + QStringLiteral("/6-folder-bubble.png")), "the folder bubble is shot");
        }
    }
    {
        QVector<StoredMessage> video = rowsFrom(kFirstChat, kShortRows);
        video.last().type = QStringLiteral("video");
        video.last().text.clear();
        video.last().attName = QStringLiteral("clip.mp4");
        video.last().attMime = QStringLiteral("video/mp4");
        video.last().attSize = 123456789;
        rows.setMessages(video, {ViewLanding::eEnd, 0});
        QTest::qWait(kSettleMs);
        QQuickItem* card = nullptr;
        std::function<void(QQuickItem*)> seek = [&](QQuickItem* const item) {
            if (item->objectName() == QStringLiteral("videoCard") && item->isVisible()) {
                card = item;
            }
            for (QQuickItem* const child : item->childItems()) {
                seek(child);
            }
        };
        seek(list->property("contentItem").value<QQuickItem*>());
        CHECK(card != nullptr);
        QQuickItem* bubble = card;
        while (bubble != nullptr && !bubble->property("msgE2eId").isValid()) {
            bubble = bubble->parentItem();
        }
        CHECK(bubble != nullptr);
        QVariant tappable;
        CHECK(QMetaObject::invokeMethod(bubble, "onTappablePart", Q_RETURN_ARG(QVariant, tappable),
            Q_ARG(QVariant, QVariant::fromValue(card->mapToScene(QPointF(card->width() / 2, card->height() / 2))))));
        expect(tappable.toBool(), "a tap on a video plays it and asks for no reaction");
    }

    {
        QVector<StoredMessage> replies = rowsFrom(kFirstChat, kShortRows);
        replies.last().attRef = QStringLiteral("story-1");
        replies.last().text = QStringLiteral("Nice view");
        replies[replies.size() - 2].attRef = QStringLiteral("story-2");
        replies[replies.size() - 2].text = QStringLiteral("\U0001F525");
        constexpr int kThumbEdge = 96;
        QImage thumb(kThumbEdge, kThumbEdge, QImage::Format_RGB32);
        thumb.fill(QColor(0x2e, 0x7d, 0x6b));
        const QString thumbPath = dir.filePath(QStringLiteral("thumb.png"));
        CHECK(thumb.save(thumbPath));
        CHECK(session->setProperty("picture", QUrl::fromLocalFile(thumbPath).toString()));
        rows.setMessages(replies, {ViewLanding::eEnd, 0});
        QTest::qWait(kSettleMs);
        int quotes = 0;
        std::function<void(QQuickItem*)> count = [&](QQuickItem* const item) {
            const QString text = item->property("text").toString();
            if (item->isVisible() && (text == QStringLiteral("Reply to a story") || text == QStringLiteral("Reply to your story"))) {
                ++quotes;
            }
            for (QQuickItem* const child : item->childItems()) {
                count(child);
            }
        };
        count(list->property("contentItem").value<QQuickItem*>());
        expect(quotes == 2, "a reply to a story names the story above its text");
        QQuickItem* quote = nullptr;
        std::function<void(QQuickItem*)> seekQuote = [&](QQuickItem* const item) {
            if (item->isVisible() && item->property("text").toString() == QStringLiteral("Reply to a story")) {
                quote = item;
            }
            for (QQuickItem* const child : item->childItems()) {
                seekQuote(child);
            }
        };
        seekQuote(list->property("contentItem").value<QQuickItem*>());
        CHECK(quote != nullptr);
        QQuickItem* replyBubble = quote;
        while (replyBubble != nullptr && !replyBubble->property("msgE2eId").isValid()) {
            replyBubble = replyBubble->parentItem();
        }
        CHECK(replyBubble != nullptr);
        QSignalSpy storyAsked(replyBubble, SIGNAL(storyRequested(QString)));
        QTest::mouseClick(&view, Qt::LeftButton, {},
            quote->mapToScene(QPointF(quote->width() / 2, quote->height() / 2)).toPoint());
        QTest::qWait(kSettleMs);
        expect(storyAsked.size() == 1 && storyAsked.first().first().toString().startsWith(QStringLiteral("story-")),
            "a tap on the story quote asks for that story");
        expect(takeWarnings() == 0, "a reply to a story draws without a warning");
        const QString shots = qEnvironmentVariable("BAZARISH_SHOT_DIR");
        if (!shots.isEmpty()) {
            expect(view.grabWindow().save(shots + QStringLiteral("/7-story-reply.png")), "the story reply is shot");
        }
    }

    {
        QVector<StoredMessage> converting = rowsFrom(kFirstChat, kShortRows);
        StoredMessage& clip = converting.last();
        clip.type = QStringLiteral("video");
        clip.outgoing = true;
        clip.text.clear();
        clip.attName = QStringLiteral("holiday.mov");
        clip.attMime = QStringLiteral("video/quicktime");
        clip.attSize = 734003200;
        rows.setMessages(converting, {ViewLanding::eEnd, 0});
        const QString stage = QStringLiteral("Converting...");
        rows.setTransferStageForId(clip.id, stage);
        rows.setUploadProgressForId(clip.id, kConvertedShare);
        QTest::qWait(kSettleMs);
        QQuickItem* card = nullptr;
        std::function<void(QQuickItem*)> seek = [&](QQuickItem* const item) {
            if (item->objectName() == QStringLiteral("videoCard") && item->isVisible()) {
                card = item;
            }
            for (QQuickItem* const child : item->childItems()) {
                seek(child);
            }
        };
        seek(list->property("contentItem").value<QQuickItem*>());
        CHECK(card != nullptr);
        expect(card->property("stage").toString() == stage && card->property("sending").toBool()
                && card->property("progress").toDouble() == kConvertedShare,
            "a video being converted hands its stage and progress to its card");
        expect(takeWarnings() == 0, "a video being converted draws without a warning");
    }

    {
        QVector<StoredMessage> files = rowsFrom(kFirstChat, kShortRows);
        const QString shortName = QStringLiteral("a.mp3");
        const QString longName = QStringLiteral("a sound with a name far longer than any bubble could hold.mp3");
        for (StoredMessage* const file : {&files.first(), &files.last()}) {
            file->type = QStringLiteral("file");
            file->outgoing = true;
            file->text.clear();
            file->attMime = QStringLiteral("audio/mpeg");
            file->attSize = 1234567;
        }
        files.first().attName = shortName;
        files.last().attName = longName;
        rows.setMessages(files, {ViewLanding::eEnd, 0});
        const QString seeding = QStringLiteral("seeding:999:1024000");
        rows.setSeedStateForId(files.last().id, seeding);
        rows.setSeedStateForId(files.first().id, QStringLiteral("stopped"));
        QTest::qWait(kSettleMs);
        QMap<QString, qreal> widths;
        QList<QQuickItem*> rates;
        std::function<void(QQuickItem*, bool)> walk = [&](QQuickItem* const item, const bool inRow) {
            const QVariant entry = item->property("entry");
            if (entry.isValid() && item->isVisible()) {
                widths.insert(entry.toMap().value(QStringLiteral("attName")).toString(), item->width());
            }
            if (item->isVisible() && item->property("seedState").toString() == seeding) {
                rates << item;
                expect(!inRow, "the rate is in the header, not in the file's row");
            }
            for (QQuickItem* const child : item->childItems()) {
                walk(child, inRow || entry.isValid());
            }
        };
        walk(list->property("contentItem").value<QQuickItem*>(), false);
        expect(widths.contains(shortName) && widths.contains(longName)
                && qFuzzyCompare(widths.value(shortName), widths.value(longName)),
            "a file's bubble is as wide whatever its name");
        expect(rates.size() == 1, "the seeding file shows its rate once");
        int seedButtons = 0;
        std::function<void(QQuickItem*)> count = [&](QQuickItem* const item) {
            if (item->isVisible() && item->inherits("QQuickAbstractButton")
                && item->property("iconName").toString() == QStringLiteral("up")) {
                ++seedButtons;
            }
            for (QQuickItem* const child : item->childItems()) {
                count(child);
            }
        };
        count(list->property("contentItem").value<QQuickItem*>());
        expect(seedButtons == 1, "a stopped share offers to seed again by an up arrow");
        for (QQuickItem* const rate : rates) {
            for (QQuickItem* const part : rate->findChildren<QQuickItem*>()) {
                expect(!part->property("truncated").toBool(), "the widest rate fits the header");
            }
        }
        expect(takeWarnings() == 0, "a seeding file draws without a warning");
        const QString shots = qEnvironmentVariable("BAZARISH_SHOT_DIR");
        if (!shots.isEmpty()) {
            expect(view.grabWindow().save(shots + QStringLiteral("/7-file-rate.png")), "the file bubbles are shot");
        }
    }

    rows.setMessages(rowsFrom(kThirdChat, kPageRows), {ViewLanding::eUnread, kThirdChat + kLandingRow});
    QTest::qWait(kSettleMs);
    rows.setMessages(rowsFrom(kFirstChat, kPageRows), {ViewLanding::eMessage, kFirstChat + kLandingRow});
    QTest::qWait(kSettleMs);
    expect(takeWarnings() == 0, "a chat opened at its unread or at a found message warns of nothing");

    rows.setMessages(rowsFrom(kThirdChat, kShortRows), {ViewLanding::eEnd, 0});
    QTest::qWait(kSettleMs);
    expect(takeWarnings() == 0, "a switch from the middle of a chat to a shorter one warns of nothing");

    for (int wait = kQuickSwitchMs; wait < kSettleMs; wait += kQuickSwitchMs) {
        rows.setMessages(rowsFrom(kThirdChat, kPageRows), {ViewLanding::eUnread, kThirdChat + kLandingRow});
        QTest::qWait(wait);
        rows.setMessages(rowsFrom(kFirstChat, kPageRows), {ViewLanding::eMessage, kFirstChat + kLandingRow});
        QTest::qWait(wait);
        rows.setMessages(rowsFrom(kThirdChat, kShortRows), {ViewLanding::eEnd, 0});
        QTest::qWait(wait);
    }
    expect(takeWarnings() == 0, "chats switched while their bubbles are being built warn of nothing");

    {
        constexpr int kOlderPages = 4;
        constexpr qint64 kNewestPageFirst = kFirstChat + kOlderPages * kPageRows;
        rows.setMessages(rowsFrom(kNewestPageFirst, kPageRows), {ViewLanding::eEnd, 0});
        QTest::qWait(kSettleMs);
        qint64 oldestLoaded = kNewestPageFirst;
        constexpr double kSlowStep = 3;
        constexpr int kFrameMs = 16;
        constexpr double kJerkPixels = 1;
        const auto rowAt = [list](const double y) {
            int index = -1;
            QMetaObject::invokeMethod(list, "indexAt", Q_RETURN_ARG(int, index),
                Q_ARG(qreal, list->width() / 2), Q_ARG(qreal, y));
            QQuickItem* item = nullptr;
            QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem*, item),
                Q_ARG(int, index));
            return item;
        };
        int jerks = 0;
        double worst = 0;
        QPointer<QQuickItem> tracked;
        double seenAt = 0;
        constexpr int kMostSteps = 4000;
        CHECK(list->setProperty("stickToBottom", false));
        for (int step = 0; step < kMostSteps
             && list->property("contentY").toDouble() - list->property("originY").toDouble() > kSlowStep;
             ++step) {
            const double top = list->property("contentY").toDouble();
            if (tracked.isNull()) {
                tracked = rowAt(top + list->height() / 2);
                seenAt = tracked.isNull() ? 0 : tracked->y() - top;
            }
            if (top - list->property("originY").toDouble() < list->height() && oldestLoaded > kFirstChat) {
                oldestLoaded -= kPageRows;
                rows.prependMessages(rowsFrom(oldestLoaded, kPageRows));
                QTest::qWait(kFrameMs);
                if (!tracked.isNull()) {
                    const double shifted = tracked->y() - list->property("contentY").toDouble();
                    if (std::abs(shifted - seenAt) > kJerkPixels) {
                        ++jerks;
                        worst = std::max(worst, std::abs(shifted - seenAt));
                    }
                    seenAt = shifted;
                }
            }
            list->setProperty("contentY", list->property("contentY").toDouble() - kSlowStep);
            QTest::qWait(kFrameMs);
            if (tracked.isNull()) {
                continue;
            }
            const double now = tracked->y() - list->property("contentY").toDouble();
            const double off = std::abs(now - seenAt - kSlowStep);
            if (off > kJerkPixels) {
                ++jerks;
                worst = std::max(worst, off);
            }
            seenAt = now;
            if (now > list->height()) {
                tracked.clear();
            }
        }
        std::printf("  slow scroll back over %d rows: %d jerks, the worst %.1f px\n", rows.rowCount(), jerks, worst);
        expect(jerks == 0, "a slow scroll back moves every row by the scroll and no more");
    }

    {
        constexpr int kOlderPages = 4;
        constexpr qint64 kNewestPageFirst = kFirstChat + kOlderPages * kPageRows;
        rows.setMessages(rowsFrom(kNewestPageFirst, kPageRows), {ViewLanding::eEnd, 0});
        QTest::qWait(kSettleMs);
        qint64 oldestLoaded = kNewestPageFirst;
        constexpr int kNotchAngle = 120;
        constexpr int kFrameMs = 16;
        constexpr int kFramesPerNotch = 12;
        constexpr int kMostNotches = 300;
        constexpr double kJerkPixels = 1;
        const QPointF inWindow = list->mapToScene(QPointF(list->width() / 2, list->height() / 2));
        int jerks = 0;
        double worst = 0;
        QPointer<QQuickItem> tracked;
        double seenAt = 0;
        int notches = 0;
        for (; notches < kMostNotches
             && list->property("contentY").toDouble() - list->property("originY").toDouble() > 1;
             ++notches) {
            if (tracked.isNull()) {
                int index = -1;
                QMetaObject::invokeMethod(list, "indexAt", Q_RETURN_ARG(int, index),
                    Q_ARG(qreal, list->width() / 2),
                    Q_ARG(qreal, list->property("contentY").toDouble() + list->height() / 2));
                QQuickItem* item = nullptr;
                QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem*, item),
                    Q_ARG(int, index));
                tracked = item;
                seenAt = tracked.isNull() ? 0 : tracked->y() - list->property("contentY").toDouble();
            }
            QWheelEvent notch(inWindow, view.mapToGlobal(inWindow), QPoint(), QPoint(0, kNotchAngle),
                Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(&view, &notch);
            for (int frame = 0; frame < kFramesPerNotch; ++frame) {
                QTest::qWait(kFrameMs);
                const double top = list->property("contentY").toDouble();
                if (top - list->property("originY").toDouble() < list->height()
                    && oldestLoaded > kFirstChat) {
                    oldestLoaded -= kPageRows;
                    rows.prependMessages(rowsFrom(oldestLoaded, kPageRows));
                }
                if (tracked.isNull()) {
                    continue;
                }
                const double now = tracked->y() - list->property("contentY").toDouble();
                if (now < seenAt - kJerkPixels) {
                    ++jerks;
                    worst = std::max(worst, seenAt - now);
                }
                seenAt = now;
                if (now > list->height()) {
                    tracked.clear();
                }
            }
        }
        std::printf("  wheel back over %d rows in %d notches: %d jerks, the worst %.1f px\n",
            rows.rowCount(), notches, jerks, worst);
        expect(jerks == 0, "a wheel back through the history never jumps against the wheel");
    }

    {
        ConversationModel said;
        said.setMessages(rowsFrom(kFirstChat, kShortRows), {ViewLanding::eEnd, 0});
        CHECK(session->setProperty("conversation", QVariant::fromValue<QObject*>(&said)));
        QTest::qWait(kSettleMs);
        std::function<void(QQuickItem*, const std::function<void(QQuickItem*)>&)> walk
            = [&walk](QQuickItem* item, const std::function<void(QQuickItem*)>& see) {
                  see(item);
                  for (QQuickItem* const child : item->childItems()) {
                      walk(child, see);
                  }
              };
        QQuickItem* text = nullptr;
        walk(view.contentItem(), [&text](QQuickItem* item) {
            if (item->inherits("QQuickTextEdit") && item->isVisible() && item->property("length").toInt() > 0) {
                text = item;
            }
        });
        CHECK(text != nullptr);
        const QPoint at = text->mapToScene(QPointF(kInsideText, text->height() / 2)).toPoint();
        QTest::mouseDClick(&view, Qt::LeftButton, {}, at);
        QTest::qWait(kSettleMs);
        const QString chosen = text->property("selectedText").toString();
        expect(!chosen.isEmpty(), "a double click selects a word of the bubble");
        QTest::mouseClick(&view, Qt::RightButton, {}, at);
        QTest::qWait(kSettleMs);
        expect(text->property("selectedText").toString() == chosen, "the menu leaves the selection as it was");
        QQuickItem* copy = nullptr;
        walk(view.contentItem(), [&copy](QQuickItem* item) {
            if (item->isVisible() && item->property("text").toString() == QStringLiteral("Copy")
                && item->property("iconName").isValid()) {
                copy = item;
            }
        });
        if (const QString shots = qEnvironmentVariable("BAZARISH_SHOT_DIR"); !shots.isEmpty()) {
            CHECK(view.grabWindow().save(shots + QStringLiteral("/bubble-menu.png")));
        }
        expect(copy != nullptr, "the menu offers to copy the selection");
        if (copy != nullptr) {
            const QPoint inMenu = copy->mapToScene(QPointF(copy->width() / 2, 1)).toPoint();
            const QColor menu = view.grabWindow().pixelColor(inMenu);
            expect(menu.lightnessF() < kHalf, "over a light chat the menu is dark");
            QGuiApplication::clipboard()->clear();
            CHECK(QMetaObject::invokeMethod(copy, "triggered"));
            expect(QGuiApplication::clipboard()->text() == chosen, "it copies the selected text alone");
        }
        QTest::keyClick(&view, Qt::Key_Escape);
        QTest::qWait(kSettleMs);
        QTest::mouseClick(&view, Qt::LeftButton, {}, at);
        QTest::qWait(kSettleMs);
        expect(text->property("selectedText").toString().isEmpty(), "a click takes the selection away");

        QObject* const platform = view.engine()->singletonInstance<QObject*>("Bazarish", "App");
        CHECK(platform != nullptr);
        CHECK(platform->setProperty("mobile", true));
        QTest::mouseClick(&view, Qt::RightButton, {}, at);
        QTest::qWait(kSettleMs);
        QQuickItem* select = nullptr;
        walk(view.contentItem(), [&select](QQuickItem* item) {
            if (item->isVisible() && item->property("text").toString() == QStringLiteral("Select text")
                && item->property("iconName").isValid()) {
                select = item;
            }
        });
        expect(select != nullptr, "on a phone the menu offers to select the text");
        if (select != nullptr) {
            QTest::mouseClick(&view, Qt::LeftButton, {},
                select->mapToScene(QPointF(select->width() / 2, select->height() / 2)).toPoint());
            QTest::qWait(kSettleMs);
            expect(!text->property("selectedText").toString().isEmpty(),
                "the text stays selected once the menu is gone");
            if (const QString shots = qEnvironmentVariable("BAZARISH_SHOT_DIR"); !shots.isEmpty()) {
                CHECK(view.grabWindow().save(shots + QStringLiteral("/bubble-selected.png")));
            }
        }
        CHECK(platform->setProperty("mobile", false));
        CHECK(session->setProperty("conversation", QVariant::fromValue<QObject*>(nullptr)));
        QTest::qWait(kSettleMs);
    }

    {
        const QStringList names = {QStringLiteral("Bob"), QStringLiteral("The Bathtub"),
            QStringLiteral("The Bathtub Gin Appreciation Society"),
            QStringLiteral("Bartholomew Montgomery-Featherstonehaugh of Greater Nottingham")};
        QVector<StoredMessage> invites = rowsFrom(kFirstChat, static_cast<int>(names.size()));
        for (qsizetype at = 0; at < names.size(); ++at) {
            invites[at].text = QStringLiteral("[%1] a public group").arg(names[at]);
            invites[at].outgoing = false;
        }
        ConversationModel plates;
        plates.setMessages(invites, {ViewLanding::eEnd, 0});
        CHECK(session->setProperty("conversation", QVariant::fromValue<QObject*>(&plates)));
        QTest::qWait(kSettleMs);
        if (const QString shots = qEnvironmentVariable("BAZARISH_SHOT_DIR"); !shots.isEmpty()) {
            CHECK(view.grabWindow().save(shots + QStringLiteral("/invite-plates.png")));
        }
        QMap<QString, QQuickItem*> shownNames;
        QList<qreal> buttonTops;
        std::function<void(QQuickItem*)> look = [&](QQuickItem* const item) {
            const QString text = item->property("text").toString();
            if (item->isVisible() && names.contains(text) && item->property("truncated").isValid()) {
                shownNames.insert(text, item);
            }
            if (item->isVisible() && text == QStringLiteral("Write") && item->inherits("QQuickButton")) {
                buttonTops << item->mapToScene({}).y();
            }
            for (QQuickItem* const child : item->childItems()) {
                look(child);
            }
        };
        look(view.contentItem());
        CHECK(shownNames.size() == names.size() && buttonTops.size() == names.size());
        std::sort(buttonTops.begin(), buttonTops.end());
        for (qsizetype at = 0; at < names.size(); ++at) {
            QQuickItem* const name = shownNames.value(names[at]);
            expect(!name->property("truncated").toBool()
                    && name->property("contentWidth").toReal() <= name->width() + 1,
                "an invite shows its whole name");
            const qreal bottom = name->mapToScene(QPointF(0, name->height())).y();
            expect((buttonTops[at] >= bottom) == (at >= 2), "the buttons go below a name only when it needs the line");
        }
        CHECK(session->setProperty("conversation", QVariant::fromValue<QObject*>(nullptr)));
        QTest::qWait(kSettleMs);
    }

    {
        constexpr int kPhotoWidth = 1200;
        constexpr int kPhotoHeight = 800;
        QImage photo(kPhotoWidth, kPhotoHeight, QImage::Format_RGB32);
        for (int y = 0; y < kPhotoHeight; ++y) {
            for (int x = 0; x < kPhotoWidth; ++x) {
                photo.setPixel(x, y, qRgb(x * 255 / kPhotoWidth, y * 255 / kPhotoHeight, 140));
            }
        }
        const QString photoPath = dir.filePath(QStringLiteral("photo.png"));
        CHECK(photo.save(photoPath));
        CHECK(session->setProperty("filePicture", QUrl::fromLocalFile(photoPath).toString()));
        QVector<StoredMessage> files = rowsFrom(kFirstChat, kPhotoRows);
        for (StoredMessage& file : files) {
            file.type = QStringLiteral("file");
            file.text.clear();
            file.attName = QStringLiteral("IMG_20270102.jpg");
            file.attSize = kClipBytes;
            file.outgoing = false;
        }
        files[1].savedPath = photoPath;
        files[2].attName = QStringLiteral("notes.txt");
        files[2].savedPath = photoPath;
        ConversationModel photos;
        photos.setMessages(files, {ViewLanding::eEnd, 0});
        CHECK(session->setProperty("conversation", QVariant::fromValue<QObject*>(&photos)));
        QTest::qWait(kSettleMs);
        QList<QQuickItem*> drawn;
        std::function<void(QQuickItem*)> find = [&](QQuickItem* const item) {
            if (item->isVisible() && item->property("room").isValid() && item->inherits("QQuickImage")) {
                drawn << item;
            }
            for (QQuickItem* const child : item->childItems()) {
                find(child);
            }
        };
        find(view.contentItem());
        expect(drawn.size() == 1, "only a photo's file that is here is drawn");
        if (drawn.size() == 1) {
            QQuickItem* const shownPhoto = drawn.first();
            expect(shownPhoto->width() > 0 && shownPhoto->width() <= shownPhoto->property("room").toReal() + 1,
                "the photo keeps inside its bubble");
            QSignalSpy opened(shownPhoto, SIGNAL(opened()));
            QTest::mouseClick(&view, Qt::LeftButton, {},
                shownPhoto->mapToScene(QPointF(shownPhoto->width() / 2, shownPhoto->height() / 2)).toPoint());
            QTest::qWait(kSettleMs);
            expect(opened.count() == 1, "a click opens the photo");
        }
        expect(takeWarnings() == 0, "a photo's file draws without a warning");
        CHECK(session->setProperty("conversation", QVariant::fromValue<QObject*>(nullptr)));
        QTest::qWait(kSettleMs);
    }

    ConversationModel otherRows;
    otherRows.setMessages(rowsFrom(kSecondChat, kPageRows), {ViewLanding::eEnd, 0});
    CHECK(session->setProperty("conversation", QVariant::fromValue<QObject*>(&otherRows)));
    QTest::qWait(kSettleMs);
    expect(takeWarnings() == 0, "another account's rows warn of nothing");
    CHECK(session->setProperty("conversation", QVariant::fromValue<QObject*>(nullptr)));
    QTest::qWait(kSettleMs);
    expect(takeWarnings() == 0, "a closed account's empty chat warns of nothing");

    qInstallMessageHandler(nullptr);
    std::printf("TestMessageBubble: %s\n", failures == 0 ? "all checks passed" : "FAILED");
    return failures == 0 ? 0 : 1;
} catch (...) {
    return testutil::failed();
}
