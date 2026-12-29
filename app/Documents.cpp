// Bazarish project (c) 2026
#include "Documents.hpp"

#include "PathText.hpp"

#include <TorrentBuild.hpp>

#include <bazarish/PlainText.hpp>

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QStandardPaths>

#ifdef Q_OS_ANDROID
#include <QJniEnvironment>
#include <QJniObject>
#include <QtCore/qcoreapplication_platform.h>

#pragma push_macro("emit")
#undef emit
#include <bazarish/Log.hpp>
#pragma pop_macro("emit")

#include <nlohmann/json.hpp>

#include <cerrno>
#include <cstring>
#include <unistd.h>
#endif

#include <array>
#include <cstddef>
#include <cstdint>
#include <istream>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace bazarish::app {

namespace {

constexpr std::size_t kReadChunkBytes = 64 * 1024;

}  // namespace

#ifdef Q_OS_ANDROID
namespace {

const char* const kDocuments = "org/bazarish/client/Documents";

QJniObject jniString(const QString& text)
{
    return QJniObject::fromString(text);
}

int openDescriptor(const QString& uri, const QString& mode)
{
    const jint fd = QJniObject::callStaticMethod<jint>(kDocuments, "open",
        "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;)I",
        QNativeInterface::QAndroidApplication::context().object(),
        jniString(uri).object<jstring>(), jniString(mode).object<jstring>());
    if (fd < 0) {
        throw std::runtime_error("the document does not open");
    }
    return fd;
}

QString documentName(const QString& uri)
{
    return QJniObject::callStaticObjectMethod(kDocuments, "name",
        "(Landroid/content/Context;Ljava/lang/String;)Ljava/lang/String;",
        QNativeInterface::QAndroidApplication::context().object(),
        jniString(uri).object<jstring>())
        .toString();
}

qint64 documentSize(const QString& uri)
{
    return QJniObject::callStaticMethod<jlong>(kDocuments, "size",
        "(Landroid/content/Context;Ljava/lang/String;)J",
        QNativeInterface::QAndroidApplication::context().object(),
        jniString(uri).object<jstring>());
}

bool isTreeUri(const QString& uri)
{
    return QJniObject::callStaticMethod<jboolean>(
        kDocuments, "isTree", "(Ljava/lang/String;)Z", jniString(uri).object<jstring>());
}

bool deleteDocument(const QString& uri)
{
    return QJniObject::callStaticMethod<jboolean>(kDocuments, "delete",
        "(Landroid/content/Context;Ljava/lang/String;)Z",
        QNativeInterface::QAndroidApplication::context().object(),
        jniString(uri).object<jstring>());
}

class DocumentOutput : public client::FileOutput {
public:
    explicit DocumentOutput(QString uri)
        : uri_(std::move(uri))
        , fd_(openDescriptor(uri_, QStringLiteral("wt")))
    {
    }
    DocumentOutput(const DocumentOutput&) = delete;
    DocumentOutput& operator=(const DocumentOutput&) = delete;

    ~DocumentOutput() override
    {
        if (fd_ >= 0) {
            // Reached only when writing failed, and that failure is the one reported.
            static_cast<void>(::close(fd_));
        }
    }

    void write(const bazarish::ByteView data) override
    {
        std::size_t done = 0;
        while (done < data.size()) {
            const bazarish::ByteView rest = data.subspan(done);
            const ssize_t put = ::write(fd_, rest.data(), rest.size());
            if (put < 0) {
                if (errno == EINTR) {
                    continue;
                }
                throw std::runtime_error(
                    std::string("the document did not take the file: ") + std::strerror(errno));
            }
            done += static_cast<std::size_t>(put);
        }
    }

    void finish() override
    {
        if (::close(std::exchange(fd_, -1)) != 0) {
            throw std::runtime_error(
                std::string("the document did not keep the file: ") + std::strerror(errno));
        }
    }

    void discard() noexcept override
    {
        if (fd_ >= 0) {
            static_cast<void>(::close(std::exchange(fd_, -1)));
        }
        if (!deleteDocument(uri_)) {
            bazarish::log::warn("a broken download stays in the document it was saved to");
        }
    }

private:
    QString uri_;
    int fd_;
};

class DocumentInput : public client::FileInput {
public:
    explicit DocumentInput(const QString& uri)
        : fd_(openDescriptor(uri, QStringLiteral("r")))
    {
    }
    DocumentInput(const DocumentInput&) = delete;
    DocumentInput& operator=(const DocumentInput&) = delete;

    ~DocumentInput() override
    {
        // Read only: closing cannot lose anything.
        static_cast<void>(::close(fd_));
    }

    std::size_t read(const bazarish::ByteBuffer buffer) override
    {
        for (;;) {
            const ssize_t got = ::read(fd_, buffer.data(), buffer.size());
            if (got >= 0) {
                return static_cast<std::size_t>(got);
            }
            if (errno != EINTR) {
                throw std::runtime_error(
                    std::string("the document did not give the file: ") + std::strerror(errno));
            }
        }
    }

private:
    int fd_;
};

class DocumentBuffer : public std::streambuf {
public:
    explicit DocumentBuffer(const QString& uri)
        : fd_(openDescriptor(uri, QStringLiteral("r")))
    {
    }
    DocumentBuffer(const DocumentBuffer&) = delete;
    DocumentBuffer& operator=(const DocumentBuffer&) = delete;

    ~DocumentBuffer() override
    {
        // Read only: closing cannot lose anything.
        static_cast<void>(::close(fd_));
    }

protected:
    int_type underflow() override
    {
        ssize_t got = -1;
        do {
            got = ::read(fd_, buffer_.data(), buffer_.size());
        } while (got < 0 && errno == EINTR);
        if (got < 0) {
            throw std::runtime_error(std::string("the document could not be read: ") + std::strerror(errno));
        }
        if (got == 0) {
            return traits_type::eof();
        }
        setg(buffer_.data(), buffer_.data(), buffer_.data() + got);
        return traits_type::to_int_type(buffer_.front());
    }

    pos_type seekoff(const off_type offset, const std::ios_base::seekdir dir, const std::ios_base::openmode) override
    {
        const int whence = dir == std::ios_base::beg ? SEEK_SET : dir == std::ios_base::cur ? SEEK_CUR : SEEK_END;
        const off_type unread = dir == std::ios_base::cur ? egptr() - gptr() : 0;
        const off_t at = ::lseek(fd_, static_cast<off_t>(offset - unread), whence);
        setg(nullptr, nullptr, nullptr);
        return at < 0 ? pos_type(off_type(-1)) : pos_type(at);
    }

    pos_type seekpos(const pos_type position, const std::ios_base::openmode which) override
    {
        return seekoff(off_type(position), std::ios_base::beg, which);
    }

private:
    int fd_;
    std::array<char, kReadChunkBytes> buffer_{};
};

class DocumentStream : public std::istream {
public:
    explicit DocumentStream(const QString& uri)
        : std::istream(nullptr)
        , buffer_(uri)
    {
        rdbuf(&buffer_);
    }

private:
    DocumentBuffer buffer_;
};

class DeviceFiles : public client::FileSource {
public:
    bool exists(const std::string& location) const override
    {
        const QString where = QString::fromStdString(location);
        return isDocumentUri(where) ? !documentName(where).isEmpty() : local_->exists(location);
    }

    std::string name(const std::string& location) const override
    {
        const QString where = QString::fromStdString(location);
        return isDocumentUri(where) ? documentName(where).toStdString() : local_->name(location);
    }

    std::unique_ptr<client::FileInput> open(const std::string& location) const override
    {
        const QString where = QString::fromStdString(location);
        if (isDocumentUri(where)) {
            return std::make_unique<DocumentInput>(where);
        }
        return local_->open(location);
    }

    std::unique_ptr<std::istream> stream(const std::string& location) const override
    {
        const QString where = QString::fromStdString(location);
        if (isDocumentUri(where)) {
            return std::make_unique<DocumentStream>(where);
        }
        return local_->stream(location);
    }

    bool isTree(const std::string& location) const override
    {
        const QString where = QString::fromStdString(location);
        return isDocumentUri(where) && isTreeUri(where);
    }

    std::optional<std::vector<client::TreeFile>> treeFiles(
        const std::string& location, const std::size_t limit) const override
    {
        const QJniObject listed = QJniObject::callStaticObjectMethod(kDocuments, "tree",
            "(Landroid/content/Context;Ljava/lang/String;I)Ljava/lang/String;",
            QNativeInterface::QAndroidApplication::context().object(),
            jniString(QString::fromStdString(location)).object<jstring>(), static_cast<jint>(limit));
        if (!listed.isValid()) {
            return std::nullopt;
        }
        std::vector<client::TreeFile> files;
        for (const nlohmann::json& file : nlohmann::json::parse(listed.toString().toStdString())) {
            files.push_back(client::TreeFile{file.at("path").get<std::string>(), file.at("size").get<std::uint64_t>(),
                file.at("modified").get<std::int64_t>(), file.at("uri").get<std::string>()});
        }
        return files;
    }

private:
    std::shared_ptr<const client::FileSource> local_ = client::localFiles();
};

}  // namespace
#endif

FileFacts factsOf(const QString& location)
{
#ifdef Q_OS_ANDROID
    if (isDocumentUri(location)) {
        return FileFacts{documentName(location), documentSize(location)};
    }
#endif
    const QFileInfo info(location);
    if (info.isDir()) {
        qint64 size = 0;
        std::size_t files = 0;
        for (QDirIterator it(location, QDir::Files | QDir::Hidden | QDir::NoSymLinks, QDirIterator::Subdirectories);
             it.hasNext() && files <= client::kMaxFolderFiles;) {
            const qint64 bytes = it.nextFileInfo().size();
            size += bytes;
            files += bytes > 0 ? 1 : 0;
        }
        return FileFacts{info.fileName(), size};
    }
    return FileFacts{info.fileName(), info.exists() ? info.size() : -1};
}

bool isFolder(const QString& location)
{
    return QFileInfo(location).isDir() || deviceFiles()->isTree(location.toStdString());
}

QString mimeOf(const QString& location)
{
#ifdef Q_OS_ANDROID
    if (isDocumentUri(location)) {
        return QJniObject::callStaticObjectMethod(kDocuments, "mime",
            "(Landroid/content/Context;Ljava/lang/String;)Ljava/lang/String;",
            QNativeInterface::QAndroidApplication::context().object(), jniString(location).object<jstring>())
            .toString();
    }
#endif
    return QMimeDatabase().mimeTypeForFile(location, QMimeDatabase::MatchExtension).name();
}

QString downloadsFolder()
{
#ifdef Q_OS_ANDROID
    return QJniObject::callStaticObjectMethod(kDocuments, "downloads", "()Ljava/lang/String;").toString();
#else
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    return dir.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::HomeLocation) : dir;
#endif
}

QString freePathIn(const QDir& folder, const QString& name)
{
    const QFileInfo wanted(name);
    QString path = folder.filePath(name);
    for (int copy = 1; QFileInfo::exists(path); ++copy) {
        path = folder.filePath(wanted.suffix().isEmpty()
                ? QStringLiteral("%1 (%2)").arg(wanted.completeBaseName()).arg(copy)
                : QStringLiteral("%1 (%2).%3").arg(wanted.completeBaseName()).arg(copy).arg(wanted.suffix()));
    }
    return path;
}

#ifdef Q_OS_ANDROID
bool showDownloads()
{
    return QJniObject::callStaticMethod<jboolean>(kDocuments, "showDownloads", "(Landroid/content/Context;)Z",
        QNativeInterface::QAndroidApplication::context().object());
}

bool showDocument(const QString& uri)
{
    return QJniObject::callStaticMethod<jboolean>(kDocuments, "showDocument",
        "(Landroid/content/Context;Ljava/lang/String;)Z",
        QNativeInterface::QAndroidApplication::context().object(),
        jniString(uri).object<jstring>());
}
#endif

std::shared_ptr<const client::FileSource> deviceFiles()
{
#ifdef Q_OS_ANDROID
    return std::make_shared<const DeviceFiles>();
#else
    return client::localFiles();
#endif
}

Bytes readWhole(const QString& location)
{
    const std::unique_ptr<client::FileInput> input = deviceFiles()->open(location.toStdString());
    Bytes whole;
    std::array<unsigned char, kReadChunkBytes> buffer{};
    for (std::size_t got = input->read(buffer); got > 0; got = input->read(buffer)) {
        whole.insert(
            whole.end(), buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(got));
    }
    return whole;
}

std::unique_ptr<client::FileOutput> openOutput(const QString& dest)
{
#ifdef Q_OS_ANDROID
    if (isDocumentUri(dest)) {
        return std::make_unique<DocumentOutput>(dest);
    }
#endif
    return client::openLocalOutput(toPath(dest));
}

QString safeSaveName(const QString& offered)
{
    return QString::fromStdString(bazarish::safeFileName(offered.toStdString()));
}

void saveIntoFolder(const QDir& folder, const QString& fileName, const QByteArray& bytes)
{
    if (!folder.mkpath(QStringLiteral("."))) {
        throw std::runtime_error("the folder to save into cannot be made");
    }
    const std::unique_ptr<client::FileOutput> out = openOutput(freePathIn(folder, fileName));
    out->write(bazarish::viewOf(
        std::string_view(bytes.constData(), static_cast<std::size_t>(bytes.size()))));
    out->finish();
}

void saveIntoDownloads(
    const QString& offeredName, [[maybe_unused]] const QString& mime, const QByteArray& bytes)
{
    const QString fileName = safeSaveName(offeredName);
#ifdef Q_OS_ANDROID
    QJniEnvironment env;
    const QJniObject array
        = QJniObject::fromLocalRef(env->NewByteArray(static_cast<jsize>(bytes.size())));
    if (!array.isValid()) {
        throw std::runtime_error("no room to hand the file to Downloads");
    }
    env->SetByteArrayRegion(array.object<jbyteArray>(), 0, static_cast<jsize>(bytes.size()),
        reinterpret_cast<const jbyte*>(bytes.constData()));
    const jboolean saved = QJniObject::callStaticMethod<jboolean>(kDocuments, "saveToDownloads",
        "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;[B)Z",
        QNativeInterface::QAndroidApplication::context().object(),
        jniString(fileName).object<jstring>(), jniString(mime).object<jstring>(),
        array.object<jbyteArray>());
    if (!saved) {
        throw std::runtime_error("Downloads did not take the file");
    }
#else
    saveIntoFolder(QDir(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)),
        fileName, bytes);
#endif
}

#ifdef Q_OS_ANDROID
bool installPackage(const QString& path)
{
    return QJniObject::callStaticMethod<jboolean>(kDocuments, "install", "(Landroid/content/Context;Ljava/lang/String;)Z",
        QNativeInterface::QAndroidApplication::context().object(), jniString(path).object<jstring>());
}
#endif

}  // namespace bazarish::app
