// Bazarish project (c) 2026
#pragma once

#include <bazarish/Bytes.hpp>

#include <TranscriptDb.hpp>

#include <filesystem>

#include <QByteArray>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QPair>
#include <QSet>
#include <QVariant>
#include <QVector>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace bazarish::app {

struct StoredMessage {
    qint64 id = 0;
    QString peer;
    bool outgoing = false;
    QString type;
    QString e2eId;
    QString text;
    QString attName;
    QString attMime;
    qint64 attSize = 0;
    qint64 attDurationMs = 0;
    QString attWave;
    QString attRef;
    QString attSrcPath;
    QString savedPath;
    bool hasPicture = false;
    QString keyboard;
    QString replyTo;
    bool edited = false;
    bool forwarded = false;
    qint64 ts = 0;
    qint64 orderKey = 0;
    int status = 0;
    QString device;
    QString author;
    bool contactable = false;
    bool fromHost = false;
    bool mentionsMe = false;
    bool pinnedMessage = false;
    QString partOf;
};

struct RemovedRow {
    QString peer;
    qint64 id = 0;
    QString e2eId;
};

enum class SearchFilter { eAll, ePictures, eFiles, eVoice, eLinks, eMentions };

struct SearchHit {
    qint64 id = 0;
    qint64 ts = 0;
    QString text;
    bool outgoing = false;
    QStringList pictures;
    QStringList files;
    QStringList voices;
};

// Where a search stopped; an album counts once however far apart its rows are read.
struct SearchCursor {
    qint64 beforeId = 0;
    QSet<QString> seenAlbums;
    bool done = false;
};

struct Reaction {
    QString reactor;
    QString emoji;
};

struct GroupState {
    QString kind;
    qint64 members = 0;
    bool write = false;
    bool admin = false;
    qint64 at = 0;
    qint64 historyTotal = 0;
    qint64 historyDone = 0;
};

inline constexpr int kKeepRecentMessages = 100;
inline constexpr int kKeepManyMessages = 1000;

struct ChatWeight {
    QString peer;
    qint64 messages = 0;
    qint64 rowBytes = 0;
    qint64 mediaBytes = 0;
    qint64 mediaCount = 0;
};

struct DatabaseFootprint {
    qint64 fileBytes = 0;
    qint64 freeBytes = 0;
};

class TranscriptReader {
public:
    TranscriptReader();
    ~TranscriptReader();

    TranscriptReader(const TranscriptReader&) = delete;
    TranscriptReader& operator=(const TranscriptReader&) = delete;

    void close();
    bool isOpen() const { return core_->isOpen(); }
    bool open(const QString& dbPath, const SecretBytes& key);

    QByteArray media(const QString& key) const;
    QString mediaKey(const QString& e2eId) const;
    std::filesystem::path mediaPath(const QString& e2eId) const;
    std::shared_ptr<const client::FileVault> fileVault() const;
    qint64 idForKey(const QString& peer, const QString& e2eId, bool outgoing) const;
    qint64 oldestOfType(const QString& peer, const QString& type, bool outgoing) const;
    StoredMessage messageByE2e(const QString& e2eId, const QString& peer) const;
    StoredMessage messageById(qint64 id) const;
    QVector<StoredMessage> latestMessages(const QString& peer, int limit) const;
    QVector<StoredMessage> albumMessages(const QString& peer, const QString& album) const;
    QVector<StoredMessage> olderMessages(const QString& peer, qint64 beforeId, int limit) const;
    QVector<StoredMessage> newerMessages(const QString& peer, qint64 afterId, int limit) const;
    QVector<StoredMessage> messagesAround(const QString& peer, qint64 id, int perSide) const;
    StoredMessage nextOfTypeAfter(const QString& peer, qint64 afterId, std::string_view type) const;
    StoredMessage pictureBeside(const QString& peer, qint64 id, bool later) const;
    bool hasMessagesBefore(const QString& peer, qint64 id) const;
    // Seconds, 0 when the chat has none.
    qint64 chatTimer(const QString& peer) const;
    QString draft(const QString& peer) const;
    // {title, command} maps, empty when the peer has none.
    QVariantList botMenu(const QString& peer) const;
    // As (peer, id), oldest first.
    QVector<QPair<QString, qint64>> expiredBy(qint64 nowMs) const;
    bool hasMessagesAfter(const QString& peer, qint64 id) const;
    // Newest first, a page at a time; reads on from where the cursor stopped.
    QVector<SearchHit> searchPage(const QString& peer, const QString& query, SearchFilter filter,
        SearchCursor& cursor) const;
    struct LastMessage {
        QString text;
        QString type;
        QString attachment;
        QString author;
        QString mime;
    };
    LastMessage lastMessage(const QString& peer) const;
    qint64 lastTime(const QString& peer) const;
    qint64 newestOrderKey(const QString& peer) const;
    QString idPlacedBefore(const StoredMessage& row) const;
    QStringList conversationPeers() const;
    qint64 lastReadId(const QString& peer) const;
    bool isPinned(const QString& peer) const;
    int unreadCount(const QString& peer) const;
    int unreadTotal() const;
    qint64 firstUnreadId(const QString& peer) const;
    QVector<Reaction> reactionsFor(const QString& peer, const QString& target) const;
    std::optional<GroupState> groupState(const QString& peer) const;
    QStringList groupMembers(const QString& peer) const;
    QStringList groupContactable(const QString& peer) const;
    client::MemberListState memberListState(const QString& peer) const;
    QString ownGroupName(const QString& peer) const;
    int unreadMentionCount(const QString& peer) const;
    QVector<qint64> pinnedMessageIds(const QString& peer) const;
    // 0 when no unread message mentions this account.
    qint64 firstUnreadMentionId(const QString& peer) const;
    QMap<QString, qint64> groupReactionCounts(const QString& peer, const QString& target) const;
    QVector<ChatWeight> chatWeights() const;
    DatabaseFootprint footprint() const;

protected:
    explicit TranscriptReader(std::unique_ptr<client::TranscriptReader> core);

    std::unique_ptr<client::TranscriptReader> core_;
};

class TranscriptStore : public TranscriptReader {
public:
    TranscriptStore();

    bool open(const QString& dbPath, const QString& passphrase = {});
    QString lastError() const;
    client::TranscriptStore& core() { return store(); }

    [[nodiscard]] qint64 append(const StoredMessage& message);
    [[nodiscard]] bool updateStatus(qint64 id, int status);
    [[nodiscard]] std::optional<int> settleUnfinishedNotes(const QString& type,
        int preparingStatus, int settledStatus, const QString& text);
    [[nodiscard]] bool markOutgoingReadUpTo(
        const QString& peer, qint64 uptoId, int readStatus, int minStatus, int maxStatus);
    [[nodiscard]] bool setSavedPath(qint64 id, const QString& path);
    [[nodiscard]] bool setMediaKey(const QString& e2eId, const QString& key);
    [[nodiscard]] bool setHasPicture(qint64 id, bool has);
    [[nodiscard]] bool keepMedia(const QString& key, const QByteArray& bytes);
    [[nodiscard]] bool editContent(qint64 id, const QString& text, const QString& keyboard);
    [[nodiscard]] bool setType(qint64 id, const QString& type);
    [[nodiscard]] bool setAttachmentSource(
        qint64 id, const QString& path, const QString& name, const QString& mime, qint64 size);
    [[nodiscard]] bool removeById(qint64 id);
    // As (peer, id, e2eId) in one change; nothing when the store failed.
    [[nodiscard]] std::optional<QVector<RemovedRow>> removeExpired(qint64 nowMs);
    [[nodiscard]] bool clearPeer(const QString& peer);
    [[nodiscard]] bool forgetPeer(const QString& peer);
    [[nodiscard]] bool setLastReadId(const QString& peer, qint64 id);
    [[nodiscard]] bool applyReadThrough(const QString& peer, qint64 sentAtMs);
    [[nodiscard]] bool setPinned(const QString& peer, bool pinned);
    [[nodiscard]] bool setChatTimer(const QString& peer, qint64 seconds);
    [[nodiscard]] bool setDraft(const QString& peer, const QString& text);
    [[nodiscard]] bool setMessagePinned(const QString& peer, qint64 id, bool pinned);
    [[nodiscard]] bool setBotMenu(const QString& peer, const QString& itemsJson);
    [[nodiscard]] bool setReaction(
        const QString& peer, const QString& target, const QString& reactor, const QString& emoji);
    [[nodiscard]] bool setGroupState(const QString& peer, const GroupState& state);
    [[nodiscard]] bool dropGroupState(const QString& peer);
    [[nodiscard]] bool setGroupReactionCounts(
        const QString& peer, const QString& target, const QMap<QString, qint64>& counts);
    qint64 pruneToLatest(const QString& peer, int keep);
    qint64 pruneEveryChatToLatest(int keep);
    bool compact(QString& reason);

private:
    client::TranscriptStore& store();
};

}  // namespace bazarish::app
