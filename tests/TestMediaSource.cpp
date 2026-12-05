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
// A read past what has come must end at once, not wait for the fetch.
constexpr qint64 kAnswerMs = 1000;
constexpr std::chrono::milliseconds kAbandonAfter{200};

}  // namespace

int main()
try {
    const QTemporaryDir dir;
    CHECK(dir.isValid());
    const std::filesystem::path root = dir.path().toStdString();
    const std::filesystem::path file = root / "song.mp3";
    const std::filesystem::path note = root / "note";
    std::filesystem::path part = file;
    part += bazarish::i2p::kTorrentPartSuffix;
    {
        std::ofstream out(part, std::ios::binary);
        out << std::string(kHave, 'a');
    }
    bazarish::client::noteStoredMediaHave(note, kHave);

    bazarish::app::MediaSource coming(file, note, kFileBytes);
    CHECK(coming.size() == kFileBytes);
    CHECK(coming.read(kRead) == QByteArray(kRead, 'a'));
    CHECK(coming.seek(kFarAhead));
    CHECK(coming.read(kRead).isEmpty());

    const std::filesystem::path stored = root / "stored";
    std::filesystem::path storedPart = stored;
    storedPart += bazarish::i2p::kTorrentPartSuffix;
    {
        std::ofstream out(storedPart, std::ios::binary);
        out << std::string(kHave, 'c');
    }
    bazarish::client::noteStoredMediaHave(stored, kHave);
    bazarish::app::MediaSource sealed(stored, bazarish::SecretBytes(bazarish::Bytes(kKeyBytes, kKeyByte)), kFileBytes);
    CHECK(sealed.read(kRead).size() == kRead);
    CHECK(sealed.seek(kFarAhead));
    QElapsedTimer asked;
    asked.start();
    CHECK(sealed.read(kRead).isEmpty());
    CHECK(asked.elapsed() < kAnswerMs);

    bazarish::app::MediaSource waiting(file, note, kFileBytes);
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
    bazarish::app::MediaSource whole(file, std::filesystem::path(), kHave);
    CHECK(whole.read(kHave) == QByteArray(kHave, 'a'));
    std::printf("TestMediaSource passed\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
