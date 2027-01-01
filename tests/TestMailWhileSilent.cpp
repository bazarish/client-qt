// Bazarish project (c) 2027
#include "AccountManager.hpp"
#include "PathText.hpp"
#include "Session.hpp"
#include "SessionWorker.hpp"
#include "TestUtil.hpp"
#include "TunnelStub.hpp"

#include <bazarish/HttpServer.hpp>
#include <bazarish/Limits.hpp>
#include <bazarish/ServerDescriptor.hpp>

#include <nlohmann/json.hpp>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QTemporaryDir>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <functional>
#include <mutex>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace bazarish;
using namespace bazarish::app;

namespace {

constexpr int kSettleMs = 20000;
constexpr int kQuietMs = 2000;
constexpr int kLateMs = 300;
constexpr int kServerThreads = 4;
constexpr std::uint64_t kQuota = 1000000;
constexpr std::uint64_t kDevicesVersion = 1;
constexpr char kUnreadable[] = "not a letter";

bool settleUntil(const std::function<bool()>& done, const int ms = kSettleMs)
{
    QElapsedTimer waited;
    waited.start();
    while (!done() && waited.elapsed() < ms) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    return done();
}

http::Response jsonAnswer(const nlohmann::json& body)
{
    http::Response response;
    response.contentType = "application/json";
    response.body = body.dump();
    return response;
}

// A mailbox whose acknowledgements are answered only when the test says so.
class Mailbox {
public:
    Mailbox()
        : server_(options())
        , tunnel_(server_, identity_, sealing_, ServerCard::Service::eMessaging)
        , nodeTunnel_(server_, identity_, nodeSealing_, ServerCard::Service::eServerService)
    {
        server_.getAsync(client::kEventsPath, [this](const http::Request& request, http::Responder respond) {
            return asked(request, std::move(respond));
        });
        server_.post("/v1/messaging/fetch", [this](const http::Request& request) { return fetched(request); });
        server_.routeAsync("POST", "/v1/messaging/ack",
            [this](const http::Request& request, http::Responder respond) -> std::optional<http::Response> {
                const std::lock_guard<std::mutex> lock(mutex_);
                if (!holds_) {
                    return jsonAnswer({{"ok", true}});
                }
                acks_.emplace_back(nlohmann::json::parse(request.body).at("ids").get<std::vector<std::string>>(),
                    std::move(respond));
                return std::nullopt;
            });
        server_.getAsync("/v1/account/i2p-status",
            [this](const http::Request&, http::Responder respond) -> std::optional<http::Response> {
                const std::lock_guard<std::mutex> lock(mutex_);
                unanswered_.push_back(std::move(respond));
                return std::nullopt;
            });
        port_ = server_.start();
        CHECK(port_ > 0);
    }
    ~Mailbox() { server_.stop(); }

    client::ServerEndpoint endpoint() const
    {
        client::ServerEndpoint endpoint;
        endpoint.serverFingerprint = identity_.fingerprint();
        endpoint.facades = {client::Facade{"127.0.0.1", port_}};
        return endpoint;
    }

    void deliver(const std::string& id)
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        pending_.push_back(id);
        answerIfNewsLocked();
    }

    void answerAcks(const int status)
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        for (auto& [ids, respond] : std::exchange(acks_, {})) {
            http::Response response = jsonAnswer({{"ok", true}});
            response.status = status;
            if (status == 200) {
                for (const std::string& id : ids) {
                    std::erase(pending_, id);
                }
            }
            respond(std::move(response));
        }
    }

    // A loopback request is not cut by a closing client: its wait has to be answered.
    void holdNoLonger()
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        holds_ = false;
        for (const http::Responder& respond : std::exchange(unanswered_, {})) {
            respond(jsonAnswer({{"approval", "approved"}, {"held", false}, {"registrationMessage", ""},
                {"transientExpires", 0}}));
        }
        if (waiter_) {
            std::exchange(waiter_, nullptr)(listedLocked());
        }
        for (const auto& [ids, respond] : std::exchange(acks_, {})) {
            respond(jsonAnswer({{"ok", true}}));
        }
    }

    std::size_t unanswered() const
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        return unanswered_.size();
    }

    std::size_t acksHeld() const
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        return acks_.size();
    }
    int timesFetched(const std::string& id) const
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        return static_cast<int>(std::count(fetched_.begin(), fetched_.end(), id));
    }
    std::size_t left() const
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        return pending_.size();
    }
    std::size_t mostDeferred() const
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        return mostDeferred_;
    }
    int asks() const
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        return asks_;
    }
    bool waiting() const
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        return static_cast<bool>(waiter_);
    }

private:
    static http::Server::Options options()
    {
        http::Server::Options options;
        options.port = 0;
        options.threads = kServerThreads;
        return options;
    }

    http::Response listedLocked() const
    {
        nlohmann::json pending = nlohmann::json::array();
        for (const std::string& id : pending_) {
            pending.push_back({{"id", id}, {"class", "content"}, {"bytes", sizeof(kUnreadable)}});
        }
        return jsonAnswer({{"pending", pending}, {"usedBytes", 0}, {"quotaBytes", kQuota},
            {"devicesVersion", kDevicesVersion}});
    }

    void answerIfNewsLocked()
    {
        const bool news = std::any_of(pending_.begin(), pending_.end(),
            [this](const std::string& id) { return !deferred_.contains(id); });
        if (news && waiter_) {
            std::exchange(waiter_, nullptr)(listedLocked());
        }
    }

    std::optional<http::Response> asked(const http::Request& request, http::Responder respond)
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        ++asks_;
        deferred_.clear();
        std::string listed = request.query(client::kEventsDeferredKey);
        for (std::size_t end = 0; !listed.empty(); listed.erase(0, end == std::string::npos ? end : end + 1)) {
            end = listed.find(',');
            deferred_.insert(listed.substr(0, end));
        }
        mostDeferred_ = std::max(mostDeferred_, deferred_.size());
        if (!holds_ || request.query("hold") != "1") {
            return listedLocked();
        }
        waiter_ = std::move(respond);
        answerIfNewsLocked();
        return std::nullopt;
    }

    http::Response fetched(const http::Request& request)
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        nlohmann::json items = nlohmann::json::array();
        const nlohmann::json body = nlohmann::json::parse(request.body);
        for (const nlohmann::json& id : body.at("ids")) {
            if (std::find(pending_.begin(), pending_.end(), id.get<std::string>()) == pending_.end()) {
                continue;
            }
            const std::string blob = kUnreadable;
            fetched_.push_back(id.get<std::string>());
            items.push_back({{"id", id},
                {"blob", nlohmann::json::binary(std::vector<std::uint8_t>(blob.begin(), blob.end()))}});
        }
        const std::vector<std::uint8_t> answer = nlohmann::json::to_cbor({{"items", items}});
        http::Response response;
        response.contentType = "application/cbor";
        response.body = std::string(answer.begin(), answer.end());
        return response;
    }

    const Identity identity_ = Identity::generate();
    const Key sealing_ = Key::generateSealing();
    const Key nodeSealing_ = Key::generateSealing();
    mutable std::mutex mutex_;
    std::vector<std::string> pending_;
    std::vector<std::string> fetched_;
    std::set<std::string> deferred_;
    std::vector<std::pair<std::vector<std::string>, http::Responder>> acks_;
    std::vector<http::Responder> unanswered_;
    http::Responder waiter_;
    bool holds_ = true;
    std::size_t mostDeferred_ = 0;
    int asks_ = 0;
    http::Server server_;
    teststub::Tunnel tunnel_;
    teststub::Tunnel nodeTunnel_;
    int port_ = 0;
};

class OnlineWorker {
public:
    explicit OnlineWorker(Mailbox& mailbox)
        : mailbox_(mailbox)
    {
        client::AccountManager accounts(toPath(home_.filePath(QStringLiteral("accounts"))));
        const std::filesystem::path file
            = accounts.fileFor(accounts.create("someone", AccountKind::eUser, {}).id);
        client::Session::open(file, {})->connectServer(mailbox.endpoint());
        worker_.openAccount(pathText(file), {}, true);
    }
    ~OnlineWorker()
    {
        mailbox_.holdNoLonger();
        worker_.shutdown();
    }

    SessionWorker& operator*() { return worker_; }

private:
    Mailbox& mailbox_;
    const QTemporaryDir home_;
    SessionWorker worker_;
};

void mailComesWhileAnAckIsUnanswered()
{
    Mailbox mailbox;
    const OnlineWorker worker(mailbox);
    mailbox.deliver("first");
    CHECK(settleUntil([&]() { return mailbox.acksHeld() == 1; }));
    mailbox.deliver("second");
    CHECK(settleUntil([&]() { return mailbox.timesFetched("second") == 1; }));
    CHECK(mailbox.timesFetched("first") == 1);
    CHECK(settleUntil([&]() {
        mailbox.answerAcks(200);
        return mailbox.left() == 0 && mailbox.waiting();
    }));
    CHECK(mailbox.timesFetched("first") == 1 && mailbox.timesFetched("second") == 1);
}

void aWaitNamesNoMoreThanItMay()
{
    Mailbox mailbox;
    for (std::size_t i = 0; i <= kMaxDeferredMailItems; ++i) {
        mailbox.deliver("item-" + std::to_string(i));
    }
    const OnlineWorker worker(mailbox);
    CHECK(settleUntil([&]() { return mailbox.acksHeld() == 1; }));
    const int asks = mailbox.asks();
    CHECK(!settleUntil([&]() { return mailbox.asks() != asks; }, kQuietMs));
    CHECK(settleUntil([&]() {
        mailbox.answerAcks(200);
        return mailbox.left() == 0 && mailbox.waiting();
    }));
    CHECK(mailbox.mostDeferred() <= kMaxDeferredMailItems);
}

void aRefusedAckIsSentAgain()
{
    Mailbox mailbox;
    const OnlineWorker worker(mailbox);
    mailbox.deliver("first");
    CHECK(settleUntil([&]() { return mailbox.acksHeld() == 1; }));
    mailbox.answerAcks(500);
    mailbox.deliver("second");
    CHECK(settleUntil([&]() {
        mailbox.answerAcks(200);
        return mailbox.left() == 0 && mailbox.waiting();
    }));
    CHECK(mailbox.timesFetched("first") == 1 && mailbox.timesFetched("second") == 1);
}

void mailComesWhileACommandIsUnanswered()
{
    Mailbox mailbox;
    OnlineWorker worker(mailbox);
    int ended = 0;
    QObject::connect(&*worker, &SessionWorker::opDone, [&ended](const QString& id) {
        ended += id == QStringLiteral("i2p-status") ? 1 : 0;
    });
    (*worker).refreshI2pStatus();
    CHECK(settleUntil([&]() { return mailbox.unanswered() == 1; }));
    mailbox.deliver("first");
    CHECK(settleUntil([&]() { return mailbox.timesFetched("first") == 1; }));
    CHECK(ended == 0);
    const std::jthread late([&mailbox]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(kLateMs));
        mailbox.holdNoLonger();
    });
    (*worker).setSyncEnabled(false);
    CHECK(ended == 1);
}

void mailComesWhileTheAliasRegistryIsSilent()
{
    Mailbox mailbox;
    std::atomic<bool> asked{false};
    std::atomic<bool> speaks{false};
    int settled = 0;
    {
        OnlineWorker worker(mailbox);
        QObject::connect(&*worker, &SessionWorker::aliasWalletSettled, [&settled]() { ++settled; });
        (*worker).setRegistryLinkMaker([&asked, &speaks]() -> registry::RegistryLink {
            asked = true;
            asked.notify_all();
            speaks.wait(false);
            throw std::runtime_error("the registry did not answer");
        });
        (*worker).refreshAliasWallet();
        CHECK(settleUntil([&]() { return asked.load(); }));
        mailbox.deliver("first");
        CHECK(settleUntil([&]() { return mailbox.timesFetched("first") == 1; }));
        CHECK(settled == 0);
        speaks = true;
        speaks.notify_all();
        CHECK(settleUntil([&]() { return settled == 1; }));
        // Closed while the alias thread asks this one for the session: neither waits for the other.
        (*worker).refreshAliasWallet();
    }
    CHECK(settled == 1);
}

}  // namespace

int main(int argc, char** argv)
try {
    const QCoreApplication app(argc, argv);
    setSelfHostedFacadeOnLoopback(true);
    mailComesWhileAnAckIsUnanswered();
    aWaitNamesNoMoreThanItMay();
    aRefusedAckIsSentAgain();
    mailComesWhileACommandIsUnanswered();
    mailComesWhileTheAliasRegistryIsSilent();
    std::fprintf(stderr, "TestMailWhileSilent passed\n");
    return 0;
} catch (...) {
    return testutil::failed();
}
