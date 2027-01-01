// Bazarish project (c) 2026
#include "MediaSource.hpp"

#include "TestUtil.hpp"

#include <MediaStore.hpp>

#include <QElapsedTimer>
#include <QTemporaryDir>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <thread>

namespace {

constexpr qint64 kFileBytes = 64 * 1024 * 1024;
constexpr qint64 kHave = 1024;
constexpr qint64 kRead = 100;
// Past what an in-order fetch is expected to bring next.
constexpr qint64 kFarAhead = 2 * 1024 * 1024;
// A song whose end is nearer than an in-order fetch runs ahead.
constexpr qint64 kSongBytes = 512 * 1024;
constexpr qint64 kTagBytes = 128;
constexpr std::size_t kKeyBytes = 32;
constexpr unsigned char kKeyByte = 7;
constexpr unsigned char kSecretByte = 9;
constexpr qint64 kUnalignedAt = 517;
// A read past what has come must end at once, not wait for the fetch.
constexpr qint64 kAnswerMs = 1000;
constexpr std::chrono::milliseconds kAbandonAfter{200};
const std::string kHead("ID3\x04\0\0\0\0\0\0\0\0", bazarish::client::kMediaHeadBytes);

std::string opening(const qint64 bytes, const char fill)
{
    return kHead + std::string(bytes - static_cast<qint64>(kHead.size()), fill);
}

QByteArray openingRead(const char fill)
{
    return QByteArray::fromStdString(opening(kRead, fill));
}

}  // namespace

int main()
try {
    const QTemporaryDir dir;
    CHECK(dir.isValid());
    const std::filesystem::path root = dir.path().toStdString();
    const auto vault = std::make_shared<const bazarish::client::FileVault>(
        bazarish::client::fileVaultDirOf(root / "account.db"),
        bazarish::SecretBytes(bazarish::Bytes(kKeyBytes, kSecretByte)));
    const std::filesystem::path file = root / "song.mp3";
    const std::filesystem::path note = vault->fileFor("song");
    std::filesystem::path part = file;
    part += bazarish::i2p::kTorrentPartSuffix;
    {
        std::ofstream out(part, std::ios::binary);
        out << opening(kHave, 'a');
    }
    bazarish::client::noteStoredMediaHave(*vault, note, kHave);

    bazarish::app::MediaSource coming(file, vault, note, kFileBytes);
    CHECK(coming.size() == kFileBytes);
    CHECK(coming.read(kRead) == openingRead('a'));
    CHECK(coming.seek(kFarAhead));
    CHECK(coming.read(kRead).isEmpty());

    const std::filesystem::path stored = vault->fileFor("stored");
    const bazarish::SecretBytes key(bazarish::Bytes(kKeyBytes, kKeyByte));
    const std::string sealedText = opening(kHave, 'c');
    bazarish::Bytes sealedBytes(sealedText.begin(), sealedText.end());
    bazarish::client::TorrentCipher(key).apply(0, sealedBytes);
    CHECK(vault->write(stored, 0, sealedBytes));
    bazarish::client::noteStoredMediaHave(*vault, stored, kHave);
    bazarish::app::MediaSource sealed(vault, stored, key, kFileBytes);
    CHECK(sealed.read(kRead) == openingRead('c'));
    CHECK(sealed.seek(kUnalignedAt));
    CHECK(sealed.read(kRead) == QByteArray(kRead, 'c'));
    CHECK(sealed.seek(kFarAhead));
    CHECK(sealed.atEnd());
    QElapsedTimer asked;
    asked.start();
    CHECK(sealed.read(kRead).isEmpty());
    CHECK(asked.elapsed() < kAnswerMs);

    bazarish::app::MediaSource waiting(file, vault, note, kFileBytes);
    CHECK(waiting.seek(kHave));
    std::thread owner([&waiting]() {
        std::this_thread::sleep_for(kAbandonAfter);
        waiting.abandon();
    });
    QElapsedTimer waited;
    waited.start();
    const QByteArray none = waiting.read(kRead);
    owner.join();
    CHECK(none.isEmpty());
    CHECK(waited.elapsed() < kAnswerMs);
    CHECK(waiting.seek(0));
    CHECK(waiting.read(kRead).isEmpty());

    bazarish::app::MediaSource tagged(file, vault, note, kSongBytes);
    CHECK(tagged.read(kRead) == openingRead('a'));
    CHECK(!tagged.atEnd());
    CHECK(tagged.seek(kSongBytes - kTagBytes));
    CHECK(tagged.atEnd());
    QElapsedTimer looked;
    looked.start();
    CHECK(tagged.read(kTagBytes).isEmpty());
    CHECK(looked.elapsed() < kAnswerMs);
    CHECK(tagged.seek(kHave));
    CHECK(!tagged.atEnd());

    const auto arriving = [&](const std::string& name, const std::string& magic) {
        const std::filesystem::path at = root / name;
        std::filesystem::path partly = at;
        partly += bazarish::i2p::kTorrentPartSuffix;
        std::ofstream(partly, std::ios::binary) << magic << std::string(kHave - magic.size(), 'f');
        return std::make_unique<bazarish::app::MediaSource>(at, vault, note, kFileBytes);
    };
    const std::unique_ptr<bazarish::app::MediaSource> flac = arriving("song.flac", "fLaC");
    CHECK(!flac->isSequential());
    CHECK(flac->size() == kHave);
    bazarish::client::noteStoredMediaHave(*vault, note, kHave - 1);
    CHECK(flac->size() == kHave - 1);
    bazarish::client::noteStoredMediaHave(*vault, note, kHave);
    const std::unique_ptr<bazarish::app::MediaSource> ogg = arriving("song.ogg", "OggS");
    CHECK(ogg->isSequential());
    CHECK(ogg->read(kRead).startsWith("OggSf"));
    CHECK(ogg->read(kRead) == QByteArray(kRead, 'f'));
    CHECK(!ogg->atEnd());

    std::filesystem::rename(part, file);
    bazarish::app::MediaSource whole(file, vault, std::filesystem::path(), kHave);
    CHECK(whole.read(kHave) == QByteArray::fromStdString(opening(kHave, 'a')));

    const std::filesystem::path playlist = root / "clip.mp4";
    {
        std::ofstream out(playlist, std::ios::binary);
        out << "#EXTM3U\n#EXT-X-VERSION:3\n";
    }
    bazarish::app::MediaSource listed(playlist, vault, std::filesystem::path(), kHave);
    CHECK(listed.read(kRead).isEmpty());
    CHECK(listed.seek(kUnalignedAt));
    CHECK(listed.read(kRead).isEmpty());
    std::printf("TestMediaSource passed\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
