// Bazarish project (c) 2026
#include "MediaSource.hpp"

#include "TestUtil.hpp"

#include <MediaStore.hpp>

#include <QTemporaryDir>

#include <filesystem>
#include <fstream>
#include <string>

namespace {

constexpr qint64 kFileBytes = 64 * 1024 * 1024;
constexpr qint64 kHave = 1024;
constexpr qint64 kRead = 100;
// Past what an in-order fetch is expected to bring next.
constexpr qint64 kFarAhead = 2 * 1024 * 1024;

}  // namespace

int main()
try {
    const QTemporaryDir dir;
    CHECK(dir.isValid());
    const std::filesystem::path root = dir.path().toStdString();
    const std::filesystem::path file = root / "song.mp3";
    const std::filesystem::path note = root / "note";
    std::filesystem::path part = file;
    part += bazarish::client::kPartSuffix;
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

    std::filesystem::rename(part, file);
    bazarish::app::MediaSource whole(file, std::filesystem::path(), kHave);
    CHECK(whole.read(kHave) == QByteArray(kHave, 'a'));
    std::printf("TestMediaSource passed\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
