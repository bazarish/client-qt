// Bazarish project (c) 2026
#include "CoreAccount.hpp"

#include "Background.hpp"
#include "LinkFailureText.hpp"

#include "AccountDb.hpp"
#include "LoginSigner.hpp"

#pragma push_macro("emit")
#undef emit
#include <bazarish/Log.hpp>
#pragma pop_macro("emit")

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>

#include <exception>
#include <optional>

namespace bazarish::app {

namespace {

constexpr char kBotHostsKey[] = "bot-hosts";

QJsonArray storedBotHosts(client::AccountDb& db)
{
    return QJsonDocument::fromJson(QByteArray::fromStdString(db.text(kBotHostsKey))).array();
}

}  // namespace

void CoreAccount::loadBotHosts()
{
    emit events_.botHosts(storedBotHosts(accountDb()).toVariantList());
}

void CoreAccount::storeBotHosts(const QJsonArray& hosts)
{
    accountDb().putText(kBotHostsKey, QJsonDocument(hosts).toJson(QJsonDocument::Compact).toStdString());
    emit events_.botHosts(hosts.toVariantList());
}

void CoreAccount::takeBotHosts(const QByteArray& hosts)
{
    storeBotHosts(QJsonDocument::fromJson(hosts).array());
}

void CoreAccount::saveBotHost(const QString& host, const QString& name)
{
    QJsonArray hosts = storedBotHosts(accountDb());
    bool found = false;
    for (qsizetype at = 0; at < hosts.size(); ++at) {
        QJsonObject entry = hosts.at(at).toObject();
        if (entry.value("host").toString() == host) {
            entry.insert("name", name);
            hosts.replace(at, entry);
            found = true;
        }
    }
    if (!found) {
        hosts.append(QJsonObject{{"host", host}, {"name", name}});
    }
    storeBotHosts(hosts);
    emit commands_.requestSyncBotHosts(QJsonDocument(hosts).toJson(QJsonDocument::Compact));
}

void CoreAccount::forgetBotHost(const QString& host)
{
    QJsonArray hosts = storedBotHosts(accountDb());
    for (qsizetype at = hosts.size() - 1; at >= 0; --at) {
        if (hosts.at(at).toObject().value("host").toString() == host) {
            hosts.removeAt(at);
        }
    }
    storeBotHosts(hosts);
    emit commands_.requestSyncBotHosts(QJsonDocument(hosts).toJson(QJsonDocument::Compact));
}

void CoreAccount::callBotHost(const QString& call, const QString& host, const QString& method, const QString& target,
    const QString& contentType, const QByteArray& body)
{
    if (!loginSigner_) {
        emit events_.botHostAnswered(call, 0, {}, {}, tr("The account is not open"));
        return;
    }
    const std::shared_ptr<client::LoginSigner> signer = loginSigner_;
    const QPointer<CoreAccount> account(this);
    inBackground([account, signer, call, host = host.toStdString(), method = method.toStdString(),
                     target = target.toStdString(), contentType = contentType.toStdString(),
                     body = body.toStdString()]() {
        std::optional<client::SiteReply> reply;
        QString problem;
        try {
            reply = signer->askBotHost(host, method, target, contentType, body);
            if (!reply) {
                problem = tr("The server does not answer");
            }
        } catch (const std::exception& error) {
            log::info("a bot host call failed: {}", error.what());
            problem = failureText(error, FarSide::eSite);
        }
        QMetaObject::invokeMethod(
            QCoreApplication::instance(),
            [account, call, reply, problem]() {
                if (!account) {
                    return;
                }
                if (!reply) {
                    emit account->events_.botHostAnswered(call, 0, {}, {}, problem);
                    return;
                }
                emit account->events_.botHostAnswered(call, reply->status,
                    QString::fromStdString(reply->contentType), QByteArray::fromStdString(reply->body), {});
            },
            Qt::QueuedConnection);
    });
}

}  // namespace bazarish::app
