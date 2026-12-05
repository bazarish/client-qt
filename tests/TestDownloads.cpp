// Bazarish project (c) 2026
#include "Documents.hpp"
#include "TestUtil.hpp"

#include <TorrentBuild.hpp>

#include <QByteArray>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QTemporaryDir>

#include <cstdio>
#include <cstdlib>

namespace {

constexpr qint64 kPastLimit = 5;
constexpr int kTopBytes = 3;
constexpr int kInnerBytes = 4;
constexpr int kFilesPerFolder = 1000;

void writeFile(const QString& path, const QByteArray& bytes)
{
    QFile file(path);
    CHECK(file.open(QIODevice::WriteOnly));
    CHECK(file.write(bytes) == bytes.size());
}

QByteArray readAll(const QString& path)
{
    QFile file(path);
    CHECK(file.open(QIODevice::ReadOnly));
    return file.readAll();
}

}  // namespace

int main()
try {
    const QTemporaryDir root;
    CHECK(root.isValid());
    const QDir downloads(root.filePath(QStringLiteral("Загрузки")));

    const QByteArray first("first picture");
    const QByteArray second("second picture");
    bazarish::app::saveIntoFolder(downloads, QStringLiteral("Снимок.jpg"), first);
    bazarish::app::saveIntoFolder(downloads, QStringLiteral("Снимок.jpg"), second);

    CHECK(readAll(downloads.filePath(QStringLiteral("Снимок.jpg"))) == first);
    CHECK(readAll(downloads.filePath(QStringLiteral("Снимок (1).jpg"))) == second);

    const QDir small(root.filePath(QStringLiteral("small")));
    CHECK(small.mkpath(QStringLiteral("inner")));
    writeFile(small.filePath(QStringLiteral("a")), QByteArray(kTopBytes, 'a'));
    writeFile(small.filePath(QStringLiteral("inner/b")), QByteArray(kInnerBytes, 'b'));
    writeFile(small.filePath(QStringLiteral("inner/empty")), QByteArray());
    const bazarish::app::FileFacts smallFacts = bazarish::app::factsOf(small.path());
    CHECK(smallFacts.name == QStringLiteral("small"));
    CHECK(smallFacts.size == kTopBytes + kInnerBytes);

    const QDir crowded(root.filePath(QStringLiteral("crowded")));
    const qint64 files = static_cast<qint64>(bazarish::client::kMaxFolderFiles) + kPastLimit;
    for (qint64 i = 0; i < files; ++i) {
        const QString folder = QString::number(i / kFilesPerFolder);
        CHECK(crowded.mkpath(folder));
        writeFile(crowded.filePath(folder + QStringLiteral("/") + QString::number(i)), QByteArray(1, 'x'));
    }
    QElapsedTimer walked;
    walked.start();
    const bazarish::app::FileFacts crowdedFacts = bazarish::app::factsOf(crowded.path());
    std::fprintf(stderr, "a folder past the file limit walked in %lld ms\n", static_cast<long long>(walked.elapsed()));
    CHECK(crowdedFacts.size == static_cast<qint64>(bazarish::client::kMaxFolderFiles) + 1);
    std::fprintf(stderr, "TestDownloads passed\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
