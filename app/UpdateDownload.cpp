// Bazarish project (c) 2026
#include "I2pRouter.hpp"

#include <BuildVersion.hpp>
#include <bazarish/Log.hpp>
#include <bazarish/PathText.hpp>
#include <bazarish/PrivateFile.hpp>

#include "UpdateDownload.hpp"

#include "DownloadRow.hpp"
#include "PathText.hpp"

#include <chrono>
#include <exception>
#include <fstream>
#include <system_error>
#include <utility>
#include <vector>

namespace bazarish::app {

namespace {

constexpr char kFileId[] = "update";
constexpr char kTorrentsFile[] = "torrents.json";
constexpr char kSha3File[] = "sha3";
constexpr char kUnverified[] = ".unverified";
constexpr std::chrono::milliseconds kLookEvery{1000};

}  // namespace

UpdateDownload::UpdateDownload(std::filesystem::path folder, QObject* const parent)
    : QObject(parent)
    , folder_(std::move(folder))
    , looking_(this)
{
    looking_.setInterval(kLookEvery);
    connect(&looking_, &QTimer::timeout, this, &UpdateDownload::look);
}

client::TorrentShelf& UpdateDownload::shelf(i2p::Router& router)
{
    if (shelf_ == nullptr) {
        const std::filesystem::path saved = folder_ / kTorrentsFile;
        auto shelf = std::make_unique<client::TorrentShelf>(
            router, nullptr, client::localFiles(), std::string(), [](const client::TransferEvent&) {},
            [saved](const std::string& text) { writePrivateFile(saved, text); },
            [](const std::string&, const std::optional<client::SharedFile>&) {},
            [](const std::string&, const std::string&) {});
        if (std::filesystem::exists(saved)) {
            shelf->restore(readFileText(saved));
        }
        shelf_ = std::move(shelf);
    }
    return *shelf_;
}

void UpdateDownload::start()
{
    if (std::filesystem::exists(folder_ / kTorrentsFile)) {
        looking_.start();
    }
}

void UpdateDownload::fetch(const ReleaseFile& file, const QString& destination)
{
    stop();
    told_ = {{QStringLiteral("name"), QString::fromStdString(file.name)}};
    try {
        const auto router = client::sharedI2pRouterIfRunning();
        if (!router.has_value()) {
            throw std::runtime_error("the I2P router is not running");
        }
        std::filesystem::create_directories(folder_);
        std::filesystem::path path = destination.isEmpty() ? folder_ / pathFromUtf8(file.name) : toPath(destination);
        path += kUnverified;
        writePrivateFile(folder_ / kSha3File, file.sha3);
        shelf(*router).fetch(
            kFileId, {}, client::TorrentTicket{file.infoHash, {}, file.peers}, file.name, file.sha256, file.size, {}, path, true);
        looking_.start();
        look();
    } catch (const std::exception& error) {
        log::warn("update: the download did not start: {}", error.what());
        fail(QStringLiteral("failed"));
    }
}

void UpdateDownload::look()
{
    const auto router = client::sharedI2pRouterIfRunning();
    if (!router.has_value()) {
        return;
    }
    const std::vector<client::TorrentItem> items = shelf(*router).items();
    if (items.empty()) {
        stop();
        return;
    }
    const client::TorrentItem& item = items.front();
    if (item.refused || item.lost == client::DataLoss::eChanged) {
        refuse(item.path);
        return;
    }
    if (item.stopped && !item.checking && item.state.phase != i2p::TorrentPhase::eFailed) {
        stop();
        return;
    }
    const bool named = item.path.extension() != kUnverified;
    if (item.fetched && !named && !item.checking) {
        giveName(item.path);
        return;
    }
    const bool ready = item.fetched && named && item.state.phase == i2p::TorrentPhase::eSeeding;
    if (ready && item.endless) {
        // A download of no chat seeds without end; from here it has an hour.
        shelf_->seedForever(kFileId, false);
    }
    QVariantMap row = downloadRow(item, {});
    row.insert(QStringLiteral("ready"), ready);
    row.insert(QStringLiteral("installed"), item.name == releaseFileName(releaseName(kBuildVersion), releaseSystem()));
    if (!ready && item.state.phase == i2p::TorrentPhase::eSeeding) {
        row.insert(QStringLiteral("phase"), QStringLiteral("checking"));
    } else if (!item.stopped && item.state.phase == i2p::TorrentPhase::eStopped) {
        row.insert(QStringLiteral("phase"), QStringLiteral("info"));
    }
    tell(row);
}

void UpdateDownload::giveName(const std::filesystem::path& unverified)
{
    std::filesystem::path path = unverified;
    path.replace_extension();
    try {
        shelf_->pause(kFileId);
        std::ifstream in(unverified, std::ios::binary);
        if (!in || sha3Of(in) != readFileText(folder_ / kSha3File)) {
            in.close();
            refuse(unverified);
            return;
        }
        in.close();
        std::filesystem::rename(unverified, path);
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
        std::filesystem::permissions(path,
            std::filesystem::perms::owner_exec | std::filesystem::perms::group_exec | std::filesystem::perms::others_exec,
            std::filesystem::perm_options::add);
#endif
        // Matched against the signed digest once more, where it stays.
        shelf_->relocate(kFileId, path);
    } catch (const std::exception& error) {
        log::warn("update: the file did not get its name: {}", error.what());
        fail(QStringLiteral("failed"));
    }
}

void UpdateDownload::refuse(const std::filesystem::path& file)
{
    log::error("update: {} is not the file the release key signed, it is deleted", utf8OfPath(file.filename()));
    std::error_code failed;
    std::filesystem::remove(file, failed);
    if (failed) {
        log::error("update: the refused file was not deleted: {}", failed.message());
    }
    fail(QStringLiteral("refused"));
}

void UpdateDownload::fail(const QString& phase)
{
    const QString name = told_.value(QStringLiteral("name")).toString();
    stop();
    tell({{QStringLiteral("name"), name}, {QStringLiteral("phase"), phase}});
}

void UpdateDownload::stop()
{
    looking_.stop();
    if (shelf_ != nullptr) {
        const std::vector<client::TorrentItem> items = shelf_->items();
        const bool unverified = !items.empty() && items.front().path.extension() == kUnverified;
        shelf_->drop(kFileId, unverified);
        shelf_ = nullptr;
    }
    std::error_code failed;
    std::filesystem::remove_all(folder_, failed);
    if (failed) {
        log::warn("update: its folder was not removed: {}", failed.message());
    }
    tell({});
}

void UpdateDownload::close()
{
    looking_.stop();
    shelf_ = nullptr;
}

void UpdateDownload::tell(const QVariantMap& row)
{
    if (told_ != row) {
        told_ = row;
        emit changed(row);
    }
}

}  // namespace bazarish::app
