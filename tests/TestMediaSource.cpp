// Bazarish project (c) 2026
#include "MediaSource.hpp"

#include "TestUtil.hpp"

#include <MediaStore.hpp>

#include <QElapsedTimer>
#include <QTemporaryDir>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

namespace {

constexpr qint64 kFileBytes = 64 * 1024 * 1024;
constexpr qint64 kHave = 1024;
constexpr qint64 kRead = 100;
// Past what an in-order fetch is expected to bring next.
constexpr qint64 kFarAhead = 2 * 1024 * 1024;
constexpr std::size_t kKeyBytes = 32;
constexpr unsigned char kKeyByte = 7;
constexpr unsigned char kSecretByte = 9;
constexpr qint64 kUnalignedAt = 517;
// A read past what has come must end at once, not wait for the fetch.
constexpr qint64 kAnswerMs = 1000;
constexpr std::chrono::milliseconds kAbandonAfter{200};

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
        out << std::string(kHave, 'a');
    }
    bazarish::client::noteStoredMediaHave(*vault, note, kHave);

    bazarish::app::MediaSource coming(file, vault, note, kFileBytes);
    CHECK(coming.size() == kFileBytes);
    CHECK(coming.read(kRead) == QByteArray(kRead, 'a'));
    CHECK(coming.seek(kFarAhead));
    CHECK(coming.read(kRead).isEmpty());

    const std::filesystem::path stored = vault->fileFor("stored");
    const bazarish::SecretBytes key(bazarish::Bytes(kKeyBytes, kKeyByte));
    bazarish::Bytes sealedBytes(kHave, 'c');
    bazarish::client::TorrentCipher(key).apply(0, sealedBytes);
    CHECK(vault->write(stored, 0, sealedBytes));
    bazarish::client::noteStoredMediaHave(*vault, stored, kHave);
    bazarish::app::MediaSource sealed(vault, stored, key, kFileBytes);
    CHECK(sealed.read(kRead) == QByteArray(kRead, 'c'));
    CHECK(sealed.seek(kUnalignedAt));
    CHECK(sealed.read(kRead) == QByteArray(kRead, 'c'));
    CHECK(sealed.seek(kFarAhead));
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

    std::filesystem::rename(part, file);
    bazarish::app::MediaSource whole(file, vault, std::filesystem::path(), kHave);
    CHECK(whole.read(kHave) == QByteArray(kHave, 'a'));
    std::printf("TestMediaSource passed\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
