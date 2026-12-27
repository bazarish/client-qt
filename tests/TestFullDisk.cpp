// Bazarish project (c) 2026
#include "AccountManager.hpp"
#include "CoreAccount.hpp"
#include "PathText.hpp"
#include "SessionWorker.hpp"
#include "SingleInstance.hpp"
#include "TestUtil.hpp"
#include "UiLock.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QStringList>
#include <QTemporaryDir>

#include <csignal>
#include <cstdio>
#include <functional>

#include <sys/resource.h>

using namespace bazarish;
using namespace bazarish::app;

namespace {

constexpr int kSettleMs = 30000;
constexpr int kFailuresToNote = 3;
constexpr std::int64_t kNotedAt = 1;
const QString kOp = QStringLiteral("op");

// The process may not write a byte to any file while this lives.
class FullDisk {
public:
    FullDisk()
    {
        CHECK(getrlimit(RLIMIT_FSIZE, &before_) == 0);
        rlimit none = before_;
        none.rlim_cur = 0;
        CHECK(setrlimit(RLIMIT_FSIZE, &none) == 0);
    }
    ~FullDisk() { setrlimit(RLIMIT_FSIZE, &before_); }

private:
    rlimit before_{};
};

bool settleUntil(const std::function<bool()>& done)
{
    QElapsedTimer waited;
    waited.start();
    while (!done() && waited.elapsed() < kSettleMs) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    return done();
}

QString newAccount(const QTemporaryDir& home)
{
    client::AccountManager accounts(toPath(home.filePath(QStringLiteral("accounts"))));
    return pathText(accounts.fileFor(accounts.create("someone", AccountKind::eUser, {}).id));
}

void aRefusedWriteStopsReceivingUntilTheAccountIsSwitched()
{
    const QTemporaryDir home;
    SessionWorker worker;
    QStringList reasons;
    QObject::connect(&worker, &SessionWorker::receivingStopped,
        [&reasons](const QString& reason) { reasons << reason; });
    worker.openAccount(newAccount(home), {}, false);
    worker.addByInvite(QStringLiteral("no invite"), {}, kOp, {});
    {
        const FullDisk full;
        worker.forgetPendingAdd(kOp);
        CHECK(reasons.size() == 1 && !reasons.front().isEmpty());
        worker.forgetPendingAdd(kOp);
        CHECK(reasons.size() == 1);
    }
    worker.setSyncEnabled(false);
    CHECK(reasons.size() == 2 && reasons.back().isEmpty());
    worker.shutdown();
}

void theCoreOutlivesARefusedWrite()
{
    const QTemporaryDir home;
    CoreAccount account(QStringLiteral("someone"));
    QStringList failures;
    int servers = 0;
    bool opened = false;
    QObject::connect(&account.events(), &AccountEvents::opened, [&opened]() { opened = true; });
    QObject::connect(&account.events(), &AccountEvents::actionFailed,
        [&failures](const QString& reason) { failures << reason; });
    account.open(newAccount(home), {}, false);
    CHECK(settleUntil([&opened]() { return opened; }));
    QObject::connect(&account.events(), &AccountEvents::servers, [&servers]() { ++servers; });
    const auto save = [&account]() {
        emit account.commands().saveServer(QStringLiteral("host"), QStringLiteral("name"), QStringLiteral("bot"));
    };
    {
        const FullDisk full;
        emit account.commands().rememberEmoji(QStringLiteral("a"));
        CHECK(failures.size() == 1);
        save();
        CHECK(failures.size() == 2 && servers == 0);
    }
    save();
    CHECK(failures.size() == 2 && servers == 1);
}

void aFailedUnlockIsCountedWithoutADisk()
{
    const QTemporaryDir home;
    IntruderNote note(toPath(home.path()));
    const FullDisk full;
    CHECK(note.noteFailure(kFailuresToNote, kNotedAt));
    note.keepPhoto(Bytes{1}, kNotedAt);
    CHECK(note.count() == kFailuresToNote && note.photo().size() == 1);
}

void aFolderThatTakesNoLockIsNotATakenOne()
{
    const QTemporaryDir home;
    SingleInstance first(home.path());
    {
        const FullDisk full;
        CHECK(first.claim() == SingleInstance::Claim::eRefused);
    }
    CHECK(first.claim() == SingleInstance::Claim::eOurs);
    CHECK(SingleInstance(home.path()).claim() == SingleInstance::Claim::eTaken);

    QFile inTheWay(home.filePath(QStringLiteral("file")));
    CHECK(inTheWay.open(QIODevice::WriteOnly));
    CHECK(SingleInstance(inTheWay.fileName() + QStringLiteral("/accounts")).claim()
        == SingleInstance::Claim::eRefused);
}

}  // namespace

int main(int argc, char** argv)
try {
    const QCoreApplication app(argc, argv);
    CHECK(std::signal(SIGXFSZ, SIG_IGN) != SIG_ERR);
    aFolderThatTakesNoLockIsNotATakenOne();
    aFailedUnlockIsCountedWithoutADisk();
    aRefusedWriteStopsReceivingUntilTheAccountIsSwitched();
    theCoreOutlivesARefusedWrite();
    std::printf("TestFullDisk: ok\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
