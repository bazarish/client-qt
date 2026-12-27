// Bazarish project (c) 2026
#include "SingleInstance.hpp"

#include "PathText.hpp"

#pragma push_macro("emit")
#undef emit
#include <bazarish/Log.hpp>
#pragma pop_macro("emit")

#include <QCryptographicHash>
#include <QFile>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QStandardPaths>

#include <filesystem>
#include <system_error>

namespace bazarish::app {

namespace {

constexpr int kHandoverWaitMs = 1000;
constexpr int kNameBytes = 8;

}  // namespace

SingleInstance::SingleInstance(QString folder, QObject* const parent)
    : QObject(parent)
    , folder_(std::move(folder))
{
}

SingleInstance::~SingleInstance() = default;

QString SingleInstance::socketName() const
{
    const QByteArray digest
        = QCryptographicHash::hash(folder_.toUtf8(), QCryptographicHash::Sha256);
    const QString name
        = QStringLiteral("bazarish-") + QString::fromLatin1(digest.left(kNameBytes).toHex());
#ifdef Q_OS_UNIX
    // A bare name would land in the shared /tmp; the runtime folder is the user's alone.
    return QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + QLatin1Char('/')
        + name;
#else
    return name;
#endif
}

QString SingleInstance::refusalText() const
{
    return tr("Cannot write to the data folder %1. Check its permissions and the free disk space, "
              "then start Bazarish again.")
        .arg(folder_);
}

SingleInstance::Claim SingleInstance::claim()
{
    std::error_code error;
    std::filesystem::create_directories(toPath(folder_), error);
    if (error) {
        bazarish::log::error("account folder could not be created: {}", error.message());
        return Claim::eRefused;
    }
    const QString lockPath = folder_ + QStringLiteral("/.lock");
#ifdef Q_OS_WIN
    // Windows refuses to delete a file its owner holds open: only a dead owner's lock goes.
    (void)QFile::remove(lockPath);
#endif
    lock_ = std::make_unique<QLockFile>(lockPath);
    if (!lock_->tryLock()) {
        const QLockFile::LockError why = lock_->error();
        lock_.reset();
        if (why == QLockFile::LockFailedError) {
            return Claim::eTaken;
        }
        bazarish::log::error("account folder could not be locked: QLockFile error {}", static_cast<int>(why));
        return Claim::eRefused;
    }
    server_ = std::make_unique<QLocalServer>();
    server_->setSocketOptions(QLocalServer::UserAccessOption);
    if (!QLocalServer::removeServer(socketName())) {
        bazarish::log::warn("a stale hand-over socket could not be removed");
    }
    if (!server_->listen(socketName())) {
        bazarish::log::warn("another copy will not be able to hand over: {}",
            server_->errorString().toStdString());
        server_.reset();
        return Claim::eOurs;
    }
    connect(server_.get(), &QLocalServer::newConnection, this, [this]() {
        while (QLocalSocket* const client = server_->nextPendingConnection()) {
            // What it sent stays readable after it hangs up, so one read is enough.
            connect(client, &QLocalSocket::disconnected, this, [this, client]() {
                const QString link = QString::fromUtf8(client->readAll()).trimmed();
                client->deleteLater();
                if (!link.isEmpty()) {
                    emit linkRequested(link);
                }
            });
            emit showRequested();
        }
    });
    return Claim::eOurs;
}

bool SingleInstance::handOver(const QString& link)
{
    QLocalSocket socket;
    socket.connectToServer(socketName());
    if (!socket.waitForConnected(kHandoverWaitMs)) {
        return false;
    }
    if (!link.isEmpty()) {
        socket.write(link.toUtf8());
        if (!socket.waitForBytesWritten(kHandoverWaitMs)) {
            bazarish::log::warn("the running copy was reached but not told what to open");
            return false;
        }
    }
    socket.disconnectFromServer();
    return true;
}

}  // namespace bazarish::app
