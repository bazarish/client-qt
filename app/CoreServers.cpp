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

constexpr char kServersKey[] = "servers";

QJsonArray storedServers(client::AccountDb& db)
{
    return QJsonDocument::fromJson(QByteArray::fromStdString(db.text(kServersKey))).array();
}

}  // namespace

void CoreAccount::loadServers()
{
    emit events_.servers(storedServers(accountDb()).toVariantList());
}

bool CoreAccount::storeServers(const QJsonArray& hosts)
{
    const bool kept = stored([&hosts](client::AccountDb& db) {
        db.putText(kServersKey, QJsonDocument(hosts).toJson(QJsonDocument::Compact).toStdString());
    });
    if (kept) {
        emit events_.servers(hosts.toVariantList());
    }
    return kept;
}

void CoreAccount::takeServers(const QByteArray& hosts)
{
    storeServers(QJsonDocument::fromJson(hosts).array());
}

void CoreAccount::saveServer(const QString& host, const QString& name, const QString& kind)
{
    QJsonArray hosts = storedServers(accountDb());
    bool found = false;
    for (qsizetype at = 0; at < hosts.size(); ++at) {
        QJsonObject entry = hosts.at(at).toObject();
        if (entry.value("host").toString() == host) {
            entry.insert("name", name);
            entry.insert("kind", kind);
            hosts.replace(at, entry);
            found = true;
        }
    }
    if (!found) {
        hosts.append(QJsonObject{{"host", host}, {"name", name}, {"kind", kind}});
    }
    if (storeServers(hosts)) {
        emit commands_.requestSyncServers(QJsonDocument(hosts).toJson(QJsonDocument::Compact));
    }
}

void CoreAccount::forgetServer(const QString& host)
{
    QJsonArray hosts = storedServers(accountDb());
    for (qsizetype at = hosts.size() - 1; at >= 0; --at) {
        if (hosts.at(at).toObject().value("host").toString() == host) {
            hosts.removeAt(at);
        }
    }
    if (storeServers(hosts)) {
        emit commands_.requestSyncServers(QJsonDocument(hosts).toJson(QJsonDocument::Compact));
    }
}

void CoreAccount::callServer(const QString& call, const QString& host, const QString& method, const QString& target,
    const QString& contentType, const QByteArray& body)
{
    if (!loginSigner_) {
        emit events_.serverAnswered(call, 0, {}, {}, tr("The account is not open"));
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
            reply = signer->askServer(host, method, target, contentType, body);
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
                    emit account->events_.serverAnswered(call, 0, {}, {}, problem);
                    return;
                }
                emit account->events_.serverAnswered(call, reply->status,
                    QString::fromStdString(reply->contentType), QByteArray::fromStdString(reply->body), {});
            },
            Qt::QueuedConnection);
    });
}

}  // namespace bazarish::app
