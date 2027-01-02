// Bazarish project (c) 2026
#include "SessionController.hpp"
#include "Background.hpp"

#include "ChatPreview.hpp"
#include "Documents.hpp"
#include "GatewayAddress.hpp"
#include "MailboxFill.hpp"
#include "MediaSource.hpp"
#include "MediaKeys.hpp"
#include "MentionText.hpp"
#include "PathText.hpp"
#include "SessionShared.hpp"
#include "SystemNotes.hpp"
#ifdef Q_OS_ANDROID
#include "AndroidWindow.hpp"
#endif

#include "I2pRouter.hpp"
#include "Invite.hpp"
#include "LinkFailureText.hpp"

#include <QJsonDocument>
#include <QJsonObject>

#include "AvatarStore.hpp"
#include "PictureStore.hpp"
#include "LetterAvatar.hpp"
#include "PhotoShot.hpp"
#include "Session.hpp"

#include <MediaStore.hpp>
#include <MessageTypes.hpp>

#include <bazarish/AccountKind.hpp>
#include <bazarish/Crypto.hpp>
#include <bazarish/Limits.hpp>
#include <bazarish/Links.hpp>
#include <bazarish/Descriptor.hpp>
#include <bazarish/Portal.hpp>
#include <bazarish/PairLink.hpp>
#include <bazarish/RegistryWallet.hpp>
#include <bazarish/ServerDescriptor.hpp>

#pragma push_macro("emit")
#undef emit
#include <bazarish/Log.hpp>
#pragma pop_macro("emit")

#include <QBuffer>
#include <QByteArray>
#include <QClipboard>
#include <QDateTime>
#include <QFileInfo>
#include <QGuiApplication>
#include <QPointer>
#include <QRectF>
#include <QMetaMethod>
#include <QSet>
#include <QImage>
#include <QAudioOutput>
#include <QMediaPlayer>
#include <QQuickItemGrabResult>
#include <chrono>
#include <cstring>
#include <QRegularExpression>
#include <QUrl>

#include <algorithm>
#include <array>
#include <ctime>
#include <exception>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

namespace bazarish::app {

namespace {

// PNG files start with these bytes; every other picture this keeps is a JPEG.
const QByteArray kPngSignature = QByteArray::fromHex("89504E47");

QString pictureSuffix(const QByteArray& bytes)
{
    return bytes.startsWith(kPngSignature) ? QStringLiteral(".png") : QStringLiteral(".jpg");
}

const QString kTimeOfDay = QStringLiteral("HH:mm");
const QString kDayAndTime = QStringLiteral("dd.MM.yyyy HH:mm");

bool forwardable(const StoredMessage& message)
{
    return message.type != QLatin1StringView(bazarish::client::kTypeSeed)
        && message.type != QLatin1StringView(bazarish::client::kTypeUnsupported);
}




constexpr int kPageSize = 25;
constexpr int kLateRowsMs = 120;
constexpr qint64 kTypedEveryMs = 1000;

constexpr int kAvatarSide = 256;
constexpr int kAvatarFallbackSide = 128;
constexpr int kAvatarFirstQuality = 90;
constexpr int kAvatarQualityStep = 15;
constexpr int kAvatarLowestQuality = 30;
constexpr int kAvatarFallbackQuality = 80;

QByteArray compressAvatarJpeg(const QImage& img)
{
    const int side = std::min(img.width(), img.height());
    QImage square = img.copy((img.width() - side) / 2, (img.height() - side) / 2, side, side);
    if (square.width() > kAvatarSide) {
        square = square.scaled(
            kAvatarSide, kAvatarSide, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }
    constexpr int kCap = static_cast<int>(bazarish::kAvatarMaxBytes);
    const auto encode = [&square](int quality) {
        QByteArray out;
        QBuffer buffer(&out);
        buffer.open(QIODevice::WriteOnly);
        square.save(&buffer, "JPEG", quality);
        buffer.close();
        return out;
    };
    QByteArray bytes;
    int quality = kAvatarFirstQuality;
    do {
        bytes = encode(quality);
        quality -= kAvatarQualityStep;
    } while (bytes.size() > kCap && quality >= kAvatarLowestQuality);
    if (bytes.size() > kCap) {
        square = square.scaled(kAvatarFallbackSide, kAvatarFallbackSide, Qt::IgnoreAspectRatio,
            Qt::SmoothTransformation);
        bytes = encode(kAvatarFallbackQuality);
    }
    return bytes;
}

bool holds(const QVector<StoredMessage>& rows, const qint64 id)
{
    return std::any_of(rows.begin(), rows.end(), [id](const StoredMessage& row) { return row.id == id; });
}

}  // namespace


SessionController::SessionController(const QString& accountId, QObject* parent)
    : QObject(parent)
    , pending_(accountId)
    , accountId_(accountId)
{
    contactsProxy_.setSourceModel(&contacts_);
    contactsProxy_.setFilterRole(ContactListModel::NameRole);
    contactsProxy_.setFilterCaseSensitivity(Qt::CaseInsensitive);
    connect(&pending_, &PendingAttachments::changed, this, &SessionController::textRoomChanged);
    connect(this, &SessionController::editingChanged, this, &SessionController::textRoomChanged);


    connect(&events_, &AccountEvents::connectProgress, this, &SessionController::onConnectProgress);
    connect(&events_, &AccountEvents::syncProgress, this,
        [this](const bool syncing, const bool shown, const qint64 takenBytes,
            const qint64 totalBytes) {
            syncing_ = syncing && shown;
            syncProgress_ = totalBytes > 0
                ? static_cast<qreal>(takenBytes) / static_cast<qreal>(totalBytes)
                : 0;
            emit syncStateChanged();
        });
    connect(&events_, &AccountEvents::addressMismatch, this,
        [this](const QString& served, const QString& ours) {
            emit addressNeedsChoice(served, ours);
        });
    connect(&events_, &AccountEvents::servedProgress, this, &SessionController::onServedProgress);
    connect(&events_, &AccountEvents::transferStage, this, &SessionController::onTransferStage);
    connect(&events_, &AccountEvents::seedState, this, &SessionController::onSeedState);
    connect(&events_, &AccountEvents::servedFinished, this, &SessionController::onServedFinished);
    connect(&events_, &AccountEvents::downloadFinished, this,
        &SessionController::onDownloadFinished);
    connect(&events_, &AccountEvents::pairOfferReady, this, &SessionController::onPairOfferReady);
    connect(&events_, &AccountEvents::pairStage, this, &SessionController::onPairStage);
    connect(&events_, &AccountEvents::pairFinished, this, &SessionController::onPairFinished);
    connect(&events_, &AccountEvents::aliasHoldings, this,
        [this](const QVariantList& rows, const QString& note) {
            aliasHoldings_ = rows;
            aliasNote_ = note;
            emit aliasChanged();
        });
    connect(&events_, &AccountEvents::aliasWallet, this, [this](const QVariantMap& wallet) {
        aliasWallet_ = wallet;
        emit aliasWalletChanged();
    });
    connect(&events_, &AccountEvents::aliasCode, this, &SessionController::aliasCodeReady);
    connect(&events_, &AccountEvents::aliasWalletSettled, this, [this]() {
        aliasBusy_ = false;
        emit aliasChanged();
    });

    connect(&events_, &AccountEvents::opened, this, &SessionController::onOpened);
    connect(&events_, &AccountEvents::accountSettings, this,
        [this](const bool acceptCalls, const bool sendReceipts, const bool showPresence) {
            if (sendReceipts_ != sendReceipts) {
                sendReceipts_ = sendReceipts;
                emit sendReceiptsChanged();
            }
            if (acceptCalls_ != acceptCalls) {
                acceptCalls_ = acceptCalls;
                emit acceptCallsChanged();
            }
            if (showPresence_ != showPresence) {
                showPresence_ = showPresence;
                emit showPresenceChanged();
            }
        });
    connect(&events_, &AccountEvents::peerPresence, this,
        [this](const QString& peer, const bool online, const bool typing) {
            peerPresence_[peer] = {online, typing};
            ++presenceRevision_;
            emit presenceChanged();
        });
    connect(&events_, &AccountEvents::stories, this,
        [this](const QVariantList& rows, const bool canPublish, const bool seederReady, const QVariantMap& audience) {
            stories_ = rows;
            canPublishStory_ = canPublish;
            storySeederReady_ = seederReady;
            lastStoryAudience_ = audience;
            emit storiesChanged();
        });
    connect(&events_, &AccountEvents::ownStatus, this, [this](const QString& status) {
        if (status != ownStatus_) {
            ownStatus_ = status;
            emit ownStatusChanged();
        }
    });
    connect(&events_, &AccountEvents::renamed, this, [this](const QString& newName) {
        if (newName != displayName_) {
            displayName_ = newName;
            emit identityChanged();
        }
    });
    connect(&events_, &AccountEvents::connectionChanged, this,
        &SessionController::onConnectionChanged);
    connect(&events_, &AccountEvents::rowAdded, this, &SessionController::onRowAdded);
    connect(&events_, &AccountEvents::rowChanged, this, &SessionController::onRowChanged);
    connect(&events_, &AccountEvents::rowRemoved, this, &SessionController::onRowRemoved);
    connect(&events_, &AccountEvents::peerReset, this, &SessionController::onPeerReset);
    connect(&events_, &AccountEvents::peerForgotten, this, &SessionController::onPeerForgotten);
    connect(&events_, &AccountEvents::chatChanged, this, &SessionController::refreshChatRow);
    connect(&events_, &AccountEvents::chatsChanged, this, &SessionController::rebuildChatList);
    connect(&events_, &AccountEvents::deliveredThrough, this,
        &SessionController::onDeliveredThrough);
    connect(&events_, &AccountEvents::reactionsChanged, this,
        &SessionController::onReactionsChanged);
    connect(&events_, &AccountEvents::reactionsToFlash, this,
        &SessionController::onReactionsToFlash);
    connect(&PictureStore::instance(), &PictureStore::pictureChanged, this,
        [this](const QString& account, const QString& key) {
            if (account == accountId_) {
                conversation_.notePictureChanged(key);
            }
        });
    connect(&events_, &AccountEvents::recentReactions, this, [this](const QStringList& recent) {
        recentReactions_ = recent;
        emit recentReactionsChanged();
    });
    connect(&events_, &AccountEvents::servers, this, [this](const QVariantList& hosts) {
        servers_ = hosts;
        emit serversChanged();
    });
    connect(&events_, &AccountEvents::serverStage, this, &SessionController::serverStage);
    connect(&events_, &AccountEvents::serverAnswered, this, &SessionController::answerServer);
    connect(&events_, &AccountEvents::catalogStep, this, &SessionController::catalogStep);
    connect(&events_, &AccountEvents::catalogPart, this, &SessionController::catalogPart);
    connect(&events_, &AccountEvents::catalogFound, this, &SessionController::catalogResult);
    connect(&events_, &AccountEvents::aliasDepositChoice, this, [this](const QString& id) {
        if (aliasDepositChoice_ != id) {
            aliasDepositChoice_ = id;
            emit aliasDepositChoiceChanged();
        }
    });
    connect(&events_, &AccountEvents::recentEmoji, this, [this](const QStringList& recent) {
        recentEmoji_ = recent;
        emit recentEmojiChanged();
    });
    connect(&events_, &AccountEvents::pinsChanged, this, [this](const QString& peer) {
        if (peer == activePeer_) {
            refreshActivePins();
        }
    });
    connect(&events_, &AccountEvents::rowRemoved, this, [this](const QString& peer) {
        if (peer == activePeer_ && !activePins_.isEmpty()) {
            refreshActivePins();
        }
    });
    connect(&events_, &AccountEvents::peerReset, this, [this](const QString& peer) {
        if (peer == activePeer_) {
            refreshActivePins();
        }
    });
    lateRowsTimer_.setSingleShot(true);
    connect(&lateRowsTimer_, &QTimer::timeout, this, &SessionController::showLateRows);
    connect(&events_, &AccountEvents::groupChanged, this, [this](const QString& peer) {
        if (peer == activePeer_) {
            refreshActiveGroup();
        }
    });
    connect(&events_, &AccountEvents::memberListChanged, this, [this](const QString& peer) {
        if (peer == activePeer_) {
            refreshActiveMembers();
        }
    });
    connect(&events_, &AccountEvents::chatTimerChanged, this,
        [this](const QString& peer, const qint64 seconds) {
            if (peer == activePeer_) {
                activeChatTimer_ = seconds;
                emit activeChatTimerChanged();
            }
        });
    connect(&events_, &AccountEvents::botMenuChanged, this, [this](const QString& peer) {
        if (peer == activePeer_) {
            activeBotMenu_ = store_.botMenu(peer);
            emit activeBotMenuChanged();
        }
    });
    connect(&events_, &AccountEvents::accountRenamed, this, [this](const QString& name) {
        if (name != displayName_) {
            displayName_ = name;
            emit identityChanged();
        }
    });
    connect(&events_, &AccountEvents::contactsRevised, this, [this]() {
        ++contactsRevision_;
        emit contactsRevisionChanged();
    });
    connect(&events_, &AccountEvents::contactsRefreshed, this,
        [this](const QVector<ContactState>& contacts, const QStringList& blocked) {
            book_.reset(contacts, blocked);
            rebuildChatList();
            emit activePeerNameChanged();
            ++contactsRevision_;
            emit contactsRevisionChanged();
        });
    connect(&events_, &AccountEvents::avatarReady, this, &SessionController::onAvatarReady);
    connect(&events_, &AccountEvents::messageError, this,
        [this](const qint64 localId, const QString& error) {
            conversation_.setErrorForId(localId, error);
        });
    connect(&events_, &AccountEvents::resendFilePickRequested, this,
        &SessionController::resendFilePickRequested);
    connect(&events_, &AccountEvents::showConversation, this, [this](const QString& peer) {
        if (peer != activePeer_) {
            openConversation(peer);
        }
    });
    connect(&events_, &AccountEvents::contactRequestBusy, this,
        &SessionController::contactRequestBusy);
    connect(&events_, &AccountEvents::transcriptOpened, this,
        [this](const QString& path, const QByteArray& key) {
            if (!store_.open(path, SecretBytes(Bytes(key.begin(), key.end())))) {
                emit openFailed(tr("This profile could not be opened"));
                return;
            }
            emit historyOpened();
        });
    connect(&events_, &AccountEvents::storageWorkDone, this, [this]() {
        loadLatestWindow();
        rebuildChatList();
        endStorageWork();
    });
    connect(&events_, &AccountEvents::contactNamed, this,
        [this](const QString& peer, const QString& name) { book_.notePendingName(peer, name); });
    connect(&events_, &AccountEvents::contactAccepted, this,
        &SessionController::onContactAccepted);
    connect(&events_, &AccountEvents::opChanged, this, [this](const OperationRow& row) {
        operations_.upsert(row);
        emit operationsChanged();
        emit aliasChanged();
    });
    connect(&events_, &AccountEvents::opRemoved, this, [this](const QString& id) {
        operations_.remove(id);
        emit operationsChanged();
        emit aliasChanged();
    });
    connect(&events_, &AccountEvents::presence, this,
        [this](const bool online, const bool reachable, const QString& gatewayRefusal,
            const int linkFailure) {
            if (online_ != online) {
                online_ = online;
                emit onlineChanged();
            }
            if (reachable_ != reachable || gatewayRefusal_ != gatewayRefusal
                || linkFailure_ != linkFailure) {
                reachable_ = reachable;
                gatewayRefusal_ = gatewayRefusal;
                linkFailure_ = linkFailure;
                emit reachableChanged();
            }
        });
    connect(&events_, &AccountEvents::approvalState, this, &SessionController::onApprovalState);
    connect(&events_, &AccountEvents::receivingStopped, this, [this](const QString& reason) {
        receivingStopped_ = reason;
        emit receivingStoppedChanged();
    });
    connect(&events_, &AccountEvents::deviceState, this, &SessionController::onDeviceState);
    connect(&events_, &AccountEvents::contactDevices, this, &SessionController::onContactDevices);
    connect(&events_, &AccountEvents::facadeInfo, this, &SessionController::onFacadeInfo);
    connect(&events_, &AccountEvents::actionOk, this, &SessionController::actionOk);
    connect(&events_, &AccountEvents::botKeySettled, this, &SessionController::botKeySettled);
    connect(&events_, &AccountEvents::actionFailed, this, [this](const QString& reason) {
        setAvatarBusy(false);
        if (connecting_) {
            connecting_ = false;
            connectPhase_.clear();
            connectError_ = reason;
            emit connectStateChanged();
        }
        emit actionFailed(reason);
    });
    connect(&events_, &AccountEvents::inviteState, this,
        [this](const QString& uri, const QString& problem) {
            ownInvite_ = uri;
            ownInviteProblem_ = problem;
            emit ownInviteChanged();
        });
    connect(&events_, &AccountEvents::loginSigned, this, &SessionController::loginSigned);
    connect(&events_, &AccountEvents::loginSendState, this,
        [this](const QString& challenge, const int phase, const QString& status,
            const qint64 startedAtMs) {
            loginSendChallenge_ = challenge;
            loginSendPhase_ = phase;
            loginSendStatus_ = status;
            loginSendStartedAt_ = startedAtMs;
            emit loginSendChanged();
        });
    connect(&events_, &AccountEvents::loginFetchState, this,
        [this](const QString& link, const bool fetching, const QString& status,
            const QString& challenge) {
            loginFetchLink_ = link;
            loginFetching_ = fetching;
            loginFetchStatus_ = status;
            loginFetchedChallenge_ = challenge;
            emit loginFetchChanged();
        });
    connect(&events_, &AccountEvents::connectionLogReady, this,
        &SessionController::connectionLogUpdated);
    connect(&events_, &AccountEvents::downloadsListed, this, [this](const QVariantList& items) {
        downloads_ = items;
        emit downloadsChanged();
    });
    connect(&events_, &AccountEvents::downloadIdsListed, this, [this](const QStringList& ids) {
        downloadIds_ = ids;
        emit downloadIdsChanged();
    });
    connect(&events_, &AccountEvents::downloadFilesListed, this, &SessionController::downloadFilesListed);
    connect(&events_, &AccountEvents::transferActivity, this,
        [this](const bool uploading, const bool downloading, const bool searching) {
            uploading_ = uploading;
            downloading_ = downloading;
            searching_ = searching;
            emit transferActivityChanged();
        });
    connect(&events_, &AccountEvents::connectionLogLine, this,
        &SessionController::connectionLogLine);
    connect(&events_, &AccountEvents::overviewReady, this, &SessionController::onOverviewReady);
    connect(&events_, &AccountEvents::overviewFailed, this, &SessionController::onOverviewFailed);
    connect(&events_, &AccountEvents::mailboxUsage, this, &SessionController::onMailboxUsage);
    connect(&events_, &AccountEvents::destChangeSettled, this, [this]() {
        i2pBusy_ = false;
        emit i2pStatusChanged();
    });
    connect(&events_, &AccountEvents::i2pKeyState, this, &SessionController::onI2pKeyState);
    connect(&events_, &AccountEvents::callStateChanged, this,
        &SessionController::onCallStateChanged);
    connect(&events_, &AccountEvents::callLevels, this, &SessionController::onCallLevels);
    connect(&events_, &AccountEvents::callEndFailed, this, &SessionController::callEndFailed);

    connect(&contacts_, &QAbstractItemModel::dataChanged, this,
        &SessionController::refreshUnreadOtherChats);
    connect(&contacts_, &QAbstractItemModel::rowsInserted, this,
        &SessionController::refreshUnreadOtherChats);
    connect(&contacts_, &QAbstractItemModel::modelReset, this,
        &SessionController::refreshUnreadOtherChats);
}

void SessionController::refreshUnreadOtherChats()
{
    const int total = contacts_.totalUnread(activePeer_);
    if (total != unreadOtherChats_) {
        unreadOtherChats_ = total;
        emit unreadOtherChatsChanged();
    }
}

SessionController::~SessionController()
{
    if (track_ != nullptr) {
        releaseMedia(track_);
    }
}

void SessionController::connectServer(const QStringList& facades, const QString& serverFp,
    const QStringList& reseedUrls)
{
    connecting_ = true;
    connectPercent_ = 0;
    connectPhase_ = tr("Starting...");
    connectError_.clear();
    emit connectStateChanged();
    emit commands_.requestConnect(facades, serverFp, reseedUrls);
}

void SessionController::onConnectProgress(const int percent, const QString& phase)
{
    connectPercent_ = std::max(connectPercent_, percent);
    connectPhase_ = phase;
    emit connectStateChanged();
}

void SessionController::onFacadeInfo(const QString& activeAddress, const QStringList& configured,
    const QString& serverFp, const QStringList& reseeds)
{
    activeFacade_ = activeAddress;
    configuredFacades_ = configured;
    serverFp_ = serverFp;
    configuredReseeds_ = reseeds;
    emit facadeInfoChanged();
}

QVariantMap SessionController::parseServerLink(const QString& uri) const
{
    QVariantMap result;
    try {
        const bazarish::client::ServerLink link
            = bazarish::client::decodeServerLink(uri.trimmed().toStdString());
        result["serverFp"] = QString::fromStdString(link.serverFingerprint);
        QStringList facades;
        for (const std::string& address : link.facades) {
            facades << QString::fromStdString(address);
        }
        result["facades"] = facades;
        QStringList reseeds;
        for (const std::string& url : link.reseedUrls) {
            reseeds << QString::fromStdString(url);
        }
        result["reseeds"] = reseeds;
    } catch (const std::exception& error) {
        bazarish::log::debug("server link not parsed: {}", error.what());
    }
    return result;
}

void SessionController::activateConversation(const QString& peer)
{
    emit commands_.viewConversation(peer);
    if (peer != activePeer_) {
        pending_.takeAll();
    }
    activePeer_ = peer;
    refreshUnreadOtherChats();
    watchOnScreen();
    emit activePeerChanged();
    emit activePeerNameChanged();
    refreshActiveGroup();
    activeChatTimer_ = peer.isEmpty() ? 0 : store_.chatTimer(peer);
    emit activeChatTimerChanged();
    activeBotMenu_ = peer.isEmpty() ? QVariantList() : store_.botMenu(peer);
    emit activeBotMenuChanged();
    refreshActivePins();
}

void SessionController::refreshActivePins()
{
    activePins_.clear();
    if (!activePeer_.isEmpty()) {
        for (const qint64 id : store_.pinnedMessageIds(activePeer_)) {
            activePins_.append(id);
        }
    }
    emit activePinsChanged();
}

bool SessionController::canPin() const
{
    return !activePeer_.isEmpty() && !isSavedChat(activePeer_) && !hasAliasSigil(activePeer_)
        && (!activeGroup_ || activeGroup_->admin);
}

void SessionController::pinMessage(const qint64 localId, const bool pinned)
{
    if (canPin() && localId > 0) {
        emit commands_.pinMessage(activePeer_, localId, pinned);
    }
}

void SessionController::refreshActiveGroup()
{
    activeGroup_ = activePeer_.isEmpty() ? std::nullopt : store_.groupState(activePeer_);
    emit activeGroupChanged();
    refreshActiveMembers();
}

void SessionController::refreshActiveMembers()
{
    const bool group = activeGroup_.has_value() && !activeIsChannel();
    activeMemberListHeld_
        = group && store_.memberListState(activePeer_) == client::MemberListState::eHeld;
    activeMembers_ = activeMemberListHeld_ ? store_.groupMembers(activePeer_) : QStringList();
    activeContactable_ = activeMemberListHeld_ ? store_.groupContactable(activePeer_) : QStringList();
    activeOwnName_ = activeMemberListHeld_ ? store_.ownGroupName(activePeer_) : QString();
    emit activeMembersChanged();
}

QVariantMap SessionController::mentionAt(const QString& before) const
{
    return mentionOffer(before, activeMembers_, activeOwnName_);
}

QString SessionController::mentionText(const QString& name) const
{
    return bazarish::app::mentionText(name);
}

QStringList SessionController::membersInOrder(
    const QStringList& names, const QString& language) const
{
    return namesInOrder(names, language);
}

QStringList SessionController::membersMatching(const QStringList& names, const QString& query) const
{
    return namesMatching(names, query);
}

void SessionController::openAtFirstMention(const QString& peer)
{
    const qint64 mention = store_.firstUnreadMentionId(peer);
    if (mention == 0) {
        openConversation(peer);
        return;
    }
    openConversationAtMessage(peer, mention);
}

QString SessionController::letterOf(const QString& name) const
{
    return bazarish::app::letterOf(name);
}

QColor SessionController::letterFill(const QString& name) const
{
    return bazarish::app::letterFill(name);
}

QColor SessionController::letterInk(const QString& name) const
{
    return bazarish::app::letterInk(bazarish::app::letterFill(name));
}

namespace {

QVariantMap linkPlate(const QString& kind, const std::string& uri)
{
    QVariantMap plate;
    plate[QStringLiteral("kind")] = kind;
    if (kind == QLatin1String("invite")) {
        const bazarish::Descriptor descriptor = bazarish::parseDescriptor(uri);
        plate[QStringLiteral("name")] = QString::fromStdString(descriptor.name);
        plate[QStringLiteral("fingerprint")] = QString::fromStdString(descriptor.fingerprint);
    } else if (kind == QLatin1String("server")) {
        const bazarish::ServerDescriptor server = bazarish::parseServerDescriptor(uri);
        plate[QStringLiteral("fingerprint")] = QString::fromStdString(server.fingerprint);
    } else if (kind == QLatin1String("pair")) {
        plate[QStringLiteral("host")] = QString::fromStdString(bazarish::parsePairLink(uri).dest);
    } else if (kind == QLatin1String("gateway")) {
        const std::optional<client::GatewayAddress> gateway = client::GatewayAddress::fromLink(uri);
        if (!gateway.has_value()) {
            throw std::invalid_argument("not a gateway link");
        }
        plate[QStringLiteral("host")] = QString::fromStdString(gateway->host);
    } else if (const std::optional<bazarish::service::LoginCallback> at
               = bazarish::service::readLoginChallengeLink(uri)) {
        plate[QStringLiteral("host")] = QString::fromStdString(at->host);
    } else {
        const bazarish::service::LoginConsumer consumer = bazarish::service::readLoginConsumer(uri);
        plate[QStringLiteral("name")] = QString::fromStdString(consumer.name);
        plate[QStringLiteral("role")] = QString::fromStdString(consumer.role);
    }
    return plate;
}

QString appLinkPattern()
{
    QStringList kinds;
    for (const char* const kind : {bazarish::kInviteKind, bazarish::kServerKind,
             bazarish::kPairKind, bazarish::kSignKind, bazarish::kGatewayKind}) {
        QString name = QString::fromLatin1(kind);
        name.chop(1);
        kinds << QRegularExpression::escape(name);
    }
    return QStringLiteral("(?:%1|%2)(%3)\\?\\S+")
        .arg(QRegularExpression::escape(QString::fromLatin1(bazarish::kWebLinkPrefix)),
            QRegularExpression::escape(QString::fromLatin1(bazarish::kSchemeLinkPrefix)),
            kinds.join(QLatin1Char('|')));
}

}  // namespace

QVariantList SessionController::linkPlatesIn(const QString& text) const
{
    QVariantList found;
    static const QRegularExpression kLink(appLinkPattern());
    for (QRegularExpressionMatchIterator it = kLink.globalMatch(text); it.hasNext();) {
        const QRegularExpressionMatch match = it.next();
        const QString uri = match.captured(0);
        try {
            QVariantMap plate = linkPlate(match.captured(1), uri.toStdString());
            plate[QStringLiteral("uri")] = uri;
            found << plate;
        } catch (const std::exception&) {
            // error-hiding: allowed - a link that does not parse stays plain text
            continue;
        }
    }
    return found;
}

QString SessionController::withoutLinkPlates(const QString& text) const
{
    QString rest = text;
    for (const QVariant& plate : linkPlatesIn(text)) {
        rest.remove(plate.toMap().value(QStringLiteral("uri")).toString());
    }
    return rest.trimmed();
}

void SessionController::loadLatestWindow()
{
    showWindow(store_.latestMessages(activePeer_, kPageSize), {});
}

void SessionController::showWindow(const QVector<StoredMessage>& window, const ViewLanding landing)
{
    hasMoreOlder_ = !window.isEmpty() && store_.hasMessagesBefore(activePeer_, window.first().id);
    hasMoreNewer_ = !window.isEmpty() && store_.hasMessagesAfter(activePeer_, window.last().id);
    putReactionsFor(window);
    conversation_.setMessages(window, landing);
    requestPicturesFor(window);
    replayTransfersForActivePeer();
    emit pagingChanged();
}

void SessionController::showInActiveView(const StoredMessage& m, bool isOwn)
{
    if (m.peer != activePeer_) {
        return;
    }
    if (hasMoreNewer_) {
        if (isOwn) {
            loadLatestWindow();
            emit scrollToBottom();
        }
        return;
    }
    // Its place is among rows not loaded yet: the page that brings them brings it too.
    if (hasMoreOlder_ && conversation_.standsBeforeFirst(m)) {
        return;
    }
    // A ListView shows rows inserted above visible ones with stale content: at the bottom they come as a page.
    if (conversation_.standsBeforeLast(m)) {
        lateRows_.push_back(m);
        if (!lateRowsTimer_.isActive()) {
            lateRowsTimer_.start(kLateRowsMs);
        }
        return;
    }
    putReactionsFor({m});
    conversation_.appendMessage(m);
}

void SessionController::showLateRows()
{
    const QVector<StoredMessage> late = std::exchange(lateRows_, {});
    if (late.isEmpty() || late.first().peer != activePeer_) {
        return;
    }
    const bool readingAbove = scrollPeer_ == activePeer_ && !scrollStick_;
    if (!readingAbove && !hasMoreNewer_) {
        loadLatestWindow();
        return;
    }
    for (const StoredMessage& row : late) {
        if (!(hasMoreOlder_ && conversation_.standsBeforeFirst(row))) {
            putReactionsFor({row});
            conversation_.appendMessage(row);
        }
    }
}

void SessionController::closeConversation()
{
    if (activePeer_.isEmpty()) {
        return;
    }
    emit commands_.viewConversation({});
    activePeer_.clear();
    refreshUnreadOtherChats();
    conversation_.setMessages({});
    emit activePeerChanged();
    emit activePeerNameChanged();
}

void SessionController::openConversation(const QString& peer)
{
    const bool switching = peer != activePeer_;
    activateConversation(peer);
    const qint64 firstUnread = store_.firstUnreadId(peer);
    const QVector<StoredMessage> latest = store_.latestMessages(peer, kPageSize);
    if (firstUnread > 0 && !latest.isEmpty()) {
        const QVector<StoredMessage> fromUnread = holds(latest, firstUnread)
            ? latest
            : store_.messagesAround(peer, firstUnread, kPageSize);
        if (!fromUnread.isEmpty()) {
            showWindow(fromUnread, {ViewLanding::eUnread, firstUnread});
            return;
        }
    }
    const bool remembered = switching && peer == scrollPeer_ && !scrollStick_;
    showWindow(latest,
        remembered ? ViewLanding{ViewLanding::eRow, scrollAnchorRow_} : ViewLanding{});
}

void SessionController::saveScroll(const QString& peer, int anchorRow, bool stick)
{
    scrollPeer_ = peer;
    scrollAnchorRow_ = anchorRow;
    scrollStick_ = stick || anchorRow < 0;
    if (peer == activePeer_) {
        conversation_.setLanding(
            scrollStick_ ? ViewLanding{} : ViewLanding{ViewLanding::eRow, anchorRow});
    }
}

void SessionController::openConversationAtMessage(const QString& peer, qint64 localId)
{
    activateConversation(peer);
    showWindow(store_.messagesAround(peer, localId, kPageSize), {ViewLanding::eMessage, localId});
}

void SessionController::openQuotedMessage(const qint64 localId)
{
    showWindow(store_.messagesAround(activePeer_, localId, kPageSize), {ViewLanding::eQuote, localId});
}

int SessionController::loadOlderMessages()
{
    if (!hasMoreOlder_ || activePeer_.isEmpty()) {
        return 0;
    }
    const QVector<StoredMessage> older
        = store_.olderMessages(activePeer_, conversation_.firstId(), kPageSize);
    if (older.isEmpty()) {
        hasMoreOlder_ = false;
        emit pagingChanged();
        return 0;
    }
    hasMoreOlder_ = store_.hasMessagesBefore(activePeer_, older.first().id);
    putReactionsFor(older);
    conversation_.prependMessages(older);
    requestPicturesFor(older);
    emit pagingChanged();
    return static_cast<int>(older.size());
}

int SessionController::loadNewerMessages()
{
    if (!hasMoreNewer_ || activePeer_.isEmpty()) {
        return 0;
    }
    const QVector<StoredMessage> newer
        = store_.newerMessages(activePeer_, conversation_.lastId(), kPageSize);
    if (newer.isEmpty()) {
        hasMoreNewer_ = false;
        emit pagingChanged();
        return 0;
    }
    hasMoreNewer_ = store_.hasMessagesAfter(activePeer_, newer.last().id);
    putReactionsFor(newer);
    conversation_.appendMessages(newer);
    requestPicturesFor(newer);
    emit pagingChanged();
    return static_cast<int>(newer.size());
}

void SessionController::jumpToLatest()
{
    if (activePeer_.isEmpty()) {
        return;
    }
    if (hasMoreNewer_) {
        loadLatestWindow();
    }
    emit scrollToBottom();
}

bool SessionController::atNewest() const
{
    return !hasMoreNewer_;
}

bool SessionController::hasMoreOlder() const
{
    return hasMoreOlder_;
}

void SessionController::searchMessages(const QString& query, const int kind)
{
    searchPeer_ = activePeer_;
    searchQuery_ = query;
    searchFilter_ = static_cast<SearchFilter>(kind);
    searchCursor_ = SearchCursor{};
    searchResults_.clear();
    searchMore();
}

void SessionController::searchMore()
{
    if (searchPeer_.isEmpty() || searchCursor_.done || searchPeer_ != activePeer_) {
        return;
    }
    QVariantList results;
    for (const SearchHit& hit : store_.searchPage(searchPeer_, searchQuery_, searchFilter_, searchCursor_)) {
        QVariantMap row;
        row["id"] = hit.id;
        row["text"] = hit.text;
        row["time"] = hit.ts;
        row["outgoing"] = hit.outgoing;
        row["pictures"] = hit.pictures;
        QVariantList files;
        for (const QString& e2eId : hit.files) {
            const StoredMessage file = store_.messageByE2e(e2eId, searchPeer_);
            files.push_back(QVariantMap{{QStringLiteral("e2eId"), e2eId},
                {QStringLiteral("name"), file.attName}, {QStringLiteral("size"), file.attSize},
                {QStringLiteral("savedPath"), file.savedPath}});
        }
        row["files"] = files;
        QVariantList voices;
        for (const QString& e2eId : hit.voices) {
            const StoredMessage voice = store_.messageByE2e(e2eId, searchPeer_);
            voices.push_back(QVariantMap{{QStringLiteral("e2eId"), e2eId},
                {QStringLiteral("durationMs"), voice.attDurationMs}, {QStringLiteral("wave"), voice.attWave}});
        }
        row["voices"] = voices;
        row["author"] = hit.outgoing ? tr("You") : peerName(searchPeer_);
        results.push_back(row);
    }
    searchResults_.append(results);
    emit searchProgressed();
}

bool SessionController::searchDone() const
{
    return searchCursor_.done;
}

void SessionController::rebuildChatList()
{
    QVector<ContactRow> rows;
    QSet<QString> known;
    if (!savedPeer().isEmpty()) {
        ContactRow saved{savedPeer(), savedChatName(), chatPreview(savedPeer()),
            store_.lastTime(savedPeer()), 0, store_.isPinned(savedPeer())};
        saved.saved = true;
        rows.push_back(saved);
        known.insert(savedPeer());
    }
    for (const QString& fp : book_.fingerprints()) {
        rows.push_back(ContactRow{fp, peerName(fp), chatPreview(fp), store_.lastTime(fp),
            store_.unreadCount(fp), store_.isPinned(fp)});
        rows.back().mentions = store_.unreadMentionCount(fp);
        known.insert(fp);
    }
    for (const QString& peer : store_.conversationPeers()) {
        if (peer.isEmpty() || known.contains(peer)) {
            continue;
        }
        rows.push_back(ContactRow{peer, peerName(peer), chatPreview(peer),
            store_.lastTime(peer), store_.unreadCount(peer), store_.isPinned(peer)});
        rows.back().mentions = store_.unreadMentionCount(peer);
    }
    contacts_.setContacts(std::move(rows));
}

QString SessionController::savedPeer() const
{
    return fingerprint_;
}

QString SessionController::savedChatName()
{
    return ContactBook::savedChatName();
}

void SessionController::retranslate()
{
    rebuildChatList();
    conversation_.retranslate();
}

QString SessionController::chatPreview(const QString& peer) const
{
    return chatPreviewOf(store_.lastMessage(peer));
}

bool SessionController::activeAliasLookup() const
{
    return hasAliasSigil(activePeer_);
}

QString SessionController::peerName(const QString& id) const
{
    return book_.peerName(id);
}

QString SessionController::contactName(const QString& fp) const
{
    return book_.state(fp).name;
}

void SessionController::setAvatarFromGrab(QObject* const grab)
{
    auto* const grabbed = qobject_cast<QQuickItemGrabResult*>(grab);
    const QByteArray jpeg = (grabbed == nullptr || grabbed->image().isNull())
        ? QByteArray()
        : compressAvatarJpeg(grabbed->image());
    if (jpeg.isEmpty()) {
        emit actionFailed(tr("The cropped avatar could not be read"));
        return;
    }
    setAvatarBusy(true);
    emit commands_.requestSetAvatar(jpeg);
}

QString SessionController::avatarToBotHost(const QString& host, const QString& target, QObject* const grab)
{
    auto* const grabbed = qobject_cast<QQuickItemGrabResult*>(grab);
    const QByteArray jpeg = (grabbed == nullptr || grabbed->image().isNull())
        ? QByteArray()
        : compressAvatarJpeg(grabbed->image());
    if (jpeg.isEmpty()) {
        const QString call = QString::number(++serverCallSeq_);
        QMetaObject::invokeMethod(
            this, [this, call]() { emit serverAnswer(call, 0, {}, tr("The cropped avatar could not be read")); },
            Qt::QueuedConnection);
        return call;
    }
    return callServer(host, QStringLiteral("POST"), target,
        QJsonObject{{QStringLiteral("data"), QString::fromLatin1(jpeg.toBase64())}});
}

void SessionController::setAvatarBusy(const bool busy)
{
    if (avatarBusy_ == busy) {
        return;
    }
    avatarBusy_ = busy;
    emit avatarChanged();
}

bool SessionController::hasAvatar() const
{
    return AvatarStore::instance().has(accountId_, fingerprint_);
}

void SessionController::clearAvatar()
{
    setAvatarBusy(true);
    emit commands_.requestClearAvatar();
}

void SessionController::setDisplayName(const QString& name)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || trimmed == displayName_) {
        return;
    }
    emit commands_.requestSetDisplayName(trimmed);
}

bool SessionController::canWriteTo(const QString& fp) const
{
    return book_.state(fp).writable;
}

QString SessionController::contactInvite(const QString& fp) const
{
    return book_.state(fp).invite;
}

void SessionController::renameContact(const QString& fp, const QString& name)
{
    if (fp.isEmpty()) {
        return;
    }
    const QString trimmed = name.trimmed();
    book_.edit(fp).name = trimmed;
    rebuildChatList();
    emit activePeerNameChanged();
    emit commands_.requestRenameContact(fp, trimmed);
}

void SessionController::clearChat(bool forEveryone)
{
    if (!activePeer_.isEmpty()) {
        emit commands_.clearChat(activePeer_, forEveryone);
    }
}

QVariantList SessionController::chatTimerChoices() const
{
    QVariantList choices;
    for (const std::int64_t seconds : bazarish::client::kChatTimerChoices) {
        choices << static_cast<qint64>(seconds);
    }
    return choices;
}

QString SessionController::linkFailureText(const int failure) const
{
    return app::linkFailureText(failure, FarSide::eServer);
}

QString SessionController::chatTimerLabel(const qint64 seconds) const
{
    return systemNoteText(chatTimerDurationNote(seconds));
}

void SessionController::setChatTimer(const qint64 seconds)
{
    if (!activePeer_.isEmpty()) {
        emit commands_.setChatTimer(activePeer_, seconds);
    }
}

void SessionController::deleteContact()
{
    if (activePeer_.isEmpty() || !online_) {
        return;
    }
    const QString peer = activePeer_;
    book_.remove(peer);
    dropChat(peer);
    if (!hasAliasSigil(peer)) {
        emit commands_.requestRemoveContact(peer);
    }
}

void SessionController::dropChat(const QString& peer)
{
    emit commands_.forgetChat(peer);
}

void SessionController::clearSavedEverywhere()
{
    emit commands_.clearSavedEverywhere();
}

void SessionController::clearSavedHere()
{
    emit commands_.clearSavedHere();
}

bool SessionController::isBlocked(const QString& peer) const
{
    return book_.isBlocked(peer);
}

QVariantList SessionController::blockedList() const
{
    QVariantList rows;
    for (const QString& peer : book_.blocked()) {
        rows.push_back(QVariantMap{{QStringLiteral("fingerprint"), peer},
            {QStringLiteral("name"), peerName(peer)}});
    }
    return rows;
}

void SessionController::setBlocked(const QString& peer, const bool blocked)
{
    if (peer.isEmpty() || isSavedChat(peer) || !online_) {
        return;
    }
    book_.setBlocked(peer, blocked);
    ++contactsRevision_;
    emit contactsRevisionChanged();
    emit commands_.requestSetBlocked(peer, blocked);
}

bool SessionController::contactNotifications(const QString& peer) const
{
    return book_.state(peer).notifications;
}

bool SessionController::contactCalls(const QString& peer) const
{
    return book_.state(peer).calls;
}

bool SessionController::contactStories(const QString& peer) const
{
    return book_.state(peer).stories;
}

QString SessionController::contactKind(const QString& peer) const
{
    return book_.state(peer).kind;
}

QString SessionController::contactStatus(const QString& peer) const
{
    return book_.state(peer).status;
}

QVariantMap SessionController::seederState(const QString& peer) const
{
    const ContactState state = book_.state(peer);
    if (state.seederService.isEmpty()) {
        return {};
    }
    return {
        {QStringLiteral("service"), state.seederService},
        {QStringLiteral("used"), state.seederUsed},
        {QStringLiteral("quota"), state.seederQuota},
    };
}

void SessionController::setStatus(const QString& status)
{
    const QString trimmed = status.trimmed();
    if (trimmed == ownStatus_ || !statusFits(trimmed)) {
        return;
    }
    emit commands_.requestSetStatus(trimmed);
}

void SessionController::publishStory(const QString& fileUrl, const QString& text, const int lifeDays, const bool only,
    const QStringList& contacts, const QVariantMap& edit)
{
    const QString source = dialogTarget(fileUrl);
    if (source.isEmpty()) {
        return;
    }
    if (mimeOf(source).startsWith(QStringLiteral("video/"))) {
        emit commands_.publishVideoStory(source, edit.value(QStringLiteral("fromMs")).toLongLong(),
            edit.value(QStringLiteral("lengthMs")).toLongLong(), text, lifeDays, only, contacts);
        return;
    }
    const QRectF part = edit.value(QStringLiteral("part")).toRectF();
    const QPointer<SessionController> self(this);
    inBackground([self, source, part, text, lifeDays, only, contacts]() {
        const PreparedPicture picture = preparePictureFile(source, part);
        QMetaObject::invokeMethod(qApp, [self, picture, text, lifeDays, only, contacts]() {
            if (self.isNull()) {
                return;
            }
            if (picture.isEmpty()) {
                emit self->actionFailed(tr("that file is not a picture this can send"));
                return;
            }
            emit self->commands_.requestPublishPhotoStory(
                picture.bytes, picture.name, picture.mime, text, lifeDays, only, contacts);
        }, Qt::QueuedConnection);
    });
}

void SessionController::deleteStory(const QString& id)
{
    emit commands_.requestDeleteStory(id);
}

void SessionController::openStory(const QString& author, const QString& id)
{
    emit commands_.requestOpenStory(author, id);
}

void SessionController::replyToStory(const QString& author, const QString& id, const QString& text)
{
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }
    unblockBeforeWriting(author);
    emit commands_.sendStoryReply(author, trimmed, id, newE2eId());
}

void SessionController::reactToStory(const QString& author, const QString& id, const QString& emoji)
{
    emit commands_.requestReactToStory(author, id, emoji);
}

QString SessionController::storyThumbUrl(const QString& id)
{
    const QString poster = posterUrl(id);
    return poster.isEmpty() ? storyPictureUrl(id) : poster;
}

void SessionController::fetchStory(const QString& author, const QString& id)
{
    emit commands_.requestFetchStory(author, id);
}

QString SessionController::storyPictureUrl(const QString& id)
{
    refillPicture(id);
    return PictureStore::instance().has(accountId_, id) ? PictureStore::url(accountId_, id) : QString();
}

bool SessionController::storyIsVideo(const QString& fileUrl) const
{
    return mimeOf(dialogTarget(fileUrl)).startsWith(QStringLiteral("video/"));
}

QString SessionController::fileNameOf(const QString& fileUrl) const
{
    return factsOf(dialogTarget(fileUrl)).name;
}

QVariantList SessionController::storyContacts() const
{
    QVariantList rows;
    for (const QString& fingerprint : book_.fingerprints()) {
        const ContactState state = book_.state(fingerprint);
        if (state.kind == QString::fromUtf8(bazarish::accountKindName(bazarish::AccountKind::eUser)) && state.writable
            && fingerprint != fingerprint_ && !book_.isBlocked(fingerprint)) {
            rows.append(QVariantMap{{QStringLiteral("fingerprint"), fingerprint},
                {QStringLiteral("name"), book_.peerName(fingerprint)}});
        }
    }
    return rows;
}

bool SessionController::statusFits(const QString& status) const
{
    return client::acceptableStatus(status.trimmed().toStdString());
}

bool SessionController::peerOnline(const QString& peer) const
{
    return peerPresence_.value(peer).first;
}

bool SessionController::peerTyping(const QString& peer) const
{
    return peerPresence_.value(peer).second;
}

void SessionController::setVisibleChats(const QStringList& peers)
{
    visibleChats_ = peers;
    watchOnScreen();
}

void SessionController::watchOnScreen()
{
    QStringList peers;
    if (!activePeer_.isEmpty() && !isSavedChat(activePeer_)) {
        peers << activePeer_;
    }
    for (const QString& peer : visibleChats_) {
        if (!peers.contains(peer) && !isSavedChat(peer)) {
            peers << peer;
        }
    }
    if (peers == watchedPeers_) {
        return;
    }
    watchedPeers_ = peers;
    emit commands_.watchPresence(peers);
}

void SessionController::typed()
{
    if (activePeer_.isEmpty() || isSavedChat(activePeer_)) {
        return;
    }
    if (sinceTyped_.isValid() && sinceTyped_.elapsed() < kTypedEveryMs) {
        return;
    }
    sinceTyped_.start();
    typingTo_ = activePeer_;
    emit commands_.presenceTyped(activePeer_);
}

QString SessionController::draftFor(const QString& peer) const
{
    const auto held = drafts_.constFind(peer);
    return held != drafts_.cend() ? *held : store_.draft(peer);
}

void SessionController::keepDraft(const QString& peer, const QString& text)
{
    if (peer.isEmpty() || draftFor(peer) == text) {
        return;
    }
    drafts_.insert(peer, text);
    emit commands_.keepDraft(peer, text);
}

void SessionController::stoppedTyping()
{
    if (typingTo_.isEmpty()) {
        return;
    }
    sinceTyped_.invalidate();
    emit commands_.presenceStoppedTyping(typingTo_);
    typingTo_.clear();
}

void SessionController::setContactNotifications(const QString& peer, const bool on)
{
    if (peer.isEmpty()) {
        return;
    }
    book_.edit(peer).notifications = on;
    ++contactsRevision_;
    emit contactsRevisionChanged();
    emit commands_.requestSetContactNotifications(peer, on);
}

void SessionController::setContactCalls(const QString& peer, const bool allowed)
{
    if (peer.isEmpty()) {
        return;
    }
    book_.edit(peer).calls = allowed;
    ++contactsRevision_;
    emit contactsRevisionChanged();
    emit commands_.requestSetContactCalls(peer, allowed);
}

void SessionController::setContactStories(const QString& peer, const bool taken)
{
    if (peer.isEmpty()) {
        return;
    }
    book_.edit(peer).stories = taken;
    ++contactsRevision_;
    emit contactsRevisionChanged();
    emit commands_.requestSetContactStories(peer, taken);
}

void SessionController::unblockBeforeWriting(const QString& peer)
{
    if (peer.isEmpty() || !isBlocked(peer)) {
        return;
    }
    setBlocked(peer, false);
}

void SessionController::sendText(const QString& text)
{
    if (activePeer_.isEmpty() || text.isEmpty()) {
        return;
    }
    const QString replyTo = replying_ ? replyingE2eId_ : QString();
    if (replying_) {
        cancelReply();
    }
    deliverText(text, replyTo);
}

void SessionController::sendOffered(const QString& text)
{
    if (activePeer_.isEmpty() || text.isEmpty()) {
        return;
    }
    deliverText(text, QString());
}

void SessionController::deliverText(const QString& text, const QString& replyTo)
{
    unblockBeforeWriting(activePeer_);
    emit commands_.sendText(activePeer_, text, replyTo, newE2eId());
}

QString SessionController::takeReply()
{
    const QString replyTo = replying_ ? replyingE2eId_ : QString();
    if (replying_) {
        cancelReply();
    }
    return replyTo;
}

void SessionController::sendFile(const QString& fileUrl)
{
    const QString source = dialogTarget(fileUrl);
    if (source.isEmpty() || activePeer_.isEmpty()) {
        return;
    }
    unblockBeforeWriting(activePeer_);
    emit commands_.sendFile(activePeer_, source, takeReply(), newE2eId(), QString(), QString());
}

void SessionController::sendMedia(const QString& fileUrl)
{
    const QString source = dialogTarget(fileUrl);
    if (source.isEmpty() || activePeer_.isEmpty()) {
        return;
    }
    unblockBeforeWriting(activePeer_);
    emit commands_.sendMedia(activePeer_, source, takeReply(), newE2eId());
}

void SessionController::attachMediaFiles(const QStringList& fileUrls)
{
    QStringList pictures;
    for (const QString& url : fileUrls) {
        if (mimeOf(dialogTarget(url)).startsWith(QStringLiteral("video/"))) {
            sendMedia(url);
        } else {
            pictures << url;
        }
    }
    if (!pictures.isEmpty()) {
        attachPictureFiles(pictures);
    }
}

void SessionController::fetchMedia(const QString& e2eId, const QString& peer)
{
    const QString chat = peer.isEmpty() ? activePeer_ : peer;
    if (!chat.isEmpty() && !store_.mediaKey(e2eId).isEmpty()) {
        emit commands_.fetchMedia(chat, e2eId);
    }
}

QVariantMap SessionController::mediaState(const QString& e2eId, const qint64 size) const
{
    const bool stored = !store_.mediaKey(e2eId).isEmpty();
    const std::filesystem::path kept = store_.mediaPath(e2eId);
    const qint64 have = stored
        ? (bazarish::client::hasStoredMedia(kept)
                ? std::min<qint64>(size, static_cast<qint64>(bazarish::client::storedMediaHave(*store_.fileVault(), kept)))
                : 0)
        : (store_.media(QString::fromLatin1(bazarish::client::kFileKeyPrefix) + e2eId).isEmpty() ? 0 : size);
    return {
        {QStringLiteral("stored"), stored},
        {QStringLiteral("have"), have},
        {QStringLiteral("whole"), size > 0 && have >= size},
    };
}

void SessionController::releaseMedia(QObject* player)
{
    for (MediaSource* const source : player->findChildren<MediaSource*>(Qt::FindDirectChildrenOnly)) {
        source->abandon();
    }
}

bool SessionController::attachMedia(QObject* player, const QString& e2eId, const qint64 size, const QString& name)
{
    auto* const media = qobject_cast<QMediaPlayer*>(player);
    if (media == nullptr) {
        return false;
    }
    const QString key = store_.mediaKey(e2eId);
    const QByteArray carried
        = key.isEmpty() ? store_.media(QString::fromLatin1(bazarish::client::kFileKeyPrefix) + e2eId) : QByteArray();
    if (key.isEmpty() && carried.isEmpty()) {
        return false;
    }
    const QUrl hint(QStringLiteral("media/") + name);
    releaseMedia(media);
    if (key.isEmpty()) {
        // ownership: allowed - the player is the source's Qt parent
        media->setSourceDevice(new MediaSource(carried, media), hint);
        return true;
    }
    const SecretBytes secret(fromHex(key.toStdString()));
    // ownership: allowed - the player is the source's Qt parent
    media->setSourceDevice(new MediaSource(store_.fileVault(), store_.mediaPath(e2eId), secret, size, media), hint);
    return true;
}

void SessionController::setPlayingMedia(const QString& e2eId)
{
    if (playingMedia_ == e2eId) {
        return;
    }
    playingMedia_ = e2eId;
    emit playingMediaChanged();
    if (!trackPlaying_.isEmpty() && trackPlaying_ != e2eId) {
        stopTrack();
    }
}

QObject* SessionController::track() const
{
    return track_;
}

bool SessionController::playTrack(const QString& e2eId, const qint64 size, const QString& name, const bool stored,
    const QString& localPath, const QString& peer)
{
    return startTrack(peer.isEmpty() ? activePeer_ : peer, e2eId, size, name, stored, localPath);
}

bool SessionController::startTrack(const QString& peer, const QString& e2eId, const qint64 size, const QString& name,
    const bool stored, const QString& localPath)
{
    if (track_ == nullptr) {
        // ownership: allowed - this controller is the player's Qt parent
        track_ = new QMediaPlayer(this);
        // ownership: allowed - the player is the output's Qt parent
        track_->setAudioOutput(new QAudioOutput(track_));
        connect(track_, &QMediaPlayer::errorOccurred, this, [this]() {
            // Qt reports the seek it tries at a resume as an error and plays on.
            if (flowsIn(track_) && track_->mediaStatus() != QMediaPlayer::InvalidMedia) {
                return;
            }
            refuseTrack();
        });
        connect(track_, &QMediaPlayer::mediaStatusChanged, this, [this](const QMediaPlayer::MediaStatus status) {
            if (status == QMediaPlayer::LoadedMedia && trackResumesAt_ > 0) {
                track_->setPosition(std::exchange(trackResumesAt_, 0));
            }
            if (status == QMediaPlayer::InvalidMedia) {
                refuseTrack();
            }
            if (status == QMediaPlayer::EndOfMedia) {
                playNextTrack();
            }
        });
    }
    if (trackPlaying_ != e2eId) {
        trackResumesAt_ = 0;
        if (!attachTrack(e2eId, size, name, stored, localPath)) {
            return false;
        }
        trackPlaying_ = e2eId;
        trackPlayingPeer_ = peer;
        trackPlayingName_ = name;
    }
    resumeTrack();
    return true;
}

bool SessionController::attachTrack(
    const QString& e2eId, const qint64 size, const QString& name, const bool stored, const QString& localPath)
{
    const QList<MediaSource*> previous = track_->findChildren<MediaSource*>(Qt::FindDirectChildrenOnly);
    if (!(stored ? attachMedia(track_, e2eId, size, name) : attachFile(track_, e2eId, size, name, localPath))) {
        return false;
    }
    for (MediaSource* const source : previous) {
        source->deleteLater();
    }
    return true;
}

bool SessionController::flowsIn(QObject* player) const
{
    const auto* const media = qobject_cast<const QMediaPlayer*>(player);
    return media != nullptr && media->sourceDevice() != nullptr && media->sourceDevice()->isSequential();
}

void SessionController::trackArrived(
    const QString& e2eId, const qint64 size, const QString& name, const bool stored, const QString& localPath)
{
    if (trackPlaying_ != e2eId || !flowsIn(track_)) {
        return;
    }
    const bool playing = track_->playbackState() == QMediaPlayer::PlayingState;
    const qint64 position = track_->position();
    if (!attachTrack(e2eId, size, name, stored, localPath)) {
        return;
    }
    // Set only now: letting the old source go also passes through LoadedMedia.
    trackResumesAt_ = position;
    if (playing) {
        track_->play();
    } else {
        track_->pause();
    }
}

void SessionController::resumeTrack()
{
    if (trackPlaying_.isEmpty()) {
        return;
    }
    if (track_->playbackState() == QMediaPlayer::PausedState && track_->isSeekable()) {
        // Qt 6.8's FFmpeg player resumes a long pause silent while its clock runs on; a seek restarts the sound.
        track_->setPosition(track_->position());
    }
    stopVoice();
    setPlayingMedia(trackPlaying_);
    track_->play();
    emit trackChanged();
}

void SessionController::playNextTrack()
{
    const QString peer = trackPlayingPeer_;
    qint64 after = store_.messageByE2e(trackPlaying_, peer).id;
    stopTrack();
    while (after != 0) {
        const StoredMessage next = store_.nextOfTypeAfter(peer, after, bazarish::client::kTypeFile);
        after = next.id;
        if (bazarish::client::playableKind(next.attName.toStdString()) != bazarish::client::Playable::eAudio
            || next.attMime == QLatin1StringView(bazarish::client::kFolderMime)) {
            continue;
        }
        const QString localPath = next.outgoing ? next.attSrcPath : next.savedPath;
        const bool stored = fileInStore(next.e2eId, next.outgoing, next.device, localPath);
        const QVariantMap state
            = stored ? mediaState(next.e2eId, next.attSize) : fileStream(next.e2eId, next.attSize, localPath);
        if (state.value(QStringLiteral("whole")).toBool()) {
            startTrack(peer, next.e2eId, next.attSize, next.attName, stored, localPath);
        }
        return;
    }
}

void SessionController::refuseTrack()
{
    if (trackPlaying_.isEmpty()) {
        return;
    }
    const QString refused = trackPlaying_;
    stopTrack();
    emit trackRefused(refused);
}

void SessionController::stopTrack()
{
    if (trackPlaying_.isEmpty()) {
        return;
    }
    track_->stop();
    trackPlaying_.clear();
    emit trackChanged();
}

void SessionController::openPlayingTrack()
{
    const qint64 localId = store_.messageByE2e(trackPlaying_, trackPlayingPeer_).id;
    if (localId != 0) {
        openConversationAtMessage(trackPlayingPeer_, localId);
    }
}

bool SessionController::fileKeyed(const QString& e2eId) const
{
    return !store_.mediaKey(e2eId).isEmpty();
}

bool SessionController::fileInStore(
    const QString& e2eId, const bool outgoing, const QString& device, const QString& localPath) const
{
    return fileKeyed(e2eId) && (!outgoing || device != deviceId_ || isDocumentUri(localPath));
}

QString SessionController::filePictureUrl(const QString& e2eId, const QString& name, const qint64 size,
    const bool stored, const QString& localPath)
{
    if (e2eId.isEmpty() || size <= 0
        || !bazarish::client::drawnAsPicture(name.toStdString(), static_cast<std::uint64_t>(size))) {
        return {};
    }
    PictureStore& pictures = PictureStore::instance();
    if (!pictures.has(accountId_, e2eId)) {
        if (mediaState(e2eId, size).value(QStringLiteral("whole")).toBool() && (stored || !fileKeyed(e2eId))) {
            const QByteArray carried = store_.media(QString::fromLatin1(bazarish::client::kFileKeyPrefix) + e2eId);
            pictures.offer(accountId_, e2eId,
                carried.isEmpty() ? storedFileReader(e2eId, size) : [carried]() { return carried; });
        } else if (!stored && !localPath.isEmpty() && QFileInfo(localPath).isFile()) {
            pictures.offer(accountId_, e2eId, [localPath]() {
                QFile file(localPath);
                if (!file.open(QIODevice::ReadOnly)) {
                    bazarish::log::warn("a photo's file could not be read: {}", file.errorString().toStdString());
                    return QByteArray();
                }
                return file.read(static_cast<qint64>(bazarish::client::kMaxDrawnFileBytes));
            });
        } else {
            return {};
        }
    }
    return PictureStore::url(accountId_, e2eId);
}

std::function<QByteArray()> SessionController::storedFileReader(const QString& e2eId, const qint64 size) const
{
    return [vault = store_.fileVault(), path = store_.mediaPath(e2eId), key = store_.mediaKey(e2eId), size]() {
        QByteArray plain;
        try {
            bazarish::client::readStoredMedia(*vault, path, SecretBytes(fromHex(key.toStdString())),
                static_cast<std::uint64_t>(size), [&plain](const bazarish::ByteView chunk) {
                    plain.append(reinterpret_cast<const char*>(chunk.data()), static_cast<qsizetype>(chunk.size()));
                });
        } catch (const std::exception& error) {
            bazarish::log::warn("a photo's file could not be read: {}", error.what());
            return QByteArray();
        }
        return plain;
    };
}

QString SessionController::playableKind(const QString& name) const
{
    switch (bazarish::client::playableKind(name.toStdString())) {
    case bazarish::client::Playable::eAudio:
        return QStringLiteral("audio");
    case bazarish::client::Playable::eVideo:
        return QStringLiteral("video");
    case bazarish::client::Playable::eNone:
        break;
    }
    return {};
}

QVariantMap SessionController::fileStream(const QString& e2eId, const qint64 size, const QString& localPath) const
{
    if (!localPath.isEmpty() && QFileInfo(localPath).isFile()) {
        return {{QStringLiteral("path"), localPath}, {QStringLiteral("have"), size}, {QStringLiteral("whole"), true}};
    }
    const std::filesystem::path note = store_.mediaPath(e2eId);
    const std::optional<std::filesystem::path> at = bazarish::client::streamedAt(*store_.fileVault(), note);
    if (!at.has_value()) {
        return {{QStringLiteral("path"), QString()}, {QStringLiteral("have"), 0}, {QStringLiteral("whole"), false}};
    }
    const qint64 have
        = std::min<qint64>(size, static_cast<qint64>(bazarish::client::storedMediaHave(*store_.fileVault(), note)));
    return {{QStringLiteral("path"), pathText(*at)}, {QStringLiteral("have"), have},
        {QStringLiteral("whole"), size > 0 && have >= size}};
}

bool SessionController::attachFile(
    QObject* player, const QString& e2eId, const qint64 size, const QString& name, const QString& localPath)
{
    auto* const media = qobject_cast<QMediaPlayer*>(player);
    const QVariantMap stream = fileStream(e2eId, size, localPath);
    const QString path = stream.value(QStringLiteral("path")).toString();
    if (media == nullptr || path.isEmpty()) {
        return false;
    }
    const std::filesystem::path note
        = stream.value(QStringLiteral("whole")).toBool() ? std::filesystem::path() : store_.mediaPath(e2eId);
    releaseMedia(media);
    const QUrl hint(QStringLiteral("media/") + name);
    // ownership: allowed - the player is the source's Qt parent
    media->setSourceDevice(new MediaSource(toPath(path), store_.fileVault(), note, size, media), hint);
    return true;
}

QByteArray SessionController::mediaBytes(const QString& e2eId, const qint64 size) const
{
    const QString key = store_.mediaKey(e2eId);
    if (key.isEmpty()) {
        return store_.media(QString::fromLatin1(bazarish::client::kFileKeyPrefix) + e2eId);
    }
    QByteArray plain;
    bazarish::client::readStoredMedia(*store_.fileVault(), store_.mediaPath(e2eId), SecretBytes(fromHex(key.toStdString())),
        static_cast<std::uint64_t>(size), [&](const bazarish::ByteView chunk) {
            plain.append(reinterpret_cast<const char*>(chunk.data()), static_cast<qsizetype>(chunk.size()));
        });
    return plain;
}

void SessionController::saveMediaAs(const QString& e2eId, const qint64 size, const QString& fileUrl)
{
    const QString path = dialogTarget(fileUrl);
    if (path.isEmpty()) {
        return;
    }
    const QString key = store_.mediaKey(e2eId);
    const std::shared_ptr<const bazarish::client::FileVault> vault = store_.fileVault();
    const std::filesystem::path stored = store_.mediaPath(e2eId);
    const QByteArray carried = key.isEmpty() ? mediaBytes(e2eId, size) : QByteArray();
    const QPointer<SessionController> self(this);
    inBackground([self, path, key, vault, stored, carried, size]() {
        bool saved = true;
        try {
            const std::unique_ptr<bazarish::client::FileOutput> out = openOutput(path);
            if (key.isEmpty()) {
                out->write(bazarish::viewOf(std::string_view(carried.constData(), static_cast<std::size_t>(carried.size()))));
            } else {
                bazarish::client::readStoredMedia(*vault, stored, SecretBytes(fromHex(key.toStdString())),
                    static_cast<std::uint64_t>(size), [&](const bazarish::ByteView chunk) { out->write(chunk); });
            }
            out->finish();
        } catch (const std::exception& error) {
            bazarish::log::warn("media not saved: {}", error.what());
            saved = false;
        }
        QMetaObject::invokeMethod(qApp, [self, saved, path]() {
            if (self.isNull()) {
                return;
            }
            if (saved) {
                emit self->actionOk(tr("Saved"));
            } else {
                emit self->actionFailed(tr("Could not write %1").arg(path));
            }
        }, Qt::QueuedConnection);
    });
}

void SessionController::attachPictureFiles(const QStringList& fileUrls)
{
    if (activePeer_.isEmpty() || fileUrls.isEmpty()) {
        return;
    }
    const QPointer<SessionController> self(this);
    inBackground([self, peer = activePeer_, fileUrls]() {
        for (const QString& fileUrl : fileUrls) {
            const QUrl url(fileUrl);
            const QString localPath = url.isLocalFile() ? url.toLocalFile() : fileUrl;
            const PreparedPicture picture = preparePictureFile(localPath);
            QMetaObject::invokeMethod(qApp, [self, peer, picture]() {
                if (self.isNull() || self->activePeer_ != peer) {
                    return;
                }
                if (picture.isEmpty()) {
                    emit self->actionFailed(tr("that file is not a picture this can send"));
                    return;
                }
                self->attachPicture(picture);
            }, Qt::QueuedConnection);
        }
    });
}

void SessionController::attachPicture(const PreparedPicture& picture)
{
    PendingAttachment item;
    item.key = QStringLiteral("pending-%1").arg(++pendingSerial_);
    item.picture = true;
    item.name = picture.name;
    item.mime = picture.mime;
    item.size = picture.bytes.size();
    item.bytes = picture.bytes;
    PictureStore::instance().hold(accountId_, item.key, item.bytes);
    pending_.append(std::move(item));
}

void SessionController::attachFile(const QString& fileUrl)
{
    const QString source = dialogTarget(fileUrl);
    if (source.isEmpty() || activePeer_.isEmpty()) {
        return;
    }
    PendingAttachment item;
    item.key = QStringLiteral("pending-%1").arg(++pendingSerial_);
    item.path = source;
    item.folder = isFolder(source);
    if (item.folder) {
        item.name = QString::fromStdString(deviceFiles()->name(source.toStdString()));
    } else {
        const FileFacts facts = factsOf(source);
        item.name = facts.name;
        item.size = facts.size;
    }
    pending_.append(std::move(item));
}

bool SessionController::carriedInMessage(const QString& fileUrl) const
{
    const QString source = dialogTarget(fileUrl);
    return !source.isEmpty() && !isFolder(source)
        && factsOf(source).size <= static_cast<qint64>(bazarish::kMaxMediaBytes);
}

void SessionController::dropAttachment(const int row)
{
    pending_.remove(row);
}

void SessionController::moveAttachment(const int from, const int to)
{
    pending_.move(from, to);
}

int SessionController::textRoom() const
{
    if (editing_) {
        return static_cast<int>(bazarish::textRoomBeside(static_cast<std::size_t>(editingCarried_)));
    }
    if (pending_.isEmpty()) {
        return static_cast<int>(bazarish::kMaxMediaBytes);
    }
    const PendingAttachment& first = pending_.first();
    const bool carried
        = first.picture || (!first.folder && first.size <= static_cast<qint64>(bazarish::kMaxMediaBytes));
    return static_cast<int>(
        bazarish::textRoomBeside(carried ? static_cast<std::size_t>(first.size) : 0));
}

void SessionController::sendPending(const QString& text)
{
    if (activePeer_.isEmpty() || pending_.isEmpty()) {
        return;
    }
    if (text.toUtf8().size() > textRoom()) {
        emit actionFailed(tr("The text does not fit beside this attachment"));
        return;
    }
    unblockBeforeWriting(activePeer_);
    sendAttachments(activePeer_, pending_.takeAll(), takeReply(), text);
}

void SessionController::sendAttachments(
    const QString& peer, const QVector<PendingAttachment>& items, QString replyTo, QString caption)
{
    QString head;
    qsizetype grouped = 0;
    for (qsizetype at = 0; at < items.size(); ++at) {
        const PendingAttachment& item = items[at];
        const QString id = newE2eId();
        if (item.folder) {
            emit commands_.sendFile(peer, item.path, replyTo, id, caption, QString());
            replyTo.clear();
            caption.clear();
            continue;
        }
        if (grouped++ % static_cast<qsizetype>(bazarish::kMaxAlbumItems) == 0) {
            head.clear();
        }
        if (item.picture) {
            PictureStore::instance().cache(accountId_, id, item.bytes);
            emit commands_.sendPicture(peer, item.bytes, item.name, item.mime, replyTo, id, caption, head);
        } else {
            emit commands_.sendFile(peer, item.path, replyTo, id, caption, head);
        }
        if (head.isEmpty()) {
            head = id;
        }
        replyTo.clear();
        caption.clear();
    }
}

QString SessionController::posterUrl(const QString& e2eId) const
{
    const QString key = QString::fromLatin1(client::kPosterKeyPrefix) + e2eId;
    const bool here = PictureStore::instance().has(accountId_, key)
        || PictureStore::instance().cache(accountId_, key, store_.media(key));
    return here ? PictureStore::url(accountId_, key) : QString();
}

void SessionController::refillPicture(const QString& e2eId)
{
    if (PictureStore::instance().has(accountId_, e2eId)) {
        return;
    }
    const QByteArray bytes = store_.media(QString::fromLatin1(client::kPictureKeyPrefix) + e2eId);
    if (!PictureStore::instance().cache(accountId_, e2eId, bytes)) {
        bazarish::log::warn("picture {} has no drawable bytes here", e2eId.toStdString());
    }
}

QVariantMap SessionController::pictureBeside(const QString& e2eId, const int step)
{
    QVariantMap beside{{QStringLiteral("found"), false}};
    const StoredMessage from = store_.messageByE2e(e2eId, activePeer_);
    if (activePeer_.isEmpty() || from.id <= 0 || step == 0) {
        return beside;
    }
    for (StoredMessage next = store_.pictureBeside(activePeer_, from.id, step > 0); next.id > 0;
         next = store_.pictureBeside(activePeer_, next.id, step > 0)) {
        if (next.type == QString::fromLatin1(bazarish::client::kTypeFile)) {
            const QString localPath = next.outgoing ? next.attSrcPath : next.savedPath;
            (void)filePictureUrl(next.e2eId, next.attName, next.attSize,
                fileInStore(next.e2eId, next.outgoing, next.device, localPath), localPath);
        } else {
            requestPicturesFor({next});
        }
        if (PictureStore::instance().has(accountId_, next.e2eId)) {
            beside[QStringLiteral("found")] = true;
            beside[QStringLiteral("e2eId")] = next.e2eId;
            beside[QStringLiteral("name")] = next.attName;
            return beside;
        }
    }
    return beside;
}

void SessionController::attachClipboardPicture()
{
#ifdef Q_OS_ANDROID
    const QString picture = AndroidWindow::clipboardPicture();
    if (picture.isEmpty()) {
        emit actionFailed(tr("there is no picture in the clipboard"));
        return;
    }
    attachPictureFiles({picture});
#else
    const QClipboard* const clipboard = QGuiApplication::clipboard();
    const PreparedPicture picture = preparePicture(
        clipboard == nullptr ? QImage() : clipboard->image(), QStringLiteral("pasted"));
    if (picture.isEmpty()) {
        emit actionFailed(tr("there is no picture in the clipboard"));
        return;
    }
    attachPicture(picture);
#endif
}

void SessionController::attachShot(QObject* const shot)
{
    auto* const held = qobject_cast<PhotoShot*>(shot);
    if (held == nullptr || held->picture().isEmpty()) {
        emit actionFailed(tr("there is no photograph to send"));
        return;
    }
    attachPicture(held->picture());
    held->discard();
}

void SessionController::sendCallback(
    const QString& data, const QString& refMsgId, const QString& label)
{
    if (!activePeer_.isEmpty()) {
        emit commands_.sendCallback(activePeer_, data, refMsgId, label);
    }
}

void SessionController::sendCommand(
    const QString& command, const QString& args, const QString& label, const QString& keyRef)
{
    if (!activePeer_.isEmpty() && !command.isEmpty()) {
        emit commands_.sendCommand(activePeer_, command, args, label, keyRef);
    }
}

void SessionController::beginEdit(qint64 localId, const QString& e2eId, const QString& text)
{
    if (replying_) {
        cancelReply();
    }
    editing_ = true;
    editingLocalId_ = localId;
    editingE2eId_ = e2eId;
    editingText_ = text;
    const StoredMessage edited = store_.messageById(localId);
    const bool carried = edited.type == QStringLiteral("image")
        || (edited.type == QStringLiteral("file")
            && edited.attSize <= static_cast<qint64>(bazarish::kMaxMediaBytes));
    editingCarried_ = carried ? edited.attSize : 0;
    editingMedia_ = edited.type != QStringLiteral("text");
    emit editingChanged();
}

void SessionController::beginReply(
    const QString& e2eId, const QString& previewText, const QString& sender)
{
    if (e2eId.isEmpty()) {
        return;
    }
    if (editing_) {
        cancelEdit();
    }
    replying_ = true;
    replyingE2eId_ = e2eId;
    replyingText_ = previewText;
    replyingSender_ = sender;
    emit replyingChanged();
}

void SessionController::cancelReply()
{
    if (!replying_) {
        return;
    }
    replying_ = false;
    replyingE2eId_.clear();
    replyingText_.clear();
    replyingSender_.clear();
    emit replyingChanged();
}

QVariantMap SessionController::replyPreview(const QString& e2eId) const
{
    return previewOf(e2eId.isEmpty() || activePeer_.isEmpty() ? StoredMessage{}
                                                              : store_.messageByE2e(e2eId, activePeer_));
}

QVariantMap SessionController::pinPreview(const qint64 localId) const
{
    const StoredMessage m = store_.messageById(localId);
    return previewOf(m.peer == activePeer_ ? m : StoredMessage{});
}

QVariantMap SessionController::previewOf(const StoredMessage& m) const
{
    QVariantMap info;
    info[QStringLiteral("found")] = false;
    info[QStringLiteral("localId")] = 0;
    info[QStringLiteral("text")] = QString();
    info[QStringLiteral("sender")] = QString();
    if (m.id == 0 || activePeer_.isEmpty()) {
        return info;
    }
    info[QStringLiteral("found")] = true;
    info[QStringLiteral("localId")] = m.id;
    info[QStringLiteral("text")] = chatPreviewOf({m.text, m.type, m.attName, {}, m.attMime});
    if (m.outgoing) {
        info[QStringLiteral("sender")] = tr("You");
    } else if (!m.author.isEmpty()) {
        info[QStringLiteral("sender")] = m.author;
    } else {
        info[QStringLiteral("sender")] = peerName(activePeer_);
    }
    return info;
}

void SessionController::commitEdit(const QString& newText)
{
    if (!editing_) {
        return;
    }
    const QString trimmed = newText.trimmed();
    if ((!trimmed.isEmpty() || editingMedia_) && trimmed != editingText_) {
        emit commands_.editMessage(activePeer_, editingLocalId_, editingE2eId_, trimmed);
    }
    cancelEdit();
}

void SessionController::cancelEdit()
{
    if (!editing_) {
        return;
    }
    editing_ = false;
    editingLocalId_ = 0;
    editingE2eId_.clear();
    editingText_.clear();
    emit editingChanged();
}

void SessionController::deleteMessage(
    qint64 localId, const QString& e2eId, bool outgoing, bool everyone)
{
    if (activePeer_.isEmpty() || localId == 0) {
        return;
    }
    const StoredMessage message = store_.messageById(localId);
    if (message.id == 0) {
        emit commands_.deleteMessage(activePeer_, localId, e2eId, outgoing, everyone);
        return;
    }
    for (const StoredMessage& row : albumWith(message)) {
        emit commands_.deleteMessage(activePeer_, row.id, row.e2eId, row.outgoing, everyone);
    }
}

void SessionController::keepThisDeviceAddress()
{
    emit commands_.requestPublishThisDeviceAddress();
}

void SessionController::useFreshAddress()
{
    emit commands_.requestPublishFreshAddress();
}

void SessionController::signLogin(const QString& challenge)
{
    emit commands_.requestSignLoginSig(challenge);
}

void SessionController::fetchLogin(const QString& link)
{
    emit commands_.fetchLogin(link.trimmed());
}

void SessionController::cancelLoginFetch(const QString& link)
{
    emit commands_.cancelLoginFetch(link.trimmed());
}

void SessionController::sendLogin(const QString& challenge)
{
    emit commands_.sendLogin(challenge.trimmed());
}

void SessionController::askForContacts()
{
    emit commands_.requestContactsFromDevices();
}

void SessionController::watchConnectionLog(const bool on)
{
    emit commands_.watchConnectionLog(on);
}

void SessionController::clearConnectionLog()
{
    emit commands_.requestClearConnectionLog();
}

QVariantMap SessionController::describeLoginChallenge(const QString& challenge) const
{
    QVariantMap described;
    try {
        if (bazarish::service::readLoginChallengeLink(challenge.trimmed().toStdString())) {
            described["ok"] = false;
            described["link"] = true;
            return described;
        }
        const bazarish::service::LoginConsumer consumer
            = bazarish::service::readLoginConsumer(challenge.trimmed().toStdString());
        described["ok"] = true;
        described["name"] = QString::fromStdString(consumer.name);
        QStringList places;
        for (const std::string& place : consumer.place) {
            places << QString::fromStdString(place);
        }
        described["place"] = places;
        described["role"] = QString::fromStdString(consumer.role);
        const std::optional<bazarish::service::LoginCallback> callback
            = bazarish::service::readLoginCallback(challenge.trimmed().toStdString());
        // Without the link's key the signature cannot be sealed for sending, only copied.
        const bool sealable
            = bazarish::service::splitLoginKey(challenge.trimmed().toStdString()).key.has_value();
        described["callback"] = callback && sealable
            ? QString::fromStdString(callback->host + callback->path)
            : QString();
        described["expiresAt"] = static_cast<double>(
            bazarish::service::loginChallengeExpiresAt(challenge.trimmed().toStdString()));
    } catch (const std::exception& error) {
        described["ok"] = false;
        described["problem"] = QString::fromUtf8(error.what());
    }
    return described;
}

void SessionController::changePassphrase(const QString& passphrase)
{
    emit passphraseChangeAsked(passphrase);
}

void SessionController::startPairing(const bool primary)
{
    pairUri_.clear();
    pairCode_.clear();
    pairStatus_ = tr("Making an address");
    pairProgress_ = kProgressUnknown;
    pairing_ = true;
    emit pairingChanged();
    emit commands_.requestStartPairing(primary);
}

void SessionController::stopPairing()
{
    pairing_ = false;
    pairUri_.clear();
    pairCode_.clear();
    pairStatus_.clear();
    pairProgress_ = kProgressUnknown;
    emit pairingChanged();
    emit commands_.requestStopPairing();
}

void SessionController::onPairOfferReady(const QString& uri, const QString& code)
{
    pairUri_ = uri;
    pairCode_ = code;
    emit pairingChanged();
}

void SessionController::onPairStage(const QString& status, const double progress)
{
    if (!pairing_) {
        return;
    }
    pairStatus_ = status;
    pairProgress_ = progress;
    emit pairingChanged();
}

void SessionController::onPairFinished(const bool ok, const QString& status)
{
    if (!pairing_) {
        return;
    }
    pairing_ = false;
    pairUri_.clear();
    pairCode_.clear();
    pairStatus_ = status;
    pairProgress_ = kProgressUnknown;
    emit pairingChanged();
    emit pairingFinished(ok);
}

void SessionController::exportAccount(
    const QString& fileUrl, const QString& password, const bool primary)
{
    const QString target = dialogTarget(fileUrl);
    if (target.isEmpty()) {
        return;
    }
    emit commands_.requestExport(target, password, primary);
}

QString SessionController::shortFingerprint(const QString& fp) const
{
    return ContactBook::shortFingerprint(fp);
}

QString SessionController::neighbourChat(const int step) const
{
    const int count = contactsProxy_.rowCount();
    if (count == 0) {
        return {};
    }
    const auto peerAt = [this](const int row) {
        return contactsProxy_.index(row, 0).data(ContactListModel::FingerprintRole).toString();
    };
    int row = -1;
    for (int i = 0; i < count && row < 0; ++i) {
        if (peerAt(i) == activePeer_) {
            row = i;
        }
    }
    if (row < 0) {
        return peerAt(step > 0 ? 0 : count - 1);
    }
    return peerAt(((row + step) % count + count) % count);
}

void SessionController::setChatFilter(const QString& text)
{
    contactsProxy_.setFilterFixedString(text.trimmed());
}

void SessionController::pinChat(const QString& peer, bool pinned)
{
    if (!peer.isEmpty()) {
        emit commands_.pinChat(peer, pinned);
    }
}

void SessionController::generatePersonalKey()
{
    emit commands_.requestGeneratePersonalKey();
}

void SessionController::loadPersonalKey(const QString& fileUrl)
{
    const QString key = dialogTarget(fileUrl);
    if (!key.isEmpty()) {
        emit commands_.requestLoadPersonalKey(key);
    }
}

void SessionController::replacePersonalKey()
{
    emit commands_.requestReplacePersonalKey();
}

void SessionController::setAliasBinding(const QString& alias, const bool on)
{
    emit commands_.requestSetAliasBinding(alias, on);
}

bool SessionController::aliasBusy() const
{
    return aliasBusy_ || operations_.runningCount(kAliasOpKind) > 0;
}

void SessionController::setAliasesShown(const bool shown)
{
    emit commands_.aliasesShown(shown);
}

void SessionController::refreshAliasWallet()
{
    if (aliasBusy_) {
        return;
    }
    aliasBusy_ = true;
    emit aliasChanged();
    emit commands_.requestAliasWallet();
}

void SessionController::openAliasDeposit()
{
    chooseAliasDeposit(QString());
    emit commands_.requestOpenAliasDeposit();
}

void SessionController::redeemAliasDeposit(const QString& id)
{
    emit commands_.requestRedeemAliasDeposit(id);
}

void SessionController::quoteAliasDeposit(const QString& id)
{
    emit commands_.requestQuoteAliasDeposit(id);
}

void SessionController::checkAliasDeposit(const QString& id)
{
    emit commands_.requestCheckAliasDeposit(id);
}

void SessionController::chooseAliasDeposit(const QString& id)
{
    if (aliasDepositChoice_ == id) {
        return;
    }
    aliasDepositChoice_ = id;
    emit aliasDepositChoiceChanged();
    emit commands_.chooseAliasDeposit(id);
}

QString SessionController::aliasDepositXmr(
    const qint64 microUsdPerXmr, const qint64 leftoverMicroUsd, const qint64 feeUsd, const int usd) const
{
    if (microUsdPerXmr <= 0 || leftoverMicroUsd < 0 || feeUsd < 0 || usd <= 0) {
        return QString();
    }
    const std::uint64_t piconero = bazarish::registry::piconeroToPay(static_cast<std::uint64_t>(usd),
        static_cast<std::uint64_t>(feeUsd), static_cast<std::uint64_t>(leftoverMicroUsd),
        static_cast<std::uint64_t>(microUsdPerXmr));
    return piconero == 0 ? QString() : QString::fromStdString(bazarish::registry::xmrText(piconero));
}

int SessionController::aliasPriceUsd(const QString& nameWithWord) const
{
    if (!aliasProblem(nameWithWord).isEmpty()) {
        return 0;
    }
    return static_cast<int>(bazarish::client::Session::aliasPriceUsd(nameWithWord.trimmed().toStdString()));
}

void SessionController::buyAlias(const QString& nameWithWord, const int years)
{
    if (!aliasProblem(nameWithWord).isEmpty()) {
        return;
    }
    emit commands_.requestBuyAlias(nameWithWord.trimmed(), years);
}

void SessionController::renewAlias(const QString& alias)
{
    emit commands_.requestRenewAlias(alias);
}

void SessionController::makeAliasReceivingCode(const QString& nameWithWord)
{
    if (!aliasProblem(nameWithWord).isEmpty()) {
        return;
    }
    emit commands_.requestAliasReceivingCode(nameWithWord.trimmed());
}

void SessionController::offerAlias(const QString& alias, const QString& receivingCode)
{
    emit commands_.requestOfferAlias(alias, receivingCode);
}

void SessionController::acceptAlias(const QString& nameWithWord, const QString& offerCode)
{
    if (!aliasProblem(nameWithWord).isEmpty()) {
        return;
    }
    emit commands_.requestAcceptAlias(nameWithWord.trimmed(), offerCode);
}

void SessionController::giveAliasTokens(const int usd)
{
    emit commands_.requestGiveAliasTokens(usd);
}

void SessionController::takeAliasTokens(const QString& code)
{
    emit commands_.requestTakeAliasTokens(code);
}

void SessionController::removeAliasDeposit(const QString& id)
{
    if (aliasDepositChoice_ == id) {
        chooseAliasDeposit(QString());
    }
    emit commands_.requestRemoveAliasDeposit(id);
}

void SessionController::showAliasGift(const QString& id)
{
    emit commands_.requestShowAliasGift(id);
}

void SessionController::returnAliasGift(const QString& id, const int usd)
{
    emit commands_.requestReturnAliasGift(id, usd);
}

void SessionController::makeAliasStorage()
{
    emit commands_.requestMakeAliasStorage();
}

void SessionController::forgetExpiredAliasTokens()
{
    emit commands_.requestForgetExpiredAliasTokens();
}

void SessionController::retryRoutingTo(const QString& peer)
{
    emit commands_.requestRetryRoutingTo(peer);
}

QString SessionController::serverLink() const
{
    if (serverFp_.isEmpty() || configuredFacades_.isEmpty()) {
        return {};
    }
    ServerDescriptor descriptor;
    descriptor.fingerprint = serverFp_.toStdString();
    for (const QString& facade : configuredFacades_) {
        descriptor.facades.push_back(facade.toStdString());
    }
    for (const QString& reseed : configuredReseeds_) {
        descriptor.reseeds.push_back(reseed.toStdString());
    }
    return QString::fromStdString(encodeServerDescriptor(descriptor));
}

void SessionController::setDelegationDays(const int days)
{
    const int bounded = std::clamp(days, minDelegationDays(), maxDelegationDays());
    if (delegationDays_ == bounded) {
        return;
    }
    delegationDays_ = bounded;
    emit commands_.requestSetDelegationDays(bounded);
    emit delegationDaysChanged();
}

void SessionController::setAcceptCalls(const bool on)
{
    if (acceptCalls_ == on) {
        return;
    }
    acceptCalls_ = on;
    emit commands_.requestSetAcceptCalls(on);
    emit acceptCallsChanged();
}

void SessionController::setShowPresence(const bool on)
{
    if (showPresence_ == on) {
        return;
    }
    showPresence_ = on;
    emit commands_.requestSetShowPresence(on);
    emit showPresenceChanged();
}

void SessionController::setSendReceipts(const bool on)
{
    if (sendReceipts_ == on) {
        return;
    }
    sendReceipts_ = on;
    emit commands_.requestSetSendReceipts(on);
    emit sendReceiptsChanged();
}

void SessionController::publishPersonalDest()
{
    i2pBusy_ = true;
    emit i2pStatusChanged();
    emit commands_.requestPublishPersonalDest(false);
}

void SessionController::renewPersonalDest()
{
    i2pBusy_ = true;
    emit i2pStatusChanged();
    emit commands_.requestPublishPersonalDest(true);
}

void SessionController::disablePersonalDest()
{
    i2pBusy_ = true;
    emit i2pStatusChanged();
    emit commands_.requestDisablePersonalDest();
}

void SessionController::watchOverview(const bool open)
{
    emit commands_.watchOverview(open);
}

void SessionController::onI2pKeyState(const bool hasKey, const QString& address)
{
    i2pHasKey_ = hasKey;
    i2pAddress_ = address;
    emit i2pStatusChanged();
}

void SessionController::onOverviewReady(const QVariantMap& overview, const bool fresh)
{
    overviewKnown_ = overview.value(QStringLiteral("known")).toBool();
    overviewFresh_ = fresh && overviewKnown_;
    overviewFailed_ = overviewFailed_ && !fresh;
    if (overviewKnown_) {
        i2pServerState_ = overview.value(QStringLiteral("state")).toString();
        i2pServedAddress_ = overview.value(QStringLiteral("dest")).toString();
        i2pTransientExpires_ = overview.value(QStringLiteral("transientExpires")).toLongLong();
        i2pEnabled_ = i2pTransientExpires_ != 0;
        devices_ = overview.value(QStringLiteral("devices")).toList();
    }
    const quint64 quota = overview.value(QStringLiteral("quotaBytes")).toULongLong();
    if (quota > 0) {
        storageKnown_ = true;
        storageFresh_ = fresh;
        storageMailboxUsed_ = overview.value(QStringLiteral("usedBytes")).toULongLong();
        storageMailboxQuota_ = quota;
    }
    emit i2pStatusChanged();
    emit devicesChanged();
    emit storageChanged();
}

void SessionController::onOverviewFailed()
{
    overviewKnown_ = false;
    overviewFresh_ = false;
    overviewFailed_ = true;
    storageKnown_ = false;
    storageFresh_ = false;
    emit i2pStatusChanged();
    emit devicesChanged();
    emit storageChanged();
}

void SessionController::onMailboxUsage(const qulonglong usedBytes, const qulonglong quotaBytes)
{
    storageKnown_ = true;
    storageFresh_ = true;
    storageMailboxUsed_ = usedBytes;
    storageMailboxQuota_ = quotaBytes;
    emit storageChanged();
}

bool SessionController::storageNearlyFull() const
{
    return mailboxNearlyFull(storageMailboxUsed_, storageMailboxQuota_);
}

bool SessionController::storageFull() const
{
    return mailboxFull(storageMailboxUsed_, storageMailboxQuota_);
}

void SessionController::reviewDevices(const QStringList& revoke)
{
    emit commands_.requestReviewDevices(revoke);
}

void SessionController::revokeDevice(const QString& deviceId)
{
    emit commands_.requestRevokeDevice(deviceId);
}

void SessionController::clearDeviceQueue(const QString& deviceId)
{
    emit commands_.requestClearDeviceQueue(deviceId);
}

void SessionController::refreshContactDevices(const QString& peer)
{
    emit commands_.readContactDevices(peer);
}

QVariantList SessionController::contactDevices(const QString& peer) const
{
    return contactDevices_.value(peer);
}

QVector<StoredMessage> SessionController::albumWith(const StoredMessage& message) const
{
    const bool voice = message.type == QStringLiteral("audio");
    QVector<StoredMessage> rows = voice || message.e2eId.isEmpty() ? QVector<StoredMessage>()
        : store_.albumMessages(
            message.peer, message.partOf.isEmpty() ? message.e2eId : message.partOf);
    rows.removeIf([](const StoredMessage& row) { return row.type == QStringLiteral("audio"); });
    std::stable_partition(rows.begin(), rows.end(),
        [](const StoredMessage& row) { return row.partOf.isEmpty(); });
    return rows.isEmpty() ? QVector<StoredMessage>{message} : rows;
}

void SessionController::forwardMessage(const QString& e2eId, const QString& toPeer)
{
    if (e2eId.isEmpty() || toPeer.isEmpty()) {
        return;
    }
    const StoredMessage message = store_.messageByE2e(e2eId, activePeer_);
    if (message.id == 0 || !forwardable(message)) {
        return;
    }
    unblockBeforeWriting(toPeer);
    QString head;
    for (const StoredMessage& row : albumWith(message)) {
        const QString id = newE2eId();
        emit commands_.forwardMessage(activePeer_, row.e2eId, toPeer, id, head);
        if (head.isEmpty()) {
            head = id;
        }
    }
}

QVector<StoredMessage> SessionController::chosenMessages(const QVariantList& localIds) const
{
    QVector<StoredMessage> chosen;
    for (const QVariant& id : localIds) {
        const StoredMessage message = store_.messageById(id.toLongLong());
        if (message.id != 0 && message.peer == activePeer_) {
            chosen.push_back(message);
        }
    }
    std::sort(chosen.begin(), chosen.end(), [](const StoredMessage& a, const StoredMessage& b) {
        return std::pair(a.orderKey, a.id) < std::pair(b.orderKey, b.id);
    });
    return chosen;
}

int SessionController::copyMessages(const QVariantList& localIds) const
{
    const QVector<StoredMessage> chosen = chosenMessages(localIds);
    const auto dayOf = [](const StoredMessage& m) {
        return QDateTime::fromMSecsSinceEpoch(m.ts).date();
    };
    const bool oneDay = std::all_of(chosen.begin(), chosen.end(),
        [&](const StoredMessage& m) { return dayOf(m) == dayOf(chosen.front()); });
    QStringList parts;
    for (const StoredMessage& message : chosen) {
        if (message.type != QStringLiteral("text") || message.text.isEmpty()) {
            continue;
        }
        const QString own = displayName_.isEmpty() ? tr("You") : displayName_;
        const QString who = message.outgoing ? own
            : (message.author.isEmpty() ? book_.peerName(message.peer) : message.author);
        const QString when = QDateTime::fromMSecsSinceEpoch(message.ts)
            .toString(oneDay ? kTimeOfDay : kDayAndTime);
        parts << QStringLiteral("%1, %2: %3").arg(who, when, message.text);
    }
    if (!parts.isEmpty()) {
        QGuiApplication::clipboard()->setText(parts.join(QStringLiteral("\n\n")));
    }
    return static_cast<int>(parts.size());
}

void SessionController::forwardMessages(const QVariantList& localIds, const QString& toPeer)
{
    QSet<qint64> sent;
    for (const StoredMessage& message : chosenMessages(localIds)) {
        if (sent.contains(message.id)) {
            continue;
        }
        for (const StoredMessage& row : albumWith(message)) {
            sent.insert(row.id);
        }
        forwardMessage(message.e2eId, toPeer);
    }
}

// Own messages go for everyone as one does; in a group every one goes from this device only.
void SessionController::deleteMessages(const QVariantList& localIds)
{
    QSet<qint64> gone;
    for (const StoredMessage& message : chosenMessages(localIds)) {
        if (gone.contains(message.id)) {
            continue;
        }
        for (const StoredMessage& row : albumWith(message)) {
            gone.insert(row.id);
        }
        deleteMessage(message.id, message.e2eId, message.outgoing,
            message.outgoing && !activeIsGroup());
    }
}

void SessionController::requestPicturesFor(const QList<StoredMessage>& messages)
{
    for (const StoredMessage& message : messages) {
        if (!message.hasPicture || message.e2eId.isEmpty()) {
            continue;
        }
        if (PictureStore::instance().has(accountId_, message.e2eId)) {
            continue;
        }
        const QByteArray bytes = store_.media(QString::fromLatin1(client::kPictureKeyPrefix) + message.e2eId);
        if (bytes.isEmpty() || !PictureStore::instance().cache(accountId_, message.e2eId, bytes)) {
            conversation_.markPictureMissingForId(message.id);
        }
    }
}

void SessionController::savePictureAs(const QString& e2eId, const QString& fileUrl)
{
    const QString path = dialogTarget(fileUrl);
    const QByteArray bytes = PictureStore::instance().bytes(accountId_, e2eId);
    if (path.isEmpty() || bytes.isEmpty()) {
        emit actionFailed(tr("This picture is not here to save"));
        return;
    }
    try {
        const std::unique_ptr<bazarish::client::FileOutput> out = openOutput(path);
        out->write(bazarish::viewOf(
            std::string_view(bytes.constData(), static_cast<std::size_t>(bytes.size()))));
        out->finish();
    } catch (const std::exception& error) {
        bazarish::log::warn("picture not saved: {}", error.what());
        emit actionFailed(tr("Could not write %1").arg(path));
        return;
    }
    emit actionOk(tr("Picture saved"));
}

bool SessionController::savePictureToDownloads(const QString& e2eId, const QString& name)
{
    const QByteArray bytes = PictureStore::instance().bytes(accountId_, e2eId);
    if (bytes.isEmpty()) {
        emit actionFailed(tr("This picture is not here to save"));
        return false;
    }
    const QString fileName = defaultPictureSaveUrl(e2eId, name).fileName();
    const QString mime = fileName.endsWith(QStringLiteral(".png")) ? QStringLiteral("image/png")
                                                                   : QStringLiteral("image/jpeg");
    try {
        saveIntoDownloads(fileName, mime, bytes);
    } catch (const std::exception& error) {
        bazarish::log::warn("picture not saved to Downloads: {}", error.what());
        emit actionFailed(tr("Could not save to Downloads"));
        return false;
    }
    emit actionOk(tr("Saved to Downloads"));
    return true;
}

void SessionController::copyPicture(const QString& e2eId)
{
#ifdef Q_OS_ANDROID
    const QByteArray bytes = PictureStore::instance().bytes(accountId_, e2eId);
    if (bytes.isEmpty()) {
        emit actionFailed(tr("This picture is not here to copy"));
        return;
    }
    if (!AndroidWindow::copyPicture(bytes, pictureSuffix(bytes))) {
        emit actionFailed(tr("The picture could not be copied"));
        return;
    }
    emit actionOk(tr("Picture copied"));
#else
    const QImage picture = PictureStore::instance().image(accountId_, e2eId);
    if (picture.isNull()) {
        emit actionFailed(tr("This picture is not here to copy"));
        return;
    }
    QClipboard* const clipboard = QGuiApplication::clipboard();
    if (clipboard == nullptr) {
        emit actionFailed(tr("There is no clipboard to copy to"));
        return;
    }
    clipboard->setImage(picture);
    emit actionOk(tr("Picture copied"));
#endif
}

QUrl SessionController::defaultPictureSaveUrl(const QString& e2eId, const QString& name) const
{
    const QByteArray bytes = PictureStore::instance().bytes(accountId_, e2eId);
    const QString suffix = pictureSuffix(bytes);
    const QString base = name.isEmpty() ? QStringLiteral("picture") : QFileInfo(name).completeBaseName();
    return defaultSaveUrl(base + suffix);
}

QVariantList SessionController::ownDevices() const
{
    QHash<QString, QVariant> queues;
    for (const QVariant& registered : devices_) {
        const QVariantMap entry = registered.toMap();
        queues.insert(entry.value(QStringLiteral("deviceId")).toString(),
            entry.value(QStringLiteral("queue")));
    }
    QVariantList rows;
    for (const QVariant& own : ownDevices_) {
        QVariantMap row = own.toMap();
        row.insert(QStringLiteral("queue"),
            queues.value(row.value(QStringLiteral("deviceId")).toString(), 0));
        rows.append(row);
    }
    return rows;
}

QVariantList SessionController::devicesToReview() const
{
    QVariantList rows;
    for (const QVariant& own : ownDevices_) {
        if (own.toMap().value(QStringLiteral("review")).toBool()) {
            rows.append(own);
        }
    }
    return rows;
}

void SessionController::onDeviceState(const QString& deviceId, const bool primary,
    const QVariantList& ownDevices, const QVariantMap& card, const qint64 epochReserveUntil,
    const bool epochReserveLow, const bool revoked)
{
    deviceRevoked_ = revoked;
    deviceId_ = deviceId;
    primaryDevice_ = primary;
    ownDevices_ = ownDevices;
    publishedCard_ = card;
    epochReserveUntil_ = epochReserveUntil;
    epochReserveLow_ = epochReserveLow;
    emit deviceStateChanged();
    emit devicesChanged();
}

void SessionController::onContactDevices(const QString& peer, const QVariantList& devices)
{
    contactDevices_.insert(peer, devices);
    ++contactDevicesRevision_;
    emit contactDevicesChanged();
}

QVariantMap SessionController::storageInfo() const
{
    QVariantMap m;
    m[QStringLiteral("mailboxOk")] = storageKnown_;
    m[QStringLiteral("fresh")] = storageFresh_;
    m[QStringLiteral("mailboxUsed")] = static_cast<qulonglong>(storageMailboxUsed_);
    m[QStringLiteral("mailboxQuota")] = static_cast<qulonglong>(storageMailboxQuota_);
    return m;
}

void SessionController::measureDeviceStorage()
{
    const QVector<ChatWeight> weights = store_.chatWeights();
    QVariantList chats;
    QVector<ChatWeight> ordered = weights;
    std::sort(ordered.begin(), ordered.end(), [](const ChatWeight& a, const ChatWeight& b) {
        return a.rowBytes + a.mediaBytes > b.rowBytes + b.mediaBytes;
    });
    for (const ChatWeight& weight : ordered) {
        QVariantMap chat;
        chat[QStringLiteral("peer")] = weight.peer;
        chat[QStringLiteral("name")] = peerName(weight.peer);
        chat[QStringLiteral("messages")] = weight.messages;
        chat[QStringLiteral("bytes")] = weight.rowBytes + weight.mediaBytes;
        chat[QStringLiteral("mediaCount")] = weight.mediaCount;
        chats << chat;
    }
    const DatabaseFootprint footprint = store_.footprint();
    deviceStorage_.clear();
    deviceStorage_[QStringLiteral("busy")] = deviceStorageBusy_;
    deviceStorage_[QStringLiteral("measuredAt")] = static_cast<qint64>(nowMillis());
    deviceStorage_[QStringLiteral("fileBytes")] = footprint.fileBytes;
    deviceStorage_[QStringLiteral("freeBytes")] = footprint.freeBytes;
    deviceStorage_[QStringLiteral("chats")] = chats;
    emit deviceStorageChanged();
}

void SessionController::trimChat(const QString& peer, const int keep)
{
    if (peer.isEmpty()) {
        return;
    }
    runTrim(peer, keep);
}

void SessionController::trimEveryChat(const int keep)
{
    runTrim({}, keep);
}

void SessionController::beginStorageWork(const QString& what, const std::function<void()>& work)
{
    deviceStorageBusy_ = true;
    deviceStorage_[QStringLiteral("busy")] = true;
    deviceStorage_[QStringLiteral("busyWhat")] = what;
    emit deviceStorageChanged();
    work();
}

void SessionController::endStorageWork()
{
    deviceStorageBusy_ = false;
    measureDeviceStorage();
}

void SessionController::compactDatabase()
{
    if (deviceStorageBusy_) {
        return;
    }
    beginStorageWork(tr("Compacting the database"), [this]() { emit commands_.compact(); });
}

void SessionController::runTrim(const QString& peer, const int keep)
{
    if (deviceStorageBusy_) {
        return;
    }
    beginStorageWork(tr("Trimming and compacting the database"),
        [this, peer, keep]() { emit commands_.trim(peer, keep); });
}

void SessionController::onOpened(
    const QString& fingerprint, const QString& displayName, bool connected)
{
    fingerprint_ = fingerprint;
    book_.setOwnFingerprint(fingerprint);
    displayName_ = displayName;
    connected_ = connected;
    emit identityChanged();
    emit connectedChanged();
}

void SessionController::onConnectionChanged(bool connected, const QString& connectionNote)
{
    connecting_ = false;
    connectPhase_.clear();
    connectError_ = connected ? QString() : connectionNote;
    emit connectStateChanged();
    connected_ = connected;
    emit connectedChanged();
}

void SessionController::onApprovalState(
    const bool pending, const bool held, const bool refused, const QString& note)
{
    if (awaitingApproval_ == pending && accountHeld_ == held && approvalRefused_ == refused
        && approvalNote_ == note) {
        return;
    }
    awaitingApproval_ = pending;
    accountHeld_ = held;
    approvalRefused_ = refused;
    approvalNote_ = note;
    emit approvalChanged();
}

void SessionController::resend(const qint64 localId)
{
    if (!activePeer_.isEmpty()) {
        emit commands_.resend(activePeer_, localId);
    }
}

void SessionController::markReadThroughRow(int row)
{
    if (activePeer_.isEmpty() || row < 0) {
        return;
    }
    qint64 id = 0;
    qint64 sentAt = 0;
    QString e2eId;
    if (!conversation_.newestIncomingThrough(row, id, e2eId, sentAt)) {
        return;
    }
    emit commands_.markRead(activePeer_, id, e2eId, sentAt);
}


}  // namespace bazarish::app
